# Micro POG Style (Open Stomp)

Unofficial, lightweight mono octave-up/octave-down DSP effect inspired by the **Electro-Harmonix Micro POG**. Written in the same single-file `os::Effect<T>` format as the prior Open Stomp effects.

## Hardware-inspired controls

| Knob | Modeled action | Default |
| --- | --- | ---: |
| Dry | Original input signal level | 0.70 |
| Sub Octave | One octave below (pitch factor 0.5) | 0.35 |
| Octave Up | One octave above (pitch factor 2) | 0.30 |

Controls range from 0 (silent) to 1 (maximum) and operate independently. The physical Micro POG has **Dry**, **Sub Octave**, and **Octave Up** knobs, plus a separate dry output jack and the effect output. The software implements just the mono **mixed effect output**; bypass belongs to the Open Stomp host.

## Algorithm

- A 4096-sample circular buffer stores audio; uses 16 KiB of persistent audio history with no dynamic memory allocation.
- The sub octave reads the stored signal at **half playback speed**; the upper octave reads at **double playback speed**.
- Two staggered read heads per octave and triangular crossfade windows hide the jumps when each delay tap resets.
- Three levels are smoothed in real time.
- At a 48 kHz sample rate, the grain length is 2048 samples (42.7 ms) and the historical read delay ranges from about 96 to 2144 samples.
- Computation uses float-only math and no standard math-library calls in the audio loop, avoiding the earlier `-Werror=double-promotion` issue.

**This is a sampled granular pitch-shifting approximation, not EHX's proprietary polyphonic tracking technology.** It operates on an entire waveform, including chords, but may produce noticeable pitch wobble, grain phasing, transient flutter, coloration on complex chords, and latency. Particularly the sub-octave of very low notes will be less polished than a real Micro POG. The output has no automatic limiting; turn down the dry/wet levels to avoid clipping.

## Build / installation

1. Create `effects/lib.micro-pog/` in your `open-stomp-effects` checkout.
2. Place `micro_pog_effect.h` inside, **renamed to** `effect.h`.
3. From the project root, run:

```sh
python3 tools/build_index.py --only lib.micro-pog
```

4. Install the generated `.osfx` module using Open Stomp Manager. Rebuilding alone does not replace the module installed on your pedal.

## Suggested test settings

| Sound | Dry | Sub Octave | Octave Up |
| --- | ---: | ---: | ---: |
| 12-string-inspired | 0.65 | 0.00 | 0.55 |
| Bass expansion | 0.50 | 0.65 | 0.00 |
| Organ-style blend | 0.45 | 0.40 | 0.40 |
| Pure low octave test | 0.00 | 0.80 | 0.00 |
| Pure high octave test | 0.00 | 0.00 | 0.80 |

**Practical verification:** Start with both octave voices at zero, then increase only Sub and verify that sustained notes are approximately an octave below. Repeat for Octave Up. Try chords and compare the artifact level to your expectations. Start at low monitoring volume.

## Sources

- [Electro-Harmonix Micro POG product page](https://www.ehx.com/products/micro-pog/)
- [Official Micro POG manual](https://www.ehx.com/wp-content/uploads/2021/01/micro-pog-manual.pdf)
- [Open Stomp effect SDK](https://open-stomp.dev/firmware/sdk)

This is an independent sound-design implementation, not developed or endorsed by Electro-Harmonix.
