# RUMBLE source, build and release workflow

## Repository

Use one source checkout. Do not initialize Git in a build, release extraction or work copy.

- `main`: reviewed 1.3.0 baseline, commit `c6a3fc2`.
- Work branch: `maintenance/install-version-git`.
- A release does not imply an Ableton audition. Release manifests explicitly record `native-validated` versus `ableton-tested`. Never label a compile-only build as a validated release.
- No GitHub remote was configured at initial setup. In GitHub Desktop select this repository → **Publish repository**, keep **Keep this code private** checked, then publish. This is the remaining user step; no public repository is created automatically. Once a private remote exists, normal `git push -u origin <branch>` and `git push origin <tag>` are appropriate. Never force-push or rewrite existing tags.

Generated SDK wrappers, Xcode projects, binaries, machine logs, scan inventories, artwork reference files and signing secrets are excluded. The external JUCE SDK is not committed. Small parameter-only legacy preset fixtures are deliberately tracked for migration tests.

## One version definition

Edit only `VERSION` (three-part major.minor.patch). `tools/prepare_build.py` derives the local JUCE project and native test header. CMake reads VERSION directly. The processor/GUI use JUCE's generated name/version macros. The installer and release packager read VERSION too.

The visible product is `RUMBLE v<version>`. Installed filenames stay `RUMBLE.component` and `RUMBLE.vst3`; project/executable names remain RUMBLE. Bundle ID `com.nolimitplugins.rumble`, AU type/subtype/manufacturer `aufx/RmB1/NOLI`, and VST3 audio CID `ABCDEF019182FAEB4E4F4C49526D4231` stay stable. AU/VST3 name changes may remain cached in an open host; quit/restart and rescan. Do not delete caches indiscriminately.

## Every update

1. Inspect `git status` and remotes. Preserve other work. Create a dedicated branch from the appropriate current branch. Increment VERSION for a delivered code update.
2. Make and review source changes, then commit them before building.
3. `bash build-mac.sh` generates configuration, builds Release AU/VST3/standalone and runs core audio regressions. `python3 tools/validate_native.py` runs cleanup tests, real processor/state/GUI tests and native AU bundle rendering. These results alone are not an Ableton audition.
4. Save and quit Ableton and other plugin hosts. `python3 uninstall_rumble.py --inspect` shows exact identities/paths. `Install.command` stages/verifies the new products, runs the same confirmed cleanup process, then installs the two stable filenames. It displays targets and requires typing REMOVE. No approval flag bypasses the confirmation.
5. `python3 tools/validate_native.py --installed` additionally checks installed version/name, native registered-AU audio, official auval and duplicate absence. Confirm the GUI's prominent name/version, then restart/rescan Live. Record actual host audition/session results separately.
6. Add the release validation manifest and notes to Git, commit the completed native-validated or Ableton-tested result, and create an annotated version tag whose message states the validation tier. Do not move an existing tag.
7. `python3 tools/package_release.py` requires a clean checkout and a matching passing release manifest. It packages committed sources, clean binary contents, VERSION, and both Install/Uninstall launchers. Release package filenames contain the version; installed bundles do not accumulate version suffixes.
8. If a configured private GitHub remote and working authentication exist, push the working branch and completed tags normally. Otherwise leave local commits/tags intact and use Desktop's private Publish repository step.

## Uninstall and privilege boundary

Double-click `Uninstall RUMBLE.command` or run `python3 uninstall_rumble.py`. It scans the user/system AU and VST3 roots and verifies bundle ID plus AU codes or VST3 class CID, irrespective of current or older version-suffixed filenames. It refuses symlinks/outside-root paths, rechecks fingerprints and running hosts, displays exact targets and requires REMOVE.

Missing files are harmless. Unidentified similarly named products are left alone and reported. Each confirmed bundle is removed individually, never its parent plugin directory. A recovery ZIP and audit report are saved under ignored `reports/`, outside all plugin scan folders. Git history, sources, presets, projects and host caches are not cleanup targets.

Only a verified system-folder bundle that is not writable requests sudo, and its worker rechecks identity, allowed system root and fingerprint. Permission failures are reported with exact paths. No attempt is made to bypass OS permission restrictions. This privileged branch has fixture boundary tests; no actual system RUMBLE copy was present to exercise an administrator prompt on this Mac.
