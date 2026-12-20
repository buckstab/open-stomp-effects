# Pugilist

Two independent distortion engines in one: a bright, tight lead drive (A) and a heavier, thicker distortion (B). Use
either on its own, stack them in series like two amp channels, or run them side by side, with a shared Tone and Level
and a Mid Cut and Bass Boost to glue the result together: from articulate crunch to crushing saturation.

| Knob | What it does |
|---|---|
| Gain A | Engine A's gain, up to 34 dB at the top (the lows are not driven: it stays tight and forward). |
| Gain B | Engine B's gain, up to 41 dB at the top (the lows are driven too, then two cascaded ceilings: thick and compressed). |
| Tone | One Tone for both engines: down is darker, up is brighter. Engine A's low-pass runs 1 kHz to 10 kHz, engine B's 700 Hz to 6 kHz. |
| Level | The output level, -18 to +12 dB. |
| Path | Series A>B (A feeds B), Series B>A (B feeds A) or Parallel (side by side). |
| Mid Cut | Off or On: a mid scoop of -6 dB at 700 Hz. |
| Bass Boost | Off or On: a +6 dB low shelf at 100 Hz that fattens the tone. |

Distortion block, mono. Modeled on the Fender Pugilist Distortion V2's documented engines, controls and switches;
Fender does not publish its circuit, so the gain stages, the clipping, the Tone ranges, the Mid Cut and Bass Boost
curves and the engines' output trims are this model's own. The build script allows seven knobs, so the pedal's two
Tone knobs are one and its two Level knobs are one: in Parallel the two engines can no longer be balanced by their
own Levels (use Gain A and Gain B instead). The two footswitches, the buffered bypass and the Multiswitch are not
modeled. Cost: not yet measured (two oversampled engines). Level: not matched to the pedal's.
