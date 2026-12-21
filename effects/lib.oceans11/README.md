# Oceans 11

Eleven reverbs in one effect, from the essential to the exotic: a concert hall, a classic spring, a warm plate, reverse
reverb, echoes through a plate, tremolo reverb, modulated reverb, a dynamic reverb that swells, gates or ducks, an
auto-infinite wash, a shimmering octave reverb, and a polyphonic reverb with two pitch shifters in front. An Infinite
switch holds whatever is ringing.

| Knob | What it does |
|---|---|
| Type | HALL, SPRING, PLATE, REVRS, ECHO, TREM, MOD, DYNA, AUTO-INF, SHIM or POLY. |
| Mode | Gives some types their own modes (see below): TREM, MOD and DYNA. The other types have none. |
| Time | The decay time: 0.6 to 12 s (AUTO-INF: 4 to 60 s). |
| Tone | Dark to bright: the reverb's low-pass, 1 kHz to 11 kHz. |
| FX Level | The reverb's volume; the dry sound always passes. |
| Secondary | The pedal's hidden parameters, on one knob; its job depends on Type (see below). |
| Infinite | On: the reverb already sounding holds forever, and nothing new goes in. |

| Type | Sound | Mode | Secondary |
|---|---|---|---|
| HALL | The rich reverberance of a grand concert hall. | | Pre-delay, 0 to 100 ms. |
| SPRING | The classic Fender 6G15 tube spring reverb: ringing and bright, half the decay. | | Pre-delay. |
| PLATE | Lush and warm, dense and a little brighter. | | Pre-delay. |
| REVRS | The reverb fades in backwards. | | The window, 85 to 340 ms. |
| ECHO | A recirculating echo through the plate reverb: crisp delays, tastefully smudged. | | The echo time, 80 to 800 ms. |
| TREM | A hall with a tremolo on both the wet and the dry. | The shape: Sine, Triangle or Square. | The rate, 0.5 to 10 Hz. |
| MOD | The reverb's tails modulated. | Chorus, Flanger or both. | The rate, 0.1 to 4 Hz. |
| DYNA | A dynamic reverb. | Swell (each note blooms in), Gate (the tail opens when you play) or Duck (the tail fades while you play, and returns when you rest). | Swell time 0.1 to 3 s; gate hold 0.1 to 1.5 s; duck release 0.2 to 3 s. |
| AUTO-INF | A wash of infinite reverb for each note or chord; a new one crossfades the last. | | The capture window, 0.15 to 1 s. |
| SHIM | The tail goes up an octave and back into the reverb. | | How much, 0 to 60 %. |
| POLY | Two pitch shifts before the reverb, from perfect to dissonant. | | Which of eight interval pairs. |

Reverb block, mono. Modeled on the Electro-Harmonix Oceans 11's published types and controls; EHX does not publish its
algorithms, so every type is built from its description on this SDK's reverb core, and the Mode details, the Secondary
parameters (which EHX does not list on its page), the ranges and the levels are this model's own. Not modeled: the
Tails switch, tap tempo, the buffered bypass and playing over an infinite wash. Seven knobs, because the build script
allows no more. Cost: not yet measured. Level: not matched to the pedal.
