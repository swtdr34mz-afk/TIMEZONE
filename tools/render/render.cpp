/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The panel as a picture (for the README, the website and checking the look without a DAW):
 *   tz_render out.png [era 0..4 | studio] [preset number] [scale] [zoom section -1..2]                               */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    juce::String eraArg = argc > 2 ? argv[2] : "1";
    int preset = argc > 3 ? juce::String(argv[3]).getIntValue() : -1;
    float scale = argc > 4 ? juce::String(argv[4]).getFloatValue() : 1.0f;
    int zoom = argc > 5 ? juce::String(argv[5]).getIntValue() : -1;
    {
        TzProcessor proc;
        if (preset >= 0) proc.setCurrentProgram(preset);
        bool studio = eraArg == "studio";
        int era = studio ? 0 : eraArg.getIntValue();
        proc.setValue(P_ERA, (float)era);
        /* (a shot as it is played: the levels in, the pedal on, SWELL on) */
        proc.inLevel.store(0.3f);
        proc.outLevel.store(0.5f);
        proc.setValue(P_SWELL, 1.0f);
        proc.studio.store(studio);
        tz_ui::Panel::clock = [] { return (juce::uint32)100000; };
        TzEditor ed(proc);
        ed.setSize((int)std::lround(tz_ui::Panel::W * scale), (int)std::lround(tz_ui::Panel::H * scale));
        auto &panel = ed.getPanel();
        panel.setEraNow(era);
        for (int i = 0; i < 40; i++) panel.refresh();
        juce::Image img;
        if (studio) img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.0f);
        else if (zoom >= 0) {
            /* a section zoomed: the editor as it shows it */
            ed.setStudio(false);
            panel.setTransform({});
            auto s = panel.zoomSections()[(size_t)zoom];
            img = panel.createComponentSnapshot(s.area.getUnion(s.tab).expanded(14.0f).getSmallestIntegerContainer(), true, scale * 3.0f);
        } else {
            panel.setTransform({});
            img = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        }
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
