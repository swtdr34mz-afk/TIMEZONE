/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* the traced parts on their own, each era's knob and the footswitch up and down, onto a sheet:  tz_metal_test out.png */
#include "../../src/Metal.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const float sc = argc > 2 ? juce::String(argv[2]).getFloatValue() : 2.5f;
    const juce::Colour under[5] = { juce::Colour(0xff2a2a2b), juce::Colour(0xff2b2a2c), juce::Colour(0xff2c2b2b), juce::Colour(0xffe4e7ea), juce::Colour(0xff4a3050) };
    const juce::Colour tint[5] = { juce::Colours::black, juce::Colours::white, juce::Colour::fromFloatRGBA(0.40f, 0.80f, 0.70f, 1), juce::Colour::fromFloatRGBA(0.58f, 0.76f, 0.92f, 1), juce::Colours::white };
    juce::Image sheet(juce::Image::ARGB, (int)(5 * 200 * sc), (int)(2 * 190 * sc), true);
    juce::Graphics g(sheet);
    for (int e = 0; e < 5; e++) {
        g.setColour(under[e]);
        g.fillRect((float)e * 200 * sc, 0.0f, 200 * sc, 380 * sc);
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto k = tz_metal::knob(50, e * 3 + 1, 0.4f, e, tint[e], under[e], sc, 0.0f);
        auto t1 = juce::Time::getMillisecondCounterHiRes();
        auto f = tz_metal::footswitch(e == 4, 1, under[e], sc * 2.0f);
        auto t2 = juce::Time::getMillisecondCounterHiRes();
        std::fprintf(stderr, "era %d: knob %.0f ms, footswitch %.0f ms\n", e, t1 - t0, t2 - t1);
        g.drawImageAt(k, (int)((e * 200 + 30) * sc), (int)(20 * sc));
        g.drawImage(f, juce::Rectangle<float>((e * 200 + 12) * sc, 170 * sc, 176 * sc, 212 * sc));
    }
    if (argc > 3) {
        for (float R : { 50.0f, 80.0f, 114.0f }) {
            auto k = tz_metal::knob(R, 3, 0.3f, 4, juce::Colours::white, under[4], 2.0f, 0.0f);
            float cx = (R + 14.0f) * 2.0f, cy = (R + 0.31f * R + 6.0f - 0.31f * R) * 2.0f;
            for (float f : { -0.4f, -0.35f, -0.3f, -0.25f, -0.2f, -0.15f, -0.1f, -0.05f, 0.0f }) {
                auto c = k.getPixelAt((int)(cx + f * R * 2.0f), (int)cy);
                std::fprintf(stderr, "R %.0f at %.1f: %d %d %d   ", R, f, c.getRed(), c.getGreen(), c.getBlue());
            }
            std::fprintf(stderr, "\n");
        }
        return 0;
    }
    {
        /* each era's knob turned: -135, -45, 45, 135 degrees (the knurl, scratches and pattern must turn, the light not) */
        juce::Image turns(juce::Image::ARGB, (int)(4 * 140 * sc), (int)(5 * 140 * sc), true);
        juce::Graphics tg(turns);
        for (int e = 0; e < 5; e++) {
            tg.setColour(under[e]); tg.fillRect(0.0f, (float)e * 140 * sc, 560 * sc, 140 * sc);
            for (int a = 0; a < 4; a++) {
                auto t0 = juce::Time::getMillisecondCounterHiRes();
                auto k = tz_metal::knob(50, e * 3 + 1, 0.6f, e, tint[e], under[e], sc, -135.0f + 90.0f * (float)a);
                if (a == 1) std::fprintf(stderr, "era %d: one angle %.0f ms\n", e, juce::Time::getMillisecondCounterHiRes() - t0);
                tg.drawImageAt(k, (int)((a * 140 + 3) * sc), (int)((e * 140 + 3) * sc));
                /* the pointer, as the editor draws it */
                float ang = (-135.0f + 90.0f * (float)a) * 0.0174533f, cx = (a * 140 + 3 + 64) * sc, cy = (e * 140 + 3 + 50 + 15.5f + 6 - 15.5f) * sc;
                tg.setColour(juce::Colours::white);
                tg.drawLine(cx + std::sin(ang) * 10 * sc, cy - std::cos(ang) * 10 * sc, cx + std::sin(ang) * 40 * sc, cy - std::cos(ang) * 40 * sc, 3.0f * sc);
            }
        }
        juce::File tf = juce::File::getCurrentWorkingDirectory().getChildFile("turns.png");
        tf.deleteFile();
        juce::FileOutputStream tos(tf);
        juce::PNGImageFormat().writeImageToStream(turns, tos);
    }
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "metal.png");
    out.deleteFile();
    juce::FileOutputStream os(out);
    juce::PNGImageFormat().writeImageToStream(sheet, os);
    return 0;
}
