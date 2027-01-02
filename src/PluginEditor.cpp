/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "Metal.h"
#include "BinaryData.h"
#include <cmath>
#include "SwtdPicture.h"

using namespace tz_ui;
using juce::Colour;
namespace L = tz_layout;

#ifndef JucePlugin_VersionString
#define JucePlugin_VersionString "0.0.0"
#endif

namespace {
constexpr float PI = 3.14159265f;
/* the swtdr34mz colours: the logo's cyan on black, the site's text and its muted grey-green */
const Colour CYAN(0xff00f6ff), TEXT(0xffd9fbfc), MUTED(0xff9fbabc), FACE(0xff0c0f10);
/* the knobs in the layout's order, and their parameters */
const int KNOB_PARAM[L::KNOBS] = { P_DECAY, P_PREDELAY, P_TRAVEL, P_BREATHE, P_LOW, P_HIGH, P_MOD, P_MIX, P_MORPH, P_X };
const char *const ERA_TAG[L::ERAS] = { "KLAR  MODERN", "NEON  80s", "KONFETTI 90s", "CHROM  Y2K", "STERNSTAUB" };
constexpr int COLS = 21;   /* (the display's characters a line) */

const void *artData(int era, int &size)
{
    switch (era) {
    case 1: size = BinaryData::neon_jpgSize; return BinaryData::neon_jpg;
    case 2: size = BinaryData::konfetti_jpgSize; return BinaryData::konfetti_jpg;
    case 3: size = BinaryData::chrom_jpgSize; return BinaryData::chrom_jpg;
    case 4: size = BinaryData::sternstaub_jpgSize; return BinaryData::sternstaub_jpg;
    default: size = BinaryData::klar_jpgSize; return BinaryData::klar_jpg;
    }
}

/* a picture made smaller, each new pixel the true average of the ones under it (no glittering dust, no jagged lines),
   on all the cores; larger, the usual resampling */
juce::Image resize(const juce::Image &src, int w, int h)
{
    w = juce::jmax(1, w); h = juce::jmax(1, h);
    juce::Image out(juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    if (!src.isValid()) return out;
    const int sw = src.getWidth(), sh = src.getHeight();
    if (w > sw || h > sh) {
        juce::Graphics g(out);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(src, juce::Rectangle<float>(0, 0, (float)w, (float)h), juce::RectanglePlacement::stretchToFit);
        return out;
    }
    /* the weights: which source columns (rows) each new one takes, and how much of each */
    struct Span { int i0, n; std::vector<float> wt; };
    auto spans = [](int from, int to) {
        std::vector<Span> v((size_t)to);
        double s = (double)from / to;
        for (int k = 0; k < to; k++) {
            double a = k * s, b = (k + 1) * s;
            int i0 = (int)std::floor(a), i1 = juce::jmin(from, (int)std::ceil(b));
            Span sp{ i0, i1 - i0, {} };
            for (int i = i0; i < i1; i++) sp.wt.push_back((float)((juce::jmin(b, (double)i + 1) - juce::jmax(a, (double)i)) / s));
            v[(size_t)k] = std::move(sp);
        }
        return v;
    };
    auto cx = spans(sw, w), cy = spans(sh, h);
    juce::Image::BitmapData s(src, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData d(out, juce::Image::BitmapData::writeOnly);
    const bool srcRGB = src.getFormat() == juce::Image::RGB;
    auto band = [&](int y0, int y1) {
        std::vector<float> row((size_t)sw * 3);
        for (int y = y0; y < y1; y++) {
            std::fill(row.begin(), row.end(), 0.0f);
            const Span &sy = cy[(size_t)y];
            for (int j = 0; j < sy.n; j++) {
                const juce::uint8 *p = s.getLinePointer(sy.i0 + j);
                float wy = sy.wt[(size_t)j];
                for (int x = 0; x < sw; x++, p += s.pixelStride) {
                    float r, g, b;
                    if (srcRGB) { auto *px = (const juce::PixelRGB *)p; r = px->getRed(); g = px->getGreen(); b = px->getBlue(); }
                    else { auto *px = (const juce::PixelARGB *)p; r = px->getRed(); g = px->getGreen(); b = px->getBlue(); }
                    row[(size_t)x * 3] += r * wy; row[(size_t)x * 3 + 1] += g * wy; row[(size_t)x * 3 + 2] += b * wy;
                }
            }
            juce::uint8 *q = d.getLinePointer(y);
            for (int x = 0; x < w; x++, q += d.pixelStride) {
                const Span &sx = cx[(size_t)x];
                float r = 0, g = 0, b = 0;
                for (int i = 0; i < sx.n; i++) {
                    float wx = sx.wt[(size_t)i];
                    size_t k = (size_t)(sx.i0 + i) * 3;
                    r += row[k] * wx; g += row[k + 1] * wx; b += row[k + 2] * wx;
                }
                ((juce::PixelARGB *)q)->setARGB(255, (juce::uint8)juce::jlimit(0.0f, 255.0f, r + 0.5f),
                                                (juce::uint8)juce::jlimit(0.0f, 255.0f, g + 0.5f), (juce::uint8)juce::jlimit(0.0f, 255.0f, b + 0.5f));
            }
        }
    };
    int n = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    if (tz_metal::maxThreads > 0) n = juce::jmin(n, tz_metal::maxThreads);
    std::vector<std::thread> th;
    for (int i = 1; i < n; i++) th.emplace_back(band, h * i / n, h * (i + 1) / n);
    band(0, h / n);
    for (auto &t : th) t.join();
    return out;
}

juce::Colour col3(const float *c, float k = 1.0f)
{
    return juce::Colour::fromFloatRGBA(juce::jlimit(0.0f, 1.0f, c[0] * k), juce::jlimit(0.0f, 1.0f, c[1] * k), juce::jlimit(0.0f, 1.0f, c[2] * k), 1.0f);
}
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->regular = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskMedium_ttf, BinaryData::SpaceGroteskMedium_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskBold_ttf, BinaryData::SpaceGroteskBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources()
{
    Fonts::release();
    art.stop();
    tz_metal::release();
}
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(regular).withHeight(h)); }
juce::Font Fonts::heavy(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)); }
juce::Font Fonts::code(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)); }

/* -------------------------------------------------------------------------------------- art --- */
/* ----------------------------------------------------------------------- the traced parts --- */
/* the knobs and footswitches are solids traced in light (src/Metal.cpp): made once per era, kept for all windows */
namespace parts {
constexpr float SC = 2.5f;                                         /* their pixels per panel unit (as the art's) */
constexpr float FS_K = 2.0f;                                       /* the footswitch's units per its model's unit */
/* the panel's colour round them, each era (it shows in the metal) */
static const juce::uint32 UNDER[5] = { 0xff2e2e2d, 0xff2d2a2c, 0xff302e30, 0xffbcc4c6, 0xff5a3a62 };
inline juce::Colour under(int e) { return juce::Colour(UNDER[e]); }
inline float radius(int i) { return tz_layout::KNOB[0][i].r * 1.02f; }
inline float height(int i) { return 0.62f * radius(i); }
/* the knob's picture, in panel units */
inline juce::Rectangle<float> knobBox(int i)
{
    const auto &c = tz_layout::KNOB[0][i];
    const float R = radius(i), Hk = height(i);
    return { c.cx - R - 14.0f, c.cy - R - Hk * 0.5f - 6.0f, 2.0f * R + 34.0f, 2.0f * R + Hk * 0.5f + 26.0f };
}
inline juce::Rectangle<float> footBox(int i)
{
    const auto &f = tz_layout::FOOT[i];
    return { f.x - 40.0f * FS_K, f.y - 60.0f * FS_K, 88.0f * FS_K, 106.0f * FS_K };
}
/* each knob its own: the plastic's colour (as the art had it), how worn */
inline juce::Colour tint(int e, int i)
{
    static const float PLASTIC[6][3] = { { 0.93f, 0.50f, 0.64f }, { 0.40f, 0.80f, 0.70f }, { 0.96f, 0.78f, 0.32f }, { 0.60f, 0.52f, 0.88f }, { 0.28f, 0.66f, 0.76f }, { 0.95f, 0.62f, 0.40f } };
    static const float FROST[4][3] = { { 0.50f, 0.72f, 0.92f }, { 0.62f, 0.78f, 0.90f }, { 0.60f, 0.62f, 0.92f }, { 0.50f, 0.82f, 0.86f } };
    const int seed = i < 8 ? 100 + i : 300 + (i - 8);
    const int st = tz_layout::KNOB[e][i].style;
    const float *c = st == tz_layout::ST_PLASTIC ? PLASTIC[seed % 6] : st == tz_layout::ST_FROST ? FROST[seed % 4] : nullptr;
    if (c == nullptr) return juce::Colours::white;
    const float k = st == tz_layout::ST_PLASTIC ? 0.86f : 0.92f;
    return juce::Colour::fromFloatRGBA(c[0] * k, c[1] * k, c[2] * k, 1.0f);
}
inline float wear(int e, int i)
{
    static const float W[5] = { 0.45f, 0.25f, 0.3f, 0.15f, 0.2f };
    return juce::jlimit(0.0f, 1.0f, W[e] + 0.25f * (float)((i * 37 + e * 11) % 7) / 6.0f - 0.1f);
}
/* the knob turned to its value (the traced shape lit again at that angle: knurl, scratches, pattern all turn): made (takes
   its time), as made already, and the quick one while it is being turned */
#define TZ_KNOB_LOOK radius(i), e * 16 + i, wear(e, i), tz_layout::KNOB[e][i].style, tint(e, i), under(e), SC
inline juce::Image knob(int e, int i, float deg) { return tz_metal::knob(TZ_KNOB_LOOK, deg); }
inline juce::Image knobReady(int e, int i, float deg) { return tz_metal::knobReady(TZ_KNOB_LOOK, deg); }
inline juce::Image knobQuick(int e, int i, float deg) { return tz_metal::knobQuick(TZ_KNOB_LOOK, deg); }
inline juce::Image knobAny(int e, int i) { return tz_metal::knobAny(TZ_KNOB_LOOK); }
inline void knobSoon(int e, int i, float deg) { tz_metal::knobSoon(TZ_KNOB_LOOK, deg); }
#undef TZ_KNOB_LOOK
} // namespace parts

