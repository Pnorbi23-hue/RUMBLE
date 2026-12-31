# RUMBLE 1.3.0 validation

Release arm64 AU, VST3 and standalone, built with the existing JUCE 9.0.3 and Xcode installation on this Mac. Identity remains `com.nolimitplugins.rumble`; AU `aufx / RmB1 / NOLI`; VST3 audio class `ABCDEF019182FAEB4E4F4C49526D4231`.

## Findings and measured changes

- The inspected 1.2 source did connect the Mono parameter to a four-pole wet Side high-pass. The unchanged stereo dry path could obscure an output-wide assessment. Actual installed folders also contained both 1.2.0 active bundles and 0.1.0 backup bundles. A historical Live instance's loaded binary is not claimed to have been identified.
- All wet processing now precedes a final eighth-order Side-only high-pass. Mid remains unfiltered. Only the shared linear rumble gain follows. Range 20–250 Hz, default 130 Hz, Full Mono retained.
- At Mono=130 Hz, known stereo Side tone measurements: approximately −130 dB at 20 Hz, −96 dB at 32.5 Hz, −48 dB at 65 Hz, −18 dB at 100 Hz, −3 dB at 130 Hz, approximately 0 dB at 260/1000/4000 Hz. These are measurements with a transition region, not an abrupt cutoff claim. Numerical floor affects the deepest result.
- Direct production Mono tests passed at 20/130/250 Hz cutoffs and 44.1/48/96/192 kHz. Mid maximum error was below 2e−8 on the tested signal.
- Complete engine, dry muted, Drive 0/35/100%, selective ducking active: 30 Hz Side changed by about −102 dB when Mono was raised 20→130 Hz; 3 kHz Side remained unchanged. Full Mono tests passed with identical final wet channels, including after switching during stereo filter memory.
- Host parameter connection tests verify the displayed/automated Mono endpoint reaches the actual final DSP cutoff after smoothing; the value is not stale or merely a GUI label.

Drive uses a 220 Hz bass split, gentle partial tanh shaping, 700 Hz enhancement roll-off and up to about 5 dB of deliberate wet level lift. At 100% on a 0.12-peak 60 Hz reference, third-harmonic/fundamental ratio fell about 28.7 dB versus the actual previous 1.2 DSP, while bass level rose another 2.38 dB. This is a measured reduction in aggression, not a listening claim.

Multitone tests at 44.1/48/96 kHz verify exact clean 0% Drive with 16-sample delay, monotonic bass/level increase through 35/65/100%, gentle harmonic levels, finite output and preserved upper texture apart from the intended level lift. Nominal reference peak at 100% was about 0.63. Actual wet kick renders rose about 5.36 dB RMS at 35% and 12.64 dB at 100%, with measured peak about 0.665. These levels are signal-dependent.

## Gain, state and formatting checks

- Independent-gain tests at mute/negative/unity/positive gain: Dry Gain changes only original input contribution; wet excitation, wet processing, detector gain and trigger count remain unchanged.
- Rumble Gain scales only the final wet contribution and leaves original dry level unchanged. Both mute endpoints give exact silence when both paths are muted. Unity dry-only passes the original samples with the documented 16-sample compensation.
- A continuous-tone gain-automation test bounds adjacent-sample steps while switching mute/unmute. Other rapid extreme-control tests remain finite and bounded. This is numerical transition testing; listening for every possible automation artifact still needs a host audition.
- Old static mixes migrate into independent levels; dry-only and wet-only legacy states are covered. Existing first 12 IDs/order are retained, the two gains are appended, and all current state values roundtrip. Old automated `mix` is intentionally inactive and requires replacing with gain lanes; see README.
- Integer readout tests cover percentage, Hz, recovery, gain/mute and all plugin parameter text except Decay. Internal fractional Hz and dB values remain precise. UI reduction and meter text are integer-valued too; the native GUI snapshot is inspected.

## Core and native checks

Logs: `Tests/dsp-results.txt`, `Tests/v13-results.txt`, `Tests/host-results.txt`, `Tests/au-results.txt`.

Core regression: 44.1/48/88.2/96/192 kHz, delayed dry transparency, wet-only isolation, zero duck amount, full-band ducking, stereo reverb, Full Mono, 27 kick pitch/tail/level combinations, tail decay, zero instrumented processing-loop heap allocations and extreme automation stability. Targeted oversampling alias reduction test passed; it is not a universal alias specification.

Native AU harness checks version 1.3.0, executable/factory, format configuration, callback input, finite/nonzero rendering, latency and class-info save/restore at 44.1/48/96 kHz and 1/32/127/512/1024-sample blocks. The VST3 factory/manifest build step must also identify 1.3.0. AU/VST3/standalone products are ad-hoc signed for local use, not notarized for commercial distribution.

## Installation audit

`Tests/install-inventory-before.json` records the four positively identified old user-folder bundles and the absence of matching system-folder copies. `install-rumble.py` checks AU codes or VST3 class CID in addition to bundle ID/executable, refuses installation while known hosts are running, preserves unknown identities, does not use sudo, and reports exact blocked paths. Confirmed removed builds are archived as a ZIP outside plugin scan folders. `INSTALL-REPORT.json` records the actual removed and installed paths. No source/preset/session or unrelated-plugin removal, and no broad wildcard deletion or host-cache deletion.

## Still requires Ableton/target-host verification

Subjective warmth/fullness, harshness and automation-click listening with the user's own kicks; a real Live session save/reopen and rewritten legacy mix automation; long many-instance CPU/audio-interface stress; host-specific bypass/suspension behavior and other macOS versions. A generic binary-state test is not a Live project test. No VST3-host audition is claimed. CMake, Intel/Rosetta and universal builds have not been tested.


## Completed installation and official validation

Local cleanup/install actually completed, with Live closed; this is not a proposed script-only operation. Four positively identified user-folder builds (active 1.2.0 AU/VST3 and 0.1.0 backups) were removed. Only the two new 1.3.0 user-folder bundles remain. No matching system-folder build, unidentified RUMBLE candidate or blocked removal was found. Exact paths and the outside-scan recovery ZIP are in `INSTALL-REPORT.json`.

The installed AU passed Apple's official `/usr/bin/auval -v aufx RmB1 NOLI`: `Component Version: 1.3.0 (0x10300)` and `AU VALIDATION SUCCEEDED`. Full log: `Tests/auval-results.txt`.

A separate test uses the actually registered installed AU, discovers its native parameter IDs by name and sets values through the Audio Unit parameter-text API. With Dry Gain=MUTE, Rumble Gain=0 dB, Drive=100% and Duck Amount=80%, changing Mono from 20 to 130 Hz measured about −105.2 dB at 30 Hz Side and +0.005 dB at 3 kHz Side; Mid maximum difference was below 3e−8. Full Mono produced identical final wet channels. Installed dry-only output matched the original stereo input exactly with 16 samples delay, and both mutes produced exact silence. See `Tests/installed-audio-results.txt` and `Tests/InstalledAudioTests.mm`.

Thus the final audio check includes the deployed AU and its real native parameter connections, not only a standalone DSP harness. VST3 host audition and subjective/Live-session checks remain outstanding.
