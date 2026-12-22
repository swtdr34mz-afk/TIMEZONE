# TIMEZONE - where it stands

- Engine check (22.12.2026, branch `engine-check`): eight engine faults found by measuring and fixed, see CHANGES.md "Unreleased".
  The new tests are in tests/demo.c ("a hit, then silence: the tail always comes"); the 1.2 engine fails all six of them.
- The PR has the labels `hold` and `test` (Windows build to listen to). When it sounds right: add `mac` (full build),
  take `hold` off - automerge and the release follow.
- Every era remembers its own X (TzProcessor::chooseEra, eraX, saved in the state); presets and automation set ERA and X directly.