Art::Art() { worker = std::thread([this] { run(); }); }
Art::~Art() { stop(); }
void Art::stop()
{
    { std::lock_guard<std::mutex> l(lock); quit = true; }
    wake.notify_all();
    if (worker.joinable()) worker.join();
}
void Art::want(const void *window, std::vector<Item> items)
{
    { std::lock_guard<std::mutex> l(lock); auto &t = todo[window]; t.now = std::move(items); t.later.clear(); }
    wake.notify_all();
}
void Art::later(const void *window, std::vector<Item> items)
{
    { std::lock_guard<std::mutex> l(lock); todo[window].later = std::move(items); }
    wake.notify_all();
}
bool Art::busy(const void *window)
{
    std::lock_guard<std::mutex> l(lock);
    auto it = todo.find(window);
    return it != todo.end() && (it->second.making || !it->second.now.empty());
}
void Art::forget(const void *window)
{
    std::lock_guard<std::mutex> l(lock);
    todo.erase(window);
    if (todo.empty()) for (auto &i : img) i = {};      /* (no window: the big pictures go, the ones at its size stay) */
}
bool Art::ready(int era) { std::lock_guard<std::mutex> l(lock); return there[era]; }
juce::Image Art::full(int era)
{
    if (!get(era).isValid()) decode(era);
    return get(era);
}
juce::Image Art::get(int era) { std::lock_guard<std::mutex> l(lock); return img[era]; }
juce::Image Art::foot(int era, int i, bool down) { std::lock_guard<std::mutex> l(lock); return feet[era][i * 2 + (down ? 1 : 0)]; }
juce::Image Art::sized(int era, int w, int h)
{
    std::lock_guard<std::mutex> l(lock);
    for (auto &s : size) if (s.era == era && s.w == w && s.h == h) return s.img;
    return {};
}
void Art::make(const Item &item)
{
    const int e = item.era;
    if (item.kind == Item::KNOB) { parts::knob(e, item.i, item.deg); return; }
    if (item.kind == Item::SOON) { parts::knobSoon(e, item.i, item.deg); return; }
    const bool sizeMissing = item.kind == Item::SIZED && item.w > 0 && item.h > 0 && !sized(e, item.w, item.h).isValid();
    if (!ready(e)) {
        int bytes = 0;
        juce::Image f[6];
        for (int k = 0; k < 6; k++) {
            const auto name = "foot_" + juce::String(e) + juce::String(k / 2) + juce::String(k % 2) + "_png";
            if (const char *png = BinaryData::getNamedResource(name.toRawUTF8(), bytes)) f[k] = swtd::soft(juce::ImageFileFormat::loadFrom(png, (size_t)bytes));
        }
        std::lock_guard<std::mutex> l(lock);
        for (int k = 0; k < 6; k++) feet[e][k] = f[k];
        there[e] = true;
    }
    if (sizeMissing) {
        /* an era's picture is 4500 x 2800, 38 MB unpacked: unpacked only to make the one at the window's size, then let go
         * again (all five stood in memory as long as the plugin did, 190 MB). Only the section zoom shows it itself (full) */
        const bool had = get(e).isValid();
        auto made = resize(had ? get(e) : unpacked(e), item.w, item.h);
        std::lock_guard<std::mutex> l(lock);
        size.push_back({ e, item.w, item.h, made });
        if (size.size() > 6) size.erase(size.begin());
    }
}
juce::Image Art::unpacked(int era)
{
    int bytes = 0;
    const void *data = artData(era, bytes);
    auto im = swtd::soft(juce::ImageFileFormat::loadFrom(data, (size_t)bytes));
    return im.isValid() ? im : swtd::picture(juce::Image::RGB, 64, 40, true);
}
void Art::decode(int era)
{
    auto im = unpacked(era);
    std::lock_guard<std::mutex> l(lock);
    for (auto &i : img) i = {};                        /* (one at a time) */
    img[era] = im;
}
void Art::run()
{
    const int cores = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    std::unique_lock<std::mutex> l(lock);
    while (!quit) {
        const void *window = nullptr;
        Item item{ Item::PANEL };
        bool now = false;
        for (auto &t : todo)
            if (!t.second.now.empty()) {
                window = t.first; now = true;
                item = t.second.now.front(); t.second.now.erase(t.second.now.begin());
                t.second.making = true;
                break;
            }
        if (window == nullptr)
            for (auto &t : todo)
                if (!t.second.later.empty()) {
                    window = t.first;
                    item = t.second.later.front(); t.second.later.erase(t.second.later.begin());
                    break;
                }
        if (window == nullptr) { wake.wait(l); continue; }
        l.unlock();
        tz_metal::maxThreads = now ? juce::jmax(1, cores - 1) : 1;      /* (a core is left to the window and the sound) */
        make(item);
        l.lock();
        if (now)
            if (auto it = todo.find(window); it != todo.end()) it->second.making = false;
    }
}

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(TzProcessor &p, int pr, std::function<void(int)> touched) : param(pr), proc(p), onTouch(std::move(touched)) {}
float Control::value() const { return proc.value(param); }
float Control::hi() const { return tz_param_max(param); }
void Control::setValue(float v)
{
    proc.setValue(param, juce::jlimit(0.0f, hi(), v));
    if (onTouch) onTouch(param);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto menu = host->getContextMenuForParameter(proc.param(param)))
                menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
void Control::begin() { swtd::gestureBegin(proc.param(param)); if (onTouch) onTouch(param); }
void Control::end() { swtd::gestureEnd(proc.param(param)); }
bool Control::changed()
{
    float v = value();
    if (std::abs(v - drawn) < 1e-6f) return false;
    drawn = v;
    return true;
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int i, int pr) : Control(p.proc, pr, [&p](int x) { p.touched(x); }), index(i), panel(p)
{
    setBounds(parts::knobBox(i).getSmallestIntegerContainer());
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity(false);
}
bool Knob::hitTest(int x, int y)
{
    const auto &c = L::KNOB[0][index];
    const float R = parts::radius(index);
    return P2((float)x + (float)getX(), (float)y + (float)getY()).getDistanceFrom({ c.cx, c.cy - parts::height(index) * 0.3f }) < R * 1.06f;
}

