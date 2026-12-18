# Caverns Delay (standalone)

A wet-only, tape-style **Magnetic Echo** delay inspired by the Keeley Caverns Delay Reverb V2. Extracted from the supplied combined `effect.h` into `caverns_delay.h` without its reverb engine.

## Controls

| Control | Range / function | Default |
| --- | --- | --- |
| Time | 30–650 ms between repeats; a 250 ms time glide bends repeat pitch while adjusted | 300 ms |
| Repeats | 0–100% knob mapped to 0–105% feedback; maximum can self-oscillate | 35% |
| Delay Blend | Wet repeat level, 0–100% | 40% |
| Delay Mod | Off, Light (±0.3% wow), Deep (±1% wow); Light/Deep also add flutter at one-fifth of wow depth | Light |
| Delay Rate | Wow speed, 0.1–6 Hz | 0.8 Hz |

## Signal path

1. A variable mono delay line, allocated for about 700 ms, reads with modulation and interpolated delay time.
2. Two one-pole 4.5 kHz low-pass filters darken the repeats. The feedback loop includes a 40 Hz low cut and soft saturation at full-scale 1.0.
3. A 6.5 Hz flutter oscillator accompanies wow. The selected wow depth controls both.
4. The output is **wet only**: `repeat * Delay Blend`; your host adds the dry path. Stereo input is summed to mono and the identical wet delay is sent to left and right.

## Install / integration

- This is an Open Stomp-style C++ effect header using `os/osfx.h` and `OS_EFFECT(CavernsDelay)`.
- Use `caverns_delay.h` as the active effect source, or rename it to `effect.h` if your host project expects that exact filename. Do not include both standalone effects in a single Open Stomp registration unit.
- Reverb has been removed completely. To recreate the original combined sound, route the delay's wet repeats together with dry audio into the standalone reverb, using the host's routing/mixer.

## Model notes

This is a behavioral approximation based on the supplied code, **not** Keeley's proprietary algorithm or circuit. Feedback shaping, saturation, modulation depths and time glide are retained from that model. The pedal's Trails/true-bypass and dual-pedal switching behaviors are not modeled. DSP cost and hardware level matching have not been measured. `reset()` now clears the delay buffer and modulation phases.
