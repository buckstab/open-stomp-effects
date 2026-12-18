# Caverns Reverb (standalone)

A **Spring / Shimmer / Modulated** stereo wet-only reverb inspired by the Keeley Caverns Delay Reverb V2. Extracted from the supplied combined `effect.h` into `caverns_reverb.h`, without its tape-delay engine.

## Controls

| Control | Range / function | Default |
| --- | --- | --- |
| Reverb Mode | Spring, Shimmer, Modulated | Spring |
| Decay | 0–100% gesture mapped exponentially to 0.5–12 s nominal −60 dB tail; Spring halves the selected value | 50% |
| Warmth | 0–100%; damping/output low-pass corner from 8 kHz (bright) to 1 kHz (dark) | 40% |
| Reverb Blend | Wet reverb level, 0–100% | 40% |
| Reverb Rate | 0.1–6 Hz: Spring tremolo rate; Shimmer/Modulated line-wobble rate | 1 Hz |

## Modes

- **Spring:** ringing Schroeder diffusers (all-pass feedback coefficient 0.75 instead of 0.65), half decay, and an output tremolo which can lower the wet level to 60%. The reverb line wobble uses a fixed 0.4 Hz in this mode. Approximation only: physical spring dispersion is not modeled.
- **Shimmer:** octave-up feedback from the reverb tail using a two-head shifter with a 2,048-sample window (about 43 ms at 48 kHz), a 3 kHz low-pass and 40% feedback contribution. Gentle six-sample line wobble.
- **Modulated:** four staggered line-wobble phases with up to ±24 samples depth, producing a chorus-like wash.

## Signal path

1. The incoming signal passes a 30 Hz high-pass filter and four all-pass diffusers (113, 211, 337, 479 samples).
2. A four-line Hadamard feedback delay network uses nominal line lengths of 1,327, 1,699, 2,113 and 2,539 samples, and a shared 16,384-sample ring. The original design describes these as roughly 28–53 ms lines at 48 kHz.
3. Loop damping, output warmth, modulation and optional shimmer/tremolo shape the wet sound.
4. Output is **wet only**; dry audio is mixed by the host. Stereo input is averaged to mono to feed the reverb, then the two reverb output mixes differ.

## Install / integration

- Requires the Open Stomp `os/osfx.h` API and uses `OS_EFFECT(CavernsReverb)`.
- Use `caverns_reverb.h` as the active effect source, or rename it to `effect.h` if your build expects that name. Do not register it alongside another `OS_EFFECT` in the same effect unit.
- This unit no longer internally receives the delay repeats. For original-style **delay into reverb**, use host routing to send dry audio **plus the separate delay's wet repeats** to this reverb input.

## Model notes

This is a behavioral approximation from the provided source, not a circuit-accurate or firmware-accurate implementation. The 16,384-sample fixed buffer and line lengths were retained; intended timing is approximately calibrated for 48 kHz operation and may change at other sample rates. Shimmer level, modulation ranges and the Shimmer mode's Rate behavior are choices of the supplied model. Trails/true bypass and two-pedal switching are not modeled. DSP cost and pedal-level matching have not been measured.
