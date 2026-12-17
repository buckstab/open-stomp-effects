/* BD-2 Blues Driver inspired Open Stomp effect.
 * Original behavioral DSP, not a measured BOSS circuit or transistor model.
 * Designed to compile with -Werror -Wdouble-promotion.
 */
#pragma once
#include "os/osfx.h"

struct BluesDriverBD2 : os::Effect<BluesDriverBD2> {
    static constexpr os::Info info = os::Info{"BD-2 Blues Driver", os::Kind::Drive}
        .id("lib.bd-2").author("Community");

    os::Knob level{"Level", 0.0f, 1.0f, 0.55f};
    os::Knob tone{"Tone", 0.0f, 1.0f, 0.5f};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.35f};

    struct OnePole {
        float a = 0.0f, z = 0.0f;
        void set(float hz, float sample_rate) {
            const float omega = 6.28318530718f * hz;
            a = omega / (sample_rate + omega);
        }
        void reset() { z = 0.0f; }
        float tick(float x) { z += a * (x - z); return z; }
    };

    OnePole input_low, stage1_low, stage2_low, tone_low;
    float dc_prev_x = 0.0f, dc_prev_y = 0.0f;
    float drive1 = 1.0f, drive2 = 1.0f, mix = 0.25f;
    float tone_high = 0.0f;
    os::Smooth output;

    static float clip1(float x) {
        const float a = x >= 0.0f ? x : -x;
        return x / (1.0f + a / (x >= 0.0f ? 0.85f : 0.95f));
    }
    static float clip2(float x) {
        const float a = x >= 0.0f ? x : -x;
        return x / (1.0f + a / (x >= 0.0f ? 0.60f : 0.68f));
    }

    void init(os::Host &) {
        const float sr = fs();
        if (sr <= 0.0f) return;
        input_low.set(95.0f, sr);
        stage1_low.set(5500.0f, sr);
        stage2_low.set(3700.0f, sr);
        tone_low.set(1700.0f, sr);
        knobs_changed();
    }

    void reset() {
        input_low.reset(); stage1_low.reset();
        stage2_low.reset(); tone_low.reset();
        dc_prev_x = dc_prev_y = 0.0f;
        output.reset();
    }

    void knobs_changed() {
        const float g = os::clamp(float(gain), 0.0f, 1.0f);
        const float t = os::clamp(float(tone), 0.0f, 1.0f);
        const float l = os::clamp(float(level), 0.0f, 1.0f);
        // Two drive stages. Raising gain increases both saturation and level.
        drive1 = 1.0f + 18.0f * g * g;
        drive2 = 1.0f + 12.0f * g * g;
        mix = 0.20f + 0.78f * g;
        // Passive-style tilt: darker at 0, brighter at 1 (design estimate).
        tone_high = (t - 0.5f) * 1.50f;
        // Level at 0 is silent. 0.5 is approximately unity into nominal signals.
        output.to(l * l * 4.0f);
    }

    void block() { output.glide(glide_k()); }

    void run(const float *x, float *y, int n) {
        for (int i = 0; i < n; ++i) {
            const float in = x[i];
            // Mild bass attenuation through the main clipping section.
            const float hp = in - input_low.tick(in);
            const float a = stage1_low.tick(clip1(hp * drive1));
            const float b = stage2_low.tick(clip2(a * drive2));
            // Preserve some guitar articulation near lower Gain settings.
            float v = (1.0f - mix) * in + mix * b;
            const float low = tone_low.tick(v);
            v += tone_high * (v - low);
            // First-order DC blocker following asymmetric nonlinear stages.
            const float dc = v - dc_prev_x + 0.999f * dc_prev_y;
            dc_prev_x = v;
            dc_prev_y = dc;
            y[i] = dc * output.at(frac(i));
        }
    }
};
OS_EFFECT(BluesDriverBD2)