/* the pointer of a knob as each era makes it */
static void pointer(juce::Graphics &g, const L::KnobCap &c, float norm, P2 off, float alpha)
{
    if (alpha < 0.01f) return;
    const float a = (-135.0f + 270.0f * norm) * PI / 180.0f;
    const P2 dir(std::sin(a), -std::cos(a)), perp(-dir.y, dir.x);
    const P2 ctr(c.capx - off.x, c.capy - off.y);
    auto stroke = [&](float r0, float r1, float w, juce::Colour col, P2 shift = {}) {
        juce::Path p;
        p.startNewSubPath(ctr + dir * r0 + shift);
        p.lineTo(ctr + dir * r1 + shift);
        g.setColour(col.withMultipliedAlpha(alpha));
        g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const float face = c.rc - c.e;
    const float w = c.big ? 5.2f : 3.8f;
    /* the lamp is up and to the left: the walls of a groove facing it catch it, the others are in shadow */
    const P2 lit = perp * (perp.x * -0.6f + perp.y * -0.8f > 0.0f ? 1.0f : -1.0f);
    switch (c.style) {
    case L::ST_CHROME:   /* a groove cut into the spun top, pink enamel in it */
        stroke(face * 0.2f, face * 0.96f, w + 1.6f, Colour(0x8c000000));
        stroke(face * 0.2f, face * 0.96f, w * 0.78f, Colour(0xfff2337f));
        stroke(face * 0.24f, face * 0.92f, 0.7f, Colour(0x66ffd0e6), -lit * (w * 0.25f));
        stroke(face * 0.22f, face * 0.95f, 0.9f, Colour(0x88ffffff), lit * (w * 0.5f + 0.5f));
        break;
    case L::ST_BLACK:    /* white paint on satin black */
        stroke(face * 0.2f, face * 0.96f, w * 0.86f, Colour(0x66000000), P2(0.6f, 0.8f));
        stroke(face * 0.2f, face * 0.96f, w * 0.78f, Colour(0xffeef0f1));
        break;
    case L::ST_PLASTIC:  /* white paint on coloured plastic */
        stroke(face * 0.2f, face * 0.96f, w * 0.86f, Colour(0x40000000), P2(0.5f, 0.7f));
        stroke(face * 0.2f, face * 0.96f, w * 0.8f, Colour(0xfff8f5ec));
        break;
    case L::ST_FROST:    /* deep blue inside the frosted plastic */
        stroke(face * 0.2f, face * 0.96f, w * 1.1f, Colour(0x30ffffff));
        stroke(face * 0.2f, face * 0.96f, w * 0.8f, Colour(0xe01b2c6e));
        break;
    default: {           /* a black enamel inlay in the pearl (silver on it could not be read) */
        const float inner = c.rc - c.e - c.r * 0.06f;
        stroke(inner * 0.32f, inner * 0.9f, 4.6f, Colour(0x50ffffff), -lit * 0.5f);
        stroke(inner * 0.32f, inner * 0.9f, 3.0f, Colour(0xff15111a));
        stroke(inner * 0.36f, inner * 0.86f, 0.7f, Colour(0x70ffffff), lit * 0.7f);
        break;
    }
    }
}

void Knob::paint(juce::Graphics &g)
{
    const float norm = value() / std::max(0.001f, hi());
    if (panel.fade < 1.0f) paintEra(g, panel.fromEra, 1.0f, hold >= 0.0f ? hold : norm);
    else hold = norm;
    paintEra(g, panel.era, panel.fade, norm);
}
/* whether it is to be painted again: it moved (the quick picture), or came to rest (the full one) */
bool Knob::turned()
{
    const auto t = juce::Time::getMillisecondCounter();
    const bool first = drawn < -50.0f;
    if (changed()) { turning = !first; turnedAt = t; return true; }
    if (turning && t - turnedAt > 220) { turning = false; return true; }
    return false;
}
/* one era's knob: the traced solid (its picture fills this component), its pointer on its top */
void Knob::paintEra(juce::Graphics &g, int e, float alpha, float norm)
{
    if (alpha < 0.01f) return;
    const float deg = -135.0f + 270.0f * norm;
    juce::Image img;
    if (Panel::clock && !turning) img = parts::knob(e, index, deg);      /* (the tests, the pictures: as it will be) */
    else if (turning) img = parts::knobQuick(e, index, deg);
    else img = parts::knobReady(e, index, deg);
    if (!img.isValid()) img = last[e];               /* (the new angle's is being made: a round thing, it hardly shows) */
    if (!img.isValid()) img = parts::knobAny(e, index);
    if (!img.isValid()) return;                      /* (a moment after the window opens) */
    last[e] = img;
    g.setOpacity(alpha);
    g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    g.setOpacity(1.0f);
    /* the pointer on the top: its centre half the knob's height up (as the eye sees it), the flat top 0.85 R round */
    L::KnobCap c = L::KNOB[e][index];
    const float R = parts::radius(index);
    c.capx = c.cx; c.capy = c.cy - parts::height(index) * 0.5f;
    c.rc = 0.85f * R; c.e = 0.0f; c.r = R;
    pointer(g, c, norm, getPosition().toFloat(), alpha);
}
void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float range = hi();
    float sens = e.mods.isShiftDown() ? 900.0f : 220.0f;
    if (panel.fade < 1.0f) { hold = -1.0f; repaint(); }
    setValue(startV - (float)e.getDistanceFromDragStartY() / sens * range);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    begin(); setValue(proc.param(param)->convertFrom0to1(proc.param(param)->getDefaultValue())); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    begin(); setValue(value() + w.deltaY * 0.05f * hi()); end();
}

