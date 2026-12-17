# TS9

A smooth, mid-focused overdrive: lows stay clean and tight while the upper mids push into soft diode clipping. Modeled on the Ibanez TS9 Tube Screamer. Good as a boost into an amp model or on its own for blues and classic rock.

## Knobs

| Knob  | Range | What it does |
| ----- | ----- | ------------ |
| Drive | 0-1   | Clipping gain, from about 11x to 117x on the upper mids. Low notes keep unity gain at every setting. |
| Tone  | 0-1   | Tilts the highs around 720 Hz: dark and round at 0, bright and biting at 1. Noon is roughly flat. |
| Level | 0-1   | Output volume. 0.5 is about the input level at default settings; 1.0 is about +6 dB. |

Defaults: Drive 0.5, Tone 0.5, Level 0.5.

## How it works

Signal path: input DC blocker, then a non-inverting op-amp clipping stage, then the tone tilt, then Level and a soft limiter.

- **Mid hump.** The op-amp's gain network to ground is 4.7 kΩ in series with 47 nF, a high-pass at about 720 Hz. Only content above that is amplified; everything below passes at unity, which is why the pedal stays tight.
- **Feedback.** The feedback path is 51 kΩ plus the 500 kΩ Drive pot, in parallel with 51 pF and a diode pair. The capacitor rolls off the top (61 kHz down to 5.7 kHz as Drive goes up, capped below Nyquist), and the diodes are modeled with a rational `tanh` soft clipper.
- **Sum.** The output is the clean input plus the clipped feedback voltage, which is the "dry blended with clipped" character of the original.
- **Tone and output.** A one-pole split at 720 Hz with an adjustable high band (-12 dB to +4.9 dB), a gentle 9 kHz fizz filter, Level, and a limiter that is transparent below 0.8 and saturates smoothly above it.

All filters are zero-delay-feedback one-poles, so the effect is cheap (a handful of multiplies and one divide per sample), stable at any knob setting, and has no memory beyond its filter states.

## Files

```
effects/lib.ts9/effect.h     the effect: one os::Effect struct, Ts9, plus OS_EFFECT(Ts9)
effects/lib.ts9/README.md    this file
```

`effect.h` uses only the SDK's own structure (`os::Effect`, `os::Info`, `os::Knob`, `init`, `knobs_changed`, `sample`) and plain float maths. It has no `double`, no libm and no heap, as the SDK requires; the small filters and the `tanh` and `tan` approximations are written inline.

## Building

Follow "Adding an Effect" in the repository README:

```
python3 tools/test_signal.py di.wav
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.ts9/effect.h di.wav out.wav drive=0.5 tone=0.5 level=0.5
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.ts9/effect.h
python3 tools/build_index.py --firmware ../open-stomp-firmware --only lib.ts9
```

Raise `.version()` in the `os::Info` whenever a published `effect.h` changes, and keep the id: presets find the effect by it.

## Notes

- Modeled on the Ibanez TS9. Product names are trademarks of their owners, used only to say which pedal this effect was modeled on; this project is not affiliated with or endorsed by them. Written from scratch; nothing of the original is copied.
- Known simplification: the clipper runs at the native sample rate, so very hot settings can alias slightly. The feedback low-pass and output filter keep it mild; a 2x oversampled clipper is the obvious upgrade if the DSP budget allows.

## License

GPL-3.0, like the rest of the repository.
