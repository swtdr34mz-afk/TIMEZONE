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
        { 215.00f, 425.00f, 50.00f, 215.00f, 415.815f, 40.400f, 3.500f, 0, false },
        { 445.00f, 425.00f, 50.00f, 445.00f, 416.129f, 40.400f, 3.500f, 0, false },
        { 215.00f, 640.00f, 50.00f, 215.00f, 631.070f, 40.400f, 3.500f, 0, false },
        { 445.00f, 640.00f, 50.00f, 445.00f, 631.273f, 40.400f, 3.500f, 0, false },
        { 1355.00f, 425.00f, 50.00f, 1355.00f, 415.700f, 40.400f, 3.500f, 0, false },
        { 1585.00f, 425.00f, 50.00f, 1585.00f, 416.159f, 40.400f, 3.500f, 0, false },
        { 1355.00f, 640.00f, 50.00f, 1355.00f, 630.715f, 40.400f, 3.500f, 0, false },
        { 1585.00f, 640.00f, 50.00f, 1585.00f, 630.793f, 40.400f, 3.500f, 0, false },
        { 900.00f, 478.00f, 112.00f, 900.00f, 464.200f, 90.000f, 7.840f, 0, true },
        { 900.00f, 712.00f, 42.00f, 900.00f, 703.600f, 34.000f, 2.940f, 0, false },
    },
    {
        { 215.00f, 425.00f, 50.00f, 215.00f, 415.762f, 42.400f, 3.500f, 1, false },
        { 445.00f, 425.00f, 50.00f, 445.00f, 416.165f, 42.400f, 3.500f, 1, false },
        { 215.00f, 640.00f, 50.00f, 215.00f, 630.776f, 42.400f, 3.500f, 1, false },
        { 445.00f, 640.00f, 50.00f, 445.00f, 630.807f, 42.400f, 3.500f, 1, false },
        { 1355.00f, 425.00f, 50.00f, 1355.00f, 416.019f, 42.400f, 3.500f, 1, false },
        { 1585.00f, 425.00f, 50.00f, 1585.00f, 416.133f, 42.400f, 3.500f, 1, false },
        { 1355.00f, 640.00f, 50.00f, 1355.00f, 631.033f, 42.400f, 3.500f, 1, false },
        { 1585.00f, 640.00f, 50.00f, 1585.00f, 630.968f, 42.400f, 3.500f, 1, false },
        { 900.00f, 478.00f, 112.00f, 900.00f, 464.200f, 94.480f, 7.840f, 1, true },
        { 900.00f, 712.00f, 42.00f, 900.00f, 703.600f, 35.680f, 2.940f, 1, false },
    },
    {
        { 215.00f, 425.00f, 50.00f, 215.00f, 416.128f, 40.400f, 3.500f, 2, false },
        { 445.00f, 425.00f, 50.00f, 445.00f, 415.833f, 40.400f, 3.500f, 2, false },
        { 215.00f, 640.00f, 50.00f, 215.00f, 630.751f, 40.400f, 3.500f, 2, false },
        { 445.00f, 640.00f, 50.00f, 445.00f, 630.749f, 40.400f, 3.500f, 2, false },
        { 1355.00f, 425.00f, 50.00f, 1355.00f, 416.038f, 40.400f, 3.500f, 2, false },
        { 1585.00f, 425.00f, 50.00f, 1585.00f, 416.261f, 40.400f, 3.500f, 2, false },
        { 1355.00f, 640.00f, 50.00f, 1355.00f, 630.802f, 40.400f, 3.500f, 2, false },
        { 1585.00f, 640.00f, 50.00f, 1585.00f, 630.829f, 40.400f, 3.500f, 2, false },
        { 900.00f, 478.00f, 112.00f, 900.00f, 464.200f, 90.000f, 7.840f, 2, true },
        { 900.00f, 712.00f, 42.00f, 900.00f, 703.600f, 34.000f, 2.940f, 2, false },
    },
    {
        { 215.00f, 425.00f, 50.00f, 215.00f, 415.787f, 40.400f, 3.500f, 3, false },
        { 445.00f, 425.00f, 50.00f, 445.00f, 416.143f, 40.400f, 3.500f, 3, false },
        { 215.00f, 640.00f, 50.00f, 215.00f, 630.732f, 40.400f, 3.500f, 3, false },
        { 445.00f, 640.00f, 50.00f, 445.00f, 631.298f, 40.400f, 3.500f, 3, false },
        { 1355.00f, 425.00f, 50.00f, 1355.00f, 415.709f, 40.400f, 3.500f, 3, false },
        { 1585.00f, 425.00f, 50.00f, 1585.00f, 415.812f, 40.400f, 3.500f, 3, false },
        { 1355.00f, 640.00f, 50.00f, 1355.00f, 631.037f, 40.400f, 3.500f, 3, false },
        { 1585.00f, 640.00f, 50.00f, 1585.00f, 631.055f, 40.400f, 3.500f, 3, false },
        { 900.00f, 478.00f, 112.00f, 900.00f, 464.200f, 90.000f, 7.840f, 3, true },
        { 900.00f, 712.00f, 42.00f, 900.00f, 703.600f, 34.000f, 2.940f, 3, false },
    },
    {
        { 215.00f, 425.00f, 50.00f, 215.00f, 416.000f, 40.400f, 3.500f, 4, false },
        { 445.00f, 425.00f, 50.00f, 445.00f, 416.283f, 40.400f, 3.500f, 4, false },
        { 215.00f, 640.00f, 50.00f, 215.00f, 630.743f, 40.400f, 3.500f, 4, false },
        { 445.00f, 640.00f, 50.00f, 445.00f, 631.222f, 40.400f, 3.500f, 4, false },
        { 1355.00f, 425.00f, 50.00f, 1355.00f, 415.927f, 40.400f, 3.500f, 4, false },
        { 1585.00f, 425.00f, 50.00f, 1585.00f, 415.993f, 40.400f, 3.500f, 4, false },
        { 1355.00f, 640.00f, 50.00f, 1355.00f, 631.135f, 40.400f, 3.500f, 4, false },
        { 1585.00f, 640.00f, 50.00f, 1585.00f, 630.827f, 40.400f, 3.500f, 4, false },
        { 900.00f, 478.00f, 112.00f, 900.00f, 464.200f, 90.000f, 7.840f, 4, true },
        { 900.00f, 712.00f, 42.00f, 900.00f, 703.600f, 34.000f, 2.940f, 4, false },
    },
};

