# Implementation Plan: Channel assistant and input section

**Spec**: [spec.md](./spec.md)

**Summary**: the parts exist. `MasterListen` measures nine bands and loudness, every channel has a `StripEqPlugin` and a compressor with characters (`Session::setComp`), audio tracks have a `GatePlugin`. New: a listener per channel that exists only while ASSIST runs, `suggestChannel()` next to `suggestMaster()`, profiles per kind, and the ASSIST card in the inspector.

**Checks against the project's rules**: off by default (like MASTERING since 5.7), no processor time at rest, everything visible and undoable, own tests without a sound card, English texts.

1. Take `MasterListen`'s measuring out of `MasterDsp` into its own header, unchanged, with its test.
2. `ChannelAssist.h`: profiles and `suggestChannel()` as pure functions; tests with generated faults (rumble, resonance, level jumps, a good recording).
3. The listener on a channel and the settings written to EQ, compressor and gate in one undo step, with loudness matching.
4. The ASSIST card: kind, LISTEN, AMOUNT, BEFORE / AFTER, the line that says what was done.
5. Input section: LOW CUT, GATE, EQ for the monitored input; PRINT.

Steps 1-4 are one release, step 5 a second one.
