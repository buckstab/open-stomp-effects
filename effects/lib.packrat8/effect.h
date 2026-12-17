/* PackRat-inspired nine-voice RAT-style distortion for Open Stomp.
 * Independent approximation, not circuit-level JHS/ProCo modeling.
 * Single precision, no libm in sample loop, no oversampling.
 */
#pragma once
#include "os/osfx.h"

struct PackRat : os::Effect<PackRat> {
    static constexpr os::Info info = os::Info{"PackRat Style", os::Kind::Drive}
        .id("lib.packrat8").author("Community");

    os::Knob volume{"Volume", 0.0f, 1.0f, 0.45f};
    os::Knob distortion{"Distortion", 0.0f, 1.0f, 0.50f};
    os::Knob filter{"Filter", 0.0f, 1.0f, 0.50f};
    // 0..8: OG, White Face, Turbo, BRAT, Dirty, LA, Landgraff,
    // Caroline Wave Cannon, JHS. Choose the closest integer.
    os::Knob mode{"Mode", 0.0f, 8.0f, 0.0f};

    struct LowPass {
        float a = 0.0f, z = 0.0f;
        void set(float hz, float sample_rate) {
            const float k = 6.28318530718f * hz;
            a = k / (sample_rate + k);
        }
        void reset() { z = 0.0f; }
        float tick(float x) { z += a * (x - z); return z; }
    };

    LowPass input_low, pre_low, post_low, tone_low;
    os::Smooth output;
    float dc_x = 0.0f, dc_y = 0.0f;
    float drive = 1.0f, ceiling = 0.7f, makeup = 1.0f;
    float soft = 0.05f, filter_hz = 2600.0f;
    bool rail = false;
    int current_mode = -1;

    static float absf(float x) { return x < 0.0f ? -x : x; }
    static float hardclip(float x, float t) {
        return x > t ? t : (x < -t ? -t : x);
    }
    static float softclip(float x, float shoulder) {
        const float ab = absf(x);
        return x / (1.0f + ab / shoulder);
    }

    void init(os::Host &) { knobs_changed(); }

    void reset() {
        input_low.reset(); pre_low.reset(); post_low.reset(); tone_low.reset();
        dc_x = dc_y = 0.0f;
        output.reset();
    }

    void knobs_changed() {
        const float sr = fs();
        if (sr <= 0.0f) return;
        const float d = os::clamp(float(distortion), 0.0f, 1.0f);
        const float f = os::clamp(float(filter), 0.0f, 1.0f);
        const float v = os::clamp(float(volume), 0.0f, 1.0f);
        const int m = (int)(os::clamp(float(mode), 0.0f, 8.0f) + 0.5f);

        // Mode-dependent numbers below are artistic estimates, not hardware values.
        // Arrays: drive factor, limiter threshold, soft-clipping fraction,
        // pre-drive bass corner, pre clipping treble corner, post corner, and output.
        static constexpr float drive_mult[9] = {1.0f,1.05f,0.78f,1.08f,1.30f,1.02f,1.1f,1.22f,1.15f};
        static constexpr float thresholds[9] = {0.65f,0.65f,1.45f,0.72f,0.42f,0.82f,0.76f,0.60f,0.85f};
        static constexpr float softness[9] = {0.05f,0.05f,0.02f,0.48f,0.20f,0.94f,0.25f,0.36f,0.25f};
        static constexpr float bass_hz[9] = {90.f,90.f,90.f,75.f,110.f,100.f,75.f,110.f,65.f};
        static constexpr float pre_hz[9] = {4800.f,4800.f,5500.f,4000.f,3800.f,4800.f,5300.f,4500.f,5200.f};
        static constexpr float post_hz[9] = {6200.f,6200.f,6500.f,5000.f,4200.f,5700.f,6500.f,4900.f,6500.f};
        static constexpr float output_mult[9] = {1.f,1.f,1.1f,1.f,0.95f,1.f,1.05f,1.05f,1.35f};

        drive = (1.2f + 56.0f*d*d) * drive_mult[m];
        ceiling = thresholds[m];
        soft = softness[m];
        rail = m == 5; // LA: approximate rail-overload rather than diode clip.
        makeup = output_mult[m];
        if (m != current_mode) {
            input_low.set(bass_hz[m], sr);
            pre_low.set(pre_hz[m], sr);
            post_low.set(post_hz[m], sr);
            // Filter taper differs for White Face; reversed here only for LA
            // as an explicit sound-design choice (not verified hardware wiring).
            current_mode = m;
            input_low.reset(); pre_low.reset(); post_low.reset(); tone_low.reset();
            dc_x = dc_y = 0.0f;
        }
        float shaped = f;
        if (m == 1) shaped = f*f;  // Different White Face taper.
        if (m == 5) shaped = 1.0f-f; // Artist's alternative slope.
        // The standard RAT Filter darkens as it turns clockwise.
        filter_hz = os::clamp(8500.0f - 7500.0f*shaped, 700.0f, 9000.0f);
        tone_low.set(filter_hz, sr);
        // Volume zero = silence. Mode compensation is estimated.
        output.to((v*v*3.0f) * makeup);
    }

    void block() { output.glide(glide_k()); }

    void run(const float *x, float *y, int n) {
        for (int i = 0; i < n; ++i) {
            const float input = x[i];
            const float hp = input - input_low.tick(input);
            const float amplified = drive * pre_low.tick(hp);
            const float clipped = rail
                ? softclip(amplified, ceiling * 0.85f)
                : hardclip(amplified, ceiling);
            // BRAT and other modified modes get an additional soft stage.
            const float rounded = softclip(amplified, ceiling * 1.3f);
            const float mixed = clipped * (1.0f-soft) + rounded * soft;
            const float voiced = tone_low.tick(post_low.tick(mixed));
            const float dc = voiced - dc_x + 0.999f * dc_y;
            dc_x = voiced; dc_y = dc;
            y[i] = dc * output.at(frac(i));
        }
    }
};
OS_EFFECT(PackRat)
