# BD-2 Blues Driver (Open Stomp)

The amp-like overdrive: two stages that clip on their own, so it breaks up and cleans up with your picking and your guitar's volume knob, from a hint of crunch to a thick, saturated drive. Good for blues and rock, and as a full-range boost into a driven amp.

## Controls

| Control | Implementation | Default |
| --- | --- | --- |
| **Level** | 0 (mute) to 4x modeled linear output scale; non-linear knob taper | 0.55 |
| **Tone** | Dark-to-bright high-frequency tilt around an estimated 1.7 kHz | 0.50 |
| **Gain** | Changes both clipping stages and the proportion of processed signal | 0.35 |

The **physical pedal** has Level, Tone and Gain knobs plus an on/off footswitch. Host bypass is used for the footswitch; independent electronic buffered bypass hardware is not emulated.

## Signal processing

1. Input is split into a lightly filtered drive path and an articulation path.
2. A pre-drive high-pass removes some bass from the clipping path.
3. Two cascaded asymmetric soft-clipping stages provide a touch-responsive transition from crunch to drive.
4. One-pole low-pass filters smooth each nonlinear stage's high end.
5. The clean/articulation and driven signals are combined according to Gain.
6. A dark-to-bright Tone tilt and DC blocker precede output Level.

### Modeling choices (not official circuit specifications)

| Parameter | Approximate choice |
| --- | --- |
| Pre-drive high-pass | 95 Hz |
| First-stage low-pass | 5.5 kHz |
| Second-stage low-pass | 3.7 kHz |
| Tone transition | 1.7 kHz |
| Clipping | Two lightweight asymmetric rational non-linearities |
| Ratio of clean-to-processed audio | Varies with Gain (design assumption, not a claim about the physical BD-2's topology) |

**Limitations:** No analog component values or JFET device model are calibrated against a real unit. No oversampling is present, so higher Gain may produce aliasing at 48 kHz. Gain and Tone updates are not smoothed, and abrupt parameter changes can click. The output scale is a modeled knob response rather than measured dB calibration. DSP parameters are chosen for a plausible sound and low CPU usage.

## Build and installation

1. Make a directory `effects/lib.bd-2/` in your `open-stomp-effects` repository.
2. Copy `bd2_effect.h` into that directory, **renaming it to `effect.h`**.
3. From the repository root, run:

```sh
python3 tools/build_index.py --only lib.bd-2
```

The source follows the same `os::Effect<T>`, `os::Info`, `os::Knob`, `init`, `reset`, `knobs_changed`, `block`, `run`, `OS_EFFECT` convention as your earlier Open Stomp examples. Its DSP code uses `float` constants and no `std::` math calls in the audio loop, seeking compatibility with `-Werror=double-promotion`.

**Note:** Local mock-SDK compilation does not establish a successful build with every Open Stomp SDK version. Build and test at low monitoring volume before connecting a loud amplifier or headphones.

## Starting points (normalized knob positions, not official presets)

| Use | Level | Tone | Gain |
| --- | ---: | ---: | ---: |
| Light boost / edge | 0.55 | 0.45 | 0.12 |
| Blues crunch | 0.50 | 0.50 | 0.40 |
| Higher-gain rock | 0.40 | 0.44 | 0.78 |

## References

- [BOSS BD-2 official product page](https://www.boss.info/us/products/bd-2/): three knobs, expressive gain range, multi-stage clipping behavior.
- [BOSS BD-2 owner's manual](https://static.roland.com/assets/media/pdf/BD-2_eng02_W.pdf): physical controls and operating characteristics.

Independent educational DSP implementation. Not developed, endorsed or approved by BOSS/Roland.
