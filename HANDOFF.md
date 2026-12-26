# TIMEZONE - where it stands

- ERA switch (27.12.2026, branch `fix/era-switch-smooth`, reported twice): nothing slow on the window's thread. `Art` makes
  everything on its own (`Panel::needs` asks: the shown era now, the others when nobody waits); a paint only takes what is
  there. The knobs share nine traced shapes (src/Metal.cpp). The footswitches are pictures (art/feet): after a change to
  traceFootswitch or UNDER run tools/render/feet.cpp (tz_feet art/feet). Measure with tools/render/era_bench.cpp.
- Readability round (23.12.2026, branch `readable`, bug report "GUI is too unergonomic", 1920 x 1200 screen): lettering a third
  larger, small controls bigger, MORPH smaller, the preset menu at full size in any window, STUDIO view larger, first window at
  most 70 % of the screen width. Approved 23.12.2026 (PR #32).
- 1.4 is out. Follow-up of the same report (24.12.2026, branch `studio-lettering`): larger names in the STUDIO view's buttons; a long name gets a wider button (Choice::row).
- The art: tools/art/tz_art.py (about 3 min per era at 2.5 x), then make_layout.py. Places that depend on the art by hand:
  EraSwitch::at (widths of the names), zoomSections, the Ko-fi button.
- Every era remembers its own X (TzProcessor::chooseEra, eraX, saved in the state); presets and automation set ERA and X directly.
- Tests: tests/demo.c (engine), tools/render/ui_test.cpp (window; needs a screen of at least 1920 x 1200 under xvfb).
