/*
 * EngagerBoost: clean boost and 3-band EQ inspired by Fender Engager Boost.
 * Original behavioral DSP approximation; not a circuit-level emulation.
 * EQ shelf corners and Q are estimates, see README.
 */
#pragma once
#include "os/osfx.h"
#include <cmath>

struct EngagerBoost : os::Effect<EngagerBoost> {
    static constexpr os::Info info = os::Info{"Engager Boost", os::Kind::Drive}
        .id("lib.engager-boost").author("Community");

    os::Knob level{"Level", 0.0f, 1.0f, 0.0f};
    os::Knob bass{"Bass", 0.0f, 1.0f, 0.5f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.5f};
    os::Knob treble{"Treble", 0.0f, 1.0f, 0.5f};
    os::Knob frequency{"Frequency", 0.0f, 1.0f, 0.0f};

    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() { z1 = z2 = 0.0f; }

        void set(double B0, double B1, double B2,
                 double A0, double A1, double A2) {
            if (A0 == 0.0) return;
            b0 = static_cast<float>(B0 / A0);
            b1 = static_cast<float>(B1 / A0);
            b2 = static_cast<float>(B2 / A0);
            a1 = static_cast<float>(A1 / A0);
            a2 = static_cast<float>(A2 / A0);
        }

        float tick(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void peak(float fs, float hz, float db, float q) {
            // Explicitly promote *all* operands for a double-precision calculation.
            const double w = 6.283185307179586 * static_cast<double>(hz)
                           / static_cast<double>(fs);
            const double c = std::cos(w), s = std::sin(w);
            const double A = std::pow(10.0, static_cast<double>(db) / 40.0);
            const double alpha = s / (2.0 * static_cast<double>(q));
            set(1.0 + alpha*A, -2.0*c, 1.0 - alpha*A,
                1.0 + alpha/A, -2.0*c, 1.0 - alpha/A);
        }

        void shelf(float fs, float hz, float db, bool high) {
            // RBJ shelf with slope S=1.
            const double w = 6.283185307179586 * static_cast<double>(hz)
                           / static_cast<double>(fs);
            const double c = std::cos(w), s = std::sin(w);
            const double A = std::pow(10.0, static_cast<double>(db) / 40.0);
            const double t = 2.0 * std::sqrt(A) * (s / std::sqrt(2.0));
            const double ap = A + 1.0, am = A - 1.0;
            if (!high) {
                set(A*(ap-am*c+t), 2.0*A*(am-ap*c), A*(ap-am*c-t),
                    ap+am*c+t, -2.0*(am+ap*c), ap+am*c-t);
            } else {
                set(A*(ap+am*c+t), -2.0*A*(am+ap*c), A*(ap+am*c-t),
                    ap-am*c+t, 2.0*(am-ap*c), ap-am*c-t);
            }
        }
    };

    Biquad low, mid, high;
    os::Smooth output;

    void init(os::Host &) { knobs_changed(); }
    void reset() {
        low.reset(); mid.reset(); high.reset(); output.reset();
    }

    void knobs_changed() {
        const float sample_rate = fs();
        if (sample_rate <= 0.0f) return;
        const float maximum = 0.45f * sample_rate;
        const float low_hz = os::clamp(120.0f, 20.0f, maximum);
        const float high_hz = os::clamp(3200.0f, 20.0f, maximum);
        const float mid_hz = os::clamp(float(frequency) < 0.5f ? 400.0f : 800.0f,
                                       20.0f, maximum);
        low.shelf(sample_rate, low_hz, 24.0f * (float(bass) - 0.5f), false);
        mid.peak(sample_rate, mid_hz, 24.0f * (float(middle) - 0.5f), 0.85f);
        high.shelf(sample_rate, high_hz, 24.0f * (float(treble) - 0.5f), true);
        output.to(os::db_to_gain(20.0f * float(level)));
    }

    void block() { output.glide(glide_k()); }

    void run(const float *x, float *y, int n) {
        for (int i = 0; i < n; ++i) {
            float v = low.tick(x[i]);
            v = mid.tick(v);
            v = high.tick(v);
            y[i] = v * output.at(frac(i));
        }
    }
};
OS_EFFECT(EngagerBoost)
