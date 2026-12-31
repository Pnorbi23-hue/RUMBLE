# RUMBLE v1.5.1 - code review fixes

Parameter IDs, state format and AU/VST3 identifiers are unchanged. The steady-state
sound is unchanged too: old and new DSP differ by -110 dB or less in null tests.

## Audio
- **Click when Body/Drive reached 0:** the stage stopped at once and cut off its filter
  memory. It now rings out first. Broadband click: -76 dB -> -134 dB.
- **Decay jumps:** smoothed on a logarithmic scale (-77 dB -> about -102 dB).
- **Host reset** was ignored, so an old reverb tail could reappear. It is now cleared.
- **Tempo dropout:** curve and display keep the same last known tempo. Tempo is also used
  when the host sends no song position.
- **NaN/infinite parameter values** from a damaged preset can no longer poison the filters.

## CPU (DSP core, 48 kHz stereo, share of one core, same Mac)
| Case | 1.5.0 | 1.5.1 |
| --- | --- | --- |
| Body and Drive at 0 | 0.85 % | 0.29 % |
| Default | 1.75 % | 1.09 % |
| Body and Drive at 100 % | 1.79 % | 1.11 % |

Coefficients are recomputed only while a control moves; FIR buffers are contiguous; the
idle Character stage is skipped; parameters are read through cached pointers. The scope
and curve editor repaint only when something changed.

## Interface
- Meters showed only the latest audio block and missed peaks. They now collect all of them.
- "Transport stopped" status was never shown after a stop.
- A small move during a double-click could drag the wrong curve point.
- Curve edits now mark the preset (`*`) and tell the host that the session changed.
- Clipped labels fixed (LOW CUT hint, last ms label, High Cut value box).

## Build
- Minimum macOS is now 12.0: Xcode 27.2 no longer accepts 11.0.
- `CMakeLists.txt` listed a deleted test and lacked the GUI images; corrected, but not run
  (CMake is not installed on the development Mac).
- `tools/package_release.py` required a check that no longer exists.

## Reviewed, no change needed
Delay-line indexing (ASan/UBSan clean), lock-free queue and curve exchange, no allocations
in the DSP, block-size independence, mono/stereo layouts, Size crossfade, filter cutoff smoothing.

## Not tested
Listening, Ableton Live, VST3 loading in a host. This build has not been installed, so
auval and the installed-plugin test were not repeated for 1.5.1.