/* ------------------------------------------------------------------------------- footswitch --- */
FootSwitch::FootSwitch(Panel &p, int i) : index(i), panel(p)
{
    setBounds(parts::footBox(i).getSmallestIntegerContainer());
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}
bool FootSwitch::hitTest(int x, int y)
{
    const auto &f = L::FOOT[index];
    return P2((float)x + (float)getX(), (float)y + (float)getY()).getDistanceFrom({ f.x, f.y - 20.0f }) < 54.0f;
}
/* the nickel footswitch, traced (src/Metal.cpp) - pressed, its cap goes down */
void FootSwitch::paint(juce::Graphics &g)
{
    auto draw = [&](int e, float alpha) {
        if (alpha < 0.01f) return;
        auto img = panel.art.foot(e, index, down);
        if (!img.isValid()) return;
        g.setOpacity(alpha);
        g.drawImage(img, parts::footBox(index) - getPosition().toFloat(), juce::RectanglePlacement::stretchToFit);
    };
    if (panel.fade < 1.0f) draw(panel.fromEra, 1.0f);
    draw(panel.era, panel.fade);
    g.setOpacity(1.0f);
}
static int footParam(int i) { return i == 0 ? P_BYPASS : i == 1 ? P_FREEZE : P_DIVE; }
void FootSwitch::mouseDown(const juce::MouseEvent &e)
{
    auto &proc = panel.proc;
    if (e.mods.isPopupMenu()) {
        if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *host = ed->getHostContext())
                if (auto menu = host->getContextMenuForParameter(proc.param(footParam(index))))
                    menu->showNativeMenu(ed->getMouseXYRelative());
        return;
    }
    down = true;
    repaint();
    if (index == 0) {
        auto *p = proc.param(P_BYPASS);
        swtd::gestureBegin(p); proc.setValue(P_BYPASS, proc.value(P_BYPASS) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(p);
        panel.message(proc.value(P_BYPASS) > 0.5f ? "BYPASSED - TRAILS" : "ON");
    } else if (index == 1) {
        pressedAt = Panel::now();
        holding = false;
        startTimer(25);
    } else {
        auto *p = proc.param(P_DIVE);
        swtd::gestureBegin(p); proc.setValue(P_DIVE, 1.0f);
        panel.message("DIVE");
    }
}
void FootSwitch::timerCallback()
{
    /* held a little longer than a tap: FREEZE, as long as it is held */
    if (down && !holding && Panel::now() - pressedAt > 380) {
        holding = true;
        auto &proc = panel.proc;
        swtd::gestureBegin(proc.param(P_FREEZE));
        proc.setValue(P_FREEZE, 1.0f);
        panel.message("FREEZE");
    }
    if (!down) stopTimer();
}
void FootSwitch::mouseUp(const juce::MouseEvent &e)
{
    if (!down) return;
    down = false;
    auto &proc = panel.proc;
    if (index == 1) {
        stopTimer();
        if (holding) {
            proc.setValue(P_FREEZE, 0.0f);
            swtd::gestureEnd(proc.param(P_FREEZE));
            panel.message("FREEZE OFF");
        } else if (!e.mods.isPopupMenu()) {
            auto *p = proc.param(P_SWELL);
            swtd::gestureBegin(p); proc.setValue(P_SWELL, proc.value(P_SWELL) > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(p);
            panel.message(proc.value(P_SWELL) > 0.5f ? "SWELL ON" : "SWELL OFF");
        }
        holding = false;
    } else if (index == 2) {
        proc.setValue(P_DIVE, 0.0f);
        swtd::gestureEnd(proc.param(P_DIVE));
    }
    repaint();
}

/* --------------------------------------------------------------------------------- HwButton --- */
bool HwButton::hitTest(int x, int y) { return P2((float)x, (float)y).getDistanceFrom(getLocalBounds().toFloat().getCentre()) < cap + 4.0f; }
void HwButton::paint(juce::Graphics &g)
{
    if (!down) return;
    auto c = getLocalBounds().toFloat().getCentre();
    g.setColour(Colour(0x55000000));
    g.fillEllipse(c.x - cap, c.y - cap + 0.6f, cap * 2.0f, cap * 2.0f);
}
void HwButton::mouseDown(const juce::MouseEvent &e) { down = true; repaint(); if (onPress) onPress(e); }
void HwButton::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* -------------------------------------------------------------------------------- era switch --- */
EraSwitch::EraSwitch(Panel &p) : panel(p)
{
    const auto &s = L::ERA_SWITCH;
    setBounds(juce::Rectangle<float>(s.x - 140.0f, s.y - 104.0f, 356.0f, 148.0f).getSmallestIntegerContainer());
    setTitle("ERA");
}
int EraSwitch::at(P2 p) const
{
    p += getPosition().toFloat();
    const auto &s = L::ERA_SWITCH;
    if (p.getDistanceFrom({ s.x, s.y }) < s.r + 6.0f) return -2;   /* (the knob itself: one on) */
    /* the names: left of the left dots, above the top one, right of the right ones */
    static const float w[L::ERAS] = { 53, 53, 106, 66, 132 };             /* (as printed: tools/art/tz_art.py) */
    for (int k = 0; k < L::ERAS; k++) {
        const P2 d(L::ERA_DOT[k].x, L::ERA_DOT[k].y);
        const auto name = k == 2 ? juce::Rectangle<float>(d.x - w[k] * 0.5f, d.y - 36.0f, w[k], 40.0f)
                                 : juce::Rectangle<float>(k < 2 ? d.x - 14.0f - w[k] : d.x - 4.0f, d.y - 24.0f, w[k] + 18.0f, 32.0f)
                                       .translated(0.0f, k == 0 || k == 4 ? 8.0f : 0.0f);
        if (name.expanded(6.0f, 4.0f).contains(p)) return k;
    }
    return -1;
}
bool EraSwitch::hitTest(int x, int y) { return at({ (float)x, (float)y }) != -1; }
void EraSwitch::mouseMove(const juce::MouseEvent &e)
{
    setMouseCursor(at(e.position) != -1 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void EraSwitch::mouseDown(const juce::MouseEvent &e)
{
    auto &proc = panel.proc;
    if (e.mods.isPopupMenu()) {
        if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *host = ed->getHostContext())
                if (auto menu = host->getContextMenuForParameter(proc.param(P_ERA)))
                    menu->showNativeMenu(ed->getMouseXYRelative());
        return;
    }
    int k = at(e.position);
    if (k == -1) return;
    if (k == -2) k = ((int)std::lround(proc.value(P_ERA)) + 1) % L::ERAS;
    proc.chooseEra(k);
    panel.touched(P_ERA);
}
void EraSwitch::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    auto &proc = panel.proc;
    int k = (int)std::lround(proc.value(P_ERA)) + (swtd::wheelSteps(this, w));
    proc.chooseEra(k);
    panel.touched(P_ERA);
}

/* ---------------------------------------------------------------------------------- display --- */
void Display::paint(juce::Graphics &g)
{
    if (panel.fade < 1.0f) paintEra(g, panel.fromEra, 1.0f - panel.fade);
    paintEra(g, panel.era, panel.fade);
}
void Display::paintEra(juce::Graphics &g, int era, float alpha)
{
    if (alpha < 0.01f) return;
    auto &f = Fonts::get();
    const auto font = f.code(30.0f).withExtraKerningFactor(0.04f);
    const float w = (float)getWidth();
    auto tag = juce::String(ERA_TAG[era]);
    juce::String l1 = tag.paddedRight(' ', COLS - line1.length()) + line1;
    juce::String texts[2] = { l1, line2 };
    juce::Path path;
    for (int i = 0; i < 2; i++) {
        juce::GlyphArrangement ga;
        ga.addLineOfText(font, texts[i], 22.0f, 32.0f + 40.0f * (float)i + 30.0f * 0.36f);
        ga.createPath(path);
    }
    const auto c = col3(L::DISPLAY_COL[era]);
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(getLocalBounds().reduced(9));
    switch (era) {
    case ERA_KONFETTI: {   /* a rack's LCD: the segments dark on the backlight, their shadow behind them */
        g.setColour(Colour(0x30000000).withMultipliedAlpha(alpha));
        g.fillPath(path, juce::AffineTransform::translation(1.8f, 1.8f));
        g.setColour(Colour(0xe01c2406).withMultipliedAlpha(alpha));
        g.fillPath(path);
        break;
    }
    case ERA_CHROM: {      /* glassy, the colours split, a row slipping now and then */
        juce::Random rnd((juce::int64)glitchSeed);
        auto draw = [&](juce::AffineTransform t) {
            juce::DropShadow(Colour(0xff6d8cff).withAlpha(0.45f * alpha), 9, {}).drawForPath(g, path.createPathWithRoundedCorners(0.0f));
            g.setColour(Colour(0xffff3070).withAlpha(0.45f * alpha)); g.fillPath(path, t.translated(2.4f, 0.0f));
            g.setColour(Colour(0xff30a0ff).withAlpha(0.55f * alpha)); g.fillPath(path, t.translated(-2.4f, 0.0f));
            g.setColour(Colour(0xffdde8ff).withAlpha(alpha)); g.fillPath(path, t);
        };
        draw({});
        if (glitchSeed != 0)
            for (int k = 0; k < 3; k++) {
                float y = 16.0f + rnd.nextFloat() * ((float)getHeight() - 32.0f), h = 2.0f + rnd.nextFloat() * 6.0f;
                juce::Graphics::ScopedSaveState s2(g);
                g.reduceClipRegion(juce::Rectangle<float>(0, y, w, h).getSmallestIntegerContainer());
                g.setColour(Colour(0xff020306)); g.fillRect(0.0f, y, w, h);
                draw(juce::AffineTransform::translation((rnd.nextFloat() - 0.5f) * 30.0f, 0.0f));
            }
        g.setColour(Colour(0x22000000).withMultipliedAlpha(alpha));
        for (float y = 9.0f; y < (float)getHeight(); y += 3.0f) g.fillRect(0.0f, y, w, 1.2f);
        break;
    }
    case ERA_STERNSTAUB:   /* soft, a glow round it */
        juce::DropShadow(Colour(0xffc8a0ff).withAlpha(0.55f * alpha), 12, {}).drawForPath(g, path);
        g.setColour(Colour(0xfff1eaff).withAlpha(alpha));
        g.fillPath(path);
        break;
    default:               /* a VFD: the glow, the glyphs, the mesh in front of them */
        juce::DropShadow(c.withAlpha(0.6f * alpha), 9, {}).drawForPath(g, path);
        g.setColour(c.interpolatedWith(juce::Colours::white, 0.25f).withAlpha(alpha));
        g.fillPath(path);
        g.setColour(Colour(0x60000000).withMultipliedAlpha(alpha));
        for (float y = 10.5f; y < (float)getHeight(); y += 3.0f) g.fillRect(0.0f, y, w, 0.9f);
        for (float x = 10.5f; x < w; x += 3.0f) g.fillRect(x, 0.0f, 0.9f, (float)getHeight());
        break;
    }
}

/* ------------------------------------------------------------------------------------ panel --- */
std::function<juce::uint32()> Panel::clock;

Panel::Panel(TzProcessor &p, Art &a) : proc(p), art(a), display(*this), eraSwitch(*this)
{
    setSize(W, H);
    setOpaque(true);
    era = fromEra = (int)std::lround(proc.value(P_ERA));
    for (int i = 0; i < L::KNOBS; i++) {
        auto k = std::make_unique<Knob>(*this, i, KNOB_PARAM[i]);
        knobs.push_back(k.get());
        addAndMakeVisible(*k);
        owned.push_back(std::move(k));
    }
    for (int i = 0; i < 3; i++) {
        auto f = std::make_unique<FootSwitch>(*this, i);
        feet.push_back(f.get());
        addAndMakeVisible(*f);
        owned.push_back(std::move(f));
    }
    auto button = [this](const L::Spot &s, std::function<void(const juce::MouseEvent &)> fn) {
        auto b = std::make_unique<HwButton>(s.r);
        b->setBounds(juce::Rectangle<float>(s.x - s.r - 4.0f, s.y - s.r - 4.0f, s.r * 2.0f + 8.0f, s.r * 2.0f + 8.0f).getSmallestIntegerContainer());
        b->onPress = std::move(fn);
        b->setMouseCursor(juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible(*b);
        owned.push_back(std::move(b));
    };
    button(L::BUTTON[0], [this](const juce::MouseEvent &) { stepPreset(-1); });
    button(L::BUTTON[1], [this](const juce::MouseEvent &) { stepPreset(1); });
    button(L::BUTTON[2], [this](const juce::MouseEvent &) { savePreset(); });
    button(L::STUDIO, [this](const juce::MouseEvent &) { if (onStudio) onStudio(); });
    const auto &d = L::DISPLAY;
    display.setBounds(juce::Rectangle<float>(d.x, d.y, d.w, d.h).getSmallestIntegerContainer());
    display.onClick = [this](const juce::MouseEvent &) { showPresetMenu(); };
    addAndMakeVisible(display);
    addAndMakeVisible(eraSwitch);
    kofi.setBounds(juce::Rectangle<int>(34, 34).withCentre(juce::Point<int>(1382, (int)L::STUDIO.y)));
    addAndMakeVisible(kofi);
    updateDisplay();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); art.forget(this); }

void Panel::setEraNow(int e)
{
    era = fromEra = juce::jlimit(0, L::ERAS - 1, e);
    fade = 1.0f;
    for (auto &item : itemsFor(era)) art.make(item);
    for (auto *k : knobs) k->settle();
    repaintAll();
}
void Panel::repaintAll()
{
    repaint();
    for (auto *k : knobs) k->repaint();
    for (auto *f : feet) f->repaint();
    display.repaint();
}

float Panel::degreesIn(int e, int i) const
{
    auto *k = knobs[(size_t)i];
    return k->degrees(e != era && KNOB_PARAM[i] == P_X ? proc.eraX[(size_t)e].load() : k->value());
}
std::vector<Art::Item> Panel::itemsFor(int e) const
{
    std::vector<Art::Item> v;
    v.push_back({ Art::Item::PANEL, e });
    if (wantW > 0) v.push_back({ Art::Item::SIZED, e, 0, 0.0f, wantW, wantH });
    if (!clock) for (int i = 0; i < L::KNOBS; i++) v.push_back({ Art::Item::SOON, e, i, degreesIn(e, i) });
    for (int i = 0; i < L::KNOBS; i++) v.push_back({ Art::Item::KNOB, e, i, degreesIn(e, i) });
    return v;
}
bool Panel::enough(int e)
{
    if (!art.ready(e) || (wantW > 0 && !art.sized(e, wantW, wantH).isValid())) return false;
    for (int i = 0; i < L::KNOBS; i++) if (!parts::knobAny(e, i).isValid()) return false;
    return true;
}
std::vector<int> Panel::asking() const
{
    std::vector<int> v{ era, wantW, wantH };
    for (int i = 0; i < L::KNOBS; i++) v.push_back((int)std::lround(degreesIn(era, i) * 2.0f));
    return v;
}
/* the era shown (or on its way), at this size, with the knobs where they are: asked for when that changed and rests. Then,
   nobody waiting, the other eras too, so a switch finds them there */
void Panel::needs()
{
    const bool anotherEra = asked.empty() || asked[0] != era;
    bool rests = true;
    for (auto *k : knobs) if (k->isTurning()) rests = false;
    if (anotherEra || (rests && fade >= 1.0f)) {
        auto a = asking();
        if (a != asked) {
            asked = a;
            othersAsked = false;
            if (clock) { for (auto &item : itemsFor(era)) art.make(item); repaintAll(); }
            else { art.want(this, itemsFor(era)); waiting = true; }
        }
    }
    if (waiting && !art.busy(this)) { waiting = false; askedAt = now(); repaintAll(); }
    if (!waiting && !othersAsked && !clock && fade >= 1.0f && rests && wantW > 0 && now() - askedAt > 700) {
        othersAsked = true;
        std::vector<Art::Item> v;
        for (int k = 1; k < L::ERAS; k++) for (auto &item : itemsFor((era + k) % L::ERAS)) v.push_back(item);
        art.later(this, v);
    }
}

void Panel::moved() { movedAt = now(); }

void Panel::touched(int index)
{
    lastTouched = index;
    touchedAt = now();
    updateDisplay();
}
void Panel::message(const juce::String &m)
{
    msg = m;
    messageAt = now();
    updateDisplay();
}

juce::Image &Panel::cached(int e, int w, int h)
{
    /* (a slot of its own: the one it has, else the one the other era shown is not in) */
    int other = fade < 1.0f ? (e == era ? fromEra : era) : -1;
    Cache *slot = nullptr;
    for (auto &c : cache) if (c.era == e) slot = &c;
    if (slot == nullptr)
        for (auto &c : cache) if (c.era != other) { slot = &c; break; }
    if (slot == nullptr) slot = &cache[0];
    const bool moving = sharp.moving || now() - movedAt < 250;
    if (slot->era == e && slot->img.isValid() && (moving || (slot->img.getWidth() == w && slot->img.getHeight() == h)))
        return slot->img;
    if (slot->era != e && !waiting && art.get(e).isValid()) art.make({ Art::Item::SIZED, e, 0, 0.0f, w, h });   /* (nothing to show meanwhile) */
    if (clock) art.make({ Art::Item::SIZED, e, 0, 0.0f, w, h });
    auto made = art.sized(e, w, h);
    if (!made.isValid()) {                               /* (on its way: the one it has, stretched) */
        static juce::Image none;
        return slot->era == e ? slot->img : none;
    }
    slot->img = made;
    slot->era = e;
    return slot->img;
}

void Panel::paintPicture(juce::Graphics &g, float)
{
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    const juce::Rectangle<float> all(0, 0, (float)W, (float)H);
    if (fade < 1.0f) {
        auto a = art.sized(fromEra, wantW, wantH);      /* (half a second of fading: the one at hand will do) */
        if (a.isValid()) { g.setOpacity(1.0f); g.drawImage(a, all, juce::RectanglePlacement::stretchToFit); }
    }
    auto b = art.full(era);
    if (b.isValid()) { g.setOpacity(fade); g.drawImage(b, all, juce::RectanglePlacement::stretchToFit); }
    g.setOpacity(1.0f);
}

void Panel::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float want = sharp.full(density);
    const int pw = juce::jmax(16, (int)std::lround((float)W * want)), ph = juce::jmax(10, (int)std::lround((float)H * want));
    const juce::Rectangle<float> all(0, 0, (float)W, (float)H);
    if (wantW == 0 || (!sharp.moving && now() - movedAt >= 250)) { wantW = pw; wantH = ph; }
    g.fillAll(FACE);
    g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
    if (fade < 1.0f) {
        auto &a = cached(fromEra, pw, ph);
        if (a.isValid()) { g.setOpacity(1.0f); g.drawImage(a, all, juce::RectanglePlacement::stretchToFit); }
    }
    auto &b = cached(era, pw, ph);
    if (b.isValid()) { g.setOpacity(fade); g.drawImage(b, all, juce::RectanglePlacement::stretchToFit); }
    g.setOpacity(1.0f);
    sharp.draw(g, density, want, [this](juce::Graphics &zg, float zd) { paintPicture(zg, zd); });
    paintLeds(g);
}

