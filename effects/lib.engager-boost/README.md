# Engager Boost

A clean boost with a three-band EQ: up to 20 dB of level that stays clear and open, and Bass, Middle and Treble to aim it where the mix needs it. Push it hard and the ceiling gives way softly instead of breaking up. Good for solos, for fattening a thin pickup, or for slamming the front of an amp.

## Controls

| Control | Range / function | Default |
| --- | --- | --- |
| **Level** | 0 to **+20 dB** output gain | 0 dB |
| **Bass** | **-12 to +12 dB** low-shelf EQ; noon is flat | 0 dB |
| **Middle** | **-12 to +12 dB** bell EQ; noon is flat | 0 dB |
| **Treble** | **-12 to +12 dB** high-shelf EQ; noon is flat | 0 dB |
| **Frequency** | Down (<0.5) = **400 Hz** mids; Up (>=0.5) = **800 Hz** mids | 400 Hz |

The control values are normalized from **0.0 to 1.0** in the SDK. The Level mapping of zero to unity and +20 dB at maximum is a software choice; hardware minimum attenuation is not documented by the sources below.

## DSP signal flow

Input -> low shelf -> peaking mid EQ -> high shelf -> clean level gain -> output.

- Bass shelf center: **120 Hz** (design estimate, not a Fender-published circuit value).
- Treble shelf center: **3.2 kHz** (design estimate).
- Mid EQ **Q = 0.85** (design estimate), with the documented 400/800 Hz center switch.
- The EQ uses RBJ-style biquad filters, implemented in transposed direct-form II.
- The gain stage is intentionally **linear/clean**. At high boost levels, downstream processors or the output bus may clip; there is no artificial saturation or limiting inside this effect.

## Installation and usage

1. Save `effect.h` in the effect directory used by your Open Stomp SDK project, replacing or renaming the sample `effect.h` as appropriate.
2. Place it where the SDK can resolve `#include "os/osfx.h"`.
3. Build and load the effect using your existing Open Stomp project workflow. Exact commands depend on your SDK version and build setup.
4. Start with Level=0, Bass/Middle/Treble=0.5, Frequency=0 and raise Level as needed.

The implementation follows the sample's `os::Effect<T>`, `os::Info`, `os::Knob`, `init`, `reset`, `knobs_changed`, `block`, `run` and `OS_EFFECT` convention. It uses one each of a low-shelf, peaking, and high-shelf biquad, plus an output gain smoother. No external DSP dependencies beyond `os/osfx.h` and the C++ standard math library are required.

## Bypass and hardware differences

- A physical Engager Boost has footswitch bypass and a selector for **true vs. buffered bypass**. These are **not exposed as effect knobs** in this model; bypass is left to the Open Stomp host. Modeling cable loading/impedance of the hardware's buffered bypass would require more information and is out of scope.
- Physical input/output impedances, 9V power and LED functions are hardware characteristics and are not modeled in this audio DSP block.
- No schematic, transfer-function measurements or reference audio were provided, so this is a **functional sound design approximation**, not a claim of circuit accuracy.
- Updating biquad coefficients when changing knobs may create small clicks during rapid automation; a production version can interpolate filter parameters.

## Reference

- [Fender Engager Boost Owner's Manual](https://www.fmicassets.com/Damroot/Original/10001/OM_0234536000_Engager_Boost.pdf): boost up to +20 dB; Bass/Middle/Treble +/-12 dB; Frequency 400 Hz down / 800 Hz up; bypass functions.
- [Fender Engager Boost product page](https://intl.fender.com/products/engager-boost): clean boost, EQ and true/buffered bypass.
- Supplied `effect.h` (Ratt2) and `README.md` were used as the **structural/documentation references**, not as the Engager's circuit topology.

This is an independent, unofficial implementation and is not affiliated with Fender.
