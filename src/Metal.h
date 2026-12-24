/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The footswitches and the knobs, traced as solids in light (src/Metal.cpp). under: the panel's colour round them (it
 * shows in the metal). onlyIfReady: no tracing now - an empty picture if it has not been made yet. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <functional>

namespace tz_metal {
enum { ST_BLACK, ST_CHROME, ST_PLASTIC, ST_FROST, ST_PEARL };   /* (as tz_layout's knob styles) */
/* the pedal's footswitch (88 x 106 units; the panel point under its axis 40 units from the left, 60 from the top) */
juce::Image footswitch(bool down, int variant, juce::Colour under, float sc, bool onlyIfReady = false);
/* a knob of radius R turned by deg (clockwise; its picture: 2R+34 wide, 2R+0.31R+26 high; the axis R+14 from the left,
   R+0.31R+6 from the top); wear 0 .. 1; tint: the plastic's colour (KONFETTI, CHROM). Its shape is traced once
   (prepareKnob), each angle then only lit again - the knob's surface turns, the lamp stays */
bool prepareKnob(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc);
juce::Image knob(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, float deg, bool onlyIfReady = false, bool moving = false);
/* moving: at half the pixels (a quarter of the work), for a knob that is being turned; at rest the full picture */
/* how many threads this thread's tracing may use (0: all): the eras nobody looks at yet are traced on one */
extern thread_local int maxThreads;
void release();
}
