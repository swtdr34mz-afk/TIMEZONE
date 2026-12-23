# TIMEZONE - where it stands

- Readability round (23.12.2026, branch `readable`, bug report "GUI is too unergonomic", 1920 x 1200 screen): lettering a third
  larger, small controls bigger, MORPH smaller, the preset menu at full size in any window, STUDIO view larger, first window at
  most 70 % of the screen width. PR has `test` + `hold` until it is approved; then take both off, add `mac`.
- With that release: new pictures on the homepage (card, manual, thumbnail), then set the Discord bug thread to fixed.
- The art: tools/art/tz_art.py (about 3 min per era at 2.5 x), then make_layout.py. Places that depend on the art by hand:
  EraSwitch::at (widths of the names), zoomSections, the Ko-fi button.
- Every era remembers its own X (TzProcessor::chooseEra, eraX, saved in the state); presets and automation set ERA and X directly.
- Tests: tests/demo.c (engine), tools/render/ui_test.cpp (window; needs a screen of at least 1920 x 1200 under xvfb).
