/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The 30-second teaser: the real plugin playing a guitar (plucked strings, synthesized), its knobs turned and its
 * footswitches pressed on a timeline, the camera moving over the pedal, captions in the swtdr34mz colours.
 * (the notes: a short, warm poly synth). The pictures are the editor's own, every frame; the sound is the engine's own, every sample.
 *   tz_teaser out.wav   (raw RGB frames, 1920 x 1080, 30 fps, to stdout: pipe them into ffmpeg)               */
#include "../../src/PluginEditor.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
constexpr int FPS = 30, WV = 1920, HV = 1080, SR = 48000, SPF = SR / FPS;
constexpr float DUR = 30.0f;
const juce::Colour CYAN(0xff00f6ff), TEXT(0xffd9fbfc), MUTED(0xff7a9799);

inline float sm(float a, float b, float t) { float x = juce::jlimit(0.0f, 1.0f, (t - a) / (b - a)); return x * x * (3 - 2 * x); }
inline float ramp(float t, float t0, float t1, float v0, float v1) { return v0 + (v1 - v0) * sm(t0, t1, t); }

/* ------------------------------------------------------------------------------- the poly synth --- */
/* a short, warm poly synth: two detuned saws (band-limited) and a sub a little under them, a 24 dB lowpass that opens
   with each note and closes again, a quick amp envelope - plucky, not long */
inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
struct Voice {
    bool on = false;
    float hz = 220, vel = 0, age = 0, len = 0.3f, ph[3] = { 0, 0.33f, 0.71f }, a = 0;
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    float tick(float pan, bool right)
    {
        if (!on) return 0;
        const float dt0 = 1.0f / SR;
        age += dt0;
        /* the amp: 4 ms up, down to 35 % over 0.25 s while held, then 0.22 s away */
        float env = age < 0.004f ? age / 0.004f : 0.35f + 0.65f * std::exp(-(age - 0.004f) / 0.25f);
        if (age > len) env *= std::exp(-(age - len) / 0.22f);
        if (age > len + 1.5f) { on = false; return 0; }
        float o = 0;
        const float det[3] = { 0.9965f, 1.0041f, 0.5f };
        for (int k = 0; k < 3; k++) {
            float f = hz * det[k] * (right ? (k == 0 ? 1.0007f : 0.9994f) : 1.0f), d = f / SR;
            ph[k] += d; if (ph[k] >= 1.0f) ph[k] -= 1.0f;
            float saw = 2.0f * ph[k] - 1.0f - blep(ph[k], d);
            o += k == 2 ? 0.45f * (ph[k] < 0.5f ? 1.0f : -1.0f) * 0.6f : 0.5f * saw;
        }
        /* the filter: from bright to warm with the note (an exponential sweep), a little resonance */
        float fc = juce::jlimit(80.0f, 9000.0f, 380.0f + vel * 5200.0f * std::exp(-age / 0.16f) + hz * 1.5f);
        float g = 1.0f - std::exp(-2.0f * 3.14159265f * fc / SR), q = 0.25f;
        float x = o - q * s4;
        s1 += g * (std::tanh(x) - s1); s2 += g * (s1 - s2); s3 += g * (s2 - s3); s4 += g * (s3 - s4);
        return s4 * env * vel * (right ? 0.5f + 0.5f * pan : 0.5f - 0.5f * pan) * 2.0f;
    }
};
struct Synth {
    Voice v[32];
    float pan[32];
    int next = 0;
    void note(float hz, float vel, float len)
    {
        auto &x = v[next];
        x = Voice();
        x.on = true; x.hz = hz; x.vel = vel; x.len = len;
        pan[next] = ((float)(next % 5) - 2.0f) * 0.18f;
        next = (next + 1) % 32;
    }
    void tick(float &l, float &r)
    {
        l = r = 0;
        for (int i = 0; i < 32; i++) {
            if (!v[i].on) continue;
            l += v[i].tick(pan[i], false);
            r += vr[i].on ? vr[i].tick(pan[i], true) : 0.0f;   /* (the right side: its own copy, a hair detuned) */
        }
        l = std::tanh(0.9f * l) * 0.5f; r = std::tanh(0.9f * r) * 0.5f;
    }
    Voice vr[32];
    void noteBoth(float hz, float vel, float len)
    {
        int i = next;
        note(hz, vel, len);
        vr[i] = v[i];
        vr[i].ph[0] = 0.5f; vr[i].ph[1] = 0.12f;
    }
};
float hzOf(int midi) { return 440.0f * std::pow(2.0f, (float)(midi - 69) / 12.0f); }

