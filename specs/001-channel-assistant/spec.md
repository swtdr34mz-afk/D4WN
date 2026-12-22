# Feature Specification: Channel assistant and input section

**Feature Branch**: `spec/channel-assistant`  |  **Created**: 2026-12-22  |  **Status**: Decided 2026-12-22, waiting for the go on the picture

**Input**: "Per channel: the user picks what it is (vocals, guitar, bass, drums, synth), then minimal changes so that it sounds good right away, based on the mastering section. Plus an input section like Cubase's, but minimal (EQ, gate while recording)."

## User Scenarios & Testing

### User Story 1 - Make this channel sound right (P1)
A beginner recorded a voice. In the channel's inspector they press ASSIST, pick VOCALS and play the loudest part for eight seconds. D4WN sets the channel's EQ, compressor and gate a little and says in one line what it did.

**Why this priority**: it is the whole idea; everything else builds on it.
**Independent Test**: play a test recording with a known fault (rumble, a boxy 300 Hz bump, 20 dB of level jumps), press ASSIST: the fault is smaller, the loudness is the same.

1. **Given** a channel with sound, **When** ASSIST has listened, **Then** EQ, compressor and gate are set, visible and editable by hand.
2. **Given** the result, **When** BEFORE / AFTER is pressed, **Then** both are equally loud, so louder never wins.
3. **Given** a channel that is fine already, **When** ASSIST has listened, **Then** it changes nothing and says so.

### User Story 2 - One knob for "how much" (P2)
AMOUNT goes from 0 to 100 % (50 % at the start). 0 % is the untouched channel.

**Independent Test**: at 0 % the output is bit-identical to the channel without ASSIST.

### User Story 3 - Clean while recording (P3)
On an audio track the input section has LOW CUT, GATE and three EQ bands. The recording itself stays dry unless PRINT is on.

**Independent Test**: record with the gate on and PRINT off: the file holds the raw signal, playback sounds gated.

### Edge Cases
- Silence or less than two seconds of sound: keep listening, then say that nothing came in.
- The user already set the EQ or compressor by hand: ASSIST asks before it replaces them; one undo step brings everything back.
- Clipped recordings: say so, never "repair" them by EQ.
- A plugin on the channel adds latency: listen behind it, not before it.

## Requirements
- **FR-001**: Kinds: VOCALS, GUITAR, BASS, DRUMS, SYNTH, OTHER. A first guess comes from the track's instrument or input name.
- **FR-002**: ASSIST MUST only use the channel's own EQ, compressor and gate, so that the user sees and learns what was done.
- **FR-003**: No EQ band moves more than 4 dB, the compressor takes at most 4 dB off on average.
- **FR-004**: The loudness after equals the loudness before within 0.5 dB.
- **FR-005**: One undo step. Off by default; nothing changes in a song by itself.
- **FR-006**: It MUST NOT cost processor time when it is not listening.
- **FR-007**: The recording keeps the raw signal, dry by default; PRINT is a switch that records the input section with it. (decided)
- **FR-008**: ASSIST for all channels at once comes later. The first version has an ASSIST button on every channel in MIX: lit = on, a click switches it off (the channel sounds as before) and on again; never used on this channel: the click opens ASSIST in the inspector. (decided)
- **FR-009**: ASSIST lives in the inspector on the left: closed it is one button, open it takes the place of the hologram. (decided)

### Key Entities
- **Profile** (per kind): target balance over nine bands, low cut, gate threshold, compressor character and amount.
- **Assist state** (per channel, saved with the song): kind, amount, the values before.

## Success Criteria
- **SC-001**: From ASSIST to the result in under 15 seconds.
- **SC-002**: Rumble below the low cut at least 12 dB lower, a 6 dB resonance at least halved, on test recordings of every kind.
- **SC-003**: A good recording is changed by less than 1 dB in every band.

## Assumptions
- No AI model and no internet: measuring and rules, like LISTEN AND MASTER.
- Works on audio and instrument tracks. The master keeps its own MASTERING page.
