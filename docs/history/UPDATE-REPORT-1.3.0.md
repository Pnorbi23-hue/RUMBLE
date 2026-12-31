# RUMBLE 1.3.0 — completed update

Implemented and installed locally on this Apple Silicon Mac. Sources/builds are also delivered to the NORVIS SSD project. The GUI keeps the established slate/light-blue style with eleven knobs, including separate Dry Gain and Rumble Gain.

## Causes found

- The previous Drive used much stronger tanh excitation and became colored before it felt full enough. The new Drive separates gentle warmth, bass body and deliberate level lift.
- Mono in the inspected 1.2 source was connected and Side-only; the original stereo dry sample remained audible around it. A single Dry/Wet control made isolated wet assessment less clear. The Side slope is now doubled, and isolation has explicit mute controls.
- Both active 1.2.0 and old 0.1.0 backup bundles were present in scanned user plugin folders. This was a real duplicate-build risk; which binary the previous Live instance held in memory is not claimed. These installed copies are now cleaned up.
- Parameter decimals had been removed, but input/output meters and duck-reduction text still used decimal formatting. They now use whole numbers too. Decay alone keeps numeric decimal precision.

## Changes and checks passed

- Drive: 220 Hz bass shaping, partial gentle tanh at 4x rate, 700 Hz harmonic roll-off, up to about 5 dB intentional level lift. Zero Drive is exactly clean except for the unchanged 16-sample delay. On the bass reference at 100%, distortion ratio was about 29 dB lower than 1.2 while bass level was 2.4 dB higher. Actual wet-kick reference gained about 5.4 dB RMS at 35% and 12.6 dB at 100%; levels depend on the input.
- Dry Gain / Rumble Gain: continuous −60…+6 dB with explicit MUTE; 30 ms gain smoothing, exact unity pivot. Routing tests prove detector/excitation independence and separate scaling. Native installed-AU dry-only and dual-mute checks passed.
- Mono: final 48 dB/octave high-pass on Side only; Mid intact, range 20–250 Hz/default 130 Hz. At a 130 Hz cutoff, measured Side response was about −48 dB at 65 Hz, −18 dB at 100 Hz, −3 dB at 130 Hz and 0 dB at 260 Hz and above. Full Mono is exact after smoothing. There is a real crossover transition.
- Installed AU, native parameter API, wet-only, Drive 100%/Ducking 80%: Mono 20→130 Hz changed 30 Hz Side by about −105 dB and 3 kHz Side by only +0.005 dB; Mid remained intact. This validates the actual deployed binary and parameter connection.
- All current parameter values save/restore; actual old-binary presets migrate. Integer knob/editable/host values except Decay, including fractional internal Hz/dB preservation. Eleven visible GUI controls verified.
- AU, VST3 and standalone Release arm64 builds passed. Apple auval passed the installed 1.3.0 AU. Additional AU API tests passed 15 sample-rate/block-size combinations. Core sample-rate, dry/wet isolation, detector, latency, zero allocation, tail, automation and stability regressions passed.

## Compatibility

Original first twelve IDs/order remain; new gains are appended. Old static mix m migrates to dry=1−m and wet=m, expressed as dB (values below the new floor become MUTE). The old `mix` ID remains as an inactive legacy host parameter. Existing automated `mix` lanes must be rewritten with the two gain lanes; they cannot faithfully map to two independent controls automatically. Other existing automation IDs remain unchanged. Old DSP sound is intentionally not emulated.

## Exact installed files removed

- `~/Library/Audio/Plug-Ins/Components/RUMBLE.component` — 1.2.0
- `~/Library/Audio/Plug-Ins/Components/RUMBLE.component.backup-20261020-170648` — 0.1.0
- `~/Library/Audio/Plug-Ins/VST3/RUMBLE.vst3` — 1.2.0
- `~/Library/Audio/Plug-Ins/VST3/RUMBLE.vst3.backup-20261020-170648` — 0.1.0

## New installations

- `~/Library/Audio/Plug-Ins/Components/RUMBLE.component` — 1.3.0
- `~/Library/Audio/Plug-Ins/VST3/RUMBLE.vst3` — 1.3.0

Bundle ID `com.nolimitplugins.rumble`, AU `aufx/RmB1/NOLI`, VST3 audio CID `ABCDEF019182FAEB4E4F4C49526D4231`. All removed copies were positively identified. No matching system-folder build, unrecognized candidate or blocked removal remained. Old installed binaries were archived as a ZIP outside plugin scan folders. Source, presets, sessions, unrelated plugins and host caches were not deleted. See `INSTALL-REPORT.json` and before/after inventories for the machine-readable audit.

Restart Live and rescan Settings → Plug-Ins. Confirm `v1.3.0` in the footer. For Mono audition mute Dry Gain; a stereo dry kick intentionally remains stereo when audible.

## Still to verify in Live

Subjective warmth/fullness and automation-click listening on real kicks, actual Live session reopening, replacement of any old mix automation, many-instance CPU/audio-interface stress, and VST3-host audition. Numerical smoothness/stability tests and native AU validation passed; they do not constitute a subjective Live audition. No claim of universal click-free behavior or unlimited output headroom is made.
