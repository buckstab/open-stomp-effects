/*
 * JB Nano: compact clean compressor with switchable treble boost.
 * Original behavioral DSP, inspired by JangleBox JB Nano.
 * Unpublished circuit parameters are intentionally approximated.
 * Open Stomp interface following the user's Ratt2 effect.h example.
 */
#pragma once
#include "os/osfx.h"

struct JBNano : os::Effect<JBNano> {
    static constexpr os::Info info = os::Info{"JB Nano", os::Kind::Drive}
        .id("lib.jb-nano").author("Community");

    os::Knob gain{"Gain", 0.0f, 1.0f, 0.5f};
    os::Knob attack{"Attack", 0.0f, 1.0f, 0.5f};
    // Hardware's second footswitch, represented as an on/off parameter.
    os::Knob tboost{"T-Boost", 0.0f, 1.0f, 0.0f};

    float envelope = 0.0f;
    float reduction = 1.0f;
    float target = 1.0f;
    float treble_lp = 0.0f;
    unsigned control_count = 0;
    float env_attack = 0.0f, env_release = 0.0f, treble_coef = 0.0f;
    float knee_level = 0.02f, strength = 0.5f;
    os::Smooth output;

    void init(os::Host &) { knobs_changed(); }

    void reset() {
        envelope = 0.0f;
        reduction = target = 1.0f;
        treble_lp = 0.0f;
        control_count = 0;
        output.reset();
    }

    void knobs_changed() {
        const float sample_rate = fs();
        if (sample_rate <= 0.0f) return;

        const float g = os::clamp(float(gain), 0.0f, 1.0f);
        const float a = os::clamp(float(attack), 0.0f, 1.0f);
        // Gain changes both output makeup and compression threshold.
        // Attack controls intensity (as described by the manufacturer's manual),
        // not just an attack-time knob. These mappings are design estimates.
        const float threshold_db = -18.0f - 19.0f * g - 6.0f * a;
        knee_level = os::db_to_gain(threshold_db);
        strength = 0.08f + 0.80f * a;

        // Approximately 5-12 ms transient response, ~140 ms release.
        const float attack_ms = 12.0f - 7.0f * a;
        env_attack = (attack_ms * sample_rate) / (1000.0f + attack_ms * sample_rate);
        env_release = (140.0f * sample_rate) / (1000.0f + 140.0f * sample_rate);
        treble_coef = sample_rate / (sample_rate + 6.28318530718f * 2300.0f);
        // Level at noon is moderately raised, for jangly sustain.
        output.to(os::db_to_gain(-6.0f + 20.0f * g));
    }

    void block() { output.glide(glide_k()); }

    void run(const float *x, float *y, int n) {
        const bool bright = float(tboost) >= 0.5f;
        for (int i = 0; i < n; ++i) {
            const float input = x[i];
            const float detector = input >= 0.0f ? input : -input;
            const float c = detector > envelope ? env_attack : env_release;
            envelope = c * envelope + (1.0f - c) * detector;

            // Update compression law every eight samples to save DSP cycles;
            // smooth the resulting gain at audio rate to prevent stepping.
            if ((control_count++ & 7u) == 0u) {
                const float excess = envelope > knee_level
                    ? (envelope - knee_level) / knee_level : 0.0f;
                // Rational compression curve avoids libm in the DSP loop.
                target = 1.0f / (1.0f + strength * excess);
            }
            reduction += 0.09f * (target - reduction);
            const float compressed = input * reduction * output.at(frac(i));

            // Fixed, gently rising treble lift, activated via T-Boost.
            treble_lp = (1.0f - treble_coef) * compressed
                      + treble_coef * treble_lp;
            y[i] = bright ? compressed + 0.75f * (compressed - treble_lp)
                          : compressed;
        }
    }
};
OS_EFFECT(JBNano)
