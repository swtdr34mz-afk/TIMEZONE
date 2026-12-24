/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The window's size kept (closed and opened again, with the project, a new instance), the view (pedal or STUDIO), the
 * state with the project, the presets (and the footswitches left alone by them), the era switched by the panel, the
 * footswitches' ways (a tap, held), the audio through, and the panel checked: no part overlapping another.
 *   tz_ui_test                                                                                                     */
#include "../../src/PluginEditor.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

int main()
{
    setenv("SWTD_NO_FIT", "1", 1);   /* sizes kept as they are: the headless screen is small */
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = tz_ui::Panel::W, H = tz_ui::Panel::H;
    juce::MemoryBlock state;
    {
        TzProcessor proc;
        { TzEditor ed(proc); ed.setSize(W, H); }
        { TzEditor ed(proc); check(ed.getWidth() == W, "opened again: the size it was left at (100 %)"); }
        { TzEditor ed(proc); ed.setSize(W * 6 / 10, H * 6 / 10); }
        proc.setValue(P_MORPH, 0.81f);
        proc.setValue(P_ERA, (float)ERA_CHROM);
        proc.setValue(P_SWELL, 1.0f);
        proc.getStateInformation(state);
    }
    {
        TzProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        TzEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 6 / 10) <= 2, "a project loaded: its size (60 %)");
        check(std::abs(proc.value(P_MORPH) - 0.81f) < 1e-3f && (int)proc.value(P_ERA) == ERA_CHROM && proc.value(P_SWELL) > 0.5f,
              "a project loaded: its knobs, its era, SWELL");
        ed.setSize(W * 9 / 10, H * 9 / 10);
        ed.setStudio(true);
    }
    {
        TzProcessor proc;
        TzEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 9 / 10) <= 2, "a new instance: the size last used (90 %)");
        check(ed.getStudio().isVisible() && !ed.getPanel().isVisible(), "  and the view last used (STUDIO)");
        ed.setStudio(false);
        check(!ed.getStudio().isVisible() && ed.getPanel().isVisible(), "back to the pedal");
    }
    {
        TzProcessor proc;
        proc.setValue(P_FREEZE, 1.0f);
        proc.setValue(P_SWELL, 1.0f);
        proc.setCurrentProgram(9);
        check((int)proc.value(P_ERA) == ERA_STERNSTAUB && std::abs(proc.value(P_X) - 0.45f) < 1e-3f, "a preset (STERNSTAUB) brings its era and its X");
        check(proc.value(P_FREEZE) > 0.5f && proc.value(P_SWELL) > 0.5f, "  and leaves the footswitches as they were");
        check(proc.getProgramName(4) == "GATED DRUMS" && proc.getNumPrograms() >= TZ_NPRESETS, "the presets as the host's programs");
    }
    {
        /* every era its own X: left and found again, saved with the project; a preset brings its own */
        juce::MemoryBlock st;
        {
            TzProcessor proc;
            proc.setCurrentProgram(0);
            proc.setValue(P_X, 0.8f);
            proc.chooseEra(ERA_NEON);
            check((int)proc.value(P_ERA) == ERA_NEON && proc.value(P_X) < 1e-3f, "KLAR to NEON: a clean reverb, no gate");
            proc.setValue(P_X, 0.3f);
            proc.chooseEra(ERA_KLAR);
            check(std::abs(proc.value(P_X) - 0.8f) < 1e-3f, "  back to KLAR: its X as it was left");
            proc.getStateInformation(st);
        }
        TzProcessor proc;
        proc.setStateInformation(st.getData(), (int)st.getSize());
        proc.chooseEra(ERA_NEON);
        check(std::abs(proc.value(P_X) - 0.3f) < 1e-3f, "  and NEON's, after the project was loaded again");
    }
    {
        /* the footswitches: a tap on SWELL / FREEZE turns SWELL, holding it freezes; DIVE while held; BYPASS a click */
        TzProcessor proc;
        TzEditor ed(proc);
        auto &panel = ed.getPanel();
        juce::uint32 t = 1000;
        tz_ui::Panel::clock = [&t] { return t; };
        auto press = [&](int i, int ms) {
            auto *f = panel.feet[(size_t)i];
            auto c = f->getLocalBounds().getCentre().toFloat();
            juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(), c, {}, 1.0f, 0, 0, 0, 0, f, f, juce::Time::getCurrentTime(), c,
                               juce::Time::getCurrentTime(), 1, false);
            f->mouseDown(e);
            bool frozen = false, dived = false;
            for (int k = 0; k < ms; k += 25) {
                t += 25; f->poll();
                frozen |= proc.value(P_FREEZE) > 0.5f;
                dived |= proc.value(P_DIVE) > 0.5f;
            }
            f->mouseUp(e);
            return std::make_pair(frozen, dived);
        };
        auto r = press(1, 100);
        check(!r.first && proc.value(P_SWELL) > 0.5f, "SWELL / FREEZE tapped: SWELL on, no freeze");
        r = press(1, 900);
        check(r.first && proc.value(P_FREEZE) < 0.5f && proc.value(P_SWELL) > 0.5f, "  held: frozen while held, let go: not; SWELL as it was");
        r = press(1, 100);
        check(proc.value(P_SWELL) < 0.5f, "  tapped again: SWELL off");
        r = press(2, 600);
        check(r.second && proc.value(P_DIVE) < 0.5f, "DIVE: on while held, off when let go");
        press(0, 50);
        check(proc.value(P_BYPASS) > 0.5f, "BYPASS: a click, bypassed");
        press(0, 50);
        check(proc.value(P_BYPASS) < 0.5f, "  another, on again");
        tz_ui::Panel::clock = nullptr;
    }
    {
        /* the audio: an impulse in, the reverb out, on both sides; CC 74 taken */
        TzProcessor proc;
        proc.setValue(P_MIX, 1.0f);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        float pl = 0, pr = 0;
        for (int b = 0; b < 60; b++) {
            buf.clear();
            if (b == 0) { buf.setSample(0, 0, 1.0f); buf.setSample(1, 0, 1.0f); midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 30), 10); }
            proc.processBlock(buf, midi);
            if (b > 4) { pl = std::max(pl, buf.getMagnitude(0, 0, 512)); pr = std::max(pr, buf.getMagnitude(1, 0, 512)); }
        }
        check(pl > 0.001f && pr > 0.001f, "an impulse: the tail on both sides");
        auto layout = proc.getBusesLayout();
        layout.inputBuses.getReference(0) = juce::AudioChannelSet::mono();
        check(proc.setBusesLayout(layout), "mono in, stereo out");
    }
    {
        /* the panel: nothing overlaps; the studio view: nothing overlaps */
        TzProcessor proc;
        TzEditor ed(proc);
        int bad = 0;
        auto test = [&bad](const std::vector<std::pair<juce::String, juce::Rectangle<float>>> &parts, juce::Rectangle<float> area) {
            for (size_t i = 0; i < parts.size(); i++) {
                auto &a = parts[i];
                if (!area.contains(a.second)) { std::printf("    off the panel: %s\n", a.first.toRawUTF8()); bad++; }
                for (size_t j = i + 1; j < parts.size(); j++) {
                    auto &b = parts[j];
                    auto is = a.second.getIntersection(b.second);
                    if (is.getWidth() > 0.5f && is.getHeight() > 0.5f) { std::printf("    overlap: %s / %s\n", a.first.toRawUTF8(), b.first.toRawUTF8()); bad++; }
                }
            }
        };
        auto parts = ed.getPanel().parts();
        test(parts, { 56.0f, 50.0f, (float)W - 112.0f, (float)H - 100.0f });
        auto sp = ed.getStudio().parts();
        test(sp, { 24.0f, 24.0f, (float)W - 48.0f, (float)H - 48.0f });
        /* the buttons of the studio view: large lettering, every name whole inside its button, a click in its middle hits it */
        int rows = 0, wrong = 0;
        for (auto &c : ed.getStudio().all())
            if (auto *ch = dynamic_cast<tz_ui::Choice *>(c.get())) {
                const auto o = ch->row(); rows++; float from = 1.0f;
                if (o.height < 30.0f) wrong++;
                for (int i = 0; i < o.names.size(); i++) {
                    const float to = o.ends[(size_t)i];
                    if (juce::GlyphArrangement::getStringWidth(tz_ui::Fonts::get().heavy(o.height), o.names[i]) > to - from - 12.0f || ch->at((from + to) * 0.5f) != i) wrong++;
                    from = to;
                }
                if (from > (float)ch->getWidth()) wrong++;
            }
        check(rows == 6 && wrong == 0, "the studio view's buttons: large names, none cut off, each click on the right one");
        auto sections = ed.getPanel().zoomSections();
        for (auto &a : parts) {
            if (!a.first.startsWith("knob")) continue;
            bool in = false;
            for (auto &s : sections) if (s.area.contains(a.second)) in = true;
            if (!in) { std::printf("    outside its section: %s\n", a.first.toRawUTF8()); bad++; }
        }
        char t[160]; std::snprintf(t, sizeof t, "the panel: %d parts, the studio view: %d, none overlapping, all in place", (int)parts.size(), (int)sp.size());
        check(bad == 0, t);
        check(sections.size() == 3, "three sections to zoom into");
    }
    {
        /* the era: turned by the parameter, the panel fades over (half a second) */
        TzProcessor proc;
        TzEditor ed(proc);
        auto &panel = ed.getPanel();
        juce::uint32 t = 5000;
        tz_ui::Panel::clock = [&t] { return t; };
        panel.setEraNow(ERA_KLAR);
        proc.setValue(P_ERA, (float)ERA_NEON);
        panel.refresh();
        while (!ed.getPanel().art.ready(ERA_NEON) || !ed.getPanel().art.partsReady(ERA_NEON)) juce::Thread::sleep(5);
        panel.refresh();
        t += 250; panel.refresh();
        float mid = panel.fade;
        t += 400; panel.refresh();
        char m[120]; std::snprintf(m, sizeof m, "the era turned: halfway after 0.25 s (%.2f), done after 0.65 s (%.2f)", mid, panel.fade);
        check(panel.era == ERA_NEON && mid > 0.2f && mid < 0.8f && panel.fade >= 1.0f, m);
        tz_ui::Panel::clock = nullptr;
    }
    {
        /* a small window (reported: "at 75 % the menus are too small to read"): the preset menu keeps its size */
        TzProcessor proc;
        TzEditor ed(proc);
        ed.setSize(W * 4 / 10, H * 4 / 10);
        const float sc = juce::Component::getApproximateScaleFactorForComponent(ed.getPanel().menuTarget());
        char m[120]; std::snprintf(m, sizeof m, "a 40 %% window: its menus at their full size (%.2f)", sc);
        check(std::abs(sc - 1.0f) < 0.01f, m);
    }
    {
        /* every era's name on the panel is a button for that era, over its whole width */
        TzProcessor proc;
        TzEditor ed(proc);
        auto &panel = ed.getPanel();
        const juce::Point<int> name[5][2] = { { { 862, 160 }, { 908, 160 } }, { { 884, 108 }, { 928, 108 } }, { { 936, 77 }, { 1034, 77 } }, { { 1040, 108 }, { 1100, 108 } }, { { 1062, 160 }, { 1188, 160 } } };
        int bad = 0;
        for (int e = 0; e < 5; e++)
            for (auto at : name[e]) {
                proc.chooseEra((e + 2) % 5);
                auto *c = panel.getComponentAt(at);
                if (c == nullptr || c == &panel) { bad++; continue; }
                auto q = (at - c->getPosition()).toFloat();
                c->mouseDown(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), q, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, c, c,
                                              juce::Time::getCurrentTime(), q, juce::Time::getCurrentTime(), 1, false));
                if ((int)std::lround(proc.value(P_ERA)) != e) { std::printf("    era %d at %d, %d\n", e, at.x, at.y); bad++; }
            }
        check(bad == 0, "the ERA switch: a click on each name, at either end of it");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
