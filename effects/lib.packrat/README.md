# PackRat

Six versions of the classic op-amp distortion in one block: from the original big-box RAT's gritty crunch to the
touchy LED Turbo, the grungy BRAT, the fat germanium Dirty and the diode-free LA. Pick a mode and get that pedal's
clipping, its Filter and its character, with a Distortion that runs from edge-of-breakup to a thick, saturated roar.

| Knob | What it does |
|---|---|
| Distortion | The op-amp's gain, about 10 to 67 dB (less for the lows); its bandwidth narrows as it rises, rounding the top. |
| Filter | A low-pass after the clipping, 32 kHz down to 475 Hz. In OG, clockwise is brighter (its Tone control); in every other mode, clockwise is darker. |
| Volume | The level, -15 to +15 dB. At noon about as loud as the block switched off in the silicon modes; the others are trimmed to sit near them. |
| Mode | Six equal steps, as below. |

| Mode | Clipping |
|---|---|
| OG (1979-83) | Two silicon diodes, hard clipping. Linear Filter, brighter clockwise. |
| White (1984-86) | The same, with the Filter reversed and on an audio taper. |
| Turbo (1989) | LEDs: they clip higher, so it is touchier and takes more to saturate. |
| BRAT (1997) | Soft clipping ahead of the silicon hard clipping, for a rounder drive. |
| Dirty (2004) | Germanium diodes: the lowest, fattest clip and the most saturation. |
| LA (1986) | No diodes: the op-amp is overloaded and clips on its rails. |

OD/FX block, mono. Modeled on the JHS PackRat. Three of its nine modes (Landgraff MO'D, Caroline and JHS Mode) are
not here, because no circuit for them is published, and the capacitor changes in BRAT, Dirty and LA are not modeled
for the same reason. Which way the Filter turns, the OG's taper and each mode's loudness trim are this model's own
readings of what is published.
