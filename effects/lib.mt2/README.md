# MT2

Very high-gain metal distortion: two stages of clipping after a mid peak, for tight palm mutes and endless sustain.
A three-band EQ after it, with a sweepable mid, goes from scooped thrash rhythm to a cutting, mid-heavy lead.

| Knob | What it does |
|---|---|
| Level | The level, -15 to +15 dB. At noon about as loud as the block switched off, at any Dist (with the EQ flat). |
| Dist | The second gain stage, 6 to 48 dB (2x to 252x). The first stage is fixed and already clipping. |
| Low | A broad bell at 105 Hz, -15 to +15 dB. |
| High | A shelf near 6 kHz, -15 to +15 dB. |
| Mid | A peak at Mid Freq, -15 to +15 dB. |
| Mid Freq | 200 Hz to 5 kHz: where Mid works. |

OD/FX block, mono. Modeled on the Boss MT-2 Metal Zone.

## How it follows the circuit

Values come from the published Electric Druid analysis of the MT-2; the few that are estimates are marked in
`effect.h`.

- **Stage 1 is not a mild boost.** It is a fixed op-amp stage with a resonant leg: +36 dB at 960 Hz (Q 1.66), unity
  elsewhere, closed at the top at 7.2 kHz. On a 9 V supply it hits its own rails (about 4 V, an estimate), so it clips
  before the second stage sees anything, hardest around 1 kHz. This is where the "mid hump" in the sound comes from.
- **Between the stages** a half-level divider and a 340 Hz low-pass round off the clipped signal (this is what keeps the
  second stage from being fed a harsh square wave), then a 48 Hz high-pass.
- **Dist** is only the second stage: gain 1 + (1 k + 250 k pot) / 1 k, with an audio-taper pot, and its top closing
  as the gain goes up (13.5 kHz at the top of Dist). It runs into its own rails, then silicon diodes to ground
  behind 2.2 k, solved exactly at 4x oversampling.
- **After the diodes** a soft low-pass (-10 dB at most), then two resonances, at 105 Hz and 4.9 kHz, which with the
  mids that stay put make the pedal's "smile" response. Then the three-band EQ.

## Notes

- **Re-measure `LOUDNESS`.** The five Level-compensation values were worked out on a synthetic plucked-string signal
  (about 50 mV rms) against stand-in versions of the `os::` blocks, so they are provisional. Re-measure them on the test
  recording with your own tool before publishing. This stage is compressive: played softer or harder than the
  measuring level the block comes out a few dB louder or quieter.
- **Cost.** Not re-measured. The previous revision was about 14,400 instructions a block (about 5 % of the DSP); this
  one adds a few filters, so expect somewhat more. Run `bench`.
- **Estimates to tune by ear.** The op-amp rail (`RAIL`), the size of the two post-distortion resonances (+8 dB each)
  and the Dist pot's taper. The Low bell is set to match the 105 Hz that Boss quotes; the High shelf sits between the
  circuit's roughly 7 kHz corner and Boss's 10 kHz quote.
- **Output can clip.** With Level and every EQ band at their maximum the output goes well past full scale, as it
  would on the pedal.
- **Not modeled.** The FET bypass and buffers, the op-amps' real clipping character (they differ between chip
  makers and between production runs), component tolerances, and the Mid Freq pot's unusual real taper.
- Modeled on the Boss MT-2 Metal Zone. Product names are trademarks of their owners, used only to say which pedal this
  effect was modeled on; this project is not affiliated with or endorsed by them.
