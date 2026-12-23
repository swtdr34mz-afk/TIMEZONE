/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* Made by tools/art/make_layout.py from the art's own record (the JSON beside each picture in art/): do not edit by hand. Panel units (1800 x 1120). */
#pragma once

namespace tz_layout {

constexpr int ERAS = 5, KNOBS = 10;
enum { ST_BLACK, ST_CHROME, ST_PLASTIC, ST_FROST, ST_PEARL };
/* a knob: its place on the panel, its cap's centre (seen a little from the front: up by its height), the cap's radius
   and its chamfer, what it is made of */
struct KnobCap { float cx, cy, r, capx, capy, rc, e; int style; bool big; };
/* the knobs in the order DECAY, PRE-DELAY, TRAVEL, BREATHE, LOW, HIGH, MOD, MIX, MORPH, X */
static const KnobCap KNOB[ERAS][KNOBS] = {
    {
        { 215.00f, 446.00f, 56.00f, 215.00f, 436.815f, 45.200f, 3.920f, 0, false },
        { 445.00f, 446.00f, 56.00f, 445.00f, 437.129f, 45.200f, 3.920f, 0, false },
        { 215.00f, 668.00f, 56.00f, 215.00f, 659.070f, 45.200f, 3.920f, 0, false },
        { 445.00f, 668.00f, 56.00f, 445.00f, 659.273f, 45.200f, 3.920f, 0, false },
        { 1355.00f, 446.00f, 56.00f, 1355.00f, 436.700f, 45.200f, 3.920f, 0, false },
        { 1585.00f, 446.00f, 56.00f, 1585.00f, 437.159f, 45.200f, 3.920f, 0, false },
        { 1355.00f, 668.00f, 56.00f, 1355.00f, 658.715f, 45.200f, 3.920f, 0, false },
        { 1585.00f, 668.00f, 56.00f, 1585.00f, 658.793f, 45.200f, 3.920f, 0, false },
        { 900.00f, 490.00f, 100.00f, 900.00f, 476.200f, 80.400f, 7.000f, 0, true },
        { 900.00f, 728.00f, 52.00f, 900.00f, 719.600f, 42.000f, 3.640f, 0, false },
    },
    {
        { 215.00f, 446.00f, 56.00f, 215.00f, 436.762f, 47.440f, 3.920f, 1, false },
        { 445.00f, 446.00f, 56.00f, 445.00f, 437.165f, 47.440f, 3.920f, 1, false },
        { 215.00f, 668.00f, 56.00f, 215.00f, 658.776f, 47.440f, 3.920f, 1, false },
        { 445.00f, 668.00f, 56.00f, 445.00f, 658.807f, 47.440f, 3.920f, 1, false },
        { 1355.00f, 446.00f, 56.00f, 1355.00f, 437.019f, 47.440f, 3.920f, 1, false },
        { 1585.00f, 446.00f, 56.00f, 1585.00f, 437.133f, 47.440f, 3.920f, 1, false },
        { 1355.00f, 668.00f, 56.00f, 1355.00f, 659.033f, 47.440f, 3.920f, 1, false },
        { 1585.00f, 668.00f, 56.00f, 1585.00f, 658.968f, 47.440f, 3.920f, 1, false },
        { 900.00f, 490.00f, 100.00f, 900.00f, 476.200f, 84.400f, 7.000f, 1, true },
        { 900.00f, 728.00f, 52.00f, 900.00f, 719.600f, 44.080f, 3.640f, 1, false },
    },
    {
        { 215.00f, 446.00f, 56.00f, 215.00f, 437.128f, 45.200f, 3.920f, 2, false },
        { 445.00f, 446.00f, 56.00f, 445.00f, 436.833f, 45.200f, 3.920f, 2, false },
        { 215.00f, 668.00f, 56.00f, 215.00f, 658.751f, 45.200f, 3.920f, 2, false },
        { 445.00f, 668.00f, 56.00f, 445.00f, 658.749f, 45.200f, 3.920f, 2, false },
        { 1355.00f, 446.00f, 56.00f, 1355.00f, 437.038f, 45.200f, 3.920f, 2, false },
        { 1585.00f, 446.00f, 56.00f, 1585.00f, 437.261f, 45.200f, 3.920f, 2, false },
        { 1355.00f, 668.00f, 56.00f, 1355.00f, 658.802f, 45.200f, 3.920f, 2, false },
        { 1585.00f, 668.00f, 56.00f, 1585.00f, 658.829f, 45.200f, 3.920f, 2, false },
        { 900.00f, 490.00f, 100.00f, 900.00f, 476.200f, 80.400f, 7.000f, 2, true },
        { 900.00f, 728.00f, 52.00f, 900.00f, 719.600f, 42.000f, 3.640f, 2, false },
    },
    {
        { 215.00f, 446.00f, 56.00f, 215.00f, 436.787f, 45.200f, 3.920f, 3, false },
        { 445.00f, 446.00f, 56.00f, 445.00f, 437.143f, 45.200f, 3.920f, 3, false },
        { 215.00f, 668.00f, 56.00f, 215.00f, 658.732f, 45.200f, 3.920f, 3, false },
        { 445.00f, 668.00f, 56.00f, 445.00f, 659.298f, 45.200f, 3.920f, 3, false },
        { 1355.00f, 446.00f, 56.00f, 1355.00f, 436.709f, 45.200f, 3.920f, 3, false },
        { 1585.00f, 446.00f, 56.00f, 1585.00f, 436.812f, 45.200f, 3.920f, 3, false },
        { 1355.00f, 668.00f, 56.00f, 1355.00f, 659.037f, 45.200f, 3.920f, 3, false },
        { 1585.00f, 668.00f, 56.00f, 1585.00f, 659.055f, 45.200f, 3.920f, 3, false },
        { 900.00f, 490.00f, 100.00f, 900.00f, 476.200f, 80.400f, 7.000f, 3, true },
        { 900.00f, 728.00f, 52.00f, 900.00f, 719.600f, 42.000f, 3.640f, 3, false },
    },
    {
        { 215.00f, 446.00f, 56.00f, 215.00f, 437.000f, 45.200f, 3.920f, 4, false },
        { 445.00f, 446.00f, 56.00f, 445.00f, 437.283f, 45.200f, 3.920f, 4, false },
        { 215.00f, 668.00f, 56.00f, 215.00f, 658.743f, 45.200f, 3.920f, 4, false },
        { 445.00f, 668.00f, 56.00f, 445.00f, 659.222f, 45.200f, 3.920f, 4, false },
        { 1355.00f, 446.00f, 56.00f, 1355.00f, 436.927f, 45.200f, 3.920f, 4, false },
        { 1585.00f, 446.00f, 56.00f, 1585.00f, 436.993f, 45.200f, 3.920f, 4, false },
        { 1355.00f, 668.00f, 56.00f, 1355.00f, 659.135f, 45.200f, 3.920f, 4, false },
        { 1585.00f, 668.00f, 56.00f, 1585.00f, 658.827f, 45.200f, 3.920f, 4, false },
        { 900.00f, 490.00f, 100.00f, 900.00f, 476.200f, 80.400f, 7.000f, 4, true },
        { 900.00f, 728.00f, 52.00f, 900.00f, 719.600f, 42.000f, 3.640f, 4, false },
    },
};

struct Spot { float x, y, r; };
/* the LEDs: IN, OUT, then over the footswitches BYPASS, SWELL / FREEZE, DIVE; their colours in each era */
static const Spot LED[5] = { { 1590.0f, 232.0f, 7.2f }, { 1664.0f, 232.0f, 7.2f }, { 360.0f, 885.0f, 7.2f }, { 900.0f, 885.0f, 7.2f }, { 1440.0f, 885.0f, 7.2f } };
static const float LED_COL[ERAS][5][3] = {
    { { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f } },
    { { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 1.000f, 0.200f, 0.600f }, { 1.000f, 0.200f, 0.600f }, { 1.000f, 0.200f, 0.600f } },
    { { 1.000f, 0.500f, 0.700f }, { 1.000f, 0.500f, 0.700f }, { 0.400f, 1.000f, 0.700f }, { 0.400f, 1.000f, 0.700f }, { 0.400f, 1.000f, 0.700f } },
    { { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f } },
    { { 1.000f, 0.700f, 0.900f }, { 1.000f, 0.700f, 0.900f }, { 0.750f, 0.800f, 1.000f }, { 0.750f, 0.800f, 1.000f }, { 0.750f, 0.800f, 1.000f } },
};
static const Spot BUTTON[3] = { { 1300.0f, 232.0f, 21.0f }, { 1390.0f, 232.0f, 21.0f }, { 1480.0f, 232.0f, 21.0f } };   /* PREV, NEXT, SAVE */
static const Spot FOOT[3] = { { 360.0f, 972.0f, 27.0f }, { 900.0f, 972.0f, 27.0f }, { 1440.0f, 972.0f, 27.0f } };      /* BYPASS, SWELL / FREEZE, DIVE */
static const Spot STUDIO = { 1534.0f, 1048.0f, 17.0f };
static const Spot ERA_SWITCH = { 985.0f, 160.0f, 36.0f };
/* the ERA switch's positions (its dots), KLAR .. STERNSTAUB */
static const Spot ERA_DOT[ERAS] = { { 925.0f, 160.0f, 3.0f }, { 942.6f, 117.6f, 3.0f }, { 985.0f, 100.0f, 3.0f }, { 1027.4f, 117.6f, 3.0f }, { 1045.0f, 160.0f, 3.0f } };
struct Box { float x, y, w, h; };
static const Box DISPLAY = { 1250.0f, 62.0f, 450.0f, 106.0f };
static const float DISPLAY_COL[ERAS][3] = { { 0.200f, 0.880f, 1.000f }, { 0.250f, 0.950f, 0.900f }, { 0.000f, 0.000f, 0.000f }, { 0.620f, 0.800f, 1.000f }, { 0.880f, 0.820f, 1.000f } };
/* the sections' names (a click zooms) */
static const Box TAB_SPACE = { 284.3f, 301.0f, 91.4f, 28.0f };
static const Box TAB_MORPH = { 832.8f, 292.0f, 134.4f, 28.0f };
static const Box TAB_TONE = { 1433.2f, 301.0f, 73.7f, 28.0f };

} // namespace tz_layout
