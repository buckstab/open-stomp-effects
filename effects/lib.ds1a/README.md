# DS-1

A tight, aggressive hard-clipping distortion: a treble-boosted transistor stage drives a high-gain op-amp stage into a pair of clipping diodes, followed by the classic scooped, crossover-style tone control. Modeled on the BOSS DS-1. Good for punk, hard rock and metal rhythm tones.

## Controls

| Control | Range | Default | Behavior |
| --- | --- | --- | --- |
| Distortion | 0–1 | 0.5 | 100 kΩ VR1 mapped through an approximate audio taper into non-inverting stage gain 1–22.28×. |
| Tone | 0–1 | 0.5 | Crossfade between passive-inspired low- and high-pass paths; midpoint has a mid scoop. |
| Level | 0–1 | 0.5 | Squared volume taper and approximate passive attenuation. |

## Circuit-based stages

1. **Q1 input:** 47 nF + 470 kΩ (~7.2 Hz DC block).
2. **Q2 preamplifier:** 0.47 μF / 100 kΩ (~3.3 Hz), 47 nF / 100 kΩ (~33 Hz), approximately 56× gain (35 dB), asymmetric headroom approximation before 68 nF / 100 kΩ (~23 Hz) coupling.
3. **U1 drive:** non-inverting gain from `1 + VR1/4.7k`, with 0.47 μF / 4.7 kΩ (~72 Hz) frequency-selective feedback and independent 12 kHz HF smoothing as approximation to C7.
4. **D4/D5:** bipolar silicon-diode-inspired nonlinear clamp, updated with a 2.2 kΩ / 10 nF (~7.23 kHz) RC pole. May sound different from a true diode + capacitor nonlinear nodal solution.
5. **Tone and Level:** 6.8 kΩ / 0.1 μF (~234 Hz) low-pass branch and 6.8 kΩ / 0.022 μF (~1064 Hz) high-pass branch, mixed by Tone and attenuated by Level.

Processing is float-only, no heap, no math-library functions. Nonlinear stages run at the host sample rate, so aliasing is possible at heavy settings. `1.0` sample is treated as roughly 1 volt in the nonlinear stages: tune host I/O gain to match your audio interface before making exact tonal comparisons.

## Files / installation

Place `effect.h` and `README.md` in `effects/lib.ds1/`. The main type is `Ds1 : os::Effect<Ds1>` and the stable effect ID is `lib.ds1`.

## Test commands

```sh
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.ds1/effect.h di.wav out.wav distortion=0.5 tone=0.5 level=0.5
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.ds1/effect.h
python3 tools/build_index.py --firmware ../open-stomp-firmware --only lib.ds1
```

These assume the same repository arrangement as the attached TS9 README. The SDK itself was not provided; check against the real SDK before deployment.

## Known differences from the analog DS-1

- Q2 is a clipped linear booster rather than a transistor current/voltage solver.
- The op-amp is a gain stage with approximated high-frequency feedback.
- D4/D5 are an approximate knee limiter rather than exponential Shockley diode current.
- Tone pot loading and exact network interactions are approximated by independent filters and mixing.
- No JFET bypass/supply ripple or oversampling.

Circuit analysis: [ElectroSmash DS-1](https://electrosmash.mas-effects.com/boss-ds1-analysis.html). Original attached `effect.h` and `README.md` were used for API and document structure.

Licensed GPL-3.0-or-later. BOSS and DS-1 are trademarks of their respective owners; no affiliation or endorsement.