/* the notes: (time, string, midi note, velocity, brightness) */
struct Ev { float t; int str, midi; float vel, bright; };   /* (bright: the note's length in s, for the synth) */
std::vector<Ev> score()
{
    std::vector<Ev> v;
    auto arp = [&](float t0, float step, std::initializer_list<int> notes, float vel) {
        int i = 0;
        for (int n : notes) { v.push_back({ t0 + step * (float)i, i % 6, n, vel, 0.22f }); i++; }
    };
    auto strum = [&](float t0, std::initializer_list<int> notes, float vel, float sp = 0.018f) {
        int i = 0;
        for (int n : notes) { v.push_back({ t0 + sp * (float)i * 0.15f, i % 6, n, vel * (0.85f + 0.15f * (float)(i % 2)), 0.42f }); i++; }
    };
    /* Em(add9) - Cmaj7 - G - D/F#, clean, 92 BPM-ish */
    v.push_back({ 0.35f, 0, 64, 0.9f, 0.3f });                          /* one note, dry */
    v.push_back({ 1.75f, 1, 71, 0.8f, 0.3f });                          /* (the pedal on) */
    arp(3.0f, 0.326f, { 52, 59, 64, 66, 67, 71, 66, 64 }, 0.75f);
    arp(5.6f, 0.326f, { 48, 55, 64, 67, 71, 72, 71, 67 }, 0.75f);
    arp(8.2f, 0.33f, { 55, 62, 67, 71, 74, 79 }, 0.7f);
    arp(10.2f, 0.33f, { 54, 62, 66, 69, 74 }, 0.7f);
    strum(12.15f, { 52, 59, 64, 67, 71, 78 }, 0.85f);                   /* the chord to freeze */
    arp(13.7f, 0.25f, { 76, 74, 71, 74 }, 0.62f);                       /* played over the frozen room */
    arp(14.8f, 0.25f, { 79, 76, 74, 71 }, 0.62f);
    v.push_back({ 16.3f, 2, 83, 0.55f, 0.25f });
    v.push_back({ 18.2f, 3, 78, 0.5f, 0.25f });
    for (int k = 0; k < 6; k++) strum(21.2f + 0.46f * (float)k, k % 2 ? std::initializer_list<int>{ 55, 62, 67, 71, 74 }
                                                                    : std::initializer_list<int>{ 52, 59, 64, 67, 71 }, k % 2 ? 0.7f : 0.95f, 0.012f);
    strum(24.05f, { 52, 59, 64, 68, 71, 76 }, 0.95f);                    /* E major: the big one before the switch */
    v.push_back({ 25.25f, 0, 64, 0.8f, 0.25f });                        /* dry now - the tail rings under it */
    v.push_back({ 25.9f, 1, 67, 0.75f, 0.25f });
    v.push_back({ 26.55f, 2, 71, 0.75f, 0.25f });
    strum(27.3f, { 52, 64, 71, 76, 80, 83 }, 0.9f);                     /* the last chord, into the end card */
    return v;
}

/* ---------------------------------------------------------------------------------- the camera --- */
struct Cam { float t, cx, cy, w; };
const Cam CAMS[] = {
    { 0.0f, 900, 560, 1860 }, { 2.4f, 900, 520, 1800 }, { 3.4f, 900, 470, 760 }, { 6.6f, 900, 480, 720 },
    { 7.4f, 900, 520, 1800 }, { 11.4f, 900, 520, 1760 }, { 12.2f, 1060, 700, 1200 }, { 15.6f, 1000, 720, 1100 },
    { 16.4f, 900, 520, 1800 }, { 20.6f, 900, 520, 1760 }, { 21.4f, 1200, 820, 1100 }, { 23.8f, 1300, 820, 1000 },
    { 24.6f, 900, 520, 1800 }, { 27.6f, 900, 520, 1800 }, { 30.0f, 900, 540, 1860 },
};
Cam camAt(float t)
{
    const int n = (int)(sizeof CAMS / sizeof CAMS[0]);
    for (int i = 0; i + 1 < n; i++)
        if (t <= CAMS[i + 1].t) {
            auto &a = CAMS[i], &b = CAMS[i + 1];
            float u = sm(a.t, b.t, t);
            return { t, a.cx + (b.cx - a.cx) * u, a.cy + (b.cy - a.cy) * u, a.w + (b.w - a.w) * u };
        }
    return CAMS[n - 1];
}

