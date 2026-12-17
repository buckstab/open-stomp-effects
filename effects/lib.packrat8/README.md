# PackRat Style: Open Stomp effect

Eight versions of the classic op-amp distortion in one block. Pick a mode and get that pedal's clipping, its Filter and its character, with a Distortion that runs from edge-of-breakup to a thick, saturated roar.

## Controls

- **Volume:** output level (0 to 1, zero mutes).
- **Distortion:** raises pre-clipping amplification (0 to 1).
- **Filter:** darkens the sound clockwise in most modes. Different tapers by mode.
- **Mode:** select the nearest whole number from **0 to 8** for one of nine voices. This is a stepped selector on the real pedal.
- **On/Off:** handled by Open Stomp host bypass.

## Mode selector

| Value | Mode | Intended character of this *approximation* |
| ---: | --- | --- |
| 0 | The OG (1979) | Classic tight, hard-clipped RAT-type drive |
| 1 | White Face (1984) | OG-like distortion, altered Filter sweep |
| 2 | Turbo (1989) | Higher-threshold, more dynamic LED-like clipping |
| 3 | BRAT (1997) | Rounder, additional soft-clipping feel |
| 4 | Dirty (2004) | Lower clipping ceiling and heavy saturation |
| 5 | LA (1986) | Rail-style compressed voicing instead of hard diode clipping |
| 6 | Landgraff MO'D (2005) | Open, articulate boutique-style distortion |
| 7 | Caroline Wave Cannon (2010) | Dense drive with a tighter top end |
| 8 | JHS Mode | Fuller/louder modified RAT-style response |

The mode names and their broad historical descriptions come from the [JHS PackRat manual](https://media.rockboard.de/Artikell_PDF/Manual_PDF/JHS/EN/JHS_PACKRAT_Manual_EN.pdf). The specific DSP transfer functions, filter cutoffs, and mode gains are **design choices** rather than verified replicas of each circuit.

## DSP structure

Input -> one-pole pre-drive low cut -> pre-clipping low-pass -> gain stage -> mode-dependent clipping -> post low-pass -> Filter one-pole low-pass -> DC block -> Volume -> output.

- Uses single-precision `float` constants and no double arithmetic, avoiding the `-Werror=double-promotion` warning encountered in your prior project.
- No standard-library math functions in the audio loop, seeking low DSP overhead.
- Mode changes reset states to avoid carrying prior-mode filter memory; a sudden change can still click.
- No oversampling: higher gain settings can **alias**, particularly at 48 kHz.
- The nine presets are **not** measured component-level copies. Device physics, op-amp slew limits, component drift, actual diode breakdown curves, and buffered bypass are not modeled.

## Build/install

1. Create `effects/lib.packrat/` in your `open-stomp-effects` checkout.
2. Place `packrat_effect.h` inside, **renamed `effect.h`**.
3. From the checkout root, run:

```sh
python3 tools/build_index.py --only lib.packrat
```

## Suggested starting settings

| Sound | Mode | Volume | Distortion | Filter |
| --- | ---: | ---: | ---: | ---: |
| Classic dirty rhythm | 0 | 0.42 | 0.45 | 0.55 |
| Dynamic high-headroom drive | 2 | 0.42 | 0.50 | 0.45 |
| Heavy saturation | 4 | 0.30 | 0.75 | 0.65 |
| Wide-ranging modified RAT | 8 | 0.35 | 0.55 | 0.50 |

Start at a low downstream monitoring level and adjust Volume to avoid clipping your audio interface/amp.

## Sources

- [JHS PackRat product page](https://jhspedals.info/products/packrat)
- [JHS PackRat English manual](https://media.rockboard.de/Artikell_PDF/Manual_PDF/JHS/EN/JHS_PACKRAT_Manual_EN.pdf)
- [Open Stomp effect SDK](https://open-stomp.dev/beta/firmware/sdk)

The code follows the project's `os::Effect`, `os::Info`, `os::Knob`, `init`, `reset`, `knobs_changed`, `block`, `run`, and `OS_EFFECT` pattern. Its final compatibility with your exact SDK and audio hardware should be established by building and listening.
