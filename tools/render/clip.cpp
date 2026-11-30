/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The 30-second clip: a dry part (a WAV: PROBLEM 6's INIT patch) through the real plugin, its knobs and footswitches
 * moved on a timeline, the pedal filming itself - hard cuts on the beat with a glitch, splitscreens, spotlights instead
 * of zooms, big type, an end card with all five eras.
 *   tz_clip dry.wav out.wav [stills: t,t,...]   (raw RGB frames, 1920 x 1080, 30 fps, to stdout: pipe them into ffmpeg) */
#include "../../src/PluginEditor.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
constexpr int FPS = 30, WV = 1920, HV = 1080;
constexpr float DUR = 30.0f;
const juce::Colour CYAN(0xff00f6ff), TEXT(0xffd9fbfc), MUTED(0xff7a9799);
using R = juce::Rectangle<float>;

inline float sm(float a, float b, float t) { float x = juce::jlimit(0.0f, 1.0f, (t - a) / (b - a)); return x * x * (3 - 2 * x); }
inline float ramp(float t, float t0, float t1, float v0, float v1) { return v0 + (v1 - v0) * sm(t0, t1, t); }

/* --------------------------------------------------------------------------------- the shots --- */
enum Kind { FULL, CROP, SPLIT, END };
struct Shot { float t; Kind kind; R a, b; juce::Point<float> spot; float spotR; const char *head, *sub; };
R crop(float cx, float cy, float w) { float h = w * 9.0f / 16.0f; return { cx - w * 0.5f, cy - h * 0.5f, w, h }; }
R half(float cx, float cy, float w) { float h = w * 1.125f; return { cx - w * 0.5f, cy - h * 0.5f, w, h }; }
const juce::Point<float> NOSPOT{ -1, -1 };
std::vector<Shot> shots()
{
    const R all = crop(900, 560, 1800);
    return {
        { 0.0f, FULL, all, {}, { 360, 972 }, 150, "DRY", "PROBLEM 6  -  THE INIT PATCH" },
        { 1.0f, FULL, all, {}, NOSPOT, 0, "TIMEZONE", "THE SAME CHORD. NOW THROUGH THE PEDAL." },
        { 2.0f, CROP, crop(900, 470, 760), {}, NOSPOT, 0, "MORPH", "PLATE > HALL > COSMIC. ALL THREE AT ONCE." },
        { 4.0f, FULL, all, {}, { 900, 470 }, 190, nullptr, nullptr },
        { 6.0f, FULL, all, {}, NOSPOT, 0, "NEON", "80s 12-BIT. THE GATED REVERB." },
        { 7.0f, CROP, crop(450, 140, 860), {}, NOSPOT, 0, nullptr, nullptr },
        { 8.0f, SPLIT, half(900, 690, 430), half(1475, 190, 470), NOSPOT, 0, "X = GATE", nullptr },
        { 9.0f, FULL, all, {}, { 900, 705 }, 120, nullptr, nullptr },
        { 10.0f, FULL, all, {}, NOSPOT, 0, "KONFETTI", "A 90s RACK. THE TAIL PLAYED BACKWARDS." },
        { 11.0f, CROP, crop(330, 520, 780), {}, NOSPOT, 0, nullptr, nullptr },
        { 12.0f, CROP, crop(900, 640, 660), {}, NOSPOT, 0, "X = REVERSE", nullptr },
        { 13.0f, FULL, all, {}, { 900, 705 }, 120, nullptr, nullptr },
        { 14.0f, FULL, all, {}, NOSPOT, 0, "CHROM", "FREEZE IT. IT GLITCHES. IT FALLS APART." },
        { 14.8f, FULL, all, {}, { 900, 960 }, 150, "FREEZE", nullptr },
        { 16.0f, CROP, crop(1475, 150, 640), {}, NOSPOT, 0, nullptr, nullptr },
        { 17.0f, SPLIT, half(900, 930, 470), half(900, 690, 430), NOSPOT, 0, "X = GLITCH", nullptr },
        { 18.0f, FULL, all, {}, NOSPOT, 0, "STERNSTAUB", "HUGE. ENDLESS. IT GLITTERS AN OCTAVE UP." },
        { 19.5f, CROP, crop(900, 560, 720), {}, NOSPOT, 0, nullptr, nullptr },
        { 21.0f, FULL, all, {}, { 215, 640 }, 130, "TRAVEL", "AS IT FADES, THE ROOM MOVES ON." },
        { 22.0f, CROP, crop(900, 520, 1500), {}, NOSPOT, 0, nullptr, nullptr },
        { 23.0f, FULL, all, {}, { 1440, 960 }, 150, "DIVE", "HOLD IT: THE WHOLE TAIL STOPS LIKE TAPE." },
        { 24.0f, CROP, crop(1440, 900, 620), {}, NOSPOT, 0, nullptr, nullptr },
        { 25.5f, END, all, {}, NOSPOT, 0, nullptr, nullptr },
    };
}

/* ---------------------------------------------------------------------------------- the knobs --- */
void automate(TzProcessor &p, tz_ui::Panel &panel, float t)
{
    auto set = [&](int prm, float v, bool show = true) {
        if (std::abs(p.value(prm) - v) > 1e-4f) { p.setValue(prm, v); if (show) panel.touched(prm); }
    };
    set(P_BYPASS, t < 1.0f ? 1.0f : 0.0f, false);
    int era = t < 6.0f ? ERA_KLAR : t < 10.0f ? ERA_NEON : t < 14.0f ? ERA_KONFETTI : t < 18.0f ? ERA_CHROM : ERA_STERNSTAUB;
    if ((int)std::lround(p.value(P_ERA)) != era) { p.setValue(P_ERA, (float)era); panel.touched(P_ERA); }
    set(P_PREDELAY, 0.15f, false);
    set(P_WIDTH, 0.62f, false);
    if (t < 6.0f) {
        set(P_MORPH, ramp(t, 2.0f, 5.8f, 0.05f, 1.0f), t > 2.0f && t < 6.0f);
        set(P_DECAY, 0.55f, false); set(P_MIX, 0.45f, false); set(P_X, 0.6f, false); set(P_MOD, 0.3f, false);
    } else if (t < 10.0f) {
        set(P_MORPH, 0.22f, false); set(P_DECAY, 0.62f, false); set(P_MIX, 0.52f, false); set(P_MOD, 0.5f, false);
        set(P_HIGH, 0.66f, false);
        set(P_X, ramp(t, 8.0f, 8.6f, 0.0f, 0.1f), t > 8.0f && t < 8.9f);
    } else if (t < 14.0f) {
        set(P_HIGH, 0.6f, false);
        set(P_MORPH, 0.5f, false); set(P_DECAY, 0.55f, false); set(P_MIX, 0.6f, false); set(P_MOD, 0.35f, false);
        set(P_X, ramp(t, 10.0f, 10.4f, 0.2f, 0.95f), t > 12.0f && t < 13.0f);
    } else if (t < 18.0f) {
        set(P_MORPH, 0.55f, false); set(P_DECAY, 0.6f, false); set(P_MIX, 0.6f, false); set(P_MOD, 0.2f, false);
        set(P_X, t < 14.8f ? 0.0f : ramp(t, 16.8f, 17.4f, 0.5f, 0.85f), t > 16.8f && t < 17.6f);
    } else {
        set(P_MORPH, ramp(t, 19.5f, 20.6f, 0.7f, 0.95f), t > 19.5f && t < 20.8f);
        set(P_DECAY, 0.68f, false); set(P_MIX, 0.6f, false); set(P_MOD, 0.45f, false); set(P_LOW, 0.45f, false);
        set(P_TRAVEL, ramp(t, 21.0f, 21.6f, 0.2f, 0.85f), t > 21.0f && t < 21.9f);
        set(P_X, t < 25.4f ? ramp(t, 18.2f, 19.4f, 0.15f, 0.6f) : 0.45f, t > 18.2f && t < 19.4f);
    }
    bool frozen = t >= 14.8f && t < 17.8f;
    set(P_FREEZE, frozen ? 1.0f : 0.0f, false);
    bool diving = t >= 24.0f && t < 25.3f;
    set(P_DIVE, diving ? 1.0f : 0.0f, false);
    panel.feet[0]->down = t >= 0.95f && t < 1.15f;
    panel.feet[1]->down = frozen;
    panel.feet[2]->down = diving;
    if (std::abs(t - 1.0f) < 0.02f) panel.message("ON");
    if (std::abs(t - 14.8f) < 0.02f) panel.message("FREEZE");
    if (std::abs(t - 24.0f) < 0.02f) panel.message("DIVE");
}

/* -------------------------------------------------------------------------------- the drawing --- */
void spotlight(juce::Graphics &g, juce::Point<float> c, float r)
{
    juce::ColourGradient gr(juce::Colour(0x00000000), c.x, c.y, juce::Colour(0xb8000000), c.x + r * 1.9f, c.y, true);
    gr.addColour(0.45, juce::Colour(0x00000000));
    g.setGradientFill(gr);
    g.fillRect(0, 0, WV, HV);
}

void caption(juce::Graphics &g, const char *head, const char *sub, float age, bool top)
{
    if (head == nullptr) return;
    auto &F = tz_ui::Fonts::get();
    float in = sm(0.0f, 0.12f, age);
    float e0 = top ? 0.0f : (float)HV, e1 = top ? 360.0f : (float)HV - 360.0f;
    juce::ColourGradient lg(juce::Colour::fromFloatRGBA(0, 0, 0, 0.85f), 0, e0, juce::Colour::fromFloatRGBA(0, 0, 0, 0.0f), 0, e1, false);
    g.setGradientFill(lg); g.fillRect(0.0f, juce::jmin(e0, e1), (float)WV, 360.0f);
    float x = 96 + (1.0f - in) * -60.0f, y = top ? 70.0f : (float)HV - 250.0f;
    g.setColour(CYAN.withAlpha(in)); g.fillRect(x - 30, y + 18, 8.0f, sub ? 150.0f : 112.0f);
    g.setFont(F.heavy(124.0f));
    g.setColour(CYAN.withAlpha(0.35f * in)); g.drawText(head, R(x + 4, y + 3, 1700, 128), juce::Justification::centredLeft);
    g.setColour(TEXT.withAlpha(in)); g.drawText(head, R(x, y, 1700, 128), juce::Justification::centredLeft);
    if (sub) {
        g.setFont(F.code(34.0f)); g.setColour(CYAN.withAlpha(in));
        g.drawText(sub, R(x + 6, y + 128, 1700, 44), juce::Justification::centredLeft);
    }
}

/* the cut: for three frames the picture tears - rows slip sideways, the colours split, a bright line or two */
void glitch(juce::Image &frame, int seed, float k)
{
    if (k <= 0.0f) return;
    juce::Image src = frame.createCopy();
    juce::Random rnd(seed);
    juce::Image::BitmapData s(src, juce::Image::BitmapData::readOnly), d(frame, juce::Image::BitmapData::writeOnly);
    int y = 0;
    while (y < HV) {
        int h = 4 + rnd.nextInt(60);
        int shift = rnd.nextFloat() < 0.55f * k ? (int)((rnd.nextFloat() - 0.5f) * 260.0f * k) : 0;
        int split = (int)(10.0f * k);
        for (int yy = y; yy < juce::jmin(HV, y + h); yy++)
            for (int x = 0; x < WV; x++) {
                auto get = [&](int xx) { return s.getPixelColour(juce::jlimit(0, WV - 1, xx), yy); };
                auto c0 = get(x - shift), cr = get(x - shift + split), cb = get(x - shift - split);
                d.setPixelColour(x, yy, juce::Colour(cr.getRed(), c0.getGreen(), cb.getBlue()));
            }
        y += h;
    }
    juce::Graphics g(frame);
    for (int i = 0; i < 3; i++) {
        g.setColour((i % 2 ? CYAN : juce::Colours::white).withAlpha(0.5f * k));
        g.fillRect(0.0f, (float)rnd.nextInt(HV), (float)WV, 1.0f + (float)rnd.nextInt(4));
    }
}

/* a part of the panel, sharp, into a box of the frame */
void place(juce::Graphics &g, tz_ui::Panel &panel, R src, R dst)
{
    src = src.getIntersection(R(0, 0, (float)tz_ui::Panel::W, (float)tz_ui::Panel::H));
    float k = dst.getWidth() / src.getWidth();
    float k2 = dst.getHeight() / src.getHeight();
    k = juce::jmin(k, k2);
    auto img = panel.createComponentSnapshot(src.getSmallestIntegerContainer(), true, k);
    R out = R(0, 0, src.getWidth() * k, src.getHeight() * k).withCentre(dst.getCentre());
    g.drawImage(img, out, juce::RectanglePlacement::stretchToFit);
}

R toFrame(R src, R dst, juce::Point<float> p)
{
    float k = juce::jmin(dst.getWidth() / src.getWidth(), dst.getHeight() / src.getHeight());
    R out = R(0, 0, src.getWidth() * k, src.getHeight() * k).withCentre(dst.getCentre());
    return R(out.getX() + (p.x - src.getX()) * k, out.getY() + (p.y - src.getY()) * k, k, 0);
}

void endCard(juce::Graphics &g, const std::vector<juce::Image> &eras, float t)
{
    auto &F = tz_ui::Fonts::get();
    g.fillAll(juce::Colour(0xff030405));
    /* the five eras: a row, each a little later */
    const float w = 360.0f, h = w * 1120.0f / 1800.0f, gap = 12.0f;
    float x0 = (WV - 5 * w - 4 * gap) * 0.5f;
    for (int e = 0; e < 5; e++) {
        float in = sm(25.5f + 0.18f * (float)e, 25.9f + 0.18f * (float)e, t);
        if (in <= 0.0f) continue;
        R r(x0 + (w + gap) * (float)e, 150.0f + (1.0f - in) * 40.0f, w, h);
        g.setOpacity(in);
        g.drawImage(eras[(size_t)e], r, juce::RectanglePlacement::stretchToFit);
        g.setOpacity(1.0f);
        static const char *names[5] = { "KLAR", "NEON", "KONFETTI", "CHROM", "STERNSTAUB" };
        g.setFont(F.code(24.0f)); g.setColour(MUTED.brighter(0.5f).withAlpha(in));
        g.drawText(names[e], R(r.getX(), r.getBottom() + 10, w, 30), juce::Justification::centred);
    }
    float e2 = sm(26.6f, 27.3f, t);
    g.setFont(F.heavy(170.0f));
    float w1 = juce::GlyphArrangement::getStringWidth(F.heavy(170.0f), "TIME"), w3 = juce::GlyphArrangement::getStringWidth(F.heavy(170.0f), "ZONE");
    float xx = (WV - (w1 + w3)) * 0.5f, yy = 520 + (1.0f - e2) * 30.0f;
    g.setColour(TEXT.withAlpha(e2)); g.drawText("TIME", R(xx, yy, w1 + 4, 190), juce::Justification::centredLeft);
    g.setColour(CYAN.withAlpha(e2)); g.drawText("ZONE", R(xx + w1, yy, w3 + 6, 190), juce::Justification::centredLeft);
    float e3 = sm(27.2f, 27.9f, t);
    g.setFont(F.code(36.0f)); g.setColour(CYAN.withAlpha(e3));
    g.drawText("FREE REVERB PEDAL  //  FIVE ERAS  //  MORPH  //  FREEZE  //  DIVE", R(0, 735, WV, 46), juce::Justification::centred);
    g.setFont(F.heavy(42.0f)); g.setColour(TEXT.withAlpha(e3));
    g.drawText("VST3  AU  LV2  -  WIN  MAC  LINUX", R(0, 800, WV, 54), juce::Justification::centred);
    float e4 = sm(27.8f, 28.5f, t);
    g.setFont(F.code(34.0f)); g.setColour(MUTED.brighter(0.5f).withAlpha(e4));
    g.drawText("swtdr34mz-afk.github.io", R(0, 900, WV, 46), juce::Justification::centred);
}
} // namespace

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::fprintf(stderr, "tz_clip dry.wav out.wav [stills]\n"); return 1; }
    juce::StringArray stills;
    if (argc > 3) stills.addTokens(argv[3], ",", "");
    juce::WavAudioFormat wavf;
    std::unique_ptr<juce::AudioFormatReader> rd(wavf.createReaderFor(new juce::FileInputStream(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])), true));
    if (!rd) { std::fprintf(stderr, "no %s\n", argv[1]); return 1; }
    const int SR = (int)rd->sampleRate, SPF = SR / FPS;
    juce::AudioBuffer<float> dry(2, (int)rd->lengthInSamples);
    rd->read(&dry, 0, (int)rd->lengthInSamples, 0, true, true);

    TzProcessor proc;
    proc.setCurrentProgram(0);
    proc.prepareToPlay(SR, SPF);
    juce::uint32 clockMs = 1000;
    tz_ui::Panel::clock = [&clockMs] { return clockMs; };
    TzEditor ed(proc);
    auto &panel = ed.getPanel();
    panel.setTransform({});
    for (int e = 0; e < 5; e++) while (!panel.art.ready(e) || !panel.art.partsReady(e)) juce::Thread::sleep(5);
    panel.setEraNow(ERA_KLAR);
    auto plan = shots();

    const int frames = (int)(DUR * FPS);
    juce::AudioBuffer<float> all(2, frames * SPF);
    juce::AudioBuffer<float> buf(2, SPF / 3);
    juce::MidiBuffer midi;
    juce::Image frame(juce::Image::RGB, WV, HV, true, juce::SoftwareImageType());
    std::vector<unsigned char> raw((size_t)WV * HV * 3);
    std::vector<juce::Image> eraShots;
    int lastShot = -1;
    for (int f = 0; f < frames; f++) {
        float t = (float)f / FPS;
        clockMs = (juce::uint32)(t * 1000.0f) + 1000u;
        /* the sound: three blocks a frame, the knobs moved before each */
        for (int q = 0; q < 3; q++) {
            float tq = t + (float)q / (FPS * 3.0f);
            automate(proc, panel, tq);
            int n = SPF / 3, at = f * SPF + q * n;
            for (int c = 0; c < 2; c++) {
                if (at + n <= dry.getNumSamples()) buf.copyFrom(c, 0, dry, c, at, n);
                else buf.clear(c, 0, n);
            }
            proc.processBlock(buf, midi);
            for (int c = 0; c < 2; c++) all.copyFrom(c, at, buf, c, 0, n);
        }
        panel.refresh();
        /* (the end card's five eras: the pedal as it is now, in each) */
        if (eraShots.empty() && t >= 25.4f) {
            int keep = (int)std::lround(proc.value(P_ERA));
            for (int e = 0; e < 5; e++) {
                panel.setEraNow(e);
                for (int i = 0; i < 3; i++) panel.refresh();
                eraShots.push_back(panel.createComponentSnapshot(panel.getLocalBounds(), true, 0.4f));
            }
            panel.setEraNow(keep);
        }
        bool still = false;
        for (auto &st : stills) if (std::abs(st.getFloatValue() - t) < 0.5f / FPS) still = true;
        if (!stills.isEmpty() && !still) continue;

        int si = 0;
        for (int i = 0; i < (int)plan.size(); i++) if (plan[(size_t)i].t <= t + 1e-4f) si = i;
        const Shot &sh = plan[(size_t)si];
        float age = t - sh.t;
        {
            juce::Graphics g(frame);
            g.fillAll(juce::Colour(0xff030405));
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            const R whole(0, 0, (float)WV, (float)HV);
            if (sh.kind == END) {
                endCard(g, eraShots, t);
            } else if (sh.kind == SPLIT) {
                place(g, panel, sh.a, R(0, 0, 957, HV));
                place(g, panel, sh.b, R(963, 0, 957, HV));
                g.setColour(CYAN); g.fillRect(957.0f, 0.0f, 6.0f, (float)HV);
            } else {
                place(g, panel, sh.a, whole);
                if (sh.spot.x >= 0.0f) {
                    R p = toFrame(sh.a, whole, sh.spot);
                    spotlight(g, { p.getX(), p.getY() }, sh.spotR * p.getWidth());
                }
            }
            /* a soft vignette, the caption */
            juce::ColourGradient vg(juce::Colour(0x00000000), WV * 0.5f, HV * 0.5f, juce::Colour(0x70000000), 0.0f, 0.0f, true);
            vg.addColour(0.65, juce::Colour(0x00000000));
            g.setGradientFill(vg); g.fillRect(0, 0, WV, HV);
            if (sh.kind != END) caption(g, sh.head, sh.sub, age, sh.spot.y > 700.0f);
            float black = 1.0f - sm(0.0f, 0.25f, t) + sm(29.4f, 30.0f, t);
            if (black > 0.0f) { g.setColour(juce::Colour::fromFloatRGBA(0, 0, 0, juce::jlimit(0.0f, 1.0f, black))); g.fillRect(0, 0, WV, HV); }
        }
        /* the cut */
        if (si != lastShot) lastShot = si;
        int sinceCut = (int)std::floor(age * FPS + 0.01f);
        if (si > 0 && sinceCut < 3) glitch(frame, f * 7919 + 13, sinceCut == 0 ? 1.0f : sinceCut == 1 ? 0.55f : 0.2f);

        juce::Image::BitmapData bd(frame, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < HV; y++)
            for (int x = 0; x < WV; x++) {
                auto c = bd.getPixelColour(x, y);
                size_t o = ((size_t)y * WV + (size_t)x) * 3;
                raw[o] = c.getRed(); raw[o + 1] = c.getGreen(); raw[o + 2] = c.getBlue();
            }
        if (still) {
            juce::File pf = juce::File::getCurrentWorkingDirectory().getChildFile("clip-" + juce::String(t, 2) + ".png");
            pf.deleteFile();
            juce::FileOutputStream os(pf);
            juce::PNGImageFormat().writeImageToStream(frame, os);
            continue;
        }
        fwrite(raw.data(), 1, raw.size(), stdout);
        if (f % 60 == 0) std::fprintf(stderr, "frame %d / %d\n", f, frames);
    }
    fflush(stdout);
    if (!stills.isEmpty()) return 0;
    /* the sound: loud enough for a phone (into a soft limiter), -1 dBFS at most, out of and into silence */
    float pk = juce::jmax(all.getMagnitude(0, 0, all.getNumSamples()), all.getMagnitude(1, 0, all.getNumSamples()));
    if (pk > 0) all.applyGain(1.5f / pk);
    for (int c = 0; c < 2; c++) {
        float *d = all.getWritePointer(c);
        for (int i = 0; i < all.getNumSamples(); i++) d[i] = 0.89f * std::tanh(d[i] / 0.89f);
    }
    all.applyGainRamp(all.getNumSamples() - SR / 2, SR / 2, 1.0f, 0.0f);
    juce::File wf = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
    wf.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> w(wavf.createWriterFor(new juce::FileOutputStream(wf), SR, 2, 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples());
    std::fprintf(stderr, "wrote %s (peak was %.3f)\n", argv[2], pk);
    return 0;
}