/* the LEDs lit: the lens glowing from inside, its light on the panel round it */
void Panel::paintLeds(juce::Graphics &g)
{
    for (int i = 0; i < 5; i++) {
        float lv = ledLevel[i];
        if (lv < 0.01f) continue;
        const auto &s = L::LED[i];
        auto c = col3(L::LED_COL[era][i]);
        if (fade < 1.0f) c = col3(L::LED_COL[fromEra][i]).interpolatedWith(c, fade);
        juce::ColourGradient halo(c.withAlpha(0.42f * lv), s.x, s.y, c.withAlpha(0.0f), s.x + 26.0f, s.y, true);
        g.setGradientFill(halo);
        g.fillEllipse(s.x - 26.0f, s.y - 26.0f, 52.0f, 52.0f);
        juce::ColourGradient lens(juce::Colours::white.withAlpha(0.95f * lv), s.x - 1.0f, s.y - 1.0f, c.withAlpha(0.85f * lv), s.x + s.r, s.y, true);
        lens.addColour(0.45, c.brighter(0.4f).withAlpha(0.95f * lv));
        g.setGradientFill(lens);
        g.fillEllipse(s.x - s.r, s.y - s.r, s.r * 2.0f, s.r * 2.0f);
    }
}

void Panel::timerCallback()
{
    if (int p = watch.poll(proc); p >= 0 && p < TZ_NPARAM) touched(p);
    /* the era: when the switch turns, the old pedal fades into the new one (when the new one's picture is there) */
    int target = juce::jlimit(0, L::ERAS - 1, (int)std::lround(proc.value(P_ERA)));
    if (target != era) {
        fromEra = fade >= 0.5f ? era : fromEra;
        era = target;
        fade = 0.0f;
        fadeStart = 0;
        updateDisplay();
    }
    if (fade >= 1.0f) {
        std::vector<Knob *> jumped;
        for (auto *k : knobs) if (k->turned()) { k->repaint(); if (k->isTurning()) jumped.push_back(k); }
        if (jumped.size() > 3) for (auto *k : jumped) k->settle();        /* (a preset: they jump) */
    }
    needs();
    if (fade < 1.0f && (fadeStart != 0 || !waiting || enough(era))) {   /* (until the new one can be shown the old one stays) */
        if (fadeStart == 0) fadeStart = now();
        float t = juce::jlimit(0.0f, 1.0f, (float)(now() - fadeStart) / 500.0f);
        fade = t * t * (3.0f - 2.0f * t);
        if (t >= 1.0f) { fade = 1.0f; for (auto *k : knobs) k->settle(); }
        repaintAll();
    }
    /* resized and now at rest: the pictures sharp again */
    if (movedAt != 0 && now() - movedAt > 260) { movedAt = 0; repaint(); }
    /* the LEDs */
    auto db = [](float l) { return juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(l + 1e-6f) + 48.0f) / 48.0f); };
    float tgt[5] = { db(proc.inLevel.load()), db(proc.outLevel.load()),
                     proc.value(P_BYPASS) > 0.5f ? 0.0f : 1.0f,
                     proc.freeze.load() > 0.5f || proc.value(P_FREEZE) > 0.5f ? 1.0f : proc.value(P_SWELL) > 0.5f ? 0.45f : 0.0f,
                     proc.value(P_DIVE) > 0.5f || proc.diveSpeed.load() < 0.999f ? 1.0f : 0.0f };
    for (int i = 0; i < 5; i++) {
        float nv = ledLevel[i] + (tgt[i] - ledLevel[i]) * (tgt[i] > ledLevel[i] ? 0.6f : 0.25f);
        if (std::abs(nv - ledLevel[i]) > 0.004f || (tgt[i] <= 0.0f && ledLevel[i] > 0.0f)) {
            ledLevel[i] = std::abs(nv - tgt[i]) < 0.004f ? tgt[i] : nv;
            const auto &s = L::LED[i];
            repaint(juce::Rectangle<float>(s.x - 28.0f, s.y - 28.0f, 56.0f, 56.0f).getSmallestIntegerContainer());
        }
    }
    /* the display: CHROM's glitching rows */
    auto oldSeed = display.glitchSeed;
    if (era == ERA_CHROM && proc.value(P_X) > 0.02f && juce::Random::getSystemRandom().nextFloat() < 0.06f + 0.2f * proc.value(P_X))
        display.glitchSeed = (juce::uint32)juce::Random::getSystemRandom().nextInt(1 << 30) | 1u;
    else if (display.glitchSeed != 0 && juce::Random::getSystemRandom().nextFloat() < 0.5f)
        display.glitchSeed = 0;
    if (oldSeed != display.glitchSeed) display.repaint();
    updateDisplay();
}

