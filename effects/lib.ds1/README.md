# DS-1

A tight, aggressive hard-clipping distortion: a treble-boosted transistor stage drives a high-gain op-amp stage into a pair of clipping diodes, followed by the classic scooped, crossover-style tone control. Modeled on the BOSS DS-1. Good for punk, hard rock and metal rhythm tones, or as a front end for a high-gain amp model.

## Knobs

| Knob       | Range | What it does |
| ---------- | ----- | ------------ |
| Distortion | 0-1   | Op-amp gain on everything above about 154 Hz, from roughly unity to about 45x (33 dB). The pot is modeled with an audio taper, so the first half of the knob is gentle and most of the gain arrives in the top half. |
| Tone       | 0-1   | Blends a low band (corner about 1 kHz) and a high band (corner about 1.6 kHz): dark and thick at 0, bright and cutting at 1. Noon has a slight mid scoop. |
| Level      | 0-1   | Output volume. 0.5 is unity gain after the tone stage; 1.0 is about +12 dB. |

Defaults: Distortion 0.5, Tone 0.5, Level 0.5.

## How it works

Signal path: input DC blocker, then a transistor boost stage, then a non-inverting op-amp stage, then hard diode clipping, then the tone crossover, then Level and a soft limiter.

- **Transistor stage.** Content above about 600 Hz is boosted by roughly 12 dB and pushed through a mildly asymmetric `tanh` saturation. This adds a little even-harmonic grit and tightens the low end before the main gain stage. A coupling high-pass removes the DC offset the asymmetry creates.
- **Op-amp stage.** The gain network to ground is 2.2 kΩ in series with 470 nF, a high-pass at about 154 Hz. The feedback path is the 100 kΩ Distortion pot (plus a small fixed resistor) in parallel with 100 pF, so gain on the highs is `1 + Rf / 2.2k`. The 100 pF capacitor rolls the top off as gain rises (about 15.9 kHz at full Distortion, capped below Nyquist). The op-amp itself stays linear and only saturates softly at its supply rails.
- **Clipper.** This is where the DS-1 differs from a Tube Screamer: the diodes sit after the op-amp, not in its feedback loop, so the op-amp delivers a large, nearly undistorted signal and the diodes slice it flat. The clipper is a cubic soft-knee hard clipper (`hardClip`), followed by a low-pass at about 7.2 kHz for the series resistor and node capacitor.
- **Tone.** Two one-pole filters, a low-pass at about 1.06 kHz and a high-pass at about 1.6 kHz, are cross-faded by the Tone knob. Because the corners are offset, the two bands overlap slightly and produce the DS-1's mid scoop. A fixed makeup gain compensates for the passive network's loss.
- **Output.** Level (squared taper) and a limiter that is transparent below 0.8 and saturates smoothly above it.

All filters are zero-delay-feedback one-poles, so the effect is cheap (a handful of multiplies and a few divides per sample), stable at any knob setting, and has no memory beyond its filter states.

## Files

```
effects/lib.ds1/effect.h     the effect: one os::Effect struct, Ds1, plus OS_EFFECT(Ds1)
effects/lib.ds1/README.md    this file
```

`effect.h` uses only the SDK's own structure (`os::Effect`, `os::Info`, `os::Knob`, `init`, `knobs_changed`, `sample`) and plain float maths. It has no `double`, no libm and no heap, as the SDK requires; the small filters and the `tanh`, `tan` and clipper functions are written inline.

## Building

Follow "Adding an Effect" in the repository README:

```
python3 tools/test_signal.py di.wav
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.ds1/effect.h di.wav out.wav dist=0.5 tone=0.5 level=0.5
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.ds1/effect.h
python3 tools/build_index.py --firmware ../open-stomp-firmware --only lib.ds1
```

The knob names on the `run` line follow the TS9 example (`drive`, `tone`, `level`); if the tool matches knobs by their member names, the Distortion knob is `dist`.

Raise `.version()` in the `os::Info` whenever a published `effect.h` changes, and keep the id: presets find the effect by it.

## Notes

- Modeled on the BOSS DS-1. Product names are trademarks of their owners, used only to say which pedal this effect was modeled on; this project is not affiliated with or endorsed by them. Written from scratch; nothing of the original is copied.
- Component values are approximations of the commonly published DS-1 schematic, scaled to this effect's signal units (the diode limit is 0.5 and the op-amp rail limit is 4.0, roughly the real 0.6 V and 4.5 V ratio). It is tuned by ear rather than simulated component by component.
- Known simplification: the clipper runs at the native sample rate, and a hard clipper is far more alias-prone than a soft one. The feedback low-pass and the 7.2 kHz node filter keep it mild, but very hot settings can alias audibly. A 2x or 4x oversampled clipper is the obvious upgrade if the DSP budget allows.
- The effect uses `os::Kind::Drive`; switch it if the SDK has a dedicated distortion kind.

## License

GPL-3.0, like the rest of the repository.
