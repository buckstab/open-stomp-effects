# MT-2 Metal Zone inspired Open Stomp effect, v2

Unofficial, **behavioral** high-gain emulation. Not a measured BOSS circuit model.

## Fixes

- **Live knobs:** `block()` now reads all six controls on every audio block and recalculates the corresponding DSP parameters when any changes. It does not depend on the host invoking a custom `knobs_changed()` callback.
- **Audible gain:** Drive stage 1 now ranges **10x to 230x** and stage 2 **3x to 48x**, versus the previous 2-20x and 2-14x. Reduced clipping thresholds produce saturation even with lower-level DI inputs. This is a deliberately more aggressive approximation, not a calibrated hardware setting.
- **Level:** modeled output gain increased to `5 * Level^2`. **Turn your monitoring volume down for initial tests.**
- **Updated version:** `.version(2)` with the same module ID, `lib.mt-2`, so the new build is identified separately from the old module.

## Controls

| Control | Range, normalized 0-1 | Default |
| --- | --- | ---: |
| Level | Output volume, 0=mute | 0.40 |
| Dist | Two cascaded clipping stages, increased gain | 0.60 |
| Low | ±15 dB low shelf, estimated frequency 115 Hz | 0.50 |
| Middle | ±15 dB parametric peak, estimated Q 1.05 | 0.50 |
| Mid Freq | 200 Hz to 5 kHz logarithmic mid sweep | 0.50 |
| High | ±15 dB high shelf, estimated frequency 3.2 kHz | 0.50 |

## Installation

1. Replace `effects/lib.mt-2/effect.h` with **`mt2_effect_fixed.h`**, renaming the new file to `effect.h`.
2. In the `open-stomp-effects` repository run:

```sh
python3 tools/build_index.py --only lib.mt-2
```

3. Install/replace the new module through Open Stomp Manager; rebuilding alone doesn't update what's installed on the pedal. Verify that it identifies **version 2**, then disable/re-enable the effect or reload the preset if needed.

## Verify that the knobs are active

1. Set Level 0.35, Dist 0.60, EQs halfway; listen at low volume.
2. Change **Dist** from 0.0 to 1.0: the amount of compression/saturation should rise noticeably.
3. Set **High** from 0.0 to 1.0: the brightness should change clearly.
4. Set **Middle** at 0.0 or 1.0, then rotate **Mid Freq** across its range: the cut/boost should sweep audibly. With Middle at 0.5, Mid Freq should have almost no audible effect because the bell is flat.
5. Adjust Low 0.0 to 1.0 to test bass response. Level should control loudness and mute at zero.

## Technical limitations

- Simplified rational soft clipping and estimated pre/post-distortion filters; no verified component values, oversampling or exact gain calibration.
- EQ coefficient changes are not interpolated, which can click during rapid knob turns.
- With high gain, aliasing may be audible; clipping and loud output are possible after the effect/amp.
- Host bypass is used; the physical pedal's buffered bypass circuit is not modeled.

## Sources

- [BOSS MT-2 specifications](https://www.boss.info/us/products/mt-2/Ta/?lang=en-US)
- [Open Stomp effect SDK](https://open-stomp.dev/firmware/sdk)

Independent implementation, not affiliated with BOSS/Roland.
