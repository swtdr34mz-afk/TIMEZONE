/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The parameters: names, kinds, defaults, units and value texts. */
#include "timezone.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const C_ERA[ERA_COUNT] = { "KLAR", "NEON", "KONFETTI", "CHROM", "STERNSTAUB" };
static const char *const C_WAVE[WAVE_COUNT] = { "SINE", "TRIANGLE", "SQUARE", "RANDOM" };

#define K(n, d) { n, PK_KNOB, 0, d, 0 }
#define C(n, c, d) { n, PK_CHOICE, (uint8_t)(sizeof(c) / sizeof(c[0])), d, c }
#define S(n, d) { n, PK_SWITCH, 0, d, 0 }

static const tz_param_t PARAMS[TZ_NPARAM] = {
    K("MORPH", 0.45f), K("TRAVEL", 0.0f), K("BREATHE", 0.0f), K("DECAY", 0.45f), K("PRE-DELAY", 0.18f),
    K("LOW", 0.5f), K("HIGH", 0.6f), K("MOD", 0.3f), K("MIX", 0.35f), K("X", 0.5f),
    C("ERA", C_ERA, ERA_KLAR),
    K("ECHO", 0.0f), K("WIDTH", 0.5f), C("MOD WAVE", C_WAVE, WAVE_SINE), K("SWELL TIME", 0.45f),
    S("SWELL", 0), S("FREEZE", 0), S("DIVE", 0),
    S("BYPASS", 0),
};

const tz_param_t *tz_param_info(int p) { return p < 0 || p >= TZ_NPARAM ? 0 : &PARAMS[p]; }

float tz_param_max(int p)
{
    const tz_param_t *i = tz_param_info(p);
    return i && i->kind == PK_CHOICE ? (float)(i->count - 1) : 1.0f;
}

static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
double tz_decay_s(float v) { return 0.2 * pow(300.0, clamp01(v)); }
double tz_predelay_ms(float v) { double x = clamp01(v); return 1000.0 * x * x; }
double tz_swell_s(float v) { return 0.05 * pow(80.0, clamp01(v)); }

void tz_x_name(int era, char *out, int len)
{
    static const char *const names[ERA_COUNT] = { "DENSITY", "GATE", "REVERSE", "GLITCH", "GLITTER" };
    snprintf(out, (size_t)len, "%s", names[era < 0 ? 0 : era >= ERA_COUNT ? ERA_COUNT - 1 : era]);
}

static void hz(char *out, int len, double f)
{
    if (f >= 1000.0) snprintf(out, (size_t)len, "%.1f kHz", f / 1000.0);
    else snprintf(out, (size_t)len, "%.0f Hz", f);
}

void tz_value_text(int p, float v, char *out, int len)
{
    const tz_param_t *d = tz_param_info(p);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    if (d->kind == PK_CHOICE) {
        int k = (int)lroundf(v); k = k < 0 ? 0 : k >= d->count ? d->count - 1 : k;
        snprintf(out, (size_t)len, "%s", d->choice[k]);
        return;
    }
    if (d->kind == PK_SWITCH) { snprintf(out, (size_t)len, "%s", v > 0.5f ? "ON" : "OFF"); return; }
    switch (p) {
    case P_MORPH:
        if (v < 0.12f) snprintf(out, (size_t)len, "PLATE");
        else if (v < 0.38f) snprintf(out, (size_t)len, "PLATE > HALL");
        else if (v < 0.62f) snprintf(out, (size_t)len, "HALL");
        else if (v < 0.88f) snprintf(out, (size_t)len, "HALL > COSMIC");
        else snprintf(out, (size_t)len, "COSMIC");
        return;
    case P_DECAY: {
        double s = tz_decay_s(v);
        snprintf(out, (size_t)len, s >= 10.0 ? "%.0f s" : "%.1f s", s);
        return;
    }
    case P_PREDELAY: snprintf(out, (size_t)len, "%.0f ms", tz_predelay_ms(v)); return;
    case P_SWELL_TIME: snprintf(out, (size_t)len, "%.2f s", tz_swell_s(v)); return;
    case P_LOW:
        if (fabsf(v - 0.5f) < 0.01f) snprintf(out, (size_t)len, "FLAT");
        else if (v < 0.5f) { char h[24]; hz(h, sizeof h, 20.0 * pow(30.0, 1.0 - 2.0 * v)); snprintf(out, (size_t)len, "CUT %s", h); }
        else snprintf(out, (size_t)len, "+%.1f dB", (v - 0.5) * 12.0);
        return;
    case P_HIGH:
        if (fabsf(v - 0.5f) < 0.01f) snprintf(out, (size_t)len, "FLAT");
        else if (v < 0.5f) { char h[24]; hz(h, sizeof h, 1200.0 * pow(20000.0 / 1200.0, 2.0 * v)); snprintf(out, (size_t)len, "DARK %s", h); }
        else snprintf(out, (size_t)len, "AIR +%.1f dB", (v - 0.5) * 12.0);
        return;
    case P_WIDTH: snprintf(out, (size_t)len, "%.0f %%", v * 200.0f); return;
    default: break;
    }
    snprintf(out, (size_t)len, "%.0f %%", v * 100.0f);
}
