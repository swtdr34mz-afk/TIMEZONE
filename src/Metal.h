/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The footswitches and the knobs, traced as solids in light (src/Metal.cpp). under: the panel's colour round them (it
 * shows in the metal). */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <functional>

namespace tz_metal {
enum { ST_BLACK, ST_CHROME, ST_PLASTIC, ST_FROST, ST_PEARL };   /* (as tz_layout's knob styles) */
/* the pedal's footswitch (88 x 106 units; the panel point under its axis 40 units from the left, 60 from the top). A second's
   work: the plugin has them as pictures (art/feet, made by tools/render/feet.cpp) */
juce::Image footswitch(bool down, int variant, juce::Colour under, float sc);
/* a knob of radius R turned by deg (clockwise; its picture: 2R+34 wide, 2R+0.31R+26 high; the axis R+14 from the left,
   R+0.31R+6 from the top); wear 0 .. 1; tint: the plastic's colour (KONFETTI, CHROM). Its shape is traced once, each angle
   then only lit again - the knob's surface turns, the lamp stays. A tenth of a second and more: not on the window's thread */
juce::Image knob(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, float deg);
/* the same if it has been made already, else an empty picture */
juce::Image knobReady(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, float deg);
/* at half the pixels (a quarter of the work), for a knob being turned; empty while its shape is not there */
juce::Image knobQuick(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, float deg);
/* whatever there is of it, at any angle (it is round: under its pointer an old angle hardly shows); empty: nothing yet */
juce::Image knobAny(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc);
/* sees to it that knobAny has one: a quick one, if there is none */
void knobSoon(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, float deg);
/* how many threads this thread's work may use (0: all) */
extern thread_local int maxThreads;
void release();
}
