# RUMBLE v1.5.0

Branch `feature/v1.5-shaper-character`. Working copy: `~/NoLimit Plugins/RUMBLE`
(cloned from the SSD repository after FAT file-system corruption on the SSD
overwrote `Source/RumbleDSP.h` and `.git/HEAD`; history verified with `git fsck`).
AU/VST3 identifiers (`com.nolimitplugins.rumble`, `NOLI`/`RmB1`) unchanged.

## Wet signal flow
Reverb -> Reverb HIGH CUT (LP 24 dB/oct) -> Character (Body/Drive, 4x oversampled, DC-blocked)
-> Tone -> Character HIGH CUT (LP 24 dB/oct, after distortion) -> Shaper LOW CUT (HP 24 dB/oct)
-> Mono (Side-only HP 24 dB/oct, Full Mono) -> Shaper gain -> Rumble Gain.
The shaper low cut removes lows from the rumble; they are not passed around the shaper.

## Changes
- Size buzz root cause fixed (out-of-bounds delay read). Silent input stays exactly 0 during Size sweeps.
- New: Reverb High Cut, Character High Cut, Body; Drive is now aggressive (up to +36 dB into an
  asymmetric clipper + rectified grit, parallel bass path). Mono is now 24 dB/oct.
- Shaper: direct gain curve, `gain = (1-amount) + amount*curve`, editable points + segment bend,
  6 starting shapes, 1/32-1/1 cycle, Audio Trigger / Host Sync (stopped transport falls back to
  audio trigger), 1.5 ms linear edge slew with exact zero plateaus. Amount defaults to 100%.
- Removed from processing and GUI: Recovery, Duck Below, old bipolar Filter (IDs kept registered
  as inactive for host identity).
- Waveform inspection: Host Sync only, 1 beat / 2 beats / 1 bar / 2 / 4 / 8 bars from host tempo
  and meter; kick amber, rumble light blue, dashed curve; colours in `theme` (PluginEditor.h).
- GUI rebuilt with Neptune Kit film strips (knobs, horizontal sliders, switches, buttons), recoloured
  to light blue. Credit: `Resources/CREDITS.md` and the editor footer.

## State migration (pre-1.5 sessions)
Old Drive -> Body, new Drive = 0. Old low-pass Filter -> Character High Cut; old high-pass Filter
dropped (no equivalent). Duck Below and Recovery ignored. Shaper: Audio Trigger, 1/4, PUMP curve.
Saved Amount is kept. Old automation lanes on Drive now control the new aggressive Drive.

## Verified (native, no DAW)
`build-mac.sh` and `tools/validate_native.py`: DSP, V1.5 requirements, Size (ASan/UBSan), scope,
installer tests, 103 processor/editor checks, AU bundle and version metadata. Measured: LP/HP slopes
~24 dB/oct; Side -24.1 dB at fc/2, -48.2 dB at fc/4; Full Mono identical L/R; Character cut removes
distortion harmonics (-41 dB vs reverb cut); low cut 20-1000 Hz correct direction; exact zero
plateaus at 100% in Host Sync and Audio Trigger including retriggers and cycle boundaries.

## Needs Ableton
Listening (Body/Drive range, shaper feel), host-sync timing in a real set, saved-project reload,
automation recording, VST3 loading in Live.
