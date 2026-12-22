/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include "SwtdFolder.h"
#include "SwtdGesture.h"

/* ------------------------------------------------------------------------------- parameters --- */
juce::String tzValueText(int i, float v)
{
    char t[48];
    tz_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}
juce::String tzParamName(int i) { return juce::String(tz_param_info(i)->name); }

/* the ids the host keeps in its automation (never to change) */
juce::String TzProcessor::paramId(int i)
{
    static const char *const ids[TZ_NPARAM] = { "morph", "travel", "breathe", "decay", "predelay", "low", "high", "mod", "mix", "x",
                                                "era", "echo", "width", "mod_wave", "swell_time", "swell", "freeze", "dive", "bypass" };
    return ids[i];
}

juce::AudioProcessorValueTreeState::ParameterLayout TzProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < TZ_NPARAM; i++) {
        const tz_param_t *d = tz_param_info(i);
        juce::ParameterID id{ paramId(i), 1 };
        auto name = tzParamName(i);
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, ch, (int)d->def));
        } else if (i == P_BYPASS) {
            layout.add(std::make_unique<juce::AudioParameterBool>(id, name, false));
        } else if (d->kind == PK_SWITCH) {
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, juce::StringArray{ "OFF", "ON" }, d->def > 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, name, juce::NormalisableRange<float>(0.0f, 1.0f), d->def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return tzValueText(i, v); })));
        }
    }
    return layout;
}

TzProcessor::TzProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "TIMEZONE", createLayout())
{
    sent.assign((size_t)TZ_NPARAM, -100.0f);
    for (int i = 0; i < TZ_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    }
    engine = tz_new(44100.0f);
    uiScale.store(lastScale());
    studio.store(lastStudio());
    loadUserPresets();
}

TzProcessor::~TzProcessor() { tz_free(engine); }

/* the size last used and the view, in Documents/TIMEZONE/settings.xml: a new instance opens with them */
static juce::File settingsFile() { return TzProcessor::userFolder().getChildFile("settings.xml"); }
juce::File TzProcessor::userFolder()
{
    return swtd::folder::of("TIMEZONE");
}
static std::unique_ptr<juce::XmlElement> settings() { return juce::XmlDocument::parse(settingsFile()); }
static void writeSetting(const char *name, double v)
{
    juce::XmlElement xml("TZSETTINGS");
    if (auto old = settings()) xml = *old;
    xml.setAttribute(name, v);
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}
float TzProcessor::lastScale()
{
    if (auto xml = settings())
        if (xml->hasAttribute("window"))   /* ("uiScale" of 0.1.0, often far too large on 4K, is no longer read) */
            return (float)juce::jlimit(0.3, 1.5, xml->getDoubleAttribute("window"));
    return -1.0f;
}
void TzProcessor::rememberScale(float s) { if (s > 0.0f) writeSetting("window", (double)juce::jlimit(0.3f, 1.5f, s)); }
bool TzProcessor::lastStudio() { if (auto xml = settings()) return xml->getBoolAttribute("studio", false); return false; }
void TzProcessor::rememberStudio(bool s) { writeSetting("studio", s ? 1.0 : 0.0); }

bool TzProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    return !(in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void TzProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sendParams(true);
    tz_set_rate(engine, (float)(sampleRate > 0 ? sampleRate : 44100.0));
    monoR.assign((size_t)juce::jmax(1, samplesPerBlock), 0.0f);
    std::fill(sent.begin(), sent.end(), -100.0f);
    sendParams(true);
}

void TzProcessor::reset() { tz_reset(engine); }

void TzProcessor::sendParams(bool all)
{
    for (int i = 0; i < TZ_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || std::abs(v - sent[(size_t)i]) > 0.0f) { tz_param(engine, i, v); sent[(size_t)i] = v; }
    }
}

void TzProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, tz_param_max(i), v)));
}

void TzProcessor::chooseEra(int k)
{
    k = juce::jlimit(0, ERA_COUNT - 1, k);
    const int old = juce::jlimit(0, ERA_COUNT - 1, (int)std::lround(value(P_ERA)));
    if (k == old) return;
    eraX[(size_t)old].store(value(P_X));
    auto *pe = params[P_ERA], *px = params[P_X];
    swtd::gestureBegin(px); setValue(P_X, eraX[(size_t)k].load()); swtd::gestureEnd(px);
    swtd::gestureBegin(pe); setValue(P_ERA, (float)k); swtd::gestureEnd(pe);
}

void TzProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels();
    if ((int)monoR.size() < n) monoR.resize((size_t)n);
    sendParams(false);
    float *l = buffer.getWritePointer(0);
    float *r = outs > 1 ? buffer.getWritePointer(1) : monoR.data();
    const float *il = buffer.getReadPointer(0);
    const float *ir = ins > 1 ? buffer.getReadPointer(1) : il;
    /* (the engine reads a sample before it writes it: in place is fine) */
    int pos = 0;
    auto renderTo = [&](int end) {
        if (end <= pos) return;
        tz_process(engine, il + pos, ir + pos, l + pos, r + pos, end - pos);
        pos = end;
    };
    for (const auto meta : midi) {
        auto m = meta.getMessage();
        if (!m.isController()) continue;
        renderTo(juce::jlimit(0, n, meta.samplePosition));
        tz_cc(engine, m.getControllerNumber(), (float)m.getControllerValue() / 127.0f);
    }
    renderTo(n);
    if (outs == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < outs; c++) buffer.clear(c, 0, n);
    midi.clear();

    inLevel.store(tz_in_level(engine));
    outLevel.store(tz_out_level(engine));
    tail.store(tz_tail_level(engine));
    freeze.store(tz_freeze_amount(engine));
    diveSpeed.store(tz_dive_speed(engine));
    duck.store(tz_duck(engine));
    travel.store(tz_travel(engine));
    swell.store(tz_swell(engine));
}

/* -------------------------------------------------------------------------------- programs --- */
void TzProcessor::applyPreset(const std::vector<float> &v)
{
    for (int i = 0; i < TZ_NPARAM; i++) {
        if (i == P_SWELL || i == P_FREEZE || i == P_DIVE || i == P_BYPASS) continue;   /* (a preset never steps on the footswitches) */
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
}

void TzProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    program = index;
    std::vector<float> v((size_t)TZ_NPARAM);
    if (index < TZ_NPRESETS) tz_preset(index, v.data());
    else v = userPresets[(size_t)(index - TZ_NPRESETS)].v;
    applyPreset(v);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String TzProcessor::getProgramName(int index)
{
    if (index >= 0 && index < TZ_NPRESETS) return TZ_PRESETS[index].name;
    if (index >= TZ_NPRESETS && index < getNumPrograms()) return userPresets[(size_t)(index - TZ_NPRESETS)].name;
    return {};
}

bool TzProcessor::readPreset(const juce::File &f, UserPreset &u) const
{
    auto xml = juce::XmlDocument::parse(f);
    if (!xml || !xml->hasTagName("TIMEZONEPRESET")) return false;
    std::vector<float> def((size_t)TZ_NPARAM);
    tz_preset(0, def.data());
    u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension()).toUpperCase().substring(0, 18);
    u.v.resize((size_t)TZ_NPARAM);
    for (int i = 0; i < TZ_NPARAM; i++)
        u.v[(size_t)i] = juce::jlimit(0.0f, tz_param_max(i), (float)xml->getDoubleAttribute(paramId(i), def[(size_t)i]));
    return true;
}

void TzProcessor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.tzp");
    files.sort();
    for (auto &f : files) {
        UserPreset u;
        if (readPreset(f, u)) userPresets.push_back(std::move(u));
    }
}

int TzProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 18);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("TIMEZONEPRESET");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < TZ_NPARAM; i++) xml.setAttribute(paramId(i), (double)value(i));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".tzp"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = TZ_NPRESETS + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

int TzProcessor::importPresets(const juce::Array<juce::File> &files)
{
    auto folder = presetFolder();
    folder.createDirectory();
    juce::String first;
    for (auto &f : files) {
        UserPreset u;
        if (!readPreset(f, u)) continue;
        auto dest = folder.getChildFile(f.getFileName());
        if (dest != f) f.copyFileTo(dest);
        if (first.isEmpty()) first = u.name;
    }
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == first) return TZ_NPRESETS + (int)i;
    return -1;
}

/* ----------------------------------------------------------------------------------- state --- */
void TzProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("uiScale2", (double)uiScale.load());
    xml->setAttribute("studio", studio.load());
    for (int k = 0; k < ERA_COUNT; k++) xml->setAttribute("eraX" + juce::String(k), (double)eraX[(size_t)k].load());
    copyXmlToBinary(*xml, dest);
}

void TzProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, getNumPrograms() - 1, xml->getIntAttribute("program", 0));
    /* (0.1.0 saved "uiScale" and opened far too large on 4K screens: such a size above 100 % is dropped once) */
    double v = xml->hasAttribute("uiScale2") ? xml->getDoubleAttribute("uiScale2")
             : (xml->hasAttribute("uiScale") && xml->getDoubleAttribute("uiScale") <= 1.0) ? xml->getDoubleAttribute("uiScale")
                                                                                                : (double)lastScale();
    uiScale.store(v > 0.0 ? (float)juce::jlimit(0.3, 1.5, v) : -1.0f);
    studio.store(xml->getBoolAttribute("studio", lastStudio()));
    for (int k = 0; k < ERA_COUNT; k++) {
        auto id = "eraX" + juce::String(k);
        if (xml->hasAttribute(id)) eraX[(size_t)k].store((float)juce::jlimit(0.0, 1.0, xml->getDoubleAttribute(id)));
    }
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<tz_ui::UiResources> r0;
};

} // namespace

juce::AudioProcessorEditor *TzProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new TzEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new TzProcessor(); }
