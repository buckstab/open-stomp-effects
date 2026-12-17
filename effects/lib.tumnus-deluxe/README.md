# Tumnus Deluxe

The transparent overdrive: a clear, open drive that keeps the string-to-string detail and the pick attack, from a light push on a clean amp to a fuller crunch, with a three-band EQ to shape it. Use it as an always-on sweetener, a boost into a driven amp, or on its own.

## Knobs and switches

| Control | Implementation | Default |
| --- | --- | --- |
| **Volume** | -24 to +12 dB output adjustment (modeled range) | 0.50 |
| **Gain** | Raises driven-path gain and blends in more overdrive while retaining part of the clean path | 0.35 |
| **Bass** | Low-frequency boost/cut (modeled -12 to +12 dB) | 0.50 (neutral) |
| **Mid** | Midrange boost/cut (modeled -12 to +12 dB) | 0.50 (neutral) |
| **Treble** | Treble boost/cut (modeled -10 to +10 dB) | 0.50 (neutral) |
| **Hot** | On/off gain switch, noticeably stronger as Gain increases | 0 (Normal) |

The **real pedal** has five knobs (Volume, Gain, Bass, Mid, Treble), a Normal/Hot gain switch, and a separate **buffered/true-bypass selector**. The latter changes the physical bypass signal path and is therefore **not** modeled as an effect parameter. Host bypass controls the software effect.

Wampler describes the bass and mid as **active** and the treble as the **regular treble circuit**, and specifies that the Hot switch adds gain. It does **not** publish the filter turnover frequencies, boost/cut ranges, actual diode curve, or wet/dry-blend coefficients used here. These are implementation estimates.

## Signal flow

```
                   +------------------------------- clean path ---------+
Input -------------+                                                      +--> 3-band EQ --> DC block --> Volume --> Output
                   +--> 130 Hz highpass --> Gain --> asymmetric soft clip --> 4 kHz lowpass --+
```

- Input is split into a clean and a driven signal. Increasing Gain increases drive and reweights the blend toward the driven path.
- The driven path is low-cut before soft clipping and gently darkened after it, for a relatively tight, mid-forward overdrive.
- A lightweight asymmetric rational clipper is used instead of modeling specific diodes.
- The EQ uses low-, band- and high-frequency components built from inexpensive one-pole filters.
- Hot increases the input drive more strongly at higher Gain settings.
- A lightweight DC blocker helps reject clipping asymmetry's offset.
- The code uses **float constants only** in DSP arithmetic and does not call `libm` in the audio loop; it is designed to avoid `-Werror=double-promotion` failures.
- **No oversampling is included.** High-gain harmonics can alias. This is a deliberately lightweight first-pass model. Filter transitions and Gain/Hot switching are not click-free under fast automation.

### Modeling assumptions (not hardware specifications)

| DSP parameter | Value |
| --- | --- |
| Pre-drive high-pass | 130 Hz |
| Post-drive low-pass | 4 kHz |
| EQ bands | Bass 170 Hz, mid region ~360-1150 Hz, treble above ~2.4 kHz |
| Volume range | -24 to +12 dB |
| Bass/Mid | ±12 dB |
| Treble | ±10 dB |

## Install / build

1. Create `effects/lib.tumnus-deluxe/` in your `open-stomp-effects` repository.
2. Place the supplied `tumnus_deluxe_effect.h` there **renamed to `effect.h`**.
3. From the repository root, execute:

```sh
python3 tools/build_index.py --only lib.tumnus-deluxe
```

The build command follows your existing `build_index.py` workflow; final compatibility and actual pedal performance require testing in your Open Stomp environment.

## Suggested settings (normalized 0 to 1; starting points)

| Sound | Volume | Gain | Bass | Mid | Treble | Hot |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Clean-ish push | 0.55 | 0.13 | 0.50 | 0.50 | 0.50 | Off |
| Mid-rich edge | 0.43 | 0.42 | 0.53 | 0.60 | 0.52 | Off |
| Stronger lead | 0.33 | 0.75 | 0.55 | 0.58 | 0.55 | On |

At high settings, lower output level before feeding an amp or audio interface. These are **suggested tones**, not manufacturer presets.

## Hardware references

- [Wampler Tumnus Deluxe product page](https://www.wamplerpedals.com/products/distortion-overdrive/tumnus-deluxe/)
- [Wampler Tumnus Deluxe owner's manual](https://www.wamplerpedals.com/wp-content/uploads/2019/11/tumnus_deluxe_2019.pdf)
- [Wampler Tumnus Deluxe quick guide](https://www.wamplerpedals.com/wp-content/uploads/2021/11/WP_-Tumnus-Deluxe-Wampler-Manual-10-26-21_OL-w-bleed.pdf)

This implementation is unofficial and not affiliated with Wampler Pedals.
