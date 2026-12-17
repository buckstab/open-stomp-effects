# JB Nano (Open Stomp)

A compressor and sustainer with a treble boost on a footswitch: the bright, ringing chime of a squashed clean tone, with notes that hang on instead of dying away. Made for jangly electrics and 12-strings, and just as happy under a drive.

## Hardware-inspired controls

| Control | Behavior in this implementation | Default |
| --- | --- | --- |
| **Gain** | Adjusts output makeup **and** compression strength via a lower threshold | 0.50 (noon) |
| **Attack** | Adjusts **compression intensity**, as described in the JB Nano manual. Also mildly changes envelope attack time. | 0.50 (noon) |
| **T-Boost** | 0=Off; 1=On. Models the pedal's separate **preset treble-boost footswitch**. | Off |

In the real pedal, **Gain and Attack** are the only two knobs; T-Boost is a second on/off footswitch, not an adjustable tone knob. The normal on/off footswitch is handled by the host's effect bypass. The treble boost is intended to be used only when compression is engaged.

## DSP

`Input -> envelope follower / gain reduction -> makeup gain -> optional high-frequency lift -> Output`

- Feed-forward, level-dependent dynamic compression, with separate attack/release tracking.
- The Gain control simultaneously increases makeup gain and lowers the modeled threshold.
- The Attack control increases compression intensity and slightly shortens response time.
- Preset treble boost: approximate high-frequency shelf-like lift using a one-pole highpass residue.
- A lightweight rational gain-reduction curve is recalculated once every eight samples; output gain reduction is smoothed every sample.
- All audio-rate processing uses `float` arithmetic without libm calls. This also avoids `-Werror=double-promotion` failures.
- No intentional clipping, distortion, or limiter; ensure sufficient downstream output headroom.

### Model design estimates, **not** measured pedal specs

| Parameter | Implementation |
| --- | --- |
| Compression threshold | -18 to -43 dB depending on Gain/Attack |
| Compression shape | Level-dependent rational transfer, stronger at higher Attack |
| Envelope attack | 12 down to 5 ms |
| Envelope release | 140 ms |
| Makeup gain | -6 to +14 dB |
| Treble lift | Approximately +4.9 dB at very high frequencies, rising around 2.3 kHz |

These values are **design choices** because published documentation does not give compressor circuit transfer curves, absolute thresholds, time constants, or treble boost response. This is a **sound-alike functional approximation**, not a schematic-derived or measured circuit clone.

## Installation

1. Create an effect directory such as `effects/lib.jb-nano/` in your Open Stomp effects repository.
2. Rename the included file `jb_nano_effect.h` to `effect.h` and place it in that directory.
3. Build with your project's existing toolchain, for example:

```sh
python3 tools/build_index.py --only lib.jb-nano
```

Open Stomp SDK availability and enumeration names may vary. The code uses `os::Kind::Drive`, which places this compressor in the Open Stomp OD/FX category.

**Starter setting:** Gain 0.50, Attack 0.50, T-Boost 0.00. Raise Attack for stronger compression and activate T-Boost for glassier single-coil arpeggios. You may need to lower downstream gain at higher settings.

## Sources

- [JangleBox JB Nano manufacturer's page](https://www.janglebox.com/jb-nano)
- [JB Nano manufacturer's manual (2023)](https://irp.cdn-website.com/a3999469/files/uploaded/JB%20Nano%20Insert%202023.pdf)

Model is not affiliated with, endorsed by, or verified against JangleBox hardware.
