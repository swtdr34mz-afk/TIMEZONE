/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* TIMEZONE's panel: a big stereo pedal on the pedalboard, seen from above, in five eras - each its own pedal (KLAR the
 * swtdr34mz colours, NEON a neon sign and a synthwave grid, KONFETTI a Memphis print and coloured knobs, CHROM a liquid
 * chrome finish, STERNSTAUB a dusk flake lacquer and pearl knobs). The pictures are traced offline, once, in light
 * (tools/art/tz_art.py: every part a height and a material, one lamp, the room the shiny parts mirror); here they are
 * crossfaded (half a second) when the ERA switch turns, and what moves is drawn on them: the knobs' pointers in each
 * era's own way, the LEDs, the display, the footswitches pressed.
 * Across the top the name, the ERA switch, the display with the presets. SPACE (DECAY, PRE-DELAY, TRAVEL, BREATHE) on
 * the left, MORPH and X in the middle, TONE (LOW, HIGH, MOD, MIX) on the right, three footswitches below (BYPASS,
 * SWELL / FREEZE, DIVE). STUDIO: every parameter on faders instead of the pedal.
 * Drawn at 1800 x 1120 and scaled to the window. */
#pragma once
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include "SwtdKofi.h"   /* (a copy of swtd-common's) */
#include "SectionZoom.h"
#include "Layout.h"
#include <mutex>
#include <thread>
#include "SwtdPicture.h"

namespace tz_ui {

struct Fonts {
    juce::Typeface::Ptr regular, bold, mono;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heavy(float h) const;
    juce::Font code(float h) const;
};

/* the five pictures, decoded for all the windows together: the one wanted first, the others after it on a thread of
   their own (ended, and the pictures freed, with the last window) */
class Art
{
public:
    Art();
    ~Art();
    juce::Image get(int era);      /* (null while it is still being decoded) */
    void want(int era);            /* this one next */
    bool ready(int era);
    bool partsReady(int era);      /* its knobs and footswitches traced (src/Metal.cpp) */
    void stop();                   /* (the thread ended: with the last window) */
private:
    void run();
    std::mutex lock;
    juce::Image img[tz_layout::ERAS];
    bool parts[tz_layout::ERAS] = {};
    int next = -1;
    std::atomic<bool> quit{ false };
    std::thread worker;
};

struct UiResources {
    UiResources() = default;
    ~UiResources();
    Art art;
};

class Panel;
using P2 = juce::Point<float>;

/* a control bound to a parameter; a right click opens the host's menu for it (MIDI learn, automation ...) */
class Control : public juce::Component
{
public:
    Control(TzProcessor &p, int pr, std::function<void(int)> touched);
    float value() const;
    float hi() const;
    void setValue(float v);
    void begin();
    void end();
    bool changed();
    const int param;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    TzProcessor &proc;
    std::function<void(int)> onTouch;
    float drawn = -100.0f;
    float startV = 0.0f;
};

/* a knob: traced in 3D, each era its own material (src/Metal.cpp); this draws it and its pointer (each era its own:
   a pink groove, a silver inlay, white paint ...) and takes the mouse */
class Knob : public Control
{
public:
    Knob(Panel &p, int index, int param);
    void paint(juce::Graphics &) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool turned();                           /* to be painted again? */
    const int index;
private:
    bool turning = false;                    /* being turned: the quick picture */
    juce::uint32 turnedAt = 0;
    void paintEra(juce::Graphics &g, int era, float alpha, float norm);
    Panel &panel;
};

/* the footswitches: BYPASS (a click), SWELL / FREEZE (tap: SWELL on or off; held: FREEZE for as long as it is held),
   DIVE (held: the tape stops) */
class FootSwitch : public juce::Component, private juce::Timer
{
public:
    FootSwitch(Panel &p, int index);
    void paint(juce::Graphics &) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool down = false;
    const int index;
    void poll() { timerCallback(); }   /* (for the tests) */
private:
    void timerCallback() override;
    Panel &panel;
    bool holding = false;
    juce::uint32 pressedAt = 0;
};

/* a little round button (PREV, NEXT, SAVE, STUDIO): its cap is in the picture; pressed, it goes in */
class HwButton : public juce::Component
{
public:
    explicit HwButton(float capRadius) : cap(capRadius) {}
    std::function<void(const juce::MouseEvent &)> onPress;
    void paint(juce::Graphics &) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
private:
    float cap;
    bool down = false;
};

/* the ERA switch: a click on an era's name or dot turns it there; on the knob, one on */
class EraSwitch : public juce::Component
{
public:
    explicit EraSwitch(Panel &p);
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
private:
    int at(P2 p) const;
    Panel &panel;
};

/* the display: two lines, each era its own kind (a VFD, a rack's LCD, a glitching screen, a soft glow) */
class Display : public juce::Component
{
public:
    explicit Display(Panel &p) : panel(p) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &e) override { if (onClick) onClick(e); }
    juce::String line1, line2;
    std::function<void(const juce::MouseEvent &)> onClick;
    juce::uint32 glitchSeed = 0;
private:
    void paintEra(juce::Graphics &g, int era, float alpha);
    Panel &panel;
};

