# MT-2 Metal Zone-inspired effect (Open Stomp)

An **unofficial, mono high-gain distortion** based on the *behavior* and main controls of the BOSS MT-2 Metal Zone (standard model, **not** MT-2W). Written in the same Open Stomp C++ `os::Effect<T>` structure as the other effects in this project.

This is **not** an exact circuit emulation or a measured hardware match. The pedal uses a complex dual-stage analog gain circuit and multiple filters; the code provides a lightweight behavioral approximation with two clipped stages, pre/post EQ and modeled three-band active EQ.

## Hardware-matched controls

Values are normalized from 0 to 1 in this effect:

| Parameter | Modeled behavior | Default |
| --- | --- | --- |
| Level | Output volume (0 mutes, model scale up to 2.5x) | 0.40 |
| Dist | Drive through two cascaded saturation stages | 0.55 |
| Low | Low-shelf cut/boost, -15 to +15 dB | 0.50 |
| Middle | Peak EQ cut/boost, -15 to +15 dB | 0.50 |
| Mid Freq | Sweeps that peak from 200 to 5,000 Hz logarithmically | 0.50 |
| High | High-shelf cut/boost, -15 to +15 dB | 0.50 |

The **physical MT-2** features a dual-stage gain circuit; a post-distortion Low/Middle/High EQ with up to ±15 dB shaping; and variable mid frequency of **200 Hz to 5 kHz**. The front-panel controls are LEVEL, DIST, LOW, HIGH, MIDDLE and MID FREQ (some are concentric knobs). The on/off function remains the **host's effect bypass**. Buffered bypass input/output behavior, LED and battery functions are not modeled.

## DSP structure

`Input -> 95 Hz low cut -> 1st soft-clipping stage -> 5.8 kHz low pass -> 180 Hz low cut -> 2nd soft-clipping stage -> 4.6 kHz low pass -> 6 kHz low pass -> Bass shelf -> Mid bell -> Treble shelf -> DC blocker -> Level -> Output`

Numbers above are **design estimates**, not verified component values. The shelves use estimated corners of 110 Hz and 3.6 kHz and the mid peak uses **Q=1.05** (also estimated). RBJ-style biquads implement the three EQ controls. The low-pass and high-pass treatment is intentionally light on CPU, and saturation uses a rational nonlinear function.

### Limitations

- The manufacturer documents **seven** pre/post-distortion filter stages, but this model does not reconstruct each of their actual analog transfer functions.
- No oversampling is present. Very high gain can cause audible digital aliasing, especially on high notes.
- Filter-coefficient changes for live EQ automation are not interpolated. Rapid changes may click.
- No detailed diode, op-amp, component-tolerance, noise or dynamic supply analysis is included.
- Level-knob calibration and the pre/post cutoff choices are approximations, not measured specifications.
- Boosting several bands by +15 dB can substantially raise output levels. Begin testing with a low monitoring volume.

## Install/build

1. Create `effects/lib.mt-2/` inside your Open Stomp effects repository.
2. Place `mt2_effect.h` there, **renaming it to `effect.h`**.
3. From the repository root, run:

```sh
python3 tools/build_index.py --only lib.mt-2
```

This source uses the same SDK constructs as the supplied reference: `os::Info`, `os::Kind::Drive`, `os::Knob`, `os::Smooth`, `init`, `reset`, `knobs_changed`, `block`, `run`, `OS_EFFECT`. The coefficient math uses **only float inputs and constants**, deliberately avoiding the earlier `-Werror=double-promotion` issue. Device build and real-hardware sound still require verification against your installed SDK.

## Starting settings (suggested, not official presets)

| Use | Level | Dist | Low | Middle | Mid Freq | High |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Tight metal rhythm | 0.42 | 0.65 | 0.56 | 0.38 | 0.47 | 0.52 |
| Cutting lead | 0.40 | 0.60 | 0.50 | 0.62 | 0.55 | 0.56 |
| Scooped heavy rhythm | 0.38 | 0.75 | 0.60 | 0.30 | 0.49 | 0.56 |

## Verified references

- [BOSS MT-2 official product page](https://www.boss.info/us/products/mt-2/Ta/?lang=en-US): design features, EQ ranges and mid-frequency sweep.
- [Open Stomp effect SDK](https://open-stomp.dev/firmware/sdk): source structure and build conventions.

Independent implementation. Not developed or endorsed by BOSS/Roland.
