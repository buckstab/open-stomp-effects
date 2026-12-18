# Caverns Chain: 7-knob Delay + Reverb

An all-in-one, wet-only Open Stomp C++ effect based on the supplied Keeley Caverns V2-inspired `effect.h`. It combines Magnetic Echo-style tape delay and a three-mode stereo reverb, with **exactly seven exposed controls**.

## Exposed controls (7)

| Knob | Function | Default |
| --- | --- | --- |
| **Time** | Delay time, 30–650 ms, with quarter-second glide | 300 ms |
| **Repeats** | 0–100% knob, mapped to 0–105% feedback | 35% |
| **Delay Blend** | Delay wet output, 0–100% | 40% |
| **Delay Mod** | Off / Light / Deep, controlling wow/flutter depth | Light |
| **Decay** | Reverb decay, 0.5–12 s nominal; Spring halves the selected decay | 50% |
| **Reverb Blend** | Reverb wet output, 0–100% | 40% |
| **Reverb Mode** | Spring / Shimmer / Modulated | Spring |

## Removed controls, now fixed internally

- **Delay Rate:** 0.8 Hz, the original default wow rate. Flutter remains 6.5 Hz with 20% of the selected wow depth.
- **Warmth:** 40%, the original default. The low-pass cutoff follows the original 8 kHz to 1 kHz mapping, evaluated at 40% (approximately 3.48 kHz).
- **Reverb Rate:** 1.0 Hz, the original default Spring tremolo or Shimmer/Modulated wobble rate. Spring's line wobble remains fixed at 0.4 Hz, as in the original algorithm.

These internal defaults retain the original sonic behavior when the removed controls were at their defaults.

## Signal flow

1. Input enters the tape-style delay, with filtered, saturating feedback and optional wow/flutter modulation.
2. The delay's blended repeats (`echo`) are combined with the original input and fed into the reverb.
3. The reverb offers Spring (with tremolo), Shimmer (octave-up tail feedback), and Modulated (chorused tail).
4. Output is wet-only: delay repeats plus blended stereo reverb. The host is responsible for mixing in the dry signal. Stereo input is summed to mono at the effect input, with separate reverb output mixes on left/right.

## Installation

- Source: `caverns_chain_7knobs.h`. Uses `os/osfx.h` and registers `OS_EFFECT(CavernsChain)`.
- Identifier: `lib.caverns_chain7`, distinct from the original combined effect.
- If your Open Stomp project requires the source to be named `effect.h`, rename/copy this header accordingly.
- The two standalone effect headers are *not* required for this single-file chain.

## Model limitations

This retains the supplied behavioral model rather than reproducing Keeley's proprietary firmware or circuit. Trails/true bypass and two-pedal switching are not modeled. DSP consumption, unit testing against the actual Open Stomp SDK, and hardware output-level matching have not been verified. The reverb tank uses fixed-length sample lines, with timing based on the supplied source's nominal 48 kHz descriptions.
