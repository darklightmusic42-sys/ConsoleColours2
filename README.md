# ConsoleColours

14-console colour VST3. Saturation is driven entirely by **Input Drive**: the harder you push the input,
the more saturated and the warmer it gets, like a real console input stage.

Saturation lineage: Airwindows ConsoleX3 (Spiral + BIP) and BussColors4 (sine pre-saturation,
level-dependent impulse, 1-cos stage). MIT, (c) Chris Johnson / airwindows.

## Consoles
British Class A, British VCA, American Discrete, Vintage TG, British Class AB, Tube Console,
plus the eight BussColors4 consoles: BC Dark, BC Rock, BC Lush, BC Vibe, BC Holo, BC Punch, BC Steel, BC Tube.

## Signal flow
DC block -> crosstalk -> dynamic console EQ -> emphasis -> drive -> Spiral saturator -> slew limiter -> de-emphasis
-> BussColors level-dependent impulse -> 1-cos stage -> low corner -> warmth tilt -> output corner -> DC block.

* No crossover in the audio path (clean low end). Lows saturate harder than highs through an exactly invertible
  emphasis/de-emphasis pair.
* Level detectors move EQ gains/corners, output corner, bias and drive: the response changes with level.
* Warmth tilt and output-corner roll-off grow with drive, so more saturation never means brighter.

## Controls
Console, Input Drive, Console Curve, Dynamic Interaction, Trim Low/Low-Mid/High-Mid/High, Crosstalk,
Channel Tolerance, Analog Slew + Slew Rate (full-power bandwidth in kHz, V/us shown), DC Filter,
Oversampling (Auto, Off, 2x-32x), Oversampling Mode (min-phase IIR / linear-phase FIR), Width, Mix, Output,
Auto Gain (measured per console), Noise Floor. Latency is reported and the dry path compensated.

## Voicing notes
* **BC Rock** (SSL-style): original BussColors impulse with its top-end fall corrected, so the highs stay neutral
  (within about 0.4 dB to 16 kHz); only the saturation and level-dependent behaviour colour the top. Bus-style glue.
* **British VCA**: open top, tight low end, forward upper mids, VCA-style glue (the dynamic response tightens lows and
  keeps highs forward as level rises).
* **British Class A** (Neve-inspired): wide-bandwidth smooth top, bass saturation that grows with level and is
  stronger at low frequencies (transformer-flux style), low-mid weight, gentle warmth with drive.
* **Dynamic Interaction** gives the same result at every oversampling setting (checked through the whole plug-in).
  The BIP stage works over a fixed time, not a fixed number of samples.
* Crosstalk and Channel Tolerance default to 25%.

## Build with GitHub
1. Push this folder to a GitHub repo (branch `main`).
2. Actions tab -> **Build VST3** -> open the finished run -> **Artifacts** -> download your OS zip.
3. Release page: `git tag v1.2.0 && git push --tags`.

## Install
* Windows: `C:\Program Files\Common Files\VST3\`
* macOS: `~/Library/Audio/Plug-Ins/VST3/` then `xattr -cr ~/Library/Audio/Plug-Ins/VST3/ConsoleColours.vst3`
* Linux: `~/.vst3/`

## Build locally
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
`tools/dsp_test.cpp`, `tools/gen_tables.cpp` (regenerates `source/AutoGain.h`) and `tools/ab_phase.cpp`
are JUCE-free DSP tools.
