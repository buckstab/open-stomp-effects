# Pitch Fork

A polyphonic pitch shifter and harmonizer: shift everything you play, chords included, up or down by an interval or
up to three octaves, or add a harmony on top, from a fat 17-cent detune to dive-bomb octaves. Blend it with the dry
signal for harmonies, or go fully wet to retune your guitar.

| Knob | What it does |
|---|---|
| Shift | The interval, in 11 steps: D (a detune of 17 cents), m2, M2, M3, P4, P5, M6, m7, 1 Oct, 2 Oct, 3 Oct. |
| Mode | Up: the notes go up by the interval. Down: they go down by it. Dual: two voices at once, the first as in Up and the second a harmony. |
| Blend | Dry to wet: all dry at zero, 100 % wet at full. |

| Shift | Dual mode |
|---|---|
| D | +17 cents and -17 cents: a three-guitar chorus at 50 % Blend. |
| m2 | m2 up + a detune down. |
| M2 | M2 up + M6 up. |
| M3 | M3 up + P5 up. |
| P4 | P4 up + P5 down. |
| P5 | P5 up + 1 Oct down. |
| M6 | M6 up + P5 down. |
| m7 | m7 up + M6 up. |
| 1 Oct | 1 Oct up + 1 Oct down. |
| 2 Oct | 2 Oct up + 1 Oct down. |
| 3 Oct | 3 Oct up + 1 Oct down. |

Pitch shifter block, mono: the whole signal passes through. Modeled on the Electro-Harmonix Pitch Fork's documented
intervals, modes and controls, using the SDK's two-head pitch shifter. The Latch and Momentary modes, the EXP jack and
the glissando between intervals are not modeled, and the dry signal is not delayed to match the shifter, so a Blend
in the middle has a little comb filtering. The second voice at D is this model's own choice (EHX does not publish it).
Cost: not yet measured.
