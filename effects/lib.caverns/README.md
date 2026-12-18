# Caverns

A warm tape-style delay running into a three-mode reverb: the repeats echo into the room, so you get everything from
a subtle slapback in a small space to huge, cavernous washes. Turn either Blend down to zero and the other runs on its
own.

## Signal flow

1. Stereo audio is averaged to mono as the chain input.
2. The delay line generates tape-shaped feedback repeats; `Delay Blend` scales the repeat output to produce `echo`.
3. The reverb processes **dry input + echo**. This lets the delay repeats ring into the reverb even after the original dry sound stops.
4. The output is **echo + (`Reverb Blend` × reverb output)**, with distinct left and right reverb branches and the same echo in each channel.
5. The host is responsible for supplying the dry path at the final mix stage. Do not add the dry signal twice.

To approximate the original effect as individual blocks using the separate headers, configure host routing so both dry input and the delay's wet signal enter the reverb, while delay wet and reverb wet also reach the output. A purely serial delay-wet-only to reverb-wet-only chain will **not** produce the same result.

## Controls

| Control | Range / meaning | Default |
| --- | --- | --- |
| Time | 30–650 ms; 250 ms pitch-gliding transitions | 300 ms |
| Repeats | 0–100% knob mapped to 0–105% feedback | 35% |
| Delay Blend | 0–100% wet echoes | 40% |
| Delay Mod | Off / Light (±0.3%) / Deep (±1%) wow, plus 6.5 Hz flutter | Light |
| Delay Rate | 0.1–6 Hz wow | 0.8 Hz |
| Reverb Mode | Spring / Shimmer / Modulated | Spring |
| Decay | 0.5–12 s nominal −60 dB tail, halved in Spring | 50% |
| Warmth | Damping cutoff 8 kHz to 1 kHz | 40% |
| Reverb Blend | 0–100% wet reverb | 40% |
| Reverb Rate | 0.1–6 Hz; Spring tremolo speed or other modes' wobble speed | 1 Hz |

### Reverb modes

- **Spring:** ringing all-pass reverb and post-reverb tremolo, with amplitude down to 60%; shortened decay.
- **Shimmer:** octave-up tail feedback (40% contribution), with filtering around 3 kHz.
- **Modulated:** chorus-like modulation with line wobble up to ±24 samples.

## Build / use

- Copy `caverns_chain.h` as your Open Stomp effect source, renaming it to `effect.h` if your project requires that filename.
- Requires `os/osfx.h`. Registers the effect with `OS_EFFECT(CavernsChain)` and uses the unique ID `lib.caverns_chain`.
- Do not include the separate standalone effect headers and the combined header in a single Open Stomp effect registration unit.
- This combined effect is modeled after the behavior of the provided original header, not an exact reverse engineering of Keeley's circuit or firmware.
- Trails/true-bypass switching and the two-pedal switching mode are not modeled. CPU cost and level matching are unmeasured. The reverb network uses fixed sample counts and is best aligned with the source's nominal 48 kHz design.

## Example starting point

For warm ambience: Time 350 ms, Repeats 35%, Delay Blend 30%, Delay Mod Light, Delay Rate 0.8 Hz; Reverb Mode Modulated, Decay 65%, Warmth 55%, Reverb Blend 30%, Reverb Rate 0.6 Hz. These are suggested starting settings, not verified Keeley factory settings.