/* -------------------------------------------------------------------------------- presets --- */
void Panel::stepPreset(int d)
{
    int n = proc.getNumPrograms();
    int p = (proc.getCurrentProgram() + d + n) % n;
    proc.setCurrentProgram(p);
    message(proc.getProgramName(p));
}
void Panel::showPresetMenu()
{
    juce::PopupMenu m;
    for (int e = 0; e < L::ERAS; e++) {
        juce::PopupMenu sub;
        const char *name = tz_param_info(P_ERA)->choice[e];
        for (int i = 0; i < TZ_NPRESETS; i++)
            if (juce::String(TZ_PRESETS[i].group) == name) sub.addItem(1 + i, TZ_PRESETS[i].name, true, proc.getCurrentProgram() == i);
        m.addSubMenu(name, sub);
    }
    if (!proc.userPresets.empty()) {
        juce::PopupMenu us;
        for (size_t i = 0; i < proc.userPresets.size(); i++)
            us.addItem(1 + TZ_NPRESETS + (int)i, proc.userPresets[i].name, true, proc.getCurrentProgram() == TZ_NPRESETS + (int)i);
        m.addSubMenu("YOURS", us);
    }
    m.addSeparator();
    m.addItem(1000, "Save as ...");
    m.addItem(1001, "Import presets ...");
    m.addItem(1002, "Open the preset folder");
    m.addItem(1003, "Look again (the folder)");
    /* (the menu at the size menus have, however small the window: a menu takes its target's scale, and the display's is the
       window's. So its target is the editor - which has only the host's HiDPI scale - and its place the display) */
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(menuTarget()).withTargetScreenArea(display.getScreenBounds()), [this](int r) {
        if (r > 0 && r < 1000) { proc.setCurrentProgram(r - 1); message(proc.getProgramName(r - 1)); }
        if (r == 1000) savePreset();
        if (r == 1001) {
            chooser = std::make_unique<juce::FileChooser>("Import TIMEZONE presets", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.tzp");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                                 [this](const juce::FileChooser &fc) {
                                     auto files = fc.getResults();
                                     if (files.isEmpty()) return;
                                     int p = proc.importPresets(files);
                                     if (p >= 0) { proc.setCurrentProgram(p); message("IMPORTED " + proc.getProgramName(p)); }
                                     else message("NOTHING TO IMPORT");
                                 });
        }
        if (r == 1002) { TzProcessor::presetFolder().createDirectory(); TzProcessor::presetFolder().startAsProcess(); }
        if (r == 1003) { proc.loadUserPresets(); message(juce::String((int)proc.userPresets.size()) + " OF YOURS"); }
    });
}
void Panel::savePreset()
{
    auto *w = new juce::AlertWindow("Save preset", "A name for it (18 letters):", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.getProgramName(proc.getCurrentProgram()));
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Component> open(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, open](int res) {
        if (open == nullptr) return;   /* (the window was closed while the dialog was open) */
        if (res == 1) {
            int p = proc.savePreset(w->getTextEditorContents("name"));
            message(p >= 0 ? "SAVED " + proc.getProgramName(p) : "COULD NOT SAVE");
        }
    }), true);
}

void Panel::updateDisplay()
{
    auto t = now();
    int p = proc.getCurrentProgram();
    juce::String l1 = p < TZ_NPRESETS ? "P" + juce::String(p + 1).paddedLeft('0', 2) : "U" + juce::String(p - TZ_NPRESETS + 1).paddedLeft('0', 2);
    juce::String l2;
    auto pair = [](juce::String a, juce::String b) { return a.substring(0, COLS - 1 - b.length()).paddedRight(' ', COLS - b.length()) + b; };
    if (msg.isNotEmpty() && t - messageAt < 1800) l2 = msg.substring(0, COLS);
    else if (lastTouched >= 0 && t - touchedAt < 2200) {
        juce::String n = tzParamName(lastTouched);
        if (lastTouched == P_X) { char x[24]; tz_x_name(era, x, (int)sizeof x); n = juce::String(x); }
        l2 = pair(n, tzValueText(lastTouched, proc.value(lastTouched)));
    } else if (proc.value(P_BYPASS) > 0.5f) l2 = "BYPASSED - TRAILS";
    else if (proc.freeze.load() > 0.5f) l2 = "FROZEN";
    else if (proc.value(P_DIVE) > 0.5f) l2 = "DIVE";
    else l2 = pair(proc.getProgramName(p), juce::String((int)std::lround(proc.value(P_MIX) * 100.0f)) + "%");
    if (l1 != display.line1 || l2 != display.line2) {
        display.line1 = l1;
        display.line2 = l2;
        display.repaint();
    }
}

