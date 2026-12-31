# Validation status

The current code version is defined in `VERSION`. Per-release tracked evidence is under `releases/`; current machine logs are under ignored `reports/`.

A successful build alone is not a validated release. Native validation covers the DSP, processor state/GUI, AU bundle rendering, cleanup fixtures, installed identity/name, official auval and installed audio. Ableton audition and real Live session reopening are explicitly separate; see UPDATE-REPORT.md for the current status.

Before release, run `tools/validate_native.py --installed` and record its passing manifest. Packaging refuses missing checks, changed source inputs or changed binary hashes. See WORKFLOW.md for the complete commit/build/confirmed cleanup/install/validation/tag sequence.

Historical validation remains in docs/history.
