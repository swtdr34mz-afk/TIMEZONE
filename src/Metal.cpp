/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The pedal's footswitches and knobs traced as solids in light, as on SCHALL&RAUM (its src/Metal.cpp): the nickel
 * 3PDT footswitch (washer, hex nut, threaded bushing, the plunger, the cap scratched by shoes) and the knobs - each era
 * its own material: black anodized aluminium with a diamond-cut chamfer (KLAR), polished spun aluminium (NEON),
 * coloured injection-moulded plastic (KONFETTI), frosted ice plastic lit from inside (CHROM), a chrome body with a
 * mother-of-pearl top (STERNSTAUB). Each made once and kept. */
#include "Metal.h"
#include <cmath>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace tz_metal
{
namespace
{
struct V3 { float x, y, z; };
inline V3 norm3(V3 v)
{
    float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 0.0f ? V3{v.x / l, v.y / l, v.z / l} : V3{0, 0, 1};
}
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float smooth(float a, float b, float x)
{
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
const V3 LAMP = norm3({-0.55f, -0.6f, 0.75f});        /* the lamp, upper left (as the panel's) */
inline void put(juce::Image::BitmapData &bd, int x, int y, float r, float g, float b, float a)
{
    bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(clamp01(r), clamp01(g), clamp01(b), clamp01(a)));
}
} // namespace

namespace
{
struct TgScene {
    V3 a, b;          /* the lever's base and tip */
    float nutRot = 0.0f;
    V3 panel{0.45f, 0.33f, 0.06f};
};
inline V3 v3(float x, float y, float z) { return {x, y, z}; }
inline V3 sub3(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 add3(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 mul3(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float len3(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline float len2(float x, float y) { return std::sqrt(x * x + y * y); }
/* a hexagon (2D, apothem r) */
inline float sdHex(float px, float py, float r)
{
    const float kx = -0.866025404f, ky = 0.5f, kz = 0.577350269f;
    px = std::fabs(px), py = std::fabs(py);
    float d = 2.0f * std::min(kx * px + ky * py, 0.0f);
    px -= d * kx, py -= d * ky;
    px -= juce::jlimit(-kz * r, kz * r, px);
    py -= r;
    return len2(px, py) * (py > 0.0f ? 1.0f : -1.0f);
}
/* an upright cylinder from z0 to z1, its edges rounded by e */
inline float sdCyl(V3 p, float r, float z0, float z1, float e)
{
    float dx = len2(p.x, p.y) - (r - e), dz = std::fabs(p.z - (z0 + z1) * 0.5f) - ((z1 - z0) * 0.5f - e);
    return std::min(std::max(dx, dz), 0.0f) + len2(std::max(dx, 0.0f), std::max(dz, 0.0f)) - e;
}
/* the room the chrome reflects: the key light's soft box upper left, the lamp upper right, a window strip, the
 * ceiling's dim grey; below the horizon the panel's colour */
inline V3 tgEnv(const TgScene &s, V3 r)
{
    /* the room, as chrome shows it: mostly dark, with bright things in it. Below the horizon the panel (its colour,
     * darkened in the metal); round the horizon the walls - dark, with a big window upper left and a smaller one to
     * the right; above, a large soft box over the desk and the lamp. Hard, bright edges against the dark: chrome. */
    float az = std::atan2(r.y, r.x);
    auto win = [&](float centre, float width, float zlo, float zhi) {
        float d = std::fabs(std::remainder(az - centre, 6.2831853f));
        return smooth(width, width * 0.8f, d) * smooth(zlo - 0.05f, zlo + 0.02f, r.z) * (1.0f - smooth(zhi - 0.02f, zhi + 0.05f, r.z));
    };
    if (r.z < 0.0f) {
        /* the panel in the metal: dark close by (the switch's own shadow, the grime round it), lighter and more its
         * colour further off, towards the horizon */
        float far = smooth(-0.9f, -0.05f, r.z);
        V3 pc = add3(mul3(s.panel, 0.12f + 0.45f * far), v3(0.05f + 0.1f * far, 0.05f + 0.1f * far, 0.055f + 0.1f * far));
        float edge = 0.6f * std::exp(-std::fabs(r.z) * 12.0f) * (0.5f + win(-2.25f, 0.9f, -1.0f, 1.0f));
        return add3(pc, v3(edge, edge * 0.97f, edge * 0.9f));
    }
    float v = 0.30f + 0.12f * clamp01(-std::cos(az + 0.8f)) - 0.12f * r.z;   /* (a lit room: grey walls, lighter towards the key light) */
    v += 1.7f * win(-2.25f, 0.55f, 0.02f, 0.55f);                          /* the big window, upper left */
    v += 0.9f * win(-0.55f, 0.22f, 0.05f, 0.35f);                          /* a small one, upper right */
    v += 0.35f * win(1.6f, 0.9f, 0.0f, 0.18f);                             /* a pale wall behind you */
    float box = smooth(0.80f, 0.90f, dot3(r, norm3({-0.25f, -0.3f, 1.0f})));
    v += 1.5f * box;                                                       /* the soft box over the desk */
    v += 3.0f * smooth(0.975f, 0.992f, dot3(r, LAMP));                     /* the lamp */
    return {v * 1.0f, v * 0.99f, v * 1.02f};
}
} // namespace

/* ================================================================== the pedal's footswitches and knobs === */
/* Traced like the toggles, from the same eye (above, a little from the front: a point h units high shows h/2
 * further up) in the same room. The footswitch: a nickel washer, the hex nut, the threaded bushing, the plunger's
 * rod and the cylinder cap with its rounded edge - its top dulled and scratched by shoes. The knob: machined
 * aluminium, black anodized - a skirt, a knurled side, a diamond-cut chamfer where the bare metal shines, a flat top
 * with its turning rings; worn: the anodizing scuffed off the knurl's ridges and scratched on the top. */
namespace
{
inline juce::uint32 hsh(int x, int y, juce::uint32 s)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hfl(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
inline float vnz(float x, float y, juce::uint32 s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = hfl(hsh(xi, yi, s)), b = hfl(hsh(xi + 1, yi, s)), c = hfl(hsh(xi, yi + 1, s)), d = hfl(hsh(xi + 1, yi + 1, s));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
/* scratches: thin straight lines at random, on a flat face (u, v in units); 0 .. 1 how deep at this point */
inline float scratchesAt(float u, float v, juce::uint32 seed, int n, float span)
{
    float s = 0.0f;
    for (int i = 0; i < n; i++) {
        juce::uint32 h = hsh(i, 7, seed);
        float cx = (hfl(h) - 0.5f) * span, cy = (hfl(h * 3u + 1u) - 0.5f) * span, a = hfl(h * 7u + 5u) * 3.14159f;
        float len = (0.2f + 0.8f * hfl(h * 11u + 3u)) * span * 0.6f, w = 0.12f + 0.25f * hfl(h * 13u + 9u);
        float dx = u - cx, dy = v - cy, ca = std::cos(a), sa = std::sin(a);
        float along = dx * ca + dy * sa, across = std::fabs(-dx * sa + dy * ca);
        if (std::fabs(along) > len * 0.5f) continue;
        float taper = 1.0f - std::fabs(along) / (len * 0.5f);
        s = std::max(s, (1.0f - smooth(0.0f, w, across)) * (0.3f + 0.7f * taper) * (0.4f + 0.6f * hfl(h * 17u)));
    }
    return s;
}
struct Mat { V3 base; float metal, rough, rings; bool lit = false; float amb = 0.0f; V3 glow{0, 0, 0}; };
/* (amb: light the plastic scatters back from all round - it is never black in its shadow; glow: light from inside) */   /* (lit: polished, catches the room all round - as a chrome bat looks lit) */

template <class MAP, class MAT>
juce::Image traceSolid(float sc, float x0, float y0, float WU, float HU, float zTop, V3 panelCol, MAP map, MAT mat)
{
    const int W = juce::jmax(4, (int)std::ceil(WU * sc)), H = juce::jmax(4, (int)std::ceil(HU * sc));
    juce::Image img(juce::Image::ARGB, W, H, true);
    std::vector<juce::PixelARGB> px((size_t)W * (size_t)H);
    TgScene s;
    s.panel = panelCol;
    const V3 rd = norm3({0.0f, -0.5f, -1.0f}), Ldir = norm3({-0.4f, -0.5f, 1.25f});
    const float ZT = zTop + 4.0f;
    auto dist = [&](V3 p) { int id; return map(p, id); };
    auto normal = [&](V3 p) {
        const float e = 0.015f;
        return norm3({dist(add3(p, v3(e, 0, 0))) - dist(sub3(p, v3(e, 0, 0))), dist(add3(p, v3(0, e, 0))) - dist(sub3(p, v3(0, e, 0))),
                      dist(add3(p, v3(0, 0, e))) - dist(sub3(p, v3(0, 0, e)))});
    };
    auto softShadow = [&](V3 p, V3 l, float t = 0.05f) {
        float res = 1.0f;
        for (int i = 0; i < 36 && t < 40.0f; ++i) {
            float h = dist(add3(p, mul3(l, t)));
            res = std::min(res, 6.0f * h / t);
            if (res < 0.01f) return 0.0f;
            t += juce::jlimit(0.1f, 1.6f, h);
        }
        return clamp01(res);
    };
    auto rows = [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < W; ++x) {
                float aR = 0, aG = 0, aB = 0, cov = 0, shA = 0;
                for (int sy = 0; sy < 2; ++sy)
                    for (int sx = 0; sx < 2; ++sx) {
                        float pxu = x0 + ((float)x + 0.25f + 0.5f * (float)sx) / sc, pyu = y0 + ((float)y + 0.25f + 0.5f * (float)sy) / sc;
                        V3 ro = v3(pxu, pyu + 0.5f * ZT, ZT);
                        float t = 0.0f;
                        int id = 0;
                        bool hit = false;
                        for (int i = 0; i < 140; ++i) {
                            V3 p = add3(ro, mul3(rd, t));
                            if (p.z < -0.01f) break;
                            float d = map(p, id);
                            if (d < 0.003f) { hit = true; break; }
                            t += d * 0.85f;
                        }
                        if (!hit) {
                            V3 pp = v3(pxu, pyu, 0.0f);
                            float sh = 1.0f - softShadow(add3(pp, v3(0, 0, 0.03f)), Ldir);
                            float ao = std::exp(-std::max(0.0f, dist(pp)) * 0.55f) * 0.35f;
                            shA += clamp01(sh * 0.62f + ao);
                            continue;
                        }
                        V3 p = add3(ro, mul3(rd, t));
                        V3 n = normal(p);
                        Mat m = mat(id, p, n);
                        V3 r = sub3(rd, mul3(n, 2.0f * dot3(rd, n)));
                        float cosv = clamp01(-dot3(n, rd));
                        if (m.lit && r.z < 0.2f) r = norm3({r.x, r.y, 0.2f + std::fabs(r.z) * 0.3f});
                        V3 env = tgEnv(s, r);
                        if (m.rough > 0.05f) {
                            float q = m.rough;
                            V3 e2 = tgEnv(s, norm3(add3(r, v3(q, 0, 0)))), e3 = tgEnv(s, norm3(add3(r, v3(-q, 0, 0)))),
                               e4 = tgEnv(s, norm3(add3(r, v3(0, q, 0)))), e5 = tgEnv(s, norm3(add3(r, v3(0, -q, q))));
                            env = mul3(add3(add3(env, e2), add3(add3(e3, e4), e5)), 0.2f);
                        }
                        if (m.rings > 0.0f) env = mul3(env, 1.0f - m.rings * 0.5f + m.rings * (0.5f + 0.5f * std::sin(len2(p.x, p.y) * 2.4f)));
                        float shadow = 0.35f + 0.65f * softShadow(add3(p, mul3(n, 0.06f)), Ldir, 0.8f);
                        float diff = clamp01(dot3(n, Ldir)) * shadow;
                        float occ = 0.45f + 0.55f * clamp01(dist(add3(p, mul3(n, 0.8f))) / 0.8f);
                        float fM = 0.62f + 0.38f * std::pow(1.0f - cosv, 5.0f), fD = 0.04f + 0.96f * std::pow(1.0f - cosv, 5.0f);
                        V3 c;
                        float kd = (1.0f - m.metal);
                        c.x = m.base.x * (m.metal * env.x * fM * (0.75f + 0.25f * shadow) + 0.10f * diff + kd * 0.75f * diff) + kd * fD * env.x * 0.5f;
                        c.y = m.base.y * (m.metal * env.y * fM * (0.75f + 0.25f * shadow) + 0.10f * diff + kd * 0.75f * diff) + kd * fD * env.y * 0.5f;
                        c.z = m.base.z * (m.metal * env.z * fM * (0.75f + 0.25f * shadow) + 0.10f * diff + kd * 0.75f * diff) + kd * fD * env.z * 0.5f;
                        c = add3(c, mul3(m.base, m.amb * (0.55f + 0.45f * shadow)));
                        c = mul3(c, occ);
                        c = add3(c, m.glow);
                        auto tone = [](float u) { return u / (1.0f + 0.35f * u); };
                        aR += tone(c.x) * 1.18f; aG += tone(c.y) * 1.18f; aB += tone(c.z) * 1.18f;
                        cov += 1.0f;
                    }
                float covA = cov / 4.0f, sa = shA / 4.0f, a = covA + sa * (1.0f - covA), k = a > 0.0f && cov > 0.0f ? covA / a / cov : 0.0f;
                auto c8 = [](float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v * 255.0f)); };
                float r = cov > 0 ? aR * k : 0.0f, g = cov > 0 ? aG * k : 0.0f, b = cov > 0 ? aB * k : 0.0f;
                /* (premultiplied, as JUCE keeps it) */
                px[(size_t)y * (size_t)W + (size_t)x] = juce::PixelARGB(c8(a), c8(r * a), c8(g * a), c8(b * a));
            }
    };
    int nt = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    for (int i = 1; i < nt; i++) pool.emplace_back(rows, H * i / nt, H * (i + 1) / nt);
    rows(0, H / nt);
    for (auto &th : pool) th.join();
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            auto *d = reinterpret_cast<juce::PixelARGB *>(bd.getPixelPointer(x, y));
            *d = px[(size_t)y * (size_t)W + (size_t)x];
        }
    return img;
}
} // namespace

/* the footswitch: the panel point under its axis at (0, 0); the picture covers x -40 .. 48, y -60 .. 46 */
static juce::Image traceFootswitch(float sc, bool down, int variant, juce::Colour under)
{
    const float drop = down ? 2.4f : 0.0f, rot = 0.2f + 0.33f * (float)(variant % 5);
    const juce::uint32 seed = 0xF5u + (juce::uint32)variant * 977u;
    auto map = [=](V3 p, int &id) {
        float best = 1e9f;
        float dw = sdCyl(p, 25.0f, 0.0f, 1.3f, 0.3f);
        if (dw < best) best = dw, id = 1;
        float cr = std::cos(rot), sr = std::sin(rot);
        float dh = sdHex(p.x * cr - p.y * sr, p.x * sr + p.y * cr, 19.0f);
        float dn = std::max(dh, std::fabs(p.z - 4.25f) - 2.95f);
        dn = std::max(dn, len2(p.x, p.y) + (p.z - 7.2f + 1.3f) * 1.1f - 21.6f);
        if (dn < best) best = dn, id = 2;
        if (p.z > 6.5f && p.z < 16.0f) {
            float thread = 0.45f * std::fabs(std::sin((p.z + std::atan2(p.y, p.x) * 0.16f) * 3.3f));
            float db = sdCyl(p, 13.0f - thread, 6.7f, 15.4f, 0.5f);
            if (db < best) best = db, id = 3;
        }
        float dr = sdCyl(p, 9.6f, 14.0f, 20.0f - drop, 0.3f);
        if (dr < best) best = dr, id = 4;
        float dc = sdCyl(p, 14.2f, 19.0f - drop, 34.0f - drop, 2.6f);
        if (dc < best) best = dc, id = 5;
        return best;
    };
    auto mat = [=](int id, V3 p, V3 n) {
        Mat m{ v3(0.88f, 0.86f, 0.81f), 1.0f, 0.1f, 0.0f };        /* nickel */
        if (id == 1) { m.rough = 0.34f; m.rings = n.z > 0.9f ? 0.15f : 0.0f; }
        else if (id == 2) {
            m.rough = 0.12f;
            /* the nut's corners and top edges rubbed by shoes: dull, a little darker */
            float rub = smooth(0.55f, 0.9f, vnz(p.x * 0.35f, p.y * 0.35f, seed)) * (n.z > 0.5f ? 1.0f : 0.5f);
            m.rough += 0.12f * rub; m.base = mul3(m.base, 1.0f - 0.05f * rub);
            if (n.z > 0.9f) m.rings = 0.1f;
        } else if (id == 3) { m.rough = 0.3f; m.base = mul3(m.base, 0.86f); }
        else if (id == 4) { m.base = v3(0.38f, 0.38f, 0.39f); m.rough = 0.22f; }
        else {
            /* the cap: polished, but its top dulled and scratched by shoes - many fine lines, a few deep, a scuffed patch */
            m.rough = 0.035f;
            if (n.z > 0.75f) {
                float fine = scratchesAt(p.x, p.y, seed, 30, 26.0f), deep = scratchesAt(p.x * 0.8f, p.y * 0.8f, seed + 9u, 4, 22.0f);
                float patch = smooth(0.35f, 0.8f, vnz(p.x * 0.16f + 3.0f, p.y * 0.16f, seed + 3u));
                m.rough += 0.08f * fine + 0.14f * patch + 0.22f * deep;
                m.base = mul3(m.base, 1.0f - 0.07f * fine - 0.15f * deep - 0.04f * patch);
                m.rings = 0.0f;
            } else {
                float rub = smooth(0.6f, 0.95f, vnz(std::atan2(p.y, p.x) * 3.0f, p.z * 0.4f, seed + 5u));
                m.rough += 0.18f * rub;
            }
        }
        return m;
    };
    return traceSolid(sc, -40.0f, -60.0f, 88.0f, 106.0f, 34.0f,
                      v3(under.getFloatRed(), under.getFloatGreen(), under.getFloatBlue()), map, mat);
}

/* a knob of radius R (its skirt): the panel point under its axis at (0, 0); the picture covers x -R-14 .. R+20,
   y -R-0.31R-6 .. R+20. The same machined shape in every era, each era's material */
static juce::Image traceKnob(float sc, float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under)
{
    const float Hk = 0.62f * R, ch = 0.11f * R, kr = 0.06f * R;
    const juce::uint32 seed = 0x4B0Bu + (juce::uint32)variant * 7919u;
    const int N = 36 + (int)(R * 0.6f);
    const float fade = 0.03f * hfl(hsh(variant, 1, 3u));            /* (no two quite alike: a little faded, a touch of tint) */
    const V3 T = v3(tint.getFloatRed(), tint.getFloatGreen(), tint.getFloatBlue());
    const bool plastic = style == ST_PLASTIC || style == ST_FROST;
    /* the moulded ones have softer edges and a rounder chamfer; the pearl's top is a low dome */
    const float dome = style == ST_PEARL ? 0.07f * R : 0.0f;
    auto map = [=](V3 p, int &id) {
        float rr = len2(p.x, p.y);
        /* (far off: a bound that never steps past the surface - the moulded ones stand a hair proud of it) */
        const float out = 2.0f + 0.01f * R;
        if (rr > R + out || p.z > Hk + dome + out) { id = 0; return std::max(rr - R - out, p.z - Hk - dome - out) * 0.8f + 0.55f * out; }
        /* the skirt, then the knurled side a hair narrower, the chamfer at the top */
        float ang = std::atan2(p.y, p.x);
        float inKnurl = smooth(0.2f * Hk, 0.26f * Hk, p.z) * (1.0f - smooth(Hk - ch - 0.12f * R, Hk - ch - 0.06f * R, p.z));
        float knurl = (plastic ? 0.8f : 1.0f) * kr * (0.5f + 0.5f * std::cos(ang * (float)N)) * inKnurl;
        float rSide = R - (p.z > 0.2f * Hk ? 0.04f * R : 0.0f) - knurl;
        const float rTop = R - ch - 0.04f * R;
        float top = Hk + (dome > 0.0f ? dome * clamp01(1.0f - (rr * rr) / (rTop * rTop)) : 0.0f);
        float dx = rr - rSide, dz1 = p.z - top, dz0 = -p.z;
        float d = std::max(dx, std::max(dz1, dz0));
        float cham = (rr + p.z - (R - ch + Hk)) * 0.7071f;
        d = std::max(d, cham);
        if (plastic) d -= 0.006f * R;                                   /* (moulded: every edge a little round) */
        id = p.z > Hk - 0.02f && rr < rTop + 0.04f * R - 0.02f ? 3 : (rr + p.z > R - ch + Hk - 0.25f ? 2 : 1);
        return d * 0.8f;
    };
    auto mat = [=](int id, V3 p, V3 n) {
        Mat m{ v3(0.16f + fade, 0.165f + fade, 0.18f + fade), 1.0f, 0.2f, 0.0f };
        const float ang = std::atan2(p.y, p.x);
        const float ridge = std::pow(clamp01(0.5f + 0.5f * std::cos(ang * (float)N)), 6.0f);
        switch (style) {
        case ST_CHROME: {   /* polished, spun aluminium: the top's rings, the knurl bright, the chamfer a mirror */
            m.base = v3(0.92f - fade, 0.92f - fade, 0.94f - fade);
            if (id == 3) {
                m.rough = 0.05f; m.rings = 0.32f;
                float s2 = scratchesAt(p.x, p.y, seed, 2 + (int)(6.0f * wear), R * 0.9f);
                m.rough += 0.12f * s2; m.base = mul3(m.base, 1.0f - 0.08f * s2);
            } else if (id == 2) { m.rough = 0.03f; m.lit = true; }
            else { m.rough = 0.16f + 0.1f * (1.0f - ridge); m.lit = true; }
            break;
        }
        case ST_PLASTIC: {  /* coloured plastic out of a mould: glossy, its colour all through; the top fine-grained */
            m.base = mul3(T, 0.96f + 2.0f * fade); m.metal = 0.0f; m.amb = 0.34f;
            if (id == 3) {
                float grain = vnz(p.x * 2.2f, p.y * 2.2f, seed + 1u);
                m.rough = 0.16f + 0.05f * grain;
                float s2 = scratchesAt(p.x, p.y, seed, 1 + (int)(5.0f * wear), R * 0.9f);
                m.base = mul3(m.base, 1.0f + 0.10f * s2); m.rough += 0.2f * s2;
            } else if (id == 2) { m.rough = 0.08f; }
            else { m.rough = 0.12f; m.base = mul3(m.base, 0.92f + 0.08f * ridge); }
            break;
        }
        case ST_FROST: {    /* frosted ice plastic: matte, pale, lit from inside - brighter at its edges and foot */
            m.base = mul3(T, 0.95f); m.metal = 0.0f; m.amb = 0.40f;
            m.rough = id == 3 ? 0.42f : id == 2 ? 0.25f : 0.32f;
            float edge = id == 2 ? 0.9f : id == 1 ? 0.35f + 0.4f * (1.0f - clamp01(p.z / Hk)) : 0.18f;
            float spark = id == 3 ? smooth(0.93f, 0.99f, hfl(hsh((int)std::floor(p.x * 3.0f), (int)std::floor(p.y * 3.0f), seed + 8u))) : 0.0f;
            m.glow = add3(mul3(T, 0.24f * edge), v3(0.25f * spark, 0.27f * spark, 0.3f * spark));
            if (id == 1) m.base = mul3(m.base, 0.9f + 0.1f * ridge);
            break;
        }
        case ST_PEARL: {    /* the body chrome, the top mother of pearl: soft silk in patches, its colour turning */
            if (id == 3) {
                float rr = len2(p.x, p.y), rTop = R - ch - 0.04f * R;
                if (rr > rTop - 0.07f * R) {   /* a silver bezel round the pearl */
                    m.base = v3(0.9f, 0.89f, 0.92f); m.rough = 0.06f; m.rings = 0.2f;
                } else {
                    /* nacre: fine silky fibres in soft patches (a few octaves, each turned its own way) */
                    auto fbm = [&](float x, float y, juce::uint32 sd) {
                        float a = 0.0f, w = 0.5f, tot = 0.0f;
                        for (int o = 0; o < 4; o++) {
                            float c = std::cos(0.7f * (float)o + 0.3f), s = std::sin(0.7f * (float)o + 0.3f);
                            a += w * vnz(x * c - y * s, x * s + y * c, sd + (juce::uint32)o * 31u);
                            tot += w; x *= 2.03f; y *= 2.03f; w *= 0.55f;
                        }
                        return a / tot;
                    };
                    float warp = fbm(p.x * 0.09f, p.y * 0.09f, seed + 1u);
                    float silk = fbm(p.x * 0.35f + warp * 4.0f, p.y * 1.4f + warp * 3.0f, seed + 2u);
                    float patch = fbm(p.x * 0.06f + 5.0f, p.y * 0.06f, seed + 3u);
                    float hue = 6.2831853f * (patch * 1.2f + silk * 0.35f) + rr / R * 1.8f + (float)(variant % 7);
                    V3 irid = v3(0.5f + 0.5f * std::sin(hue), 0.5f + 0.5f * std::sin(hue + 2.1f), 0.5f + 0.5f * std::sin(hue + 4.2f));
                    V3 base = mul3(v3(0.88f, 0.86f, 0.86f), 0.9f + 0.1f * silk);
                    m.base = add3(mul3(base, 0.86f), mul3(irid, 0.12f * (0.5f + 0.5f * silk)));
                    m.metal = 0.0f; m.rough = 0.05f; m.amb = 0.28f;
                }
            } else if (id == 2) { m.base = v3(0.93f, 0.92f, 0.95f); m.rough = 0.03f; m.lit = true; }
            else { m.base = v3(0.86f, 0.85f, 0.89f); m.rough = 0.16f + 0.1f * (1.0f - ridge); m.lit = true; }
            break;
        }
        default: {          /* black anodized aluminium, the chamfer diamond-cut and bare */
            if (id == 2) {
                m.base = v3(0.95f, 0.95f, 0.97f); m.rough = 0.05f; m.lit = true;
                float nick = smooth(0.82f, 0.95f, vnz(ang * 6.0f, 1.0f, seed + 2u));
                m.rough += 0.3f * nick; m.base = mul3(m.base, 1.0f - 0.35f * nick);
            } else if (id == 3) {
                m.rough = 0.14f; m.rings = 0.12f;
                float sc2 = 0.7f * scratchesAt(p.x, p.y, seed, 2 + (int)(9.0f * wear), R * 0.9f) * smooth(0.0f, 0.3f, wear + 0.1f);
                float scuff = smooth(0.6f - 0.3f * wear, 0.95f, vnz(p.x * 0.25f, p.y * 0.25f, seed + 4u)) * wear;
                m.base = add3(mul3(m.base, 1.0f - sc2), mul3(v3(0.75f, 0.76f, 0.78f), sc2 * 0.85f));
                m.rough += 0.2f * sc2 + 0.3f * scuff;
                m.base = add3(m.base, v3(0.05f * scuff, 0.05f * scuff, 0.05f * scuff));
            } else if (id == 1) {
                float where = smooth(0.35f, 0.85f, vnz(ang * 2.2f + 9.0f, p.z * 0.3f, seed + 6u));
                float bare = ridge * where * (0.25f + 0.75f * wear) * smooth(0.3f * Hk, 0.7f * Hk, p.z);
                m.base = add3(mul3(m.base, 1.0f - bare), mul3(v3(0.78f, 0.78f, 0.8f), bare));
                m.rough = 0.18f - 0.1f * bare;
            }
            break;
        }
        }
        /* the lamp is near, up to the left: the top a shade lighter on that side, darker away from it */
        if (id == 3) m.base = mul3(m.base, 1.0f + 0.07f * juce::jlimit(-1.0f, 1.0f, -(p.x + p.y) / R));
        (void)n;
        return m;
    };
    return traceSolid(sc, -R - 14.0f, -R - Hk * 0.5f - 6.0f, 2.0f * R + 34.0f, 2.0f * R + Hk * 0.5f + 26.0f, Hk + dome,
                      v3(under.getFloatRed(), under.getFloatGreen(), under.getFloatBlue()), map, mat);
}

/* ------------------------------------------------------------------------------------- the cache --- */
static std::mutex cacheLock;
static std::map<juce::uint64, juce::Image> *cache = nullptr;
static juce::Image cached(juce::uint64 key, const std::function<juce::Image()> &make, bool onlyIfReady)
{
    {
        std::lock_guard<std::mutex> l(cacheLock);
        if (cache == nullptr) cache = new std::map<juce::uint64, juce::Image>();
        if (auto it = cache->find(key); it != cache->end()) return it->second;
    }
    if (onlyIfReady) return {};
    auto img = make();
    std::lock_guard<std::mutex> l(cacheLock);
    if (cache == nullptr) cache = new std::map<juce::uint64, juce::Image>();
    (*cache)[key] = img;
    return img;
}
static juce::uint64 colKey(juce::Colour c) { return (juce::uint64)(c.getARGB() & 0xffffffu); }
static juce::uint64 fsKey(bool down, int variant, juce::Colour under, float sc)
{
    return 3ull << 60 | (juce::uint64)(down ? 1 : 0) << 56 | (juce::uint64)(variant & 0xff) << 48 | colKey(under) << 16 | (juce::uint64)(sc * 8.0f);
}
static juce::uint64 knKey(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc)
{
    juce::uint64 h = 1469598103934665603ull;
    for (juce::uint64 v : { (juce::uint64)(R * 8.0f), (juce::uint64)variant, (juce::uint64)(wear * 100.0f), (juce::uint64)style, colKey(tint), colKey(under), (juce::uint64)(sc * 8.0f) })
        h = (h ^ v) * 1099511628211ull;
    return 4ull << 60 | (h & 0x0fffffffffffffffull);
}
juce::Image footswitch(bool down, int variant, juce::Colour under, float sc, bool onlyIfReady)
{
    return cached(fsKey(down, variant, under, sc), [=] { return traceFootswitch(sc, down, variant, under); }, onlyIfReady);
}
juce::Image knob(float R, int variant, float wear, int style, juce::Colour tint, juce::Colour under, float sc, bool onlyIfReady)
{
    return cached(knKey(R, variant, wear, style, tint, under, sc), [=] { return traceKnob(sc, R, variant, wear, style, tint, under); }, onlyIfReady);
}
void release()
{
    std::lock_guard<std::mutex> l(cacheLock);
    delete cache;
    cache = nullptr;
}
} // namespace tz_metal
