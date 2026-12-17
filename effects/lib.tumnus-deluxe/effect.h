/*
 * Tumnus Deluxe: Klon-inspired clean/overdrive blend + 3-band EQ + Hot mode.
 * Behavioral approximation, NOT a measured Wampler circuit simulation.
 * Mono Open Stomp effect patterned after the supplied effect.h.
 * Float-only hot path; no libm calls or implicit double promotion.
 */
#pragma once
#include "os/osfx.h"

struct TumnusDeluxe : os::Effect<TumnusDeluxe> {
    static constexpr os::Info info = os::Info{"Tumnus Deluxe", os::Kind::Drive}
        .id("lib.tumnus-deluxe").author("Community");

    os::Knob volume{"Volume", 0.0f, 1.0f, 0.5f};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.35f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob mid{"Mid", 0.0f, 1.0f, 0.5f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    // 0 = Normal; 1 = Hot. Hardware bypass is handled by the host.
    os::Knob hot{"Hot", 0.0f, 1.0f, 0.0f};

    struct LP {
        float a = 0.0f;
        float z = 0.0f;
        void set(float hz, float fs) {
            const float k = 6.28318530718f * hz;
            a = k / (fs + k); // Stable one-pole approximation.
        }
        void reset() { z = 0.0f; }
        float tick(float x) { z += a * (x - z); return z; }
    };

    LP prebass, wetlow, basslp, midlow, midhigh, treblelp;
    os::Smooth level;
    float drive = 1.0f, wetmix = 0.3f, cleanmix = 0.7f;
    float bass_gain = 1.0f, mid_gain = 1.0f, treble_gain = 1.0f;
    float dc_x1 = 0.0f, dc_y1 = 0.0f;

    void init(os::Host &) {
        const float sr = fs();
        if (sr <= 0.0f) return;
        prebass.set(130.0f, sr); // Low cut feeding the driven path.
        wetlow.set(4000.0f, sr); // Smooth the upper drive harmonics.
        basslp.set(170.0f, sr);
        midlow.set(360.0f, sr);
        midhigh.set(1150.0f, sr);
        treblelp.set(2400.0f, sr);
        knobs_changed();
    }

    void reset() {
        prebass.reset(); wetlow.reset(); basslp.reset();
        midlow.reset(); midhigh.reset(); treblelp.reset();
        dc_x1 = dc_y1 = 0.0f;
        level.reset();
    }

    void knobs_changed() {
        const float g = os::clamp(float(gain), 0.0f, 1.0f);
        const bool hotter = float(hot) >= 0.5f;
        // Normal/Hot differ most at high Gain, as described in Wampler manual.
        drive = 1.0f + 38.0f * g * g * (hotter ? (1.0f + 0.85f * g) : 1.0f);
        // The blend tilts toward dirt as Gain rises; retains clean pick attack.
        wetmix = 0.12f + 0.80f * g;
        cleanmix = 1.0f - 0.70f * g;

        // EQ ranges are approximate, NOT published Tumnus Deluxe specifications.
        bass_gain = os::db_to_gain(24.0f * (float(bass) - 0.5f));
        mid_gain = os::db_to_gain(24.0f * (float(mid) - 0.5f));
        treble_gain = os::db_to_gain(20.0f * (float(treble) - 0.5f));
        level.to(os::db_to_gain(-24.0f + 36.0f * float(volume)));
    }

    void block() { level.glide(glide_k()); }

    static float soft_clip(float x) {
        // Smooth, gently asymmetric limiting. No diodes or components asserted.
        const float ab = x >= 0.0f ? x : -x;
        const float shoulder = x >= 0.0f ? 0.62f : 0.72f;
        return x / (1.0f + ab / shoulder);
    }

    void run(const float *x, float *y, int n) {
        for (int i = 0; i < n; ++i) {
            const float dry = x[i];
            const float highpassed = dry - prebass.tick(dry);
            float driven = soft_clip(drive * highpassed);
            driven = 1.65f * wetlow.tick(driven);
            float v = cleanmix * dry + wetmix * driven;

            // A simple mid-forward voicing and independently variable EQ.
            const float b = basslp.tick(v);
            const float midband = midhigh.tick(v) - midlow.tick(v);
            const float highs = v - treblelp.tick(v);
            v += (bass_gain - 1.0f) * b
               + (mid_gain - 1.0f) * midband
               + (treble_gain - 1.0f) * highs;

            // Remove very-low-frequency offset from asymmetric clipping.
            const float ac = v - dc_x1 + 0.999f * dc_y1;
            dc_x1 = v;
            dc_y1 = ac;
            y[i] = ac * level.at(frac(i));
        }
    }
};
OS_EFFECT(TumnusDeluxe)
