# LuthenBox

![LuthenBox UI](LuthenBox_Cover.png)

**LuthenBox** is an open-source generative ambient synthesizer for standalone **Akai MPC** hardware (MPC Live, Live II, One, One+, X, X SE, Key 61, and Gen2). It combines a clocked step sequencer, dual-voice macro oscillator, modal resonator, sub-oscillator, tape-style LFO drift, and lush stereo space with **25 curated presets**.

## DSP Engines & Credits
All DSP synthesis, sequencing, modal resonator, and granular space algorithms in `src/LuthenBox.cpp` are **original C++ implementations written from scratch** for the MPC Plugin Builder SDK and do not contain third-party Mutable Instruments source code. The tab names (`Marbles`, `Plaits`, `Rings`, `Clouds`) refer conceptually to standard modular synthesis paradigms (random/clocked sequencer, macro oscillator, modal resonator, and granular texture).

## Building from Source
1. Clone the MPC Plugin Builder SDK and copy this repository into `plugins/LuthenBox/`.
2. Run the SDK build script (compiles native, `armv7`, and `aarch64` targets with Zig):
   `python tools/build.py plugins/LuthenBox`
3. Validate and package the resulting plugin bundle:
   `python tools/validate.py "plugins/LuthenBox/build/DLKRaw - VST - LuthenBox"`
   `python tools/package.py plugins/LuthenBox`

## Hardware Testing
Verified on **Akai MPC Live II** running **MPC OS 3.10.1** (see `tested.json`).

## License
Released under the **MIT License** ? see `LICENSE` for full details.
