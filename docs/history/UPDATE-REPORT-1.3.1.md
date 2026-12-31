# Installation, version identity and Git maintenance update

Current version: read VERSION. Authoritative release validation and source/binary hashes are in releases/; exact machine cleanup/install results are in reports/.

- Added reusable double-click Uninstall RUMBLE.command and shared identity/fingerprint-checked cleanup used by installation. Current and older suffixed filenames are supported. Exact targets must be confirmed before removal. No broad folder deletion/cache purge; outside-root, wrong-ID, symlink and changed targets are refused.
- One VERSION definition now generates plugin display name, build metadata and native test expectations. GUI and host advertise RUMBLE v<version>; stable bundle filenames and plugin IDs remain unchanged.
- Saved the original source baseline before implementation, then used a dedicated maintenance branch in the actual SSD repository registered in GitHub Desktop. Generated builds, local reports and secrets are ignored.
- Added repeatable native validation and a clean-commit release packager that always includes the uninstaller and checks validated source/binary hashes. Release records distinguish native validation from Ableton testing.

The DSP and parameter behavior are unchanged from the audio release. Historical reports are preserved under docs/history. See WORKFLOW.md for private GitHub publishing and future updates.

## Completed on 2026-10-20

Installed RUMBLE v1.3.1 in the user Components and VST3 directories using stable RUMBLE bundle filenames. Both verified v1.3.0 bundles were archived outside host scan folders before removal; two removed, zero failures, no unidentified candidates. Sources, presets, sessions and host caches were preserved.

Release arm64 AU, VST3 and standalone built successfully. All 11 recorded native checks passed, including cleanup fixtures, DSP regressions, processor/GUI, native AU, version metadata, installed identity/no duplicates, Apple auval and installed audio. Registered AU name: NoLimit Plugins: RUMBLE v1.3.1. Installed wet-only test at Drive 100% measured 105.18 dB attenuation of 30-Hz Side, 0.005 dB change at 3 kHz, and passed Full Mono and dry transparency.

Ableton audition, existing Live session reopening and its cached browser name still require local host testing. Restart Live and rescan Plug-Ins if needed; no caches were cleared. Intel builds, notarization and the privileged system-install removal path were not validated on this Apple Silicon machine.

Git branch: maintenance/install-version-git. Baseline: c6a3fc2. GitHub Desktop manages this same SSD checkout. No GitHub remote exists and nothing was pushed. In Desktop choose Publish repository and retain Keep this code private. Final package RELEASE-COMMIT.txt identifies its exact commit; v1.3.1 marks native validation, not an Ableton-tested release.
