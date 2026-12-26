/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The footswitches' pictures for the plugin (art/feet): traced here once instead of in every window (a second each, thirty
 * of them).  tz_feet DIR  - after a change to traceFootswitch (src/Metal.cpp) or the panel's colours (UNDER). */
#include "../../src/Metal.h"
#include <iostream>

int main(int argc, char **argv)
{
    static const juce::uint32 UNDER[5] = { 0xff2e2e2d, 0xff2d2a2c, 0xff302e30, 0xffbcc4c6, 0xff5a3a62 };   /* (as src/PluginEditor.cpp's) */
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "feet");
    dir.createDirectory();
    for (int e = 0; e < 5; e++)
        for (int i = 0; i < 3; i++)
            for (int d = 0; d < 2; d++) {
                auto img = tz_metal::footswitch(d == 1, 1 + i * 2, juce::Colour(UNDER[e]), 5.0f);
                auto f = dir.getChildFile("foot_" + juce::String(e) + juce::String(i) + juce::String(d) + ".png");
                f.deleteFile();
                juce::FileOutputStream os(f);
                if (!juce::PNGImageFormat().writeImageToStream(img, os)) return 1;
            }
    std::cout << "30 pictures\n";
    return 0;
}
