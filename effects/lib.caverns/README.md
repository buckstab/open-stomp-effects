# Caverns

A warm tape-style delay running into a three-mode reverb: the repeats echo into the room, so you get everything from
a subtle slapback in a small space to huge, cavernous washes. Turn either Blend down to zero and the other runs on its
own.

| Knob | What it does |
|---|---|
| Time | 30 to 650 ms: the time between repeats. Turning it while repeats ring bends their pitch. |
| Repeats | 0 to 105 %: how much of each repeat comes back; at the top the tape runs away into self-oscillation. |
| Delay Blend | How loud the repeats are. |
| Reverb Mode | Spring, Shimmer or Modulated. |
| Decay | Short to long: 0.5 to 12 s (Spring: half that). |
| Reverb Blend | The reverb's level. |
| Rate | 0.1 to 6 Hz, one knob for both halves: the wow's speed on the repeats, and, by Reverb Mode, the speed of the tremolo over the reverb (Spring) or of the reverb's wobble (Shimmer and Modulated). |

| Reverb Mode | Sound |
|---|---|
| Spring | The classic blackface spring: bright and ringing, with a Fender-style tremolo over the tail. |
| Shimmer | The tail goes up an octave and back into the reverb, so it climbs and glitters. |
| Modulated | The reverb's lines wobble hard: a choral, swimming wash. |

Delay and reverb block, stereo: the dry signal passes by itself; the effect adds the repeats and the reverb, fed the
mix of both sides, the right side another mix of the reverb's four lines (the repeats are the same on both sides). With
the output on Mono it plays the left side. Modeled on the Keeley Caverns Delay Reverb V2's documented controls; Keeley
does not publish its circuit or algorithm, so the roll-offs, the modulation depths, the shimmer's level, what Rate does
in Shimmer and the spring (an approximation: no real spring dispersion) are this model's own. The Trails/true bypass
switch and the two-pedal switching mode are not modeled. Seven knobs, because the build script allows no more: the pedal's
two Rate knobs are one, its Mod switch is fixed at Light (a gentle wow and flutter, +-0.3 % of the delay time) and its
Warmth is fixed at 3.5 kHz. Cost: not yet measured. Level: not yet matched to the pedal.