struct Spot { float x, y, r; };
/* the LEDs: IN, OUT, then over the footswitches BYPASS, SWELL / FREEZE, DIVE; their colours in each era */
static const Spot LED[5] = { { 1590.0f, 228.0f, 7.2f }, { 1660.0f, 228.0f, 7.2f }, { 360.0f, 885.0f, 7.2f }, { 900.0f, 885.0f, 7.2f }, { 1440.0f, 885.0f, 7.2f } };
static const float LED_COL[ERAS][5][3] = {
    { { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f } },
    { { 0.200f, 0.900f, 1.000f }, { 0.200f, 0.900f, 1.000f }, { 1.000f, 0.200f, 0.600f }, { 1.000f, 0.200f, 0.600f }, { 1.000f, 0.200f, 0.600f } },
    { { 1.000f, 0.500f, 0.700f }, { 1.000f, 0.500f, 0.700f }, { 0.400f, 1.000f, 0.700f }, { 0.400f, 1.000f, 0.700f }, { 0.400f, 1.000f, 0.700f } },
    { { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f }, { 0.350f, 0.550f, 1.000f } },
    { { 1.000f, 0.700f, 0.900f }, { 1.000f, 0.700f, 0.900f }, { 0.750f, 0.800f, 1.000f }, { 0.750f, 0.800f, 1.000f }, { 0.750f, 0.800f, 1.000f } },
};
static const Spot BUTTON[3] = { { 1300.0f, 228.0f, 15.0f }, { 1380.0f, 228.0f, 15.0f }, { 1460.0f, 228.0f, 15.0f } };   /* PREV, NEXT, SAVE */
static const Spot FOOT[3] = { { 360.0f, 972.0f, 27.0f }, { 900.0f, 972.0f, 27.0f }, { 1440.0f, 972.0f, 27.0f } };      /* BYPASS, SWELL / FREEZE, DIVE */
static const Spot STUDIO = { 1578.0f, 1057.0f, 10.0f };
static const Spot ERA_SWITCH = { 1010.0f, 150.0f, 30.0f };
/* the ERA switch's positions (its dots), KLAR .. STERNSTAUB */
static const Spot ERA_DOT[ERAS] = { { 958.0f, 150.0f, 3.0f }, { 973.2f, 113.2f, 3.0f }, { 1010.0f, 98.0f, 3.0f }, { 1046.8f, 113.2f, 3.0f }, { 1062.0f, 150.0f, 3.0f } };
struct Box { float x, y, w, h; };
static const Box DISPLAY = { 1250.0f, 72.0f, 450.0f, 106.0f };
static const float DISPLAY_COL[ERAS][3] = { { 0.200f, 0.880f, 1.000f }, { 0.250f, 0.950f, 0.900f }, { 0.000f, 0.000f, 0.000f }, { 0.620f, 0.800f, 1.000f }, { 0.880f, 0.820f, 1.000f } };
/* the sections' names (a click zooms) */
static const Box TAB_SPACE = { 294.6f, 299.0f, 70.8f, 26.0f };
static const Box TAB_MORPH = { 843.1f, 279.0f, 113.7f, 26.0f };
static const Box TAB_TONE = { 1441.6f, 299.0f, 56.8f, 26.0f };

} // namespace tz_layout
