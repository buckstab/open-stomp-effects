# SemiShift

SemiShift is a pitch shifter that retunes your guitar up or down by 0 to 12 semitones, for drop tunings, a virtual capo or octave sounds. The output is 100% shifted signal.

## Knobs

|Knob|Range|What it does|
|-|-|-|
|**Mode**|`0–1`|Below `0.5` shifts down; `0.5` and above shifts up.|
|**Semitones**|`0–1`|13 steps of 0 to 12 semitones (value = semitones / 12). `0` passes the dry signal.|

**Default:** `mode=0`, `semitones=0.083` (1 semitone down).

### Suggested settings

|Mode|Semitones|Result|
|-|-|-|
|`0`|`0.083`|1 down (Eb standard)|
|`0`|`0.167`|2 down (D standard)|
|`0`|`0.417`|5 down (B standard)|
|`0`|`1.00`|Octave down|
|`1`|`0.167`|2 up (capo at 2nd fret)|
|`1`|`1.00`|Octave up|

Tunings assume a guitar in E standard.

## How it works

Signal path: **input → ring buffer → variable-speed read head → aligned splice and crossfade → output**.

* **Buffer:** 8192 samples (32 KB).
* **Shifting:** The read head runs at `2^(±n/12)` speed, with 4-point Hermite interpolation.
* **Splice alignment:** Before the head drifts too far, a correlation search finds a jump of 480 to 1056 samples that matches the waveform. It tests one candidate per sample to spread the CPU load.
* **Crossfade:** 256 samples between the old and new positions.

Processing uses only floats and integers, without the heap or `libm`. It is designed for 48 kHz.

## Files

* `effects/lib.semishift/effect.h` – `SemiShiftPedal : os::Effect<SemiShiftPedal>` and `OS_EFFECT(SemiShiftPedal)`.
* `effects/lib.semishift/README.md` – this documentation.

The effect uses `os::Info`, `os::Knob`, `init`, `reset`, `knobs_changed`, and `sample`, following the Prestige reference.

## Building and testing

Put these two files in `effects/lib.semishift/` in your Open Stomp effects repository. Adapt the firmware path if your checkout is arranged differently.

```bash
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.semishift/effect.h di.wav out.wav mode=0 semitones=0.167
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.semishift/effect.h
python3 tools/build_index.py --firmware ../open-stomp-firmware --only lib.semishift
```

**These commands have not been run against your firmware SDK.** Check `bench` carefully: the search adds up to 384 multiply-accumulate steps (two sums each) per sample.

## Notes

* **Accuracy:** In a PC test with a stand-in SDK header, sine waves from 73 to 1000 Hz shifted 1, 2, 5 and 12 semitones both ways had pitch error within 1.5 cents. Real guitar and chords are untested.
* **Latency** varies with the splicing, up to roughly 32 ms.
* **Chords** can warble, especially at large intervals.
* **Large upward shifts** can alias on bright or distorted signals. Put this pedal first in the chain.
* **Kind:** It is registered as `os::Kind::Drive`, the kind used by the reference. Change it if your SDK has a better fit.

## License

GPL-3.0, matching the license declared in the supplied reference example.