std::vector<szoom::Section> Panel::zoomSections() const
{
    auto box = [](const L::Box &b) { return juce::Rectangle<float>(b.x - 2.0f, b.y, b.w + 24.0f, b.h); };
    return {
        { { 112.0f, 302.0f, 436.0f, 450.0f }, box(L::TAB_SPACE) },
        { { 735.0f, 292.0f, 330.0f, 492.0f }, box(L::TAB_MORPH) },
        { { 1252.0f, 302.0f, 436.0f, 450.0f }, box(L::TAB_TONE) },
    };
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> Panel::parts() const
{
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    for (auto *k : knobs) {
        const auto &c = L::KNOB[0][k->index];
        const float R = parts::radius(k->index), Hk = parts::height(k->index);
        v.push_back({ "knob " + tzParamName(k->param), juce::Rectangle<float>(c.cx - R, c.cy - R - Hk * 0.5f, 2.0f * R, 2.0f * R + Hk * 0.5f) });
    }
    const char *fn[3] = { "BYPASS", "SWELL / FREEZE", "DIVE" };
    for (int i = 0; i < 3; i++) v.push_back({ juce::String("footswitch ") + fn[i], juce::Rectangle<float>(L::FOOT[i].x - 50.0f, L::FOOT[i].y - 63.0f, 100.0f, 113.0f) });
    const char *bn[3] = { "PREV", "NEXT", "SAVE" };
    for (int i = 0; i < 3; i++) { auto &b = L::BUTTON[i]; v.push_back({ juce::String("button ") + bn[i], { b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f } }); }
    v.push_back({ "button STUDIO", { L::STUDIO.x - L::STUDIO.r, L::STUDIO.y - L::STUDIO.r, L::STUDIO.r * 2.0f, L::STUDIO.r * 2.0f } });
    for (int i = 0; i < 5; i++) v.push_back({ "led " + juce::String(i), { L::LED[i].x - 12.0f, L::LED[i].y - 12.0f, 24.0f, 24.0f } });
    v.push_back({ "display", display.getBounds().toFloat() });
    v.push_back({ "ko-fi", kofi.getBounds().toFloat() });
    v.push_back({ "era switch", { L::ERA_SWITCH.x - L::ERA_SWITCH.r, L::ERA_SWITCH.y - L::ERA_SWITCH.r, L::ERA_SWITCH.r * 2.0f, L::ERA_SWITCH.r * 2.0f } });
    return v;
}

/* ----------------------------------------------------------------------------------- studio --- */
void Fader::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(Colour(0xff050707)); g.fillRoundedRectangle(r, 6.0f);
    g.setColour(Colour(0xff233033)); g.drawRoundedRectangle(r, 6.0f, 1.4f);
    float norm = value() / std::max(0.001f, hi());
    auto fill = r.reduced(3.0f).withWidth((r.getWidth() - 6.0f) * norm);
    juce::ColourGradient cg(CYAN.withAlpha(0.35f), fill.getX(), 0, CYAN.withAlpha(0.85f), fill.getRight(), 0, false);
    g.setGradientFill(cg); g.fillRoundedRectangle(fill, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.fillRect(juce::Rectangle<float>(fill.getRight() - 1.5f, r.getY() + 3.0f, 3.0f, r.getHeight() - 6.0f));
    auto txt = tzValueText(param, value());
    if (param == P_X) txt = juce::String((int)std::lround(value() * 100.0f)) + " %";
    g.setFont(Fonts::get().code(31.0f));
    g.setColour(TEXT);
    g.drawText(txt, r.reduced(12.0f, 0.0f), juce::Justification::centredRight);
}
void Fader::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    startV = value();
    begin();
    if (!e.mods.isShiftDown()) setValue(juce::jlimit(0.0f, 1.0f, (e.position.x - 4.0f) / ((float)getWidth() - 8.0f)) * hi());
    startV = value();
}
void Fader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float sens = e.mods.isShiftDown() ? 4.0f : 1.0f;
    setValue(startV + (float)e.getDistanceFromDragStartX() / ((float)getWidth() - 8.0f) / sens * hi());
}
void Fader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Fader::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    begin(); setValue(proc.param(param)->convertFrom0to1(proc.param(param)->getDefaultValue())); end();
}
void Fader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) { begin(); setValue(value() + w.deltaY * 0.05f * hi()); end(); }

/* the buttons' names, the lettering as large as the row allows, and where each button ends: a long name gets a wider button */
Choice::Row Choice::row() const
{
    const tz_param_t *d = tz_param_info(param);
    Row o; const int n = d->kind == PK_CHOICE ? d->count : 2;
    for (int i = 0; i < n; i++) o.names.add(d->kind == PK_CHOICE ? juce::String(d->choice[i]) : juce::String(i ? "ON" : "OFF"));
    const float w = (float)getWidth() - 2.0f, air = 24.0f;
    auto wide = [](const juce::String &t, float h) { return juce::GlyphArrangement::getStringWidth(Fonts::get().heavy(h), t); };
    float sum = 0.0f;
    for (o.height = 33.0f; ; o.height -= 0.5f) {
        sum = 0.0f; for (auto &t : o.names) sum += wide(t, o.height) + air;
        if (sum <= w || o.height <= 20.0f) break;
    }
    const float spare = (w - sum) / (float)n; float x = 1.0f;
    bool even = true; for (auto &t : o.names) if (wide(t, o.height) + air > w / (float)n) even = false;
    for (auto &t : o.names) { x += even ? w / (float)n : wide(t, o.height) + air + spare; o.ends.push_back(x); }
    return o;
}
void Choice::paint(juce::Graphics &g)
{
    const Row o = row();
    const int n = o.names.size(), sel = (int)std::lround(value());
    const auto r = getLocalBounds().toFloat().reduced(1.0f);
    for (int i = 0; i < n; i++) {
        const float x0 = i ? o.ends[(size_t)i - 1] : r.getX();
        auto s = juce::Rectangle<float>(x0, r.getY(), o.ends[(size_t)i] - x0, r.getHeight()).reduced(2.0f, 0.0f);
        bool on = i == sel;
        g.setColour(on ? CYAN.withAlpha(0.85f) : Colour(0xff050707)); g.fillRoundedRectangle(s, 6.0f);
        g.setColour(on ? CYAN : Colour(0xff233033)); g.drawRoundedRectangle(s, 6.0f, 1.4f);
        g.setColour(on ? Colour(0xff031012) : TEXT.withAlpha(0.8f));
        g.setFont(Fonts::get().heavy(o.height));
        g.drawText(o.names[i], s, juce::Justification::centred, false);
    }
}
int Choice::at(float x) const
{
    const Row o = row();
    for (size_t i = 0; i + 1 < o.ends.size(); i++) if (x < o.ends[i]) return (int)i;
    return (int)o.ends.size() - 1;
}
void Choice::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    const int i = at(e.position.x);
    if (param == P_ERA) { proc.chooseEra(i); if (onTouch) onTouch(param); return; }
    begin(); setValue((float)i); end();
}

namespace {
struct Row { int param; int kind; };   /* kind: 0 fader, 1 choice */
const Row COL_A[] = { { P_MORPH, 0 }, { P_TRAVEL, 0 }, { P_BREATHE, 0 }, { P_DECAY, 0 }, { P_PREDELAY, 0 }, { P_ECHO, 0 }, { P_MOD, 0 }, { P_WAVE, 1 } };
const Row COL_B[] = { { P_LOW, 0 }, { P_HIGH, 0 }, { P_X, 0 }, { P_MIX, 0 }, { P_WIDTH, 0 }, { P_SWELL_TIME, 0 }, { P_ERA, 1 } };
const int SWITCHES[] = { P_SWELL, P_FREEZE, P_DIVE, P_BYPASS };
constexpr float ROW0 = 156.0f, ROWH = 97.0f, LABEL = 38.0f, CTRL = 46.0f, XA = 80.0f, XB = 940.0f, CW = 780.0f;
}