/* ---------------------------------------------------------------------------------- the knobs --- */
void automate(TzProcessor &p, tz_ui::Panel &panel, float t)
{
    auto set = [&](int prm, float v, bool show = true) {
        if (std::abs(p.value(prm) - v) > 1e-4f) { p.setValue(prm, v); if (show) panel.touched(prm); }
    };
    set(P_BYPASS, t < 1.6f ? 1.0f : 0.0f, false);
    /* the eras: KLAR, then a tour through them */
    int era = t < 7.4f ? ERA_KLAR : t < 11.6f ? ERA_NEON : t < 16.2f ? ERA_STERNSTAUB : t < 20.8f ? ERA_KONFETTI : t < 24.6f ? ERA_CHROM : ERA_STERNSTAUB;
    set(P_ERA, (float)era, false);
    set(P_PREDELAY, 0.2f, false);
    set(P_MORPH, ramp(t, 3.4f, 6.6f, 0.05f, 0.95f), t > 3.4f && t < 6.8f);
    set(P_DECAY, t < 7.4f ? 0.5f : t < 11.6f ? 0.55f : t < 16.2f ? 0.62f : 0.5f, false);
    set(P_MIX, t < 7.4f ? 0.4f : 0.45f, false);
    set(P_MOD, t < 11.6f ? 0.45f : 0.35f, false);
    float x = t < 7.4f ? 0.5f : t < 11.6f ? ramp(t, 9.2f, 9.6f, 0.0f, 0.3f) : t < 16.2f ? ramp(t, 12.4f, 14.0f, 0.0f, 0.55f)
            : t < 20.8f ? ramp(t, 16.8f, 17.6f, 0.0f, 0.85f) : t < 24.6f ? 0.7f : 0.35f;
    set(P_X, x, (t > 9.2f && t < 9.8f) || (t > 12.4f && t < 14.2f) || (t > 16.8f && t < 17.8f));
    set(P_FREEZE, (t >= 21.6f && t < 24.0f) ? 1.0f : 0.0f, false);
    set(P_DIVE, (t >= 25.6f && t < 26.8f) ? 1.0f : 0.0f, false);
    if (std::abs(t - 1.6f) < 0.02f) panel.message("ON");
    if (std::abs(t - 21.6f) < 0.02f) panel.message("FREEZE");
    if (std::abs(t - 25.6f) < 0.02f) panel.message("DIVE");
}

/* -------------------------------------------------------------------------------- the captions --- */
struct Cap { float t0, t1; const char *head, *sub; };
const Cap CAPS[] = {
    { 0.5f, 2.9f, "FIVE ERAS", "ONE REVERB PEDAL. EACH ERA ITS OWN SOUND AND LOOK." },
    { 3.6f, 6.9f, "MORPH", "PLATE > HALL > COSMIC. ALL THREE AT ONCE." },
    { 7.6f, 11.4f, "NEON", "12-BIT 80s DIGITAL. CHORUS. THE GATED REVERB." },
    { 12.4f, 15.9f, "STERNSTAUB", "HUGE. ENDLESS. IT GLITTERS AN OCTAVE UP." },
    { 16.6f, 20.6f, "KONFETTI", "A 90s RACK. THE TAIL PLAYED BACKWARDS." },
    { 21.4f, 24.4f, "CHROM", "FREEZE IT. WATCH IT GLITCH AND FALL APART." },
    { 25.0f, 27.0f, "DIVE", "HOLD IT: THE WHOLE TAIL STOPS LIKE TAPE." },
};

