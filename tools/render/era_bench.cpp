/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* How long the ERA switch takes and how long it holds the window's thread (reported: "it needs 3 seconds, all hangs"):
 *   tz_era_bench [density] [seconds the window is open before] [knobs turned before: 1]
 * Ten clicks, one era on each time. Fails when a single step (a timer tick and the picture painted) takes over 150 ms more
 * than one at rest. */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto ms = [] { return juce::Time::getMillisecondCounterHiRes(); };
    const float density = argc > 1 ? juce::String(argv[1]).getFloatValue() : 1.0f;
    const double before = argc > 2 ? juce::String(argv[2]).getDoubleValue() * 1000.0 : 0.0;
    const bool turn = argc > 3 && argv[3][0] == '1';
    TzProcessor proc;
    proc.setCurrentProgram(0);
    TzEditor ed(proc);
    ed.setSize((int)std::lround(tz_ui::Panel::W * 0.8f), (int)std::lround(tz_ui::Panel::H * 0.8f));
    auto &panel = ed.getPanel();
    auto frame = [&] {
        const double a = ms();
        panel.refresh();
        ed.createComponentSnapshot(ed.getLocalBounds(), true, density);
        return ms() - a;
    };
    double top = 0.0;
    for (double t = ms(); ms() - t < before;) { top = juce::jmax(top, frame()); juce::Thread::sleep(20); }
    if (before > 0) std::cout << "open for " << before / 1000 << " s: longest standstill " << juce::roundToInt(top) << " ms\n";
    double worst = 0.0, rest = 0.0;
    for (int k = 1; k <= 10; k++) {
        if (turn) {   /* (every knob somewhere else, a short rest) */
            for (int p : { P_DECAY, P_PREDELAY, P_TRAVEL, P_BREATHE, P_LOW, P_HIGH, P_MOD, P_MIX, P_MORPH })
                proc.setValue(p, tz_param_max(p) * (0.1f + 0.08f * (float)((k * 7 + p * 3) % 10)));
            for (double w = ms(); ms() - w < 1500;) { frame(); juce::Thread::sleep(20); }
        }
        const int to = ((int)std::lround(proc.value(P_ERA)) + 1) % 5;
        proc.chooseEra(to);
        double longest = 0.0;
        const double s = ms();
        while (ms() - s < 30000.0) {
            longest = juce::jmax(longest, frame());
            if (panel.era == to && panel.fade >= 1.0f) break;
            juce::Thread::sleep(8);
        }
        const double there = ms() - s;
        frame();
        rest = frame();
        worst = juce::jmax(worst, longest - rest);
        std::cout << "click " << k << ", era " << to << ": there after " << juce::roundToInt(there) << " ms, longest standstill " << juce::roundToInt(longest) << " ms (at rest " << juce::roundToInt(rest) << ")\n" << std::flush;
        for (double w = ms(); ms() - w < 300;) { frame(); juce::Thread::sleep(20); }
    }
    std::cout << (worst < 150.0 ? "ok\n" : "FAILED\n");
    return worst < 150.0 ? 0 : 1;
}
