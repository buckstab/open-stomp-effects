// Drop Tune: an original approximation of DigiTech Drop for Open Stomp.
// Fixed memory, mono, floats only, no heap or libm in audio callbacks.
// License: GPL-3.0-or-later.
#include "os/osfx.h"

namespace drop_dsp {
inline float clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float window(float p) { return p < 0.5f ? 2.0f*p : 2.0f*(1.0f-p); }
// Values are 2^(-semitones/12), for 1..7, OCT and OCT+DRY.
static constexpr float ratio[9] = {
    0.943874313f, 0.890898718f, 0.840896415f,
    0.793700526f, 0.749153538f, 0.707106781f,
    0.667419927f, 0.5f, 0.5f
};
}

struct DropTune : os::Effect<DropTune> {
    // Drive is a known kind in the supplied SDK example.
    static constexpr os::Info info =
        os::Info{"Drop Tune", os::Kind::Drive}.id("lib.drop-tune").author("Open Stomp");
    os::Knob amount{"Drop", 0.0f, 1.0f, 0.0f, os::Unit::Percent};
    os::Knob engage{"Engage", 0.0f, 1.0f, 1.0f, os::Unit::Percent};

    static constexpr int kSize = 8192;
    static constexpr int kMask = kSize - 1;
    float ring[kSize] = {};
    int writeHead = 0;
    float phase = 0.0f, grain = 2205.0f, step = 0.0f;
    float target = 1.0f, engaged = 1.0f, smoothing = 0.004f;
    bool octaveDry = false;

    void init(os::Host &) {
        float rate = fs();
        if (rate < 8000.0f) rate = 8000.0f;
        grain = drop_dsp::clamp(0.05f * rate, 256.0f, 8160.0f);
        smoothing = drop_dsp::clamp(200.0f / rate, 0.0001f, 1.0f);
        reset();
        knobs_changed();
    }
    void reset() {
        for (int i = 0; i < kSize; ++i) ring[i] = 0.0f;
        writeHead = 0;
        phase = 0.0f;
        engaged = target;
    }
    void knobs_changed() {
        float a = drop_dsp::clamp(static_cast<float>(amount), 0.0f, 1.0f);
        int mode = static_cast<int>(a * 9.0f);
        if (mode > 8) mode = 8;
        step = (1.0f - drop_dsp::ratio[mode]) / grain;
        octaveDry = mode == 8;
        target = static_cast<float>(engage) >= 0.5f ? 1.0f : 0.0f;
    }
    inline float read(float delay) const {
        float p = static_cast<float>(writeHead) - delay;
        if (p < 0.0f) p += static_cast<float>(kSize);
        int i = static_cast<int>(p);
        float frac = p - static_cast<float>(i);
        return ring[i & kMask] * (1.0f - frac) + ring[(i+1) & kMask] * frac;
    }
    float sample(float in) {
        ring[writeHead] = in;
        float p2 = phase + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;
        float wet = drop_dsp::window(phase) * read(8.0f + phase * grain)
                  + drop_dsp::window(p2) * read(8.0f + p2 * grain);
        phase += step;
        if (phase >= 1.0f) phase -= 1.0f;
        writeHead = (writeHead + 1) & kMask;
        // Octave-and-dry is an equal-gain mix; Engage is smoothed around bypass.
        float effected = octaveDry ? 0.5f * (wet + in) : wet;
        engaged += smoothing * (target - engaged);
        return in + engaged * (effected - in);
    }
};
OS_EFFECT(DropTune)
