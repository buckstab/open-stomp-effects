#pragma once
// SemiShift semitone pitch shifter for the Open Stomp effect SDK.
//
// Two knobs, one os::Effect struct, OS_EFFECT(...) registration.
// Float-only DSP; no libm or heap allocation.
//
// Original time-domain design (correlation-aligned delay-line splicing),
// not a model of any specific pedal. Designed for 48 kHz.
//
// License: GPL-3.0, consistent with the reference effect repository.
#include "os/osfx.h"

// Enumeration values are indices: 0 = DOWN, 1 = UP.
static constexpr const char* MODES[] = {"DOWN", "UP"};
static constexpr const char* SEMITONES[] = {
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"
};

namespace semishift {
constexpr int kSize   = 8192;                     // 32 KB, power of two
constexpr int kMask   = kSize - 1;
constexpr int kFade   = 256;                      // splice crossfade
constexpr int kSearch = 192;                      // samples reserved for search
constexpr int kLagMin = kFade + kSearch + 32;     // 480
constexpr int kLagMax = 1056;                     // periods down to ~45 Hz
constexpr int kWindow = 384;                      // correlation window
constexpr float kStart = 600.0f;                  // safe read delay

inline float clamp01(float x) {
    if (x < 0.0f) return 0.0f;
    if (x > 1.0f) return 1.0f;
    return x;
}

// 2^(n/12) for n = 0..12.
inline float semitoneRatio(int n) {
    static constexpr float t[13] = {
        1.000000000f, 1.059463094f, 1.122462048f, 1.189207115f, 1.259921050f,
        1.334839854f, 1.414213562f, 1.498307077f, 1.587401052f, 1.681792831f,
        1.781797436f, 1.887748625f, 2.000000000f };
    return t[n];
}

struct Ring {
    float buf[kSize] = {};
    int write = 0;

    void push(float x) {
        write = (write + 1) & kMask;
        buf[write] = x;
    }
    inline float at(int i) const { return buf[(i + 2 * kSize) & kMask]; }

    // 4-point Hermite read, `d` samples behind the newest input.
    float read(float d) const {
        if (d < 2.0f) d = 2.0f;
        const int di = static_cast<int>(d);
        const float t = 1.0f - (d - static_cast<float>(di));
        const int i = write - di - 1;
        const float a = at(i - 1), b = at(i), c = at(i + 1), e = at(i + 2);
        const float c1 = 0.5f * (c - a);
        const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * e;
        const float c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }
    void reset() {
        for (int i = 0; i < kSize; ++i) buf[i] = 0.0f;
        write = 0;
    }
};

// Finds the splice jump that best matches the waveform, one lag per sample.
struct Splicer {
    bool searching = false, fine = false, ready = false;
    int ref = 0, lag = 0, lagEnd = 0, bestLag = kLagMin, dir = 1;
    float bestScore = -1.0e30f;

    void start(const Ring &r, float delay, int direction) {
        dir = direction;                          // +1 = jump older, -1 = newer
        ref = (r.write - static_cast<int>(delay) + kSize) & kMask;
        lag = bestLag = kLagMin;
        lagEnd = kLagMax;
        bestScore = -1.0e30f;
        fine = ready = false;
        searching = true;
    }

    // Coarse pass (step 4), then +/-3 refinement.
    void step(const Ring &r) {
        const int stride = fine ? 1 : 4;
        const int other = ref - dir * lag;
        float xy = 0.0f, yy = 1.0e-9f;
        for (int k = 0; k < kWindow; k += stride) {
            const float p = r.at(ref - k);
            const float q = r.at(other - k);
            xy += p * q;
            yy += q * q;
        }
        // Signed, squared normalised correlation (no sqrt needed).
        const float score = (xy < 0.0f ? -xy : xy) * xy / yy;
        if (score > bestScore) { bestScore = score; bestLag = lag; }

        lag += stride;
        if (lag <= lagEnd) return;
        if (!fine) {
            fine = true;
            lag = bestLag - 3 < kLagMin ? kLagMin : bestLag - 3;
            lagEnd = bestLag + 3 > kLagMax ? kLagMax : bestLag + 3;
            bestScore = -1.0e30f;
        } else {
            searching = false;
            ready = true;
        }
    }
    void reset() { searching = fine = ready = false; }
};
} // namespace semishift

struct PitchShiftPedal : os::Effect<PitchShiftPedal> {
    static constexpr os::Info info =
        os::Info{"Pitch Drop", os::Kind::Drive}.id("lib.pitchdrop").author("Open Stomp");

    // Categorical knob with two labeled options; default index 1 = UP.
    os::Knob mode{"Mode", MODES, 2, 1};
    // Categorical knob with 13 discrete selections; default index 1 = 1 semitone.
    os::Knob semitone{"Semitone", SEMITONES, 13, 1};

    semishift::Ring ring;
    semishift::Splicer splicer;
    float ratio = 1.0f;
    float delayA = semishift::kStart;             // active read head
    float delayB = semishift::kStart;             // outgoing read head
    int fade = 0;

    void init(os::Host &) {}

    void reset() {
        ring.reset();
        splicer.reset();
        delayA = delayB = semishift::kStart;
        fade = 0;
    }

    void knobs_changed() {
        // Enum knob value is the chosen semitone index (0..12), not a percent.
        int n = static_cast<int>(semitone);
        if (n < 0) n = 0;
        if (n > 12) n = 12;
        const float up = semishift::semitoneRatio(n);
        // Enumerated knob reports selection index, not a percentage.
        const int modeIndex = static_cast<int>(mode);
        const float r = (modeIndex == 1) ? up : 1.0f / up;
        if (r == ratio) return;
        ratio = r;
        splicer.reset();
        delayB = delayA;                          // fade to a safe position
        delayA = semishift::kStart;
        fade = semishift::kFade;
    }

    float sample(float in) {
        using namespace semishift;
        ring.push(in);
        if (ratio == 1.0f && fade == 0) return in;   // 0 semitones: dry

        float y = ring.read(delayA);
        if (fade > 0) {
            float g = static_cast<float>(fade) / static_cast<float>(kFade);
            g = g * g * (3.0f - 2.0f * g);
            y += g * (ring.read(delayB) - y);
            delayB += 1.0f - ratio;
            --fade;
        }
        delayA += 1.0f - ratio;

        if (ratio != 1.0f && fade == 0) {
            const bool up = ratio > 1.0f;
            const float trigger = up ? 4.0f + (kFade + kSearch) * (ratio - 1.0f)
                                     : static_cast<float>(kLagMax + 64);
            const bool due = up ? delayA <= trigger : delayA >= trigger;
            if (due && !splicer.searching && !splicer.ready)
                splicer.start(ring, delayA, up ? 1 : -1);
            if (splicer.searching) splicer.step(ring);
            if (splicer.ready) {
                delayB = delayA;
                delayA += static_cast<float>(splicer.dir * splicer.bestLag);
                fade = kFade;
                splicer.ready = false;
            }
        }
        return y;
    }
};

OS_EFFECT(PitchShiftPedal)