class Panel : public juce::Component, private juce::Timer
{
public:
    Panel(TzProcessor &p, Art &a);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void touched(int index);
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    void message(const juce::String &m);
    void refresh() { timerCallback(); }
    void moved();                                   /* (the window being resized: the pictures only stretched) */
    static std::function<juce::uint32()> clock;
    static juce::uint32 now() { return clock ? clock() : juce::Time::getMillisecondCounter(); }
    TzProcessor &proc;
    Art &art;
    static constexpr int W = 1800, H = 1120;
    std::vector<szoom::Section> zoomSections() const;
    /* the parts' places (for the checks: nothing overlaps) */
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> parts() const;
    szoom::Sharp sharp;
    std::function<void()> onStudio;
    /* the eras: the one shown, the one it comes from, how far the crossfade is */
    int era = 0, fromEra = 0;
    float fade = 1.0f;
    void setEraNow(int e);                          /* (no crossfade: for the pictures of the panel) */
    const tz_layout::KnobCap &cap(int e, int knob) const { return tz_layout::KNOB[e][knob]; }
    std::vector<Knob *> knobs;
    std::vector<FootSwitch *> feet;
    Display display;
    void stepPreset(int d);
    void showPresetMenu();
    juce::Component *menuTarget() { return getParentComponent() != nullptr ? getParentComponent() : this; }
    void savePreset();

private:
    void timerCallback() override;
    void updateDisplay();
    void paintPicture(juce::Graphics &g, float density);
    void paintLeds(juce::Graphics &g);
    juce::Image &cached(int era, int w, int h);

    std::vector<std::unique_ptr<juce::Component>> owned;
    EraSwitch eraSwitch;
    swtd::KofiButton kofi;   /* in front of the STUDIO label, on its height */
    std::unique_ptr<juce::FileChooser> chooser;
    struct Cache { juce::Image img; int era = -1; };
    Cache cache[2];
    juce::uint32 movedAt = 0, fadeStart = 0;
    bool partsShown = false;
    float ledLevel[5] = {};
    int lastTouched = -1;
    juce::uint32 touchedAt = 0, messageAt = 0;
    juce::String msg;
};

/* STUDIO: every parameter on faders, in the swtdr34mz colours - for the DAW, in place of the pedal */
class Fader : public Control
{
public:
    Fader(TzProcessor &p, int pr, std::function<void(int)> t) : Control(p, pr, std::move(t)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
};
class Choice : public Control
{
public:
    Choice(TzProcessor &p, int pr, std::function<void(int)> t) : Control(p, pr, std::move(t)) {}
    void paint(juce::Graphics &) override;
    struct Row { juce::StringArray names; std::vector<float> ends; float height = 33.0f; };
    Row row() const;
    int at(float x) const;          /* the button at this place */
    void mouseDown(const juce::MouseEvent &) override;
};
class StudioView : public juce::Component, private juce::Timer
{
public:
    explicit StudioView(TzProcessor &p);
    void paint(juce::Graphics &) override;
    std::function<void()> onPedal;
    static constexpr int W = 1800, H = 1120;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> parts() const;
    const std::vector<std::unique_ptr<Control>> &all() const { return controls; }
private:
    void timerCallback() override;
    TzProcessor &proc;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<juce::String> labels;
    HwButton pedal{ 26.0f };
    juce::Rectangle<float> pedalBox;
};

} // namespace tz_ui

class TzEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TzEditor(TzProcessor &);
    ~TzEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff050606)); }
    tz_ui::Panel &getPanel() { return panel; }
    tz_ui::StudioView &getStudio() { return studio; }
    void setStudio(bool on);
private:
    TzProcessor &proc;
    juce::SharedResourcePointer<tz_ui::UiResources> resources;
    tz_ui::Panel panel;
    tz_ui::StudioView studio;
    szoom::Driver zoom{ *this, panel, (float)tz_ui::Panel::W, (float)tz_ui::Panel::H, juce::Colour(0xff00f6ff), juce::Colour(0xffd9fbfc), &panel.sharp };
    bool ready = false;
    /* once it is on the screen: does it fit? (some hosts, FL Studio on a scaled Windows display, blow the window up
       by the display's scale on top of ours) */
    void timerCallback() override;
    bool firstOpen = false;
    int fitChecks = 0, shownChecks = 0;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TzEditor)
};
