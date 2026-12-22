# PitchShiftPedal: Two-Knob Guitar Pitch Shifter

Two-knob **Open Stomp** SDK effect, rewritten to match the attached `effect 1.h` structure: `os::Effect`, `os::Info`, two `os::Knob`s, `init`, `reset`, `knobs_changed`, `sample`, and `OS_EFFECT(...)`. Designed for **48 kHz mono float** DSP. This is a fixed-interval transposer, **not** an automatic tuner or note corrector.

## Controls

| Knob | 0.0 | 1.0 | Interpretation |
|---|---|---|---|
| **MODE** | **DOWN** | **UP** | Below `0.5` selects DOWN; `0.5` and above selects UP. |
| **AMOUNT** | 0 semitones | 12 semitones | Quantized in 13 steps: `round(12 * knob)` (0 through 12). |

Examples:
- `setKnobs(1.0f, 1.0f / 12.0f)` = **+1 semitone**.
- `setKnobs(0.0f, 2.0f / 12.0f)` = **-2 semitones** (drop D equivalent when the input is tuned E standard).
- `setKnobs(0.0f, 1.0f)` = **-12 semitones**, one octave below.
- `setKnobs(1.0f, 0.0f)` = **0 semitones**, dry pass-through.

For a physical encoder or discrete UI, `setShift(/*up=*/false, /*semitones=*/2)` avoids float quantization issues.

## Knob calibration guide

These values follow the **actual mapping in `PitchShiftPedal.h`**. The DSP accepts normalized inputs from `0.0` to `1.0` via `setKnobs(mode, amount)`; hardware ADC values must be normalized by your pedal's host firmware first. No hardware ADC driver is included in this project.

### 1. Calibrate MODE (direction)

- Turn **MODE fully counterclockwise**: normalized `0.0` = **DOWN**.
- Turn **MODE fully clockwise**: normalized `1.0` = **UP**.
- The exact selection boundary is `0.5`: values **below 0.5 = DOWN**, values **at or above 0.5 = UP**.
- For a conventional potentiometer, this divides the travel into two halves, rather than smoothly sweeping pitch. For reliable performance, a two-position switch or a host-side hysteresis threshold is preferable near the midpoint.

### 2. Calibrate AMOUNT (semitones)

The DSP uses `round(12 * normalizedAmount)` to produce integer shifts from **0 to 12**. Use the following nominal knob positions. ADC values assume a hypothetical **12-bit ADC reporting 0 to 4095** with no trim offset; they are examples, not known measurements of your hardware.

| Semitones | Knob travel | Normalized amount | Example 12-bit ADC |
|---:|---:|---:|---:|
| 0 | 0.00% | 0.0000 | 0 |
| 1 | 8.33% | 0.0833 | 341 |
| 2 | 16.67% | 0.1667 | 682 |
| 3 | 25.00% | 0.2500 | 1024 |
| 4 | 33.33% | 0.3333 | 1365 |
| 5 | 41.67% | 0.4167 | 1706 |
| 6 | 50.00% | 0.5000 | 2048 |
| 7 | 58.33% | 0.5833 | 2389 |
| 8 | 66.67% | 0.6667 | 2730 |
| 9 | 75.00% | 0.7500 | 3071 |
| 10 | 83.33% | 0.8333 | 3412 |
| 11 | 91.67% | 0.9167 | 3754 |
| 12 | 100.00% | 1.0000 | 4095 |

Each displayed position is the **center** of that semitone's quantization step, not a boundary. Midpoints between neighboring positions are where the value changes. For example, **1 semitone** is selected for approximately `4.17%` up to (but not including) `12.50%` of travel, subject to rounding at exact boundaries; **0** covers `0%` through just below `4.17%`, and **12** begins at `95.83%`.

### 3. Calibrate a real analog potentiometer / ADC

1. On your pedal, read the raw ADC at the knob's **minimum** and **maximum** travel. Record `adcMin` and `adcMax`. Do not assume they are exactly zero and the ADC maximum.
2. Map the input to `[0, 1]` using `(adcRaw - adcMin) / (adcMax - adcMin)`; clamp values outside that range. If `adcMax == adcMin`, report a calibration error instead of dividing by zero.
3. If a knob works backward, invert its normalized value with `1.0f - normalized`.
4. If ADC readings fluctuate, filter readings at the control-update rate, then apply a small **host-side hysteresis/debounce** before selecting a new integer step. Do not repeatedly toggle values at a step boundary.
5. Pass the final values to `setKnobs(mode, amount)` from the **audio thread**, or transfer values safely from the UI thread as described under Integration. Avoid changing the same instance from two threads without synchronization.

Example normalization for an ADC-reading integration (use your specific hardware API to obtain `adcRaw`):

~~~cpp
#include <algorithm>
#include <stdexcept>

float normalizeAdc(int adcRaw, int adcMin, int adcMax, bool reversed = false) {
    if (adcMax <= adcMin) throw std::invalid_argument("invalid ADC endpoints");
    const float value = std::clamp(
        float(adcRaw - adcMin) / float(adcMax - adcMin), 0.0f, 1.0f);
    return reversed ? 1.0f - value : value;
}

// Read both knobs using your device's ADC interface, then send to audio thread:
// const float mode = normalizeAdc(modeRaw, modeMin, modeMax);
// const float amount = normalizeAdc(amountRaw, amountMin, amountMax);
// pitch.setKnobs(mode, amount);
~~~

