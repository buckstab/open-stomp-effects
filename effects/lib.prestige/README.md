# Prestige

The JHS Prestige is a highly versatile boost pedal that can be used to highlight the natural tonal qualities of your electric guitar, or to gently push your preamp tubes in preparation for gain or overdrive pedals.



## Knobs

|Knob|Range|What it does|
|-|-|-|
|**Volume**|`0–1`|Combines buffer/enhancement and boost. `0` is near-unity with subtly enhanced presence; `1` reaches approximately **+27 dB** of clean gain.|

**Default:** `volume=0.25`.

### Suggested settings

|Volume|Designed use|Approx. boost|
|-|-|-|
|`0.00`|Buffer/enhancer|0 dB|
|`0.25`|Slight lift|+3 dB|
|`0.50`|Dynamic solo boost|+10 dB|
|`0.75`|Push downstream amp/drive|+18 dB|
|`1.00`|Maximum boost|+27 dB|

These values are **software design targets**, not a measured calibration of the hardware. Between anchor points, amplitude gain is interpolated linearly.

According to the hardware documentation, the first quarter of the knob focuses on buffer/enhance with mild volume changes, 25–50% provides solo boost, and 50% and higher is intended to push a downstream tube amp into breakup. The actual overdrive occurs in the *amplifier*, not necessarily in the booster itself.

## How it works

Signal path: **DC blocker → subtle presence lift → smoothly controlled clean gain → output**.

* **Input conditioning:** An 18 Hz high-pass is formed with a trapezoidal one-pole low-pass, to reduce DC offset.
* **Tone enhancement:** A small high-frequency lift of up to `1.08x` (\~0.67 dB), split near 3 kHz, fades toward flat as Volume rises. This EQ is a subjective approximation.
* **Boost:** Volume follows a piecewise curve from unity to `22.38721x` (\~+27 dB).
* **Smoothing:** Roughly 5 ms gain smoothing reduces zipper noise when the knob changes.
* **No internal diode clipping / limiter:** Higher settings are meant to **drive the next audio stage**. The plugin does not emulate tube distortion or actual electrical cable buffering.

Processing uses only floats and inline arithmetic without the heap or `libm`. The input and presence filters hold only a single state each. **Caution:** +27 dB can produce output samples above `±1.0`; preserve floating-point headroom and lower downstream level if clipping is unwanted.

## Files

* `effects/lib.prestige/effect.h` – `JhsPrestige : os::Effect<JhsPrestige>` and `OS\_EFFECT(JhsPrestige)`.
* `effects/lib.prestige/README.md` – this documentation.

The effect uses `os::Info`, `os::Knob`, `init`, `reset`, `knobs\_changed`, and `sample`, consistent with the attached Open Stomp reference code.

## Building and testing

Put these two files in `effects/lib.prestige/` in your Open Stomp effects repository. Adapt the firmware path if your checkout is arranged differently.

```bash
python3 ../open-stomp-firmware/tools/osfx.py run effects/lib.prestige/effect.h di.wav out.wav volume=0.25
python3 ../open-stomp-firmware/tools/osfx.py bench effects/lib.prestige/effect.h
python3 tools/build\_index.py --firmware ../open-stomp-firmware --only lib.prestige
```

For a safe first test, try `volume=0.0` and use a low input level when testing `volume=1.0`. The example commands follow the structure of the attached TS9 README; **they have not been run against your firmware SDK**.

Keep `lib.prestige` stable once presets are published; increase the effect version according to your repository's versioning conventions when replacing a published build.

## Notes

* Product/pedal usage ranges and maximum boost are based on JHS's published product information and Prestige manual, **not** proprietary circuit tracing.
* Digital processing cannot reproduce the load/isolation properties of a physical buffer connected to long instrument cables. This effect approximates the audible enhancement and gain, not analog input/output impedance behavior.
* Future improvement: compare the modeled gain/EQ response to level-matched hardware recordings, and fine-tune the knob taper and shelf.
* JHS and Prestige are trademarks of their respective owner(s). This independent educational/community implementation is not affiliated with or endorsed by JHS Pedals.

## Sources

* JHS Pedals official product description: https://jhspedals.jp/prestige.html
* JHS Prestige manual (English): https://cdn.rockboard.de/nos/data/erp/Artikell\_PDF/Manual\_PDF/JHS/EN/JHS\_PRESTIGE\_manual\_EN.pdf
* `effect.h` and `README.md` TS9 examples attached to this request (structure and conventions only).

## License

GPL-3.0, matching the license declared in the supplied reference example.

