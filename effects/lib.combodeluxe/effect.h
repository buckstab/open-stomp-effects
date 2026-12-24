#pragma once
#include <os/osfx.h>
//#include <algorithm>
//#include <cmath>

// Original approximation inspired by the TC Electronic Combo Deluxe 65.
struct ComboDeluxe65 : os::Effect<ComboDeluxe> {
//struct PitchPedal : os::Effect<PitchPedal> {	
    //static constexpr int VERSION = 2;
    //static constexpr auto NAME = "Combo Deluxe 65";
	static constexpr os::Info info = os::Info{"Combo Deluxe 65", os::Kind::Drive}.id("lib.combodeluxe").author("Open Stomp");
	static constexpr const char *CHANS[2] = {"Green", "Red"};

	os::Knob time{"Time", 0.0f, 1.0f, 0.5f};
    os::Knob reverb{"Reverb", 0.0f, 1.0f, 0.20f};
    os::Knob gain{"Gain", 0.0f, 1.0f, 0.30f};
    os::Knob level{"Level", 0.0f, 1.0f, 0.30f};
    os::Knob bass{"Bass", 0.0f, 1.0, 0.50f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.50f};
    os::Knob treble{"Treble", 0.0f, 1.0, 0.50f};
    //os::Knob channel{"Channel", 0.0f};
	os::Knob channel{"Channel", CHANS, 2, 0};

    float fs = 48000.0f;
    float input_hp = 0.0f, input_lp = 0.0f;
    float bass_lp = 0.0f, mid_lp = 0.0f;
    float cab_hp = 0.0f, cab_lp = 0.0f;
    float reverb_lp = 0.0f, level_smooth = 0.42f;
    static constexpr int DELAY_SIZE = 32768;
    float delay[DELAY_SIZE]{};
    int write_pos = 0;

    static float limit(float x, float a, float b) {
        return std::max(a, std::min(x, b));
    }
    float coeff(float hz) const {
        return 1.0f - std::exp(-6.28318530718f * hz / fs);
    }
    void init(float sample_rate) {
        fs = std::max(8000.0f, sample_rate);
        reset();
    }
    void reset() {
        input_hp = input_lp = bass_lp = mid_lp = 0.0f;
        cab_hp = cab_lp = reverb_lp = 0.0f;
        level_smooth = 0.42f;
        write_pos = 0;
        for (float &v : delay) v = 0.0f;
    }
    void knobs_changed() {} // Controls are read live, including within audio blocks.

    float process(float x) {
        const float g = limit(static_cast<float>(gain), 0.0f, 1.0f);
        const float vol = limit(static_cast<float>(level), 0.0f, 1.0f);
        const float lo = limit(static_cast<float>(bass), 0.0f, 1.0f);
        const float md = limit(static_cast<float>(middle), 0.0f, 1.0f);
        const float hi = limit(static_cast<float>(treble), 0.0f, 1.0f);
        const float rev = limit(static_cast<float>(reverb), 0.0f, 1.0f);
        const bool red = static_cast<float>(channel.index()) >= 0.5f;
		//const bool red = channel.index();

        input_hp += coeff(70.0f) * (x - input_hp);
        float s = x - input_hp;
        input_lp += coeff(4400.0f) * (s - input_lp);
        s = input_lp;

        const float drive = (red ? 3.0f : 1.7f) + (red ? 32.0f : 16.0f) * g * g;
        s = std::tanh(s * drive * 1.7f) / 1.7f;
        s = std::tanh(s * (red ? 1.85f : 1.20f));

        bass_lp += coeff(180.0f) * (s - bass_lp);
        mid_lp += coeff(1100.0f) * (s - mid_lp);
        const float lows = bass_lp;
        const float mids = mid_lp - bass_lp;
        const float highs = s - mid_lp;
        s = lows * (0.25f + 1.50f * lo)
          + mids * (0.25f + 1.50f * md)
          + highs * (0.25f + 1.50f * hi);

        // Compact spring-inspired feedback delay. Not a convolution IR.
        const int d1 = std::min(DELAY_SIZE - 1, static_cast<int>(fs * 0.037f));
        const int d2 = std::min(DELAY_SIZE - 1, static_cast<int>(fs * 0.071f));
        const int d3 = std::min(DELAY_SIZE - 1, static_cast<int>(fs * 0.113f));
        const auto tap = [this](int d) {
            return delay[(write_pos + DELAY_SIZE - d) % DELAY_SIZE];
        };
        const float wet = (tap(d1) + 0.65f * tap(d2) + 0.45f * tap(d3)) * 0.47f;
        reverb_lp += coeff(2800.0f) * (wet - reverb_lp);
        // Reverb is fully OFF at 0; above 0 it mixes in wet signal.
        if (rev > 0.0f) {
            delay[write_pos] = limit(s + 0.38f * reverb_lp, -3.0f, 3.0f);
            s += reverb_lp * rev * 0.8f;
        } else {
            delay[write_pos] = 0.0f;
            reverb_lp = 0.0f;
        }
        write_pos = (write_pos + 1) % DELAY_SIZE;

        // Permanently enabled simplified cab-like filtering.
        cab_hp += coeff(95.0f) * (s - cab_hp);
        s -= cab_hp;
        cab_lp += coeff(4100.0f) * (s - cab_lp);
        s = cab_lp;

        level_smooth += 0.002f * (vol - level_smooth);
        return limit(s * (0.08f + 2.2f * level_smooth * level_smooth), -1.0f, 1.0f);
    }
    void block(float* out, const float* in, int n) {
        for (int i = 0; i < n; ++i) out[i] = process(in[i]);
    }
    void run(float* out, const float* in, int n) { block(out, in, n); }
};
OS_EFFECT(ComboDeluxe);