StudioView::StudioView(TzProcessor &p) : proc(p)
{
    setSize(W, H);
    setOpaque(true);
    auto touched = [this](int) { repaint(); };
    auto add = [&](const Row &r, float x, float y) {
        std::unique_ptr<Control> c;
        if (r.kind == 0) c = std::make_unique<Fader>(proc, r.param, touched);
        else c = std::make_unique<Choice>(proc, r.param, touched);
        c->setBounds(juce::Rectangle<float>(x, y + LABEL, CW, CTRL).toNearestInt());
        addAndMakeVisible(*c);
        controls.push_back(std::move(c));
    };
    for (size_t i = 0; i < std::size(COL_A); i++) add(COL_A[i], XA, ROW0 + ROWH * (float)i);
    for (size_t i = 0; i < std::size(COL_B); i++) add(COL_B[i], XB, ROW0 + ROWH * (float)i);
    for (int i = 0; i < 4; i++) {
        auto c = std::make_unique<Choice>(proc, SWITCHES[i], touched);
        c->setBounds(juce::Rectangle<float>(XA + (float)i * 420.0f, ROW0 + ROWH * 8.0f + LABEL, 380.0f, CTRL).toNearestInt());
        addAndMakeVisible(*c);
        controls.push_back(std::move(c));
    }
    pedalBox = { 1390.0f, 52.0f, 330.0f, 66.0f };
    pedal.setBounds(pedalBox.toNearestInt());
    pedal.onPress = [this](const juce::MouseEvent &) { if (onPedal) onPedal(); };
    pedal.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible(pedal);
    startTimerHz(20);
}

void StudioView::timerCallback()
{
    bool any = false;
    for (auto &c : controls) if (c->changed()) { c->repaint(); any = true; }
    if (any) repaint(juce::Rectangle<int>(0, (int)ROW0, W, (int)(ROWH * 8.0f)));
}

void StudioView::paint(juce::Graphics &g)
{
    auto &f = Fonts::get();
    juce::ColourGradient bg(Colour(0xff0d1112), 0, 0, Colour(0xff050707), 0, (float)H, false);
    g.setGradientFill(bg); g.fillAll();
    g.setColour(Colour(0xff1a2426)); g.drawRoundedRectangle(24.0f, 24.0f, (float)W - 48.0f, (float)H - 48.0f, 18.0f, 2.0f);
    g.setColour(CYAN); g.setFont(f.heavy(54.0f));
    g.drawText("TIMEZONE", 78, 46, 600, 70, juce::Justification::centredLeft);
    g.setColour(MUTED); g.setFont(f.code(22.0f));
    g.drawText(juce::String("STUDIO VIEW  //  EVERY PARAMETER  //  V") + JucePlugin_VersionString, 80, 110, 1000, 30, juce::Justification::centredLeft);
    /* the way back */
    g.setColour(Colour(0xff050707)); g.fillRoundedRectangle(pedalBox, 10.0f);
    g.setColour(CYAN); g.drawRoundedRectangle(pedalBox, 10.0f, 1.6f);
    g.setFont(f.heavy(32.0f)); g.drawText("BACK TO THE PEDAL", pedalBox, juce::Justification::centred);
    /* the labels */
    int era = juce::jlimit(0, L::ERAS - 1, (int)std::lround(proc.value(P_ERA)));
    g.setFont(f.heavy(30.0f));
    for (auto &c : controls) {
        juce::String n = tzParamName(c->param);
        if (c->param == P_X) { char x[24]; tz_x_name(era, x, (int)sizeof x); n = juce::String("X  -  ") + juce::String(x) + "  (" + juce::String(tz_param_info(P_ERA)->choice[era]) + ")"; }
        if (c->param == P_MORPH) n = "MORPH  -  " + tzValueText(P_MORPH, c->value());
        g.setColour(TEXT);
        g.drawText(n, c->getX(), c->getY() - 37, c->getWidth(), 36, juce::Justification::centredLeft);
    }
    g.setColour(MUTED); g.setFont(f.code(22.0f));
    g.drawText("RIGHT CLICK ANY FADER: MIDI LEARN  //  SHIFT: FINE  //  DOUBLE CLICK: DEFAULT", 80, 1044, 1240, 30, juce::Justification::centredLeft);
    g.setColour(CYAN); g.setFont(f.heavy(24.0f));
    g.drawText("swtdr34mz", W - 280, 1044, 200, 30, juce::Justification::centredRight);
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>> StudioView::parts() const
{
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> v;
    for (auto &c : controls) v.push_back({ tzParamName(c->param), c->getBounds().toFloat().withTop((float)c->getY() - 37.0f) });
    v.push_back({ "back", pedalBox });
    return v;
}

/* ----------------------------------------------------------------------------------- editor --- */
TzEditor::TzEditor(TzProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p, resources->art), studio(p)
{
    float s = proc.uiScale.load();
    firstOpen = s <= 0.0f;
    if (s <= 0.0f) {
        /* the first time: its own size (100 %), smaller only where the screen is too small for it (then 70 % of its
           width, 74 % of its height). Never larger: on a 4K screen "as large as the screen allows" was huge, and a window
           that fills a 1920 x 1200 screen leaves no room for the DAW. */
        auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
        if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            area = d->userArea;
        s = juce::jmin(1.0f, (float)area.getWidth() * 0.7f / (float)tz_ui::Panel::W, (float)area.getHeight() * 0.74f / (float)tz_ui::Panel::H);
    }
    s = juce::jlimit(0.3f, 1.5f, s);
    addAndMakeVisible(panel);
    addChildComponent(studio);
    zoom.setSections(panel.zoomSections());
    panel.onStudio = [this] { setStudio(true); };
    studio.onPedal = [this] { setStudio(false); };
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)tz_ui::Panel::W / tz_ui::Panel::H);
    setResizeLimits(tz_ui::Panel::W * 3 / 10, tz_ui::Panel::H * 3 / 10, tz_ui::Panel::W * 3 / 2, tz_ui::Panel::H * 3 / 2);
    ready = true;
    setSize((int)std::lround(tz_ui::Panel::W * s), (int)std::lround(tz_ui::Panel::H * s));
    setStudio(proc.studio.load());
    startTimer(120);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on, HiDPI included */
}

/* the window as the screen sees it (with whatever scale the host lays on top): too big for the display it is on -
   smaller, to 72 % x 82 % of it the first time, never past 96 % x 94 % */
void TzEditor::timerCallback()
{
    if (++fitChecks > 50) { stopTimer(); return; }
    if (!isShowing()) return;
    const auto sb = getScreenBounds().toFloat();
    const auto *d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(sb.toNearestInt());
    if (d == nullptr || sb.isEmpty()) return;
    const auto area = d->userArea.toFloat();
    const float fw = firstOpen ? 0.72f : 0.96f, fh = firstOpen ? 0.82f : 0.94f;
    const float k = juce::jmin(1.0f, area.getWidth() * fw / sb.getWidth(), area.getHeight() * fh / sb.getHeight());
    if (k < 0.98f)
        setSize(juce::jmax(tz_ui::Panel::W * 3 / 10, (int)std::lround((float)getWidth() * k)),
                juce::jmax(tz_ui::Panel::H * 3 / 10, (int)std::lround((float)getHeight() * k)));
    if (++shownChecks >= 3) stopTimer();       /* (a few looks: some hosts set their scale a moment after opening) */
}

TzEditor::~TzEditor()
{
    stopTimer();
    TzProcessor::rememberScale(proc.uiScale.load());
}

void TzEditor::setStudio(bool on)
{
    if (on) zoom.zoomTo(-1);
    proc.studio.store(on);
    TzProcessor::rememberStudio(on);
    studio.setVisible(on);
    panel.setVisible(!on);
    if (on) studio.toFront(false);
}

void TzEditor::resized()
{
    float s = (float)getWidth() / (float)tz_ui::Panel::W;
    zoom.resized();
    panel.moved();
    studio.setTransform(juce::AffineTransform::scale(s));
    if (ready) proc.uiScale.store(s);
}
