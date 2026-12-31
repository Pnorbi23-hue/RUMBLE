# RUMBLE 1.4 native GUI and timing display

The reference video informed compact control grouping and immediate signal feedback. This is an original charcoal/slate/light-blue vector interface. No Sub/Body/Dirt audio layers were added.

## Signal meaning

- Kick: original L/R input before Dry Gain, delayed by the existing 16-sample algorithmic latency. It remains visible at Dry MUTE.
- Rumble: wet L/R after Drive, Tone, Filter, ducking, final Side high-pass, Rumble Gain and bypass fade, before summation. Wet MUTE is exactly silent after smoothing settles.
- Duck: the actual latency-aligned low-band gain (0–1), shown as a dashed off-white control curve on the right axis. It is not a third audio waveform. Below Duck Freq is a first-order complementary low-pass band, with a smooth full-band transition at 19–20 kHz.
- L/R are overlaid for both audio signals, using the same fixed signed ±1 scale. Out-of-range peaks are visually clipped to the plot; input/output clipping is separately latched in the footer. Neither audio trace is normalized.
- Wide views draw per-pixel signed min/max extrema; close zoom draws raw signed samples. This is a timing/overlap aid, not phase correction or proof of phase alignment.

Kick view uses the existing DSP trigger delayed by the same 16 samples, with up to 5 ms of pretrigger. It has a 500 ms base window, holds the most recent complete kick trace, and falls back to rolling history when triggers cease. Host view uses valid 20–400 BPM, PPQ, time signature and reported bar origin, compensating the same algorithmic latency. Intentional reverb delays are never removed. Host seeks, tempo changes, sample-rate changes and dropped capture frames invalidate old contiguous history. Host stop holds the display and is explicitly labelled; missing host information falls back to trigger view. Freeze affects display capture only, and the GUI keeps draining the FIFO. Zoom is 1–128× around the kick/beat/bar origin.

## Threading and bounds

The processor owns a fixed 65,536-frame single-producer/single-consumer queue, allocated at construction. Release/acquire atomics transfer slot ownership; the producer never overwrites unread frames. Full queues drop visualization data without waiting. The audio callback makes no GUI calls and allocates no display memory. Capture and DSP continue with the editor closed. The GUI owns a fixed 1,048,576-frame raw history (72 MiB with current frame layout), caps drain work per tick, and repaints only the scope/meters at 30 Hz. At 192 kHz the history holds about 5.46 s; longer requested bars are explicitly marked HISTORY LIMIT. The callback's cost does not grow with view length or zoom.

Native vectors scale with editor size (1020×612 through 1800×1080 at a fixed aspect ratio). All 11 audible continuous controls, Full Mono and Bypass remain on screen. Existing parameter IDs/indexes, AU identifiers, VST3 class IDs and the inactive legacy mix migration remain unchanged. Preset parameter references survive state serialization; a changed preset is marked with an asterisk. Numeric entry, default reset, and tooltips use the actual parameter conversions.

## Separately justified Size fix

The previous engine smoothly moved delay read positions over 200 ms, which still frequency-modulated a ringing feedback network. Size now crossfades between stationary delay taps with a cubic smoothstep over 100 ms. Incoming automation during a transition is coalesced to the latest next destination, bounding work and avoiding tap jumps. Other parameter ramps are retained. At stationary Size, output is bit-identical to 1.3.1. On the measured 220 Hz transition signal, >500 Hz filtered transition energy falls approximately 2.1 dB and no abrupt jump or digital clipping occurs. This is not a claim that changing a reverb's dimensions is inaudible. Rapid 127-sample Size updates at maximum Drive/Decay remain finite and bounded at 44.1/48/96/192 kHz.

## Validation interpretation

Tests include concurrent FIFO integrity/overflow, actual engine taps at four rates, fixed-size equivalence and Size sweeps, parameter attachment directions, legacy state, mono/stereo blocks, host transport metadata, freeze, editor lifetime audio equivalence, and vector layout bounds. Native runtime screenshots use the actual editor with a synthetic kick passed through the production processor; they are not design mockups and do not imply an Ableton audition. Native AU validation and installed checks are recorded separately in the release manifest. Target-host listening, saved Ableton project reopening, and host automation gestures remain human-host verification steps.
