# Combo Deluxe 65

A '65 blackface Deluxe Reverb in a pedal: sparkling Fender cleans, sweet breakup and a bit of black-panel overdrive,
with the spring reverb of the original. Two channels, a Green clean one and a Red one with more gain, a three-band
tone stack with the Twin Reverb's Middle control, and a Level on the output.

| Knob | What it does |
|---|---|
| Channel | Green: the normal clean channel. Red: more gain (+6 dB) and a slightly different voicing (a tighter low end and a little more mids). |
| Gain | The amp's Volume control, as the preamp's input level: clean at the bottom, breakup near the middle of its range, overdrive towards the top. |
| Level | The output volume, -12 to +12 dB, after the power amp, so it does not change how hard the amp is driven. |
| Reverb | The spring reverb's level; at zero it is off. |
| Bass | The tone stack's low band. |
| Middle | The tone stack's mid band. At noon the mids sit about 5 dB under the lows and highs: the blackface scoop. |
| Treble | The tone stack's high band. |

Preamp block, mono: the whole signal passes through, with the reverb inside it. Modeled on the TC Electronic Ampworx
Combo Deluxe 65' and the amp it recreates, from what TC documents of it (a modeled preamp, Green and Red channels,
a convolution spring reverb, a Bright switch and a Reverb Tone on the back); TC does not publish its model, so the
tube stages, the tone stack, the power amp, the Red voicing and the spring (an approximation, not a convolution of a
real tank) are this model's own. The back-panel Bright switch, the Reverb Tone and the optional cab sim are not knobs
here (the build script allows seven): they are three constants in the code (BRIGHT and CAB_SIM off, Reverb Tone at
noon). The pedal stores separate knob settings for each channel; here the six knobs are shared. The headphone and DI
outputs, USB and the optional bypass mode of the Channel footswitch are not modeled. Cost: not yet measured (two
oversampled stages and a reverb).