void overlay(juce::Graphics &g, float t)
{
    auto &F = tz_ui::Fonts::get();
    /* a soft vignette (a lens on a dark room) */
    juce::ColourGradient vg(juce::Colour(0x00000000), WV * 0.5f, HV * 0.5f, juce::Colour(0x8c000000), 0.0f, 0.0f, true);
    vg.addColour(0.6, juce::Colour(0x00000000));
    g.setGradientFill(vg); g.fillRect(0, 0, WV, HV);
    for (auto &c : CAPS) {
        if (t < c.t0 - 0.05f || t > c.t1 + 0.4f) continue;
        float in = sm(c.t0, c.t0 + 0.45f, t), out = 1.0f - sm(c.t1, c.t1 + 0.4f, t), a = in * out;
        float slide = (1.0f - in) * 40.0f;
        juce::ColourGradient lg(juce::Colour::fromFloatRGBA(0, 0, 0, 0.88f * a), 0, HV, juce::Colour::fromFloatRGBA(0, 0, 0, 0.0f), 0, HV - 330, false);
        g.setGradientFill(lg); g.fillRect(0, HV - 330, WV, 330);
        float x = 110 + slide, y = HV - 222;
        g.setColour(CYAN.withAlpha(a)); g.fillRect(x - 26, y + 14, 6.0f, 118.0f);
        g.setFont(F.heavy(96.0f));
        g.setColour(CYAN.withAlpha(0.25f * a)); g.drawText(c.head, juce::Rectangle<float>(x + 2, y + 2, 1500, 100), juce::Justification::centredLeft);
        g.setColour(TEXT.withAlpha(a)); g.drawText(c.head, juce::Rectangle<float>(x, y, 1500, 100), juce::Justification::centredLeft);
        g.setFont(F.code(30.0f)); g.setColour(CYAN.withAlpha(0.95f * a));
        g.drawText(c.sub, juce::Rectangle<float>(x + 4, y + 102, 1600, 40), juce::Justification::centredLeft);
    }
    /* the end: the name, what it is, where to get it */
    float e = sm(27.4f, 28.4f, t);
    if (e > 0.0f) {
        g.setColour(juce::Colour::fromFloatRGBA(0, 0, 0, 0.78f * e)); g.fillRect(0, 0, WV, HV);
        float rise = (1.0f - e) * 30.0f;
        g.setFont(F.heavy(170.0f));
        auto name = juce::Rectangle<float>(0, 330 + rise, WV, 190);
        float w1 = juce::GlyphArrangement::getStringWidth(F.heavy(170.0f), "TIME"), w3 = juce::GlyphArrangement::getStringWidth(F.heavy(170.0f), "ZONE"),
              x0 = (WV - (w1 + w3)) * 0.5f;
        g.setColour(TEXT.withAlpha(e)); g.drawText("TIME", juce::Rectangle<float>(x0, name.getY(), w1 + 4, 190), juce::Justification::centredLeft);
        g.setColour(CYAN.withAlpha(e)); g.drawText("ZONE", juce::Rectangle<float>(x0 + w1, name.getY(), w3 + 6, 190), juce::Justification::centredLeft);
        float e2 = sm(28.0f, 28.8f, t);
        g.setFont(F.code(34.0f)); g.setColour(CYAN.withAlpha(e2));
        g.drawText("STEREO REVERB  //  FIVE ERAS  //  MORPH  //  FREEZE  //  DIVE", juce::Rectangle<float>(0, 545, WV, 44), juce::Justification::centred);
        g.setFont(F.heavy(40.0f)); g.setColour(TEXT.withAlpha(e2));
        g.drawText("FREE  -  VST3  AU  LV2  -  WIN  MAC  LINUX", juce::Rectangle<float>(0, 615, WV, 50), juce::Justification::centred);
        float e3 = sm(28.5f, 29.2f, t);
        g.setFont(F.code(32.0f)); g.setColour(MUTED.brighter(0.4f).withAlpha(e3));
        g.drawText("swtdr34mz-afk.github.io", juce::Rectangle<float>(0, 712, WV, 44), juce::Justification::centred);
    }
    /* the very start and end: out of and into black */
    float black = 1.0f - sm(0.0f, 0.5f, t) + sm(29.5f, 30.0f, t);
    if (black > 0.0f) { g.setColour(juce::Colour::fromFloatRGBA(0, 0, 0, juce::jlimit(0.0f, 1.0f, black))); g.fillRect(0, 0, WV, HV); }
}
} // namespace

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String wavOut = argc > 1 ? argv[1] : "teaser.wav";
    /* (a preview: only these seconds' pictures, as PNGs, nothing to stdout) */
    juce::StringArray stills;
    if (argc > 2) stills.addTokens(argv[2], ",", "");
    TzProcessor proc;
    proc.setCurrentProgram(0);
    proc.prepareToPlay(SR, SPF);
    tz_ui::Panel::clock = [] { return (juce::uint32)0; };
    juce::uint32 clockMs = 0;
    tz_ui::Panel::clock = [&clockMs] { return clockMs; };
    TzEditor ed(proc);
    auto &panel = ed.getPanel();
    panel.setTransform({});
    panel.setEraNow(ERA_KLAR);
    for (int e = 0; e < 5; e++) while (!panel.art.ready(e) || !panel.art.partsReady(e)) juce::Thread::sleep(5);

    Synth syn;
    auto notes = score();
    size_t next = 0;
    const int frames = (int)(DUR * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF);
    juce::AudioBuffer<float> buf(2, SPF / 4);
    juce::MidiBuffer midi;
    juce::Image frame(juce::Image::RGB, WV, HV, true);
    std::vector<unsigned char> raw((size_t)WV * HV * 3);
    for (int f = 0; f < frames; f++) {
        float t = (float)f / FPS;
        clockMs = (juce::uint32)(t * 1000.0f) + 1000u;
        /* the sound: four blocks a frame, the knobs moved before each */
        for (int q = 0; q < 4; q++) {
            float tq = t + (float)q / (FPS * 4.0f);
            automate(proc, panel, tq);
            int n = SPF / 4;
            for (int i = 0; i < n; i++) {
                float ts = tq + (float)i / SR;
                while (next < notes.size() && notes[next].t <= ts) {
                    auto &e = notes[next++];
                    syn.noteBoth(hzOf(e.midi), e.vel, e.bright);
                }
                float sl, sr2;
                syn.tick(sl, sr2);
                buf.setSample(0, i, sl); buf.setSample(1, i, sr2);
            }
            proc.processBlock(buf, midi);
            for (int c = 0; c < 2; c++) all.copyFrom(c, f * SPF + q * n, buf, c, 0, n);
        }
        /* the picture: the panel as it is now, through the camera */
        panel.refresh();
        bool still = false;
        for (auto &st : stills) if (std::abs(st.getFloatValue() - t) < 0.5f / FPS) still = true;
        if (!stills.isEmpty() && !still) continue;
        auto full = panel.createComponentSnapshot(panel.getLocalBounds(), true, 2.0f);
        Cam cam = camAt(t);
        float h = cam.w * (float)HV / (float)WV;
        float x0 = juce::jlimit(0.0f, (float)tz_ui::Panel::W - cam.w, cam.cx - cam.w * 0.5f);
        float y0 = juce::jlimit(-200.0f, (float)tz_ui::Panel::H - h + 40.0f, cam.cy - h * 0.5f);
        {
            juce::Graphics g(frame);
            g.fillAll(juce::Colour(0xff050606));
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            float k = (float)WV / cam.w;
            g.drawImageTransformed(full, juce::AffineTransform::scale(0.5f).translated(-x0, -y0).scaled(k), false);
            overlay(g, t);
        }
        juce::Image::BitmapData bd(frame, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < HV; y++)
            for (int x = 0; x < WV; x++) {
                auto c = bd.getPixelColour(x, y);
                size_t o = ((size_t)y * WV + (size_t)x) * 3;
                raw[o] = c.getRed(); raw[o + 1] = c.getGreen(); raw[o + 2] = c.getBlue();
            }
        if (still) {
            juce::File pf = juce::File::getCurrentWorkingDirectory().getChildFile("still-" + juce::String(t, 1) + ".png");
            pf.deleteFile();
            juce::FileOutputStream os(pf);
            juce::PNGImageFormat().writeImageToStream(frame, os);
            continue;
        }
        fwrite(raw.data(), 1, raw.size(), stdout);
        if (f % 60 == 0) std::fprintf(stderr, "frame %d / %d\n", f, frames);
    }
    fflush(stdout);
    /* the sound: loud enough for a phone (the loudest moments into a soft limiter), -1 dBFS at most, a fade at the end */
    float pk = juce::jmax(all.getMagnitude(0, 0, all.getNumSamples()), all.getMagnitude(1, 0, all.getNumSamples()));
    if (pk > 0) all.applyGain(1.6f / pk);
    for (int c = 0; c < 2; c++) {
        float *d = all.getWritePointer(c);
        for (int i = 0; i < all.getNumSamples(); i++) d[i] = 0.89f * std::tanh(d[i] / 0.89f);
    }
    all.applyGainRamp(all.getNumSamples() - SR / 2, SR / 2, 1.0f, 0.0f);
    juce::File wf = juce::File::getCurrentWorkingDirectory().getChildFile(wavOut);
    wf.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(new juce::FileOutputStream(wf), SR, 2, 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples());
    std::fprintf(stderr, "wrote %s (peak was %.3f)\n", wavOut.toRawUTF8(), pk);
    return 0;
}
