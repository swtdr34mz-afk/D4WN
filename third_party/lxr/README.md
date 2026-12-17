# ERROR KIT sound engine

The drum voices of D4WN's ERROR KIT come from the open-source firmware of the Erica Synths LXR-02
(https://github.com/erica-synths/lxr-desktop-app), licensed GPL-3.0-only with the additional terms in
[NOTICE.md](NOTICE.md). D4WN's ERROR KIT is not made, approved or supported by Erica Synths.

What is here:

- `src/`, `inc/`: the firmware's sound modules (oscillators and wavetables, state variable filter, envelopes,
  transient generator and its samples, distortion), unchanged except:
  - `src/Oscillator.c`: the noise oscillator detects its phase wrap by comparison instead of the ARM overflow flag;
  - `src/random.c`: a xorshift generator instead of the STM32 hardware random generator;
  - `src/distortion.c`: `setDistortionShape` is a plain function (MSVC drops a non-static `__inline` one).
- `shim/`: stand-ins so the modules compile on a computer: the STM32 header with the ARM intrinsics written in C,
  `config.h` running the engine at exactly 44.1 kHz without the STM32 memory sections, and the two MIDI/sequencer
  items the oscillator needs.
- `d4wn/`: one voice per object (bass drum/tom, snare/clap, cymbal, hi-hat), following the firmware's
  `DrumVoice.c`, `Snare.c`, `CymbalVoice.c`, `HiHat.c`, `mixer.c` (sample rate reduction) and `MidiParser.c`
  (parameter scaling). No LFO and no panel faders: D4WN has its own automation, step locks and mixer.

D4WN runs each voice at 44.1 kHz in blocks of 64, like the hardware, and resamples it to the host rate.
