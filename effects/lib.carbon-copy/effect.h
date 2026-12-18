/* Carbon Copy: a warm analog delay, after the MXR Carbon Copy (Delay, Mix, Regen and a Mod switch). MXR publishes
 * no schematic, so this is built from what the pedal is documented to do and from how bucket-brigade delays behave,
 * not from its components. Full scale is 1.0.
 *
 * The delay: one line, 20 to 600 ms, its repeats fed back through the bucket brigade's roll-off: two one-pole
 * low-passes whose corner falls as the delay gets longer (the clock slows down, so the bandwidth does too: about
 * 7 kHz at 20 ms, 2.7 kHz at 300 ms, 1.6 kHz at 600 ms), so every repeat is darker than the last. A low cut (30 Hz)
 * keeps the loop's DC out. Turning Delay bends the pitch of what is in the line, as it does on the pedal: the time
 * glides to its new value over a quarter of a second rather than jumping.
 *
 * Regen: how much of each repeat comes back, 0 to 105 % (a little over unity at the top). The repeats are fed back
 * through a soft ceiling (os::sat, at full scale), so at the top the line runs away into self-oscillation and then
 * holds there instead of blowing up.
 *
 * Mod: the chorus-like modulation switch. A slow triangle wave (0.6 Hz) moves the delay time by up to +-0.8 % of
 * itself, about +-10 cents of pitch. It fades in and out over 50 ms when the switch is flipped. (The pedal's two
 * internal trim pots set its rate and width; here they are fixed.)
 *
 * Mix: how loud the repeats are, from none to full. Like the Duck Delay, this returns only the repeats: the dry
 * signal passes by itself at full level, so the pedal's dry/wet blend is not modeled.
 *
 * Mono, as the pedal is. The rate, the width, the roll-off and the 105 % are this model's choices. */
#pragma once
#include "os/osfx.h"

struct CarbonCopy : os::Effect<CarbonCopy> {
    static constexpr os::Info info = os::Info{"Carbon Copy", os::Kind::Delay}.id("lib.carbon-copy").author("Open Stomp")
                                         .ring_out();
    static constexpr const char *ONOFF[2] = {"Off", "On"};

    os::Knob delay{"Delay", 20.0f, 600.0f, 300.0f, os::Unit::ms, os::Taper::Log, os::Glide::None};
    os::Knob regen{"Regen", 0.0f, 1.0f, 0.4f, os::Unit::Percent};
    os::Knob mix{"Mix", 0.0f, 1.0f, 0.5f, os::Unit::Percent};
    os::Knob mod{"Mod", ONOFF, 2, 0};

    static constexpr float REGEN_MAX = 1.05f;                    /* the feedback gain at Regen full */
    static constexpr float BW_HZ = 8000.0f, BW_KNEE_MS = 150.0f; /* the roll-off: BW_HZ / (1 + delay / BW_KNEE_MS) */
    static constexpr float LOCUT_HZ = 30.0f;
    static constexpr float MOD_HZ = 0.6f, MOD_FRACTION = 0.008f; /* the modulation's rate, and its width as a fraction of the delay */
    static constexpr float SOFT = 1.0f;                          /* full scale: where the feedback flattens */

    os::DelayLine line;
    os::LowPass1 hicut1, hicut2, locut;
    float d = -1.0f, target = 0.0f, glide = 0.0f;               /* the delay in samples now, its target, its speed */
    float phase = 0.0f, phase_inc = 0.0f;                        /* the modulation's triangle wave */
    float mod_amt = 0.0f, mod_target = 0.0f, mod_k = 0.0f;       /* how much of it, and its speed */

    void init(os::Host &host)
    {
        line.init(host, (int)(0.65f * fs()) + 8);               /* 650 ms: 600, and the modulation's swing */
        locut.set(LOCUT_HZ, fs());
        glide = 1.0f / (0.25f * fs());
        phase_inc = MOD_HZ / fs();
        mod_k = 1.0f / (0.05f * fs());
    }
    void block()
    {
        float ms = delay;
        target = ms * 0.001f * fs();
        if (d < 0.0f) d = target;
        mod_target = mod.index() ? 1.0f : 0.0f;
        float now_ms = d * 1000.0f / fs();                       /* the bandwidth follows the delay as it glides */
        float hz = os::clamp(BW_HZ / (1.0f + now_ms / BW_KNEE_MS), 20.0f, 0.45f * fs());
        hicut1.set(hz, fs());
        hicut2.set(hz, fs());
    }
    float sample(float in)
    {
        float fb = REGEN_MAX * ramp(regen), m = ramp(mix);
        d += (target - d) * glide;
        phase += phase_inc;
        if (phase >= 1.0f) phase -= 1.0f;
        float tri = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;   /* -1 to 1 */
        mod_amt += (mod_target - mod_amt) * mod_k;
        float wet = hicut2.tick(hicut1.tick(line.tapf(d * (1.0f + mod_amt * MOD_FRACTION * tri))));
        float loop = locut.hp(wet);
        line.in(in + SOFT * os::sat(fb * loop * (1.0f / SOFT)));
        return wet * m;                                          /* the repeats only: the dry signal passes by itself */
    }
};
OS_EFFECT(CarbonCopy)
