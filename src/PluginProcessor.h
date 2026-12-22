/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* TIMEZONE as a plugin (VST3, AU on the Mac, LV2 and VST3 on Linux) and a standalone app: the engine
 * (dsp/timezone.h), its parameters for the host (every one automatable, saved with the project), the presets as the
 * host's programs and the user's own (SAVE, a folder of them, IMPORT), MIDI in (CC 74 moves HIGH around its knob). */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "timezone.h"
#include "presets.h"

class TzProcessor : public juce::AudioProcessor
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    TzProcessor();
    ~TzProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;
    void reset() override;

    juce::AudioProcessorParameter *getBypassParameter() const override { return params[P_BYPASS]; }
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TIMEZONE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }

    int getNumPrograms() override { return TZ_NPRESETS + (int)userPresets.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own presets: files in Documents/TIMEZONE/Presets (*.tzp), after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; };
    std::vector<UserPreset> userPresets;
    static juce::File userFolder();
    static juce::File presetFolder() { return userFolder().getChildFile("Presets"); }
    void loadUserPresets();
    int savePreset(const juce::String &name);
    int importPresets(const juce::Array<juce::File> &files);   /* (copied into the folder; the first one's index) */

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i);
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);          /* (from the panel: notifies the host) */
    /* the era turned by hand: X means something else in each (GATE, REVERSE, GLITCH ...), so each keeps its own - left
       as it stood, found again as it was. (Presets and the host's automation set both themselves) */
    void chooseEra(int k);
    std::array<std::atomic<float>, ERA_COUNT> eraX{ 0.5f, 0.0f, 0.0f, 0.0f, 0.4f };

    std::atomic<float> uiScale{ -1.0f };     /* the window's size, saved with the project; -1: never set */
    std::atomic<bool> studio{ false };       /* the studio view (every parameter on faders) or the pedal */
    static float lastScale();
    static void rememberScale(float s);
    static bool lastStudio();
    static void rememberStudio(bool s);

    /* for the panel (written each block) */
    std::atomic<float> inLevel{ 0.0f }, outLevel{ 0.0f }, tail{ 0.0f }, freeze{ 0.0f }, diveSpeed{ 1.0f }, duck{ 1.0f },
        travel{ 0.0f }, swell{ 1.0f };

private:
    tz_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    std::vector<float> sent;
    std::vector<float> monoR;
    int program = 0;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void sendParams(bool all);
    void applyPreset(const std::vector<float> &v);
    bool readPreset(const juce::File &f, UserPreset &u) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TzProcessor)
};

juce::String tzValueText(int i, float v);
juce::String tzParamName(int i);
