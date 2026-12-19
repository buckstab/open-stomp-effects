/* MT-2 Metal Zone inspired Open Stomp effect.
 * Independent behavioral approximation, NOT a Boss circuit replica.
 * Mono; float DSP; no allocations in audio callback.
 */
#pragma once
#include "os/osfx.h"
#include <cmath>

struct MetalZoneMT2 : os::Effect<MetalZoneMT2> {
    static constexpr os::Info info = os::Info{"MT-2", os::Kind::Drive}
        .id("lib.mt-2").author("Open Stomp");

    os::Knob level{"Level", 0.0f, 1.0f, 0.40f};
    os::Knob dist{"Dist", 0.0f, 1.0f, 0.55f};
    os::Knob low{"Low", 0.0f, 1.0f, 0.50f};
    os::Knob high{"High", 0.0f, 1.0f, 0.50f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.50f};
    os::Knob mid_freq{"Mid Freq", 0.0f, 1.0f, 0.50f};

    struct OnePole {
        float a = 0.0f, z = 0.0f;
        void set(float hz, float sr) {
            const float w = 6.28318530718f * hz;
            a = w / (sr + w);
        }
        void reset() { z = 0.0f; }
        float tick(float x) { z += a * (x - z); return z; }
    };
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
        void reset() { z1 = z2 = 0.0f; }
        void set(float B0, float B1, float B2,
                 float A0, float A1, float A2) {
            const float inv = 1.0f / A0;
            b0 = B0 * inv; b1 = B1 * inv; b2 = B2 * inv;
            a1 = A1 * inv; a2 = A2 * inv;
        }
        float tick(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void peak(float sr, float freq, float db, float q) {
            const float w = 6.28318530718f * freq / sr;
            const float c = std::cos(w), s = std::sin(w);
            const float A = std::pow(10.0f, db / 40.0f);
            const float alpha = s / (2.0f * q);
            set(1.0f + alpha*A, -2.0f*c, 1.0f - alpha*A,
                1.0f + alpha/A, -2.0f*c, 1.0f - alpha/A);
        }
        void shelf(float sr, float freq, float db, bool hi) {
            // RBJ low/high shelf, slope S=1.
            const float w = 6.28318530718f * freq / sr;
            const float c = std::cos(w), s = std::sin(w);
            const float A = std::pow(10.0f, db / 40.0f);
            const float t = std::sqrt(2.0f*A) * s;
            const float ap = A + 1.0f, am = A - 1.0f;
            if (!hi) {
                set(A*(ap-am*c+t), 2.0f*A*(am-ap*c), A*(ap-am*c-t),
                    ap+am*c+t, -2.0f*(am+ap*c), ap+am*c-t);
            } else {
                set(A*(ap+am*c+t), -2.0f*A*(am+ap*c), A*(ap+am*c-t),
                    ap-am*c+t, 2.0f*(am-ap*c), ap-am*c-t);
            }
        }
    };

    OnePole input_bass, first_treble, inter_bass, second_treble, post_treble;
    Biquad bass_eq, mids_eq, highs_eq;
    os::Smooth output;
    float gain_a = 1.0f, gain_b = 1.0f;
    float dc_x = 0.0f, dc_y = 0.0f;

    static float softclip(float x, float threshold) {
        const float ab = x < 0.0f ? -x : x;
        return x / (1.0f + ab/threshold);
    }

    void init(os::Host &) {
        const float sr = fs();
        if (sr <= 0.0f) return;
        // Estimated frequency shaping, NOT manufacturer's circuit values.
        input_bass.set(95.0f, sr);
        first_treble.set(5800.0f, sr);
        inter_bass.set(180.0f, sr);
        second_treble.set(4600.0f, sr);
        post_treble.set(6000.0f, sr);
        knobs_changed();
    }
    void reset() {
        input_bass.reset(); first_treble.reset(); inter_bass.reset();
        second_treble.reset(); post_treble.reset();
        bass_eq.reset(); mids_eq.reset(); highs_eq.reset();
        dc_x = dc_y = 0.0f;
        output.reset();
    }
    void knobs_changed() {
        const float sr = fs();
        if (sr <= 0.0f) return;
        const float d = os::clamp(float(dist), 0.0f, 1.0f);
        const float f = os::clamp(float(mid_freq), 0.0f, 1.0f);
        // Gain split across two cascaded nonlinear stages.
        gain_a = 2.0f + 18.0f * d * d;
        gain_b = 2.0f + 12.0f * d * d;
        // Log mid sweep: 200 * 25^f, i.e. 200 Hz to 5 kHz.
        const float frequency = 200.0f * std::pow(25.0f, f);
        const float maximum = 0.45f * sr;
        bass_eq.shelf(sr, os::clamp(110.0f, 20.0f, maximum),
                      30.0f*(float(low)-0.5f), false);
        mids_eq.peak(sr, os::clamp(frequency,20.0f,maximum),
                     30.0f*(float(middle)-0.5f), 1.05f);
        highs_eq.shelf(sr, os::clamp(3600.0f,20.0f,maximum),
                       30.0f*(float(high)-0.5f), true);
        // Output zero mutes. Software range; not measured level potentiometer.
        const float l = os::clamp(float(level), 0.0f, 1.0f);
        output.to(2.5f*l*l);
    }
    void block() { output.glide(glide_k()); }
    void run(const float *x, float *y, int n) {
        for (int i = 0; i < n; ++i) {
            // Strong filtering between two clipping stages for tight rhythm.
            const float hp1 = x[i] - input_bass.tick(x[i]);
            float v = softclip(gain_a * hp1, 0.85f);
            v = first_treble.tick(v);
            const float hp2 = v - inter_bass.tick(v);
            v = softclip(gain_b * hp2, 0.60f);
            v = second_treble.tick(v);
            v = post_treble.tick(v);
            v = bass_eq.tick(v);
            v = mids_eq.tick(v);
            v = highs_eq.tick(v);
            const float dc = v - dc_x + 0.999f * dc_y;
            dc_x = v; dc_y = dc;
            y[i] = dc * output.at(frac(i));
        }
    }
};
OS_EFFECT(MetalZoneMT2)
