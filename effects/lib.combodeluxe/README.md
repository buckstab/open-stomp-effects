# Combo Deluxe 65-inspired effect, 7-knob edition

Open Stomp Effects SDK-style single-header C++ effect inspired by the TC Electronic AMPWORX Combo Deluxe 65. **Original behavioral approximation**, not a proprietary amp model or a circuit-accurate reproduction.

## Seven knobs

| Knob | Range | Behavior |
|---|---|---|
| Reverb | 0–1 | 0 = off, greater than 0 = on with proportional mix |
| Gain | 0–1 | Amp-style saturation |
| Level | 0–1 | Output volume |
| Bass | 0–1 | Low EQ, neutral at 0.5 |
| Middle | 0–1 | Mid EQ, neutral at 0.5 |
| Treble | 0–1 | High EQ, neutral at 0.5 |
| Channel | <0.5 / >=0.5 | Green / Red voicing |

Reverb On is merged into Reverb. Bright is removed. Cab Sim is permanently enabled as simplified band-limiting (not a licensed speaker impulse response). The original pedal has channel-specific control memory; this emulation uses one set of shared controls.

## DSP chain

Input filtering -> two-stage soft saturation -> 3-band EQ -> simplified feedback-delay reverb -> fixed cabinet-like filtering -> smoothed level.

## Installation

1. Create `effects/lib.combo-deluxe-65/`.
2. Rename `combo_deluxe_65_7knob_effect.h` to `effect.h` and place it there.
3. Build from your Open Stomp repository root:

```bash
python3 tools/build_index.py --only lib.combo-deluxe-65
```

4. Install the rebuilt module through your normal Open Stomp workflow.

## Suggested starting points

| Knob | Clean | Driven |
|---|---:|---:|
| Reverb | 0.20 | 0.12 |
| Gain | 0.25 | 0.75 |
| Level | 0.55 | 0.32 |
| Bass | 0.50 | 0.48 |
| Middle | 0.50 | 0.57 |
| Treble | 0.55 | 0.52 |
| Channel | 0.0 | 1.0 |

Start at low monitoring volume. To use an external cabinet IR, remove or bypass the fixed cabinet-filter stage in the C++ code.

## Limitations

- Reverb is an inexpensive multi-tap feedback approximation, not the hardware's four-second sampled spring convolution.
- The fixed cabinet filter is not an official Celestion IR.
- Per-channel preset memory is not implemented.
- No physical Soran Dual Stomp test or compilation against the actual SDK has been performed.

## References

- [TC Electronic official product page](https://www.tcelectronic.com/en/products/0709-AJQ)
- [TC Electronic Combo Deluxe 65 Quick Start Guide](https://www.manualslib.com/manual/3155741/Tc-Electronic-Combo-Deluxe-65.html)
