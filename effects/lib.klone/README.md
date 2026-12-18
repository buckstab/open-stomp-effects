# Klone

A transparent overdrive: a drive into germanium diodes, blended with the clean guitar. Low Gain gives a thick,
mid-forward push with a little hair on hard picks; higher up, a smooth, warm overdrive that keeps the pick attack and
the lows.

| Knob | What it does |
|---|---|
| Gain | The drive, 0 to 40 dB into the diodes (peaking around 1 kHz), and the blend: the clean guitar under it falls from full to about 40 % as Gain goes up, while a fixed low-passed copy keeps the low end. |
| Treble | The highs above about 400 Hz: -8 dB at the bottom, +18 dB at the top, about +3 dB at noon. |
| Output | The level, -15 to +15 dB. At noon about as loud as the block switched off, at any Gain; above noon, a clean boost. |

OD/FX block, mono. Modeled on the Klon Centaur.

## How it follows the circuit

Values come from the published ElectroSmash analysis of the Centaur; the few that are estimates are marked in `effect.h`.

- **Three paths, summed.** The drive path (op-amp gain stage, then germanium diodes to ground) and two feed-forward
  paths that skip it: network 1, a 106 Hz low-pass that adds low end, and network 2, the second gang of the Gain pot,
  which turns down as the drive turns up. This is the "transparent" part: the clean guitar is always in the mix.
- **Gain stage.** Up to 40 dB around 1 kHz, falling either side, with its feedback cap closing the top (9 kHz down
  to 4 kHz as Gain rises). It runs on the plain 9 V supply, so at high Gain it hits its own rails (modeled as about
  3.5 V, an estimate) before the diodes do.
- **Diodes.** 1N34A germanium, 0.35 V, to ground behind a resistor: hard clipping with a soft knee, solved exactly
  at 4x oversampling.
- **Summing amp.** Runs on 18 V / -9 V so it never clips; its feedback cap is a 495 Hz low-pass over the whole sum,
  which leans everything into the mid hump. The old fixed 11 kHz low-pass is gone; this one does that job.
- **Treble.** The circuit's active high shelf from 408 Hz. The pot's two ends give the circuit's own gains
  (-8 and +18.2 dB); the positions between follow the pot's divider, with the pot taken as linear.

## Notes

- **Re-measure `LOUDNESS`.** The five Output-compensation values were worked out on a synthetic plucked-string
  signal (about 50 mV rms) against stand-in versions of the `os::` blocks, so they are provisional. Re-measure them
  on the test recording with your own tool before publishing. Because the drive compresses, "noon matches bypass"
  holds at the level it was measured at; played harder or softer, the block comes out a little quieter or louder.
- **Cost.** Not re-measured. The previous revision was about 13,800 instructions a block (about 5 % of the DSP); this
  one adds one one-pole low-pass, so expect a little more. Run `bench`.
- **Estimates to tune by ear.** The weight of network 1 in the sum (`LOWS`), the gain stage's rail (`RAIL`), the
  2x weight of the clipped path, and the Treble pot taper.
- **Not modeled.** The bypass buffer, the real op-amp slew rate, the diodes' part-to-part spread (the designer says
  different 1N34A batches sound different), and the gain pot's exact taper.
- Modeled on the Klon Centaur. Product names are trademarks of their owners, used only to say which pedal this
  effect was modeled on; this project is not affiliated with or endorsed by them.
