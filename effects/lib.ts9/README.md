# TS9

A smooth, mid-focused overdrive: lows stay clean and tight while the upper mids push into soft diode clipping, then a 723 Hz low-pass and an active tone stage shape the famous mid hump. Modeled on the Ibanez TS9 Tube Screamer. Good as a boost into an amp model or on its own for blues and classic rock.

## Knobs

| Knob  | Range | What it does |
| ----- | ----- | ------------ |
| Drive | 0-1   | Clipping gain on the upper mids, from 12x to 118x (audio-taper 500k pot). Low notes stay near unity at every setting. More Drive also lowers the diode clipping level a little and rounds the top end, as on the pedal. |
| Tone  | 0-1   | The pedal's active tone stage (linear 20k pot). At 0 the highs roll off in a second-order slope; at 1 a shelf above about 3.3 kHz levels out the 723 Hz low-pass, so the mid hump flattens and the highs open up. Noon is in between. |
| Level | 0-1   | Output volume (audio-taper 100k pot). 0.5 is about the input level for a typical guitar signal at default settings; 1.0 is about +16 dB, like the pedal's volume boost. |

Defaults: Drive 0.5, Tone 0.5, Level 0.5.

## How it works

Signal path: input high-passes, then a non-inverting op-amp clipping stage, then the 723 Hz low-pass and active tone stage, then Level and a soft limiter. Component values follow the published ElectroSmash analysis of the Tube Screamer (TS808); the TS9 is almost identical inside, with a different output stage that is not modeled. The circuit is computed in volts, with 1.0 at the input taken as 1 V (`kVoltsPerUnit`).

- **Input.** 20 nF into the buffer's ~446k input impedance (17.8 Hz) and 1 uF into 10k (15.9 Hz).
- **Mid-focused clipping.** The op-amp's gain leg to ground is 4.7 kΩ in series with 47 nF, a high-pass at about 720 Hz. Only content above that is amplified; everything below passes at unity, which keeps the pedal tight. The output is the clean input plus the voltage across the feedback network, so the dry signal stays in the mix.
- **Feedback network solved as a whole.** 51 kΩ plus the Drive pot, in parallel with 51 pF and a 1N914-type diode pair (Is = 2.52 nA, n = 1.752). The diodes and the capacitor are solved together every sample: the capacitor uses the trapezoidal rule, and the diode equation is tabulated whenever Drive changes (64 points) and read back with a short binary search and one interpolation (error under 1 mV; the whole-effect error against a high-precision solver is about -68 dB). The cap rolls the top off from 61 kHz down to 5.7 kHz as Drive goes up.
- **Tone stage.** The 1k + 220 nF low-pass feeds a second op-amp with a 20k pot, a 220 Ω + 220 nF shelf network and a 1k feedback resistor. The pot loads the low-pass node, so it is a true second-order filter; its coefficients are derived from the circuit equations (see the comment in `knobs_changed`) and applied as one biquad, bilinear-transformed with the warp matched at 1 kHz. Small-signal response agrees with the circuit's analytic response to within about 0.2 dB up to 3 kHz and about 2 dB at 10 kHz.
- **Level and limiter.** The volume pot is an audio taper. A limiter that is transparent below 0.8 and saturates smoothly toward 1.0 stands in for the output buffer's headroom.

Cost: the per-sample work is three one-pole filters, one biquad, a six-step binary search and a handful of multiplies, with a 64-point table rebuild only when Drive moves. There is no `double`, libm or heap.

## Files

```
effects/lib.ts9/effect.h     the effect: one os::Effect struct, Ts9, plus OS_EFFECT(Ts9)
effects/lib.ts9/README.md    this file
```

`effect.h` uses only the SDK's own structure (`os::Effect`, `os::Info`, `os::Knob`, `init`, `knobs_changed`, `sample`) and plain float maths. The filters and the `tanh`, `tan` and `exp` approximations are written inline.

## Building

Follow "Adding an Effect" in the repository README:

```
python3 tools/test_signal.py di.wav
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.ts9/effect.h di.wav out.wav drive=0.5 tone=0.5 level=0.5
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.ts9/effect.h
python3 tools/build_index.py --firmware ../open-stomp-firmware --only lib.ts9
```

Raise `.version()` in the `os::Info` whenever a published `effect.h` changes, and keep the id: presets find the effect by it. This revision changes the sound of the effect (new tone stage, drive and level tapers, diode model), so it needs a version bump.

## Notes

- Modeled on the Ibanez TS9. Product names are trademarks of their owners, used only to say which pedal this effect was modeled on; this project is not affiliated with or endorsed by them. Written from scratch; nothing of the original is copied.
- Calibration: `kVoltsPerUnit` (input scale) and `kMakeup` (output scale) are the two constants to adjust if the firmware's input level differs from 1.0 = 1 V. They move how hard the diodes are driven and how loud the effect is, not the filter shapes.
- Not modeled: the JFET bypass switching, op-amp slew and finite gain-bandwidth (which only matters at maximum Drive above about 20 kHz), component tolerances, and the TS9's output-stage differences from the TS808.
- Known simplification: the clipper runs at the native sample rate, so very hot settings can alias slightly. The 723 Hz low-pass after the clipper attenuates most of it; a 2x oversampled clipper is the obvious upgrade if the DSP budget allows. The trapezoidal capacitor can leave a very small Nyquist-rate residue that decays in a few milliseconds.
