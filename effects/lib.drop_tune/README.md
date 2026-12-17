# Drop Tune (Open Stomp)

An original real-time downward pitch-shift effect **inspired by the DigiTech Drop**, formatted like the attached Open Stomp DS-1 reference: a single effect struct, knob members, `init`, `reset`, `knobs_changed`, `sample`, and `OS_EFFECT`.

**Not a clone of the DigiTech algorithm.** This minimal granular shifter approximates the musical intervals but is not genuinely polyphonic/time-frequency aware. Chords and transients can warble or smear.

## Controls

| Knob | Range | Purpose |
|---|---|---|
| **Drop** (`amount`) | 0.0–1.0 | Select one of nine equally sized regions. |
| **Engage** (`engage`) | 0.0–1.0 | Below 0.5 = bypass; 0.5 or above = effect on. |

### Drop settings

| Range of Drop | Mode | Result |
|---|---|---|
| `[0/9,1/9)` | 1 | Down 1 semitone |
| `[1/9,2/9)` | 2 | Down 2 semitones |
| `[2/9,3/9)` | 3 | Down 3 semitones |
| `[3/9,4/9)` | 4 | Down 4 semitones |
| `[4/9,5/9)` | 5 | Down 5 semitones |
| `[5/9,6/9)` | 6 | Down 6 semitones |
| `[6/9,7/9)` | 7 | Down 7 semitones |
| `[7/9,8/9)` | OCT | Down 12 semitones |
| `[8/9,1]` | OCT+DRY | Octave down and original blended at 50/50 |

Defaults: Drop = 0.0 (one semitone lower), Engage = 1.0 (on).

## Signal processing

A fixed-size 8,192-sample mono ring buffer feeds two linearly interpolated delay-read heads, half a grain apart. Their triangular crossfade windows overlap to form a continuous output. The moving read delay advances at `(1 − 2^(−N/12))` samples per incoming sample for N semitones down. A nominal 50 ms grain window is bounded to fit the ring buffer. Engage changes are smoothed to reduce switching clicks.

This design needs no heap, standard math library calls, or dynamic allocations during sample processing. It does add perceptible delay and can produce pitch modulation and grain artifacts, especially on low notes and complex chords. Changes of tuning mid-note may click or wobble.

## Integration

1. Rename `drop_effect.h` to `effect.h` in a **new** effect folder in your Open Stomp project (do not overwrite your existing DS-1 unless intended).
2. Compile with the project's `os/osfx.h` and registration/build workflow.
3. Set **Drop** and turn **Engage** on. The code uses `os::Kind::Drive`, known from the provided sample; replace with a pitch-related kind if supported by your SDK.
4. If your host exposes controller mappings, map an external momentary footswitch to the `Engage` knob (0 off, 1 on).

The original pedal has a physical momentary/latching footswitch and true bypass. This implementation provides a software engage parameter, **not** its footswitch state machine or physical true bypass. It does not promise the original pedal's sound or low latency.

## Compatibility and limitations

- Mono input/output (`float sample(float in)`).
- Approximately 32 KiB of ring-buffer storage per instance.
- Suitable as a starting point for experimentation. For higher-fidelity polyphonic drop tuning, replace this simple granulator with a dedicated spectral or more advanced pitch-shift implementation.
- Uses the same GPL family as the attached DS-1 example: **GPL-3.0-or-later** for this newly written code.
- DigiTech and Drop are trademarks of their respective owners. No affiliation or endorsement is implied.

More information about the hardware's nine modes: [DigiTech Drop official product page](https://digitech.com/dp/drop/).
