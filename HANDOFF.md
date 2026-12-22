# TIMEZONE - where it stands

- Engine check (22.12.2026): eight engine faults found by measuring and fixed, see CHANGES.md "Unreleased".
  The new tests are in tests/demo.c ("a hit, then silence: the tail always comes"); the 1.2 engine fails all six of them.
- Released with the version after 1.2 (PR #31). A version to listen to: labels `hold` + `test` (Windows only); then take both off, add `mac`.
- Every era remembers its own X (TzProcessor::chooseEra, eraX, saved in the state); presets and automation set ERA and X directly.