**Note:** This is a calibration illustration, not an ADC driver. Hardware hysteresis, analog filtering and thread-safe parameter transfer are left to the pedal firmware. If both knobs share an ADC multiplexer, calibrate each channel separately.

### 4. Verify tuning with a guitar and tuner

1. Run the pedal fully wet, select **DOWN**, and set **AMOUNT = 0**. The output should be unshifted.
2. Play a clean, sustained **E2** note and set **DOWN 1**. The expected fundamental becomes **E-flat2 (D-sharp2)**.
3. Set **DOWN 2**. The expected fundamental becomes **D2**.
4. Switch to **UP 1**. The expected fundamental becomes **F2**.
5. Test **DOWN 12** (E1) and **UP 12** (E3) using a tuner or frequency analyzer capable of tracking the shifted low/high notes. Pitch-shift artifacts may cause some tuners to misread.
6. Sweep the AMOUNT knob slowly across all 13 positions, confirming the pitch changes once at each step boundary without rapid toggling. Verify MODE on both sides of its midpoint.

A correct nominal step mapping is not proof of audio fidelity. Crossfade sidebands may confuse automatic pitch trackers, especially at octave shifts. Check the dominant spectral component as well as listening for glitches, warble, and latency.

## DSP implementation (Open Stomp)

- Audio runs through a fixed-size **8192-float** circular delay line: no heap allocation in the sample callback.
- A normally single active, continuously moving read head uses cubic interpolation. A second head becomes active only during **256-sample splices** and a smooth crossfade joins the two.
- Before a splice, an incremental coarse-to-fine waveform autocorrelation search chooses a **480–1056 sample** jump that best matches the old playback phase. The search spreads its work across audio samples rather than running an expensive batch in one callback. A 13-entry ratio lookup handles integer **0–12** semitone shifts in either direction.
- Knob adjustments are smoothed (approximately **20 ms** at 48 kHz). A zero-semitone selection crossfades back to dry.
- The read-delay trajectory varies with the chosen ratio and matched splice interval. At 48 kHz, it typically operates on the scale of roughly **10–55 ms of signal history**, not a constant-latency path. Expect playing latency and possible artifacts.
- Open Stomp effect registration: name **Pitch Shift**, ID **`lib.pitchshift2knob`**, category `os::Kind::Drive` per the reference pattern.

**Sound quality limitation:** This revision greatly reduces the sidebands seen in the previous fixed-interval two-head design on simple tones; it is still not a verified high-fidelity polyphonic pitch shifter. Sustained chords, transients and shifts approaching an octave can cause flutter, sidebands or comb-like coloration. No objective tuner-accuracy or distortion guarantee is made.

## Files and SDK integration

- **`PitchShiftPedal.h`**: the full Open Stomp effect definition and `OS_EFFECT(PitchShiftPedal)` registration. This is the primary file if your SDK discovers `.h` effects, as in the reference.
- **`PitchShiftPedal.cpp`**: tiny optional translation unit which includes the header for build systems that explicitly compile `.cpp` files. **Do not register both files separately** or compile more than one translation unit including the registration.
- **`README.md`**: this documentation and the retained calibration guide.

The DSP uses `#include "os/osfx.h"`, and requires the **real Open Stomp SDK** and its effect builder. A standalone C++ compiler cannot produce the actual pedal without that SDK. Place the `.h` where your reference `effect 1.h` would be installed and build with the same existing SDK process. `init(os::Host&)`, `reset()`, `knobs_changed()` and `sample(float)` are the effect callbacks. Do not call them manually in your pedal SDK unless its host specifically requires it.

### Control mapping

| Knob | SDK title | Range | Default | Meaning |
|---|---|---|---|---|
| 1 | `Mode` | 0–100% | 0% | `<50%`: DOWN; `>=50%`: UP |
| 2 | `Semitones` | 0–100% | 8.33% | `round(12 × amount)`, 0–12 steps; default 1 |

## Testing

The effect header was syntax-compiled against a **minimal SDK-shaped stub**, not against the original Open Stomp hardware SDK. The updated algorithm was also exercised with synthetic 220 Hz sine waves at **-12, -2, +1 and +12** semitones. A 2-second steady-state FFT showed dominant bins at **110.0, 196.0, 233.0 and 440.0 Hz**, respectively (nominal values: **110.0, 196.0, 233.08 and 440.0 Hz**; FFT bin spacing **0.5 Hz**). The old fixed-dual-tap version had dominant bins at 103.5 Hz and 453.5 Hz on the octave tests. These checks do **not** establish compatibility with a particular SDK version, or transparent pitch quality.

Suggested manual test: feed clean guitar into the device, select **DOWN 2**, and compare the output with a tuner or spectrum analyzer. Confirm the knob quantization using the calibration table above. For improved accuracy on dense chords or distorted guitar, a high-quality phase-locked spectral/hybrid algorithm would be a separate, more computationally expensive design.

## Technical background

- [MathWorks: Delay-Based Pitch Shifter](https://de.mathworks.com/help/audio/ug/delay-based-pitch-shifter.html) describes using time-varying delay taps and crossfading.
- The attached **`effect 1.h`** provides the target SDK registration and knob structure. The revised DSP now uses a correlation-matched splice mechanism inspired by its approach, with a different two-pass matching schedule and smooth parameter transitions.
