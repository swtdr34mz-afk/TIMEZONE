/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The engine's tests: the decay as set in all three reverbs, the same sound at every sample rate, every preset stable,
 * FREEZE holding (in every era), the eras' X (gate, reverse, glitch, glitter), DIVE, BREATHE, TRAVEL, ECHO, SWELL, the
 * crossfade between the eras without a click, automation without blow-ups, the CPU; WAVs of it in out/.
 *   cc -O2 -o demo demo.c ../dsp/timezone.c ../dsp/params.c ../dsp/presets.c -lm && ./demo */
#include "../dsp/timezone.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int RATE = 48000;
static int fails = 0;
static void check(int ok, const char *what) { printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

static unsigned rs = 12345;
static float noise(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 8388608.0f - 1.0f; }

static void wav(const char *name, const float *l, const float *r, int n)
{
    char path[256];
    snprintf(path, sizeof path, "out/%s.wav", name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    unsigned hdr[11] = { 0x46464952, (unsigned)(36 + bytes), 0x45564157, 0x20746d66, 16, 0x00020001, (unsigned)RATE,
                         (unsigned)RATE * 4, 0x00100004, 0x61746164, (unsigned)bytes };
    fwrite(hdr, 4, 11, f);
    for (int i = 0; i < n; i++) {
        short s[2];
        for (int c = 0; c < 2; c++) {
            float v = c ? r[i] : l[i];
            v = v > 1 ? 1 : v < -1 ? -1 : v;
            s[c] = (short)lrintf(v * 32000.0f);
        }
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

static void preset(tz_t *e, int k)
{
    float v[TZ_NPARAM];
    tz_preset(k, v);
    for (int p = 0; p < TZ_NPARAM; p++) tz_param(e, p, v[p]);
}
static tz_t *fresh(void) { tz_t *e = tz_new((float)RATE); return e; }

static double tone(const float *x, int n, double f)
{
    double w = 2.0 * M_PI * f / RATE, c = 2.0 * cos(w), s1 = 0, s2 = 0;
    for (int i = 0; i < n; i++) {
        double win = 0.5 - 0.5 * cos(2.0 * M_PI * i / (n - 1));
        double s0 = x[i] * win + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    return sqrt(fabs(s1 * s1 + s2 * s2 - c * s1 * s2)) / n;
}
static double rms(const float *x, int n) { double a = 0; for (int i = 0; i < n; i++) a += (double)x[i] * x[i]; return sqrt(a / (n > 0 ? n : 1)); }
static float peak(const float *x, int n) { float p = 0; for (int i = 0; i < n; i++) { if (x[i] != x[i]) return 1e9f; if (fabsf(x[i]) > p) p = fabsf(x[i]); } return p; }

/* the decay time from an impulse: -5 to -35 dB of the energy (Schroeder), times two */
static double rt60(const float *x, int n)
{
    double *e = (double *)malloc(sizeof(double) * (size_t)n), acc = 0;
    for (int i = n - 1; i >= 0; i--) { acc += (double)x[i] * x[i]; e[i] = acc; }
    double t5 = -1, t35 = -1;
    for (int i = 0; i < n; i++) {
        double db = 10.0 * log10(e[i] / e[0] + 1e-30);
        if (t5 < 0 && db < -5.0) t5 = (double)i / RATE;
        if (t35 < 0 && db < -35.0) { t35 = (double)i / RATE; break; }
    }
    free(e);
    return t5 >= 0 && t35 >= 0 ? (t35 - t5) * 2.0 : -1.0;
}
/* the spectral centroid of x (a rough brightness) */
static double centroid(const float *x, int n)
{
    double num = 0, den = 0;
    for (double f = 100; f < 16000; f *= 1.12) { double a = tone(x, n, f); num += a * f; den += a; }
    return num / (den + 1e-30);
}
/* the decay setting for a time */
static float decay_for(double s) { return (float)(log(s / 0.2) / log(300.0)); }

static void neutral(tz_t *e)
{
    tz_param(e, P_MIX, 1.0f); tz_param(e, P_PREDELAY, 0.0f); tz_param(e, P_MOD, 0.0f); tz_param(e, P_LOW, 0.5f);
    tz_param(e, P_HIGH, 0.78f); tz_param(e, P_X, 0.7f);
}

int main(void)
{
    const int N = 48000 * 14;
    float *il = calloc(N, 4), *ir = calloc(N, 4), *ol = calloc(N, 4), *or_ = calloc(N, 4), *tmp = calloc(N, 4), *tmp2 = calloc(N, 4);
    tz_t *e = fresh();

    printf("the decay - PLATE, HALL, COSMIC\n");
    for (int a = 0; a < 3; a++)
        for (int k = 0; k < 2; k++) {
            double want = k ? 4.0 : 1.5;
            static const float morph[3] = { 0.0f, 0.5f, 1.0f };
            static const char *nm[3] = { "PLATE", "HALL", "COSMIC" };
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_MORPH, morph[a]); tz_param(e, P_DECAY, decay_for(want));
            tz_set_rate(e, (float)RATE);
            memset(il, 0, 4 * N); il[0] = 1.0f;
            tz_process(e, il, il, ol, or_, N);
            double got = rt60(ol, N);
            char t[120]; snprintf(t, sizeof t, "%-6s DECAY %.1f s: measured %.2f s", nm[a], want, got);
            check(got > want * 0.7 && got < want * 1.4, t);
            if (k == 1) { char w[40]; snprintf(w, sizeof w, "impulse-%s", nm[a]); wav(w, ol, or_, RATE * 6); }
        }

    printf("the same at every sample rate (HALL, 44.1 / 48 / 96 / 192 kHz)\n");
    {
        double rt[4], cen[4];
        int rates[4] = { 44100, 48000, 96000, 192000 };
        for (int k = 0; k < 4; k++) {
            RATE = rates[k];
            tz_t *f = fresh();
            neutral(f); tz_param(f, P_MORPH, 0.5f); tz_param(f, P_DECAY, decay_for(2.5));
            tz_set_rate(f, (float)RATE);
            int n = RATE * 8;
            float *a = calloc(n, 4), *b = calloc(n, 4), *c = calloc(n, 4);
            /* (several impulses, each into another moment of the modulation, averaged: one alone scatters by 10 %) */
            rt[k] = cen[k] = 0;
            for (int q = 0; q < 6; q++) {
                memset(a, 0, sizeof(float) * (size_t)n);
                tz_process(f, a, a, b, c, RATE * (q + 1) / 7);
                a[0] = 1.0f;
                tz_process(f, a, a, b, c, n);
                rt[k] += rt60(b, n) / 6.0;
                cen[k] += 0.5 * (centroid(b + RATE / 5, RATE / 2) + centroid(c + RATE / 5, RATE / 2)) / 6.0;
            }
            free(a); free(b); free(c); tz_free(f);
        }
        RATE = 48000;
        char t[200];
        snprintf(t, sizeof t, "decay %.2f / %.2f / %.2f / %.2f s, brightness %.0f / %.0f / %.0f / %.0f Hz", rt[0], rt[1], rt[2], rt[3], cen[0], cen[1], cen[2], cen[3]);
        int ok = 1;
        for (int k = 1; k < 4; k++) ok &= fabs(rt[k] / rt[0] - 1.0) < 0.12 && fabs(cen[k] / cen[0] - 1.0) < 0.15;
        check(ok, t);
    }

    printf("every preset (noise bursts and a chord, 10 s)\n");
    for (int k = 0; k < TZ_NPRESETS; k++) {
        tz_free(e); e = fresh();
        preset(e, k); tz_set_rate(e, (float)RATE);
        rs = 77;
        for (int i = 0; i < N; i++) {
            int ph = i % (RATE / 2);
            float env = ph < RATE / 40 ? expf(-(float)ph / (RATE / 200)) : 0.0f;
            float sn = i < RATE * 6 ? 0.12f * (sinf(2.0f * 3.14159f * 220.0f * i / RATE) + sinf(2.0f * 3.14159f * 277.2f * i / RATE) + sinf(2.0f * 3.14159f * 329.6f * i / RATE)) : 0.0f;
            il[i] = 0.6f * env * noise() + sn;
            ir[i] = 0.6f * env * noise() + sn;
        }
        tz_process(e, il, ir, ol, or_, N);
        float pk = fmaxf(peak(ol, N), peak(or_, N));
        double wet = rms(ol + RATE * 7, RATE / 2);
        char t[160]; snprintf(t, sizeof t, "%-14s %-10s peak %.2f  tail %.4f", TZ_PRESETS[k].name, TZ_PRESETS[k].group, pk, wet);
        check(pk < 3.0f && pk > 0.05f && wet > 1e-5, t);
        char nm[64]; snprintf(nm, sizeof nm, "preset-%02d", k);
        wav(nm, ol, or_, RATE * 10);
    }

    printf("everything swept fast, the eras switched, FREEZE and DIVE on and off\n");
    {
        tz_free(e); e = fresh();
        float pk = 0;
        rs = 5;
        for (int b = 0; b < N / 256; b++) {
            for (int i = 0; i < 256; i++) { il[i] = 0.4f * noise(); ir[i] = 0.4f * noise(); }
            for (int p = 0; p < TZ_NPARAM; p++) {
                if (p >= P_SWELL) continue;
                float ph = (float)b * (0.013f + 0.002f * (float)p);
                const tz_param_t *d = tz_param_info(p);
                tz_param(e, p, d->kind == PK_CHOICE ? (float)((b / 37 + p) % d->count) : 0.5f + 0.5f * sinf(ph));
            }
            tz_param(e, P_FREEZE, (b / 300) % 2 ? 1.0f : 0.0f);
            tz_param(e, P_DIVE, (b / 170) % 3 == 1 ? 1.0f : 0.0f);
            tz_param(e, P_SWELL, (b / 230) % 2 ? 1.0f : 0.0f);
            tz_process(e, il, ir, ol, or_, 256);
            pk = fmaxf(pk, fmaxf(peak(ol, 256), peak(or_, 256)));
        }
        char t[100]; snprintf(t, sizeof t, "peak %.2f, no NaN", pk);
        check(pk < 8.0f, t);
    }

    printf("FREEZE in every era\n");
    for (int era = 0; era < ERA_COUNT; era++) {
        tz_free(e); e = fresh();
        tz_param(e, P_ERA, (float)era); tz_param(e, P_DECAY, 0.35f); tz_param(e, P_MIX, 1.0f); tz_param(e, P_MORPH, 0.5f);
        tz_param(e, P_X, era == ERA_CHROM ? 0.0f : 0.5f);
        tz_set_rate(e, (float)RATE);
        rs = 9;
        for (int i = 0; i < N; i++) { il[i] = i < RATE ? 0.5f * noise() : 0.0f; ir[i] = i < RATE ? 0.5f * noise() : 0.0f; }
        tz_process(e, il, ir, ol, or_, RATE + RATE / 10);
        tz_param(e, P_FREEZE, 1.0f);
        tz_process(e, il + RATE + RATE / 10, ir + RATE + RATE / 10, ol + RATE + RATE / 10, or_ + RATE + RATE / 10, N - RATE - RATE / 10);
        double a = rms(ol + RATE * 2, RATE), b = rms(ol + RATE * 12, RATE);
        for (int i = 0; i < RATE; i++) { il[i] = 0.8f * noise(); ir[i] = il[i]; }
        tz_process(e, il, ir, tmp, tmp2, RATE);
        double c = rms(tmp + RATE / 2, RATE / 2);
        char nm[40]; snprintf(nm, sizeof nm, "freeze-%d", era); wav(nm, ol, or_, N);
        tz_param(e, P_FREEZE, 0.0f);
        memset(il, 0, 4 * N);
        tz_process(e, il, il, ol, or_, RATE * 6);
        double d = rms(ol + RATE * 5, RATE);
        char t[200]; snprintf(t, sizeof t, "%-10s held: %.4f at 2 s, %.4f at 12 s; loud input kept out (%.4f); let go: %.5f",
                              tz_param_info(P_ERA)->choice[era], a, b, c, d);
        check(a > 0.01 && b > a * 0.6 && b < a * 1.6 && c < b * 1.8 && d < b * 0.05, t);
    }

    printf("CHROM: the frozen tail stutters and falls apart\n");
    {
        tz_free(e); e = fresh();
        tz_param(e, P_ERA, ERA_CHROM); tz_param(e, P_X, 0.8f); tz_param(e, P_MIX, 1.0f); tz_param(e, P_DECAY, 0.4f);
        tz_set_rate(e, (float)RATE);
        rs = 11;
        for (int i = 0; i < N; i++) { il[i] = i < RATE ? 0.5f * noise() : 0.0f; ir[i] = il[i]; }
        tz_process(e, il, ir, ol, or_, RATE);
        tz_param(e, P_FREEZE, 1.0f);
        tz_process(e, il + RATE, ir + RATE, ol + RATE, or_ + RATE, N - RATE);
        float pk = fmaxf(peak(ol, N), peak(or_, N));
        double late = rms(ol + RATE * 10, RATE);
        wav("chrom-glitch-freeze", ol, or_, N);
        char t[120]; snprintf(t, sizeof t, "peak %.2f, still sounding at 10 s (%.4f)", pk, late);
        check(pk < 4.0f && late > 1e-4, t);
    }

    printf("the eras crossfade without a click (a tail, the era turned every second)\n");
    {
        tz_free(e); e = fresh();
        tz_param(e, P_MIX, 1.0f); tz_param(e, P_DECAY, 0.6f); tz_param(e, P_X, 0.0f);
        tz_set_rate(e, (float)RATE);
        for (int i = 0; i < N; i++) { il[i] = 0.3f * sinf(2.0f * 3.14159f * 330.0f * i / RATE) * (i < RATE * 8 ? 1.0f : 0.0f); }
        double worst = 0;
        float prev = 0;
        for (int sec = 0; sec < 12; sec++) {
            tz_param(e, P_ERA, (float)(sec % ERA_COUNT));
            tz_process(e, il + sec * RATE, il + sec * RATE, ol + sec * RATE, or_ + sec * RATE, RATE);
        }
        for (int i = RATE; i < RATE * 12; i++) { double d = fabs(ol[i] - prev); if (d > worst) worst = d; prev = ol[i]; }
        double lvl = rms(ol + RATE, RATE * 10);
        wav("eras-crossfade", ol, or_, RATE * 12);
        char t[120]; snprintf(t, sizeof t, "the biggest step between two samples %.4f (level %.4f)", worst, lvl);
        check(worst < 0.25 && worst < lvl * 3.5, t);
    }

    printf("STERNSTAUB: GLITTER climbs an octave\n");
    {
        double r[2];
        for (int k = 0; k < 2; k++) {
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_ERA, ERA_STERNSTAUB); tz_param(e, P_DECAY, 0.45f); tz_param(e, P_X, k ? 0.5f : 0.0f);
            tz_param(e, P_MORPH, 0.7f);
            tz_set_rate(e, (float)RATE);
            for (int i = 0; i < N; i++) il[i] = i < RATE * 2 ? 0.3f * sinf(2.0f * 3.14159265f * 440.0f * i / RATE) : 0.0f;
            tz_process(e, il, il, ol, or_, N);
            /* (a band of +-60 cents: the grains spread the octave, one bin alone scatters) */
            double hi_ = 0, lo_ = 0;
            for (double ct = -60; ct <= 60; ct += 3) {
                double v = tone(ol + RATE * 3, RATE * 2, 880.0 * pow(2.0, ct / 1200.0)), w = tone(ol + RATE * 3, RATE * 2, 440.0 * pow(2.0, ct / 1200.0));
                hi_ += v * v; lo_ += w * w;
            }
            r[k] = sqrt(hi_ / (lo_ + 1e-24));
            if (k) wav("glitter", ol, or_, RATE * 10);
            if (k) { float pk = peak(ol, N); if (pk > 3.0f) r[k] = -1; }
        }
        char t[120]; snprintf(t, sizeof t, "880 Hz against 440 Hz in the tail: %.3f (without %.3f)", r[1], r[0]);
        check(r[1] > r[0] * 5.0 && r[1] > 0.1, t);
    }

    printf("NEON: the gate\n");
    {
        double lv[2];
        for (int k = 0; k < 2; k++) {
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_ERA, ERA_NEON); tz_param(e, P_DECAY, 0.6f); tz_param(e, P_X, k ? 0.3f : 0.0f);
            tz_set_rate(e, (float)RATE);
            rs = 3;
            memset(il, 0, 4 * N);
            for (int i = 0; i < RATE / 20; i++) il[i] = 0.7f * noise() * expf(-(float)i / (RATE / 100));
            tz_process(e, il, il, ol, or_, RATE * 2);
            lv[k] = rms(ol + RATE * 6 / 10, RATE / 5) / (rms(ol + RATE / 20, RATE / 10) + 1e-12);
            if (k) wav("neon-gate", ol, or_, RATE * 2);
        }
        char t[120]; snprintf(t, sizeof t, "0.6 s after the hit: x%.4f of its start (without the gate x%.3f)", lv[1], lv[0]);
        check(lv[1] < lv[0] * 0.05, t);
    }

    printf("KONFETTI: the tail backwards\n");
    {
        tz_free(e); e = fresh();
        neutral(e); tz_param(e, P_ERA, ERA_KONFETTI); tz_param(e, P_DECAY, 0.5f); tz_param(e, P_X, 1.0f);
        tz_set_rate(e, (float)RATE);
        rs = 4;
        memset(il, 0, 4 * N);
        for (int i = 0; i < RATE / 30; i++) il[i] = 0.7f * noise();
        tz_process(e, il, il, ol, or_, RATE * 3);
        /* backwards: somewhere later in the window it is louder than right after the hit */
        double first = rms(ol, RATE / 20), best = 0;
        for (int w = 1; w < 20; w++) best = fmax(best, rms(ol + w * (RATE / 20), RATE / 20));
        wav("konfetti-reverse", ol, or_, RATE * 3);
        char t[120]; snprintf(t, sizeof t, "swells up after the hit: x%.2f", best / (first + 1e-12));
        check(best > first * 1.5 && peak(ol, RATE * 3) < 3.0f, t);
    }

    printf("DIVE: the tape stops\n");
    {
        tz_free(e); e = fresh();
        neutral(e); tz_param(e, P_DECAY, 0.75f);
        tz_set_rate(e, (float)RATE);
        for (int i = 0; i < N; i++) il[i] = i < RATE ? 0.3f * sinf(2.0f * 3.14159265f * 880.0f * i / RATE) : 0.0f;
        tz_process(e, il, il, ol, or_, RATE + RATE / 2);
        tz_param(e, P_DIVE, 1.0f);
        tz_process(e, il + RATE * 3 / 2, il + RATE * 3 / 2, ol + RATE * 3 / 2, or_ + RATE * 3 / 2, RATE * 2);
        double before = rms(ol + RATE, RATE / 4), stopped = rms(ol + RATE * 3, RATE / 4);
        double low = tone(ol + RATE * 3 / 2 + RATE / 5, RATE / 4, 600.0), hi = tone(ol + RATE * 3 / 2 + RATE / 5, RATE / 4, 880.0);
        tz_param(e, P_DIVE, 0.0f);
        tz_process(e, il + RATE * 7 / 2, il + RATE * 7 / 2, ol + RATE * 7 / 2, or_ + RATE * 7 / 2, RATE * 2);
        double back = rms(ol + RATE * 5, RATE / 4);
        wav("dive", ol, or_, RATE * 11 / 2);
        char t[200]; snprintf(t, sizeof t, "playing %.4f, falling in pitch (600 vs 880 Hz: %.2f), stopped %.5f, spun up again %.4f",
                              before, low / (hi + 1e-12), stopped, back);
        check(stopped < before * 0.05 && back > stopped * 5.0 && low > hi * 0.5, t);
    }

    printf("BREATHE, TRAVEL, ECHO, SWELL\n");
    {
        double lv[2];
        for (int k = 0; k < 2; k++) {
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_DECAY, 0.55f); tz_param(e, P_BREATHE, k ? 0.8f : 0.0f);
            tz_set_rate(e, (float)RATE);
            rs = 8;
            for (int i = 0; i < N; i++) il[i] = i < RATE * 3 ? 0.4f * noise() : 0.0f;
            tz_process(e, il, il, ol, or_, RATE * 5);
            lv[k] = rms(ol + RATE * 2, RATE / 2) / (rms(ol + RATE * 4, RATE / 2) + 1e-12);
        }
        char t[160]; snprintf(t, sizeof t, "BREATHE: the tail while playing against after: %.2f (without %.2f)", lv[1], lv[0]);
        check(lv[1] < lv[0] * 0.5, t);

        tz_free(e); e = fresh();
        neutral(e); tz_param(e, P_MORPH, 0.0f); tz_param(e, P_TRAVEL, 1.0f); tz_param(e, P_DECAY, 0.5f);
        tz_set_rate(e, (float)RATE);
        memset(il, 0, 4 * N); for (int i = 0; i < RATE / 10; i++) il[i] = 0.5f * noise();
        tz_process(e, il, il, ol, or_, RATE / 5);
        float m0 = tz_travel(e);
        tz_process(e, il + RATE / 5, il + RATE / 5, ol + RATE / 5, or_ + RATE / 5, RATE * 4);
        float m1 = tz_travel(e);
        wav("travel", ol, or_, RATE * 4);
        snprintf(t, sizeof t, "TRAVEL: from PLATE (%.2f) the room moves on to %.2f as the tail dies", m0, m1);
        check(m0 < 0.15f && m1 > 0.6f, t);

        double ec[2];
        for (int k = 0; k < 2; k++) {
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_ECHO, k ? 0.6f : 0.0f); tz_param(e, P_PREDELAY, 0.5f); tz_param(e, P_DECAY, 0.0f);
            tz_param(e, P_MORPH, 0.5f);
            tz_set_rate(e, (float)RATE);
            memset(il, 0, 4 * N); il[0] = 1.0f;
            tz_process(e, il, il, ol, or_, RATE * 2);
            ec[k] = rms(ol + RATE / 2, RATE / 10);      /* (the second time round: 500 ms) */
            if (k) wav("echo", ol, or_, RATE * 2);
        }
        snprintf(t, sizeof t, "ECHO: a repeat at 2 x PRE-DELAY, x%.1f against without", ec[1] / (ec[0] + 1e-12));
        check(ec[1] > ec[0] * 3.0, t);

        double on[2];
        for (int k = 0; k < 2; k++) {
            tz_free(e); e = fresh();
            neutral(e); tz_param(e, P_SWELL, (float)k); tz_param(e, P_SWELL_TIME, 0.7f); tz_param(e, P_DECAY, 0.3f);
            tz_set_rate(e, (float)RATE);
            memset(il, 0, 4 * N);
            for (int i = RATE / 2; i < RATE * 3; i++) il[i] = 0.4f * sinf(2.0f * 3.14159f * 220.0f * i / RATE);
            tz_process(e, il, il, ol, or_, RATE * 3);
            on[k] = rms(ol + RATE / 2 + RATE / 10, RATE / 10) / (rms(ol + RATE * 2, RATE / 4) + 1e-12);
        }
        snprintf(t, sizeof t, "SWELL: the reverb 0.1 s after the note x%.3f of later (without x%.3f)", on[1], on[0]);
        check(on[1] < on[0] * 0.5, t);
    }

    printf("MIX, BYPASS, mono\n");
    {
        tz_free(e); e = fresh();
        tz_param(e, P_MIX, 0.0f);
        tz_set_rate(e, (float)RATE);
        for (int i = 0; i < RATE; i++) il[i] = 0.5f * sinf((float)i * 0.05f);
        tz_process(e, il, il, ol, or_, RATE);
        double err = 0;
        for (int i = 0; i < RATE; i++) err = fmax(err, fabs(ol[i] - il[i]));
        char t[160]; snprintf(t, sizeof t, "MIX 0: the dry signal untouched (%.6f)", err);
        check(err < 1e-5, t);

        tz_free(e); e = fresh();
        tz_param(e, P_MIX, 0.5f); tz_param(e, P_DECAY, 0.5f);
        tz_set_rate(e, (float)RATE);
        for (int i = 0; i < RATE; i++) il[i] = 0.5f * noise();
        tz_process(e, il, il, ol, or_, RATE);
        tz_param(e, P_BYPASS, 1.0f);
        for (int i = 0; i < RATE * 6; i++) il[i] = 0.4f * sinf((float)i * 0.03f);
        tz_process(e, il, il, ol, or_, RATE * 6);
        double tail = 0;
        for (int i = RATE / 10; i < RATE / 2; i++) tail += fabs(ol[i] - il[i]);
        err = 0;
        for (int i = RATE * 5; i < RATE * 6; i++) err = fmax(err, fabs(ol[i] - il[i]));
        snprintf(t, sizeof t, "bypassed: the tail rings out (%.3f), then the dry signal untouched (%.5f)", tail / (RATE * 0.4), err);
        check(tail > 1e-3 && err < 2e-3, t);

        tz_free(e); e = fresh();
        neutral(e); tz_param(e, P_DECAY, 0.5f);
        tz_set_rate(e, (float)RATE);
        memset(il, 0, 4 * N); il[0] = 1.0f;
        tz_process(e, il, il, ol, or_, RATE * 3);
        double sl = 0, sr = 0, sm = 0;
        for (int i = 0; i < RATE * 3; i++) { sl += (double)ol[i] * ol[i]; sr += (double)or_[i] * or_[i]; double m = 0.5 * (ol[i] + or_[i]); sm += m * m; }
        double corr = sm / (0.5 * (sl + sr) + 1e-30);
        snprintf(t, sizeof t, "stereo: wide, yet mono-compatible (the sum keeps %.0f %% of the energy)", corr * 100.0);
        check(corr > 0.25 && corr < 0.85, t);
    }

    /* ---- what a pedal must do while you play (each of these once went wrong) ---- */
    printf("a hit, then silence: the tail always comes\n");
    {
        const int L = RATE * 12;
        float *a = calloc(L, 4), *b = calloc(L, 4), *c = calloc(L, 4);
        char t[200];
#define RUN(from, len) for (int i_ = 0; i_ < (len); i_ += 256) tz_process(f, a + (from) + i_, a + (from) + i_, b + (from) + i_, c + (from) + i_, (len) - i_ < 256 ? (len) - i_ : 256)
#define WET(m, s) tz_t *f = fresh(); neutral(f); tz_param(f, P_MORPH, m); tz_param(f, P_DECAY, decay_for(s)); tz_param(f, P_MIX, 1.0f); \
        memset(a, 0, sizeof(float) * (size_t)L); rs = 5
        {   WET(0.45f, 3); tz_param(f, P_PREDELAY, 1.0f); tz_set_rate(f, (float)RATE);
            for (int i = 0; i < RATE / 20; i++) a[i] = 0.5f * noise();
            RUN(0, RATE * 3);
            double v = rms(b + RATE, RATE);
            snprintf(t, sizeof t, "PRE-DELAY 1 s: the tail after the silence %.4f", v); check(v > 0.02, t); tz_free(f); }
        {   WET(0.45f, 20); tz_set_rate(f, (float)RATE);
            for (int i = 0; i < RATE; i++) a[i] = 0.3f * noise();
            RUN(0, RATE * 2); tz_param(f, P_DIVE, 1); RUN(RATE * 2, RATE * 4); tz_param(f, P_DIVE, 0); RUN(RATE * 6, RATE * 2);
            double v = rms(b + RATE * 13 / 2, RATE);
            snprintf(t, sizeof t, "DIVE held for 4 s: the tail back after it %.4f", v); check(v > 0.01, t); tz_free(f); }
        {   WET(0.3f, 4); tz_param(f, P_ERA, ERA_NEON); tz_param(f, P_X, 0.32f); tz_set_rate(f, (float)RATE);
            for (int i = 0; i < RATE / 10; i++) a[i] = 0.7f * noise();
            for (int i = 0; i < 200; i++) a[RATE * 10 + i] = 0.02f * noise();
            RUN(0, RATE * 12);
            double v = rms(b + RATE * 10, RATE / 3);
            snprintf(t, sizeof t, "GATE: no old tail behind a quiet note 10 s later (%.5f)", v); check(v < 0.002, t); tz_free(f); }
        {   WET(0.3f, 2); tz_param(f, P_ERA, ERA_NEON); tz_param(f, P_X, 0.5f); tz_set_rate(f, (float)RATE);
            for (int i = 0; i < RATE * 4; i++) a[i] = 0.0032f * noise();
            RUN(0, RATE * 4);
            double v = rms(b + RATE * 2, RATE * 2) / rms(a, RATE * 4);
            snprintf(t, sizeof t, "GATE: quiet playing opens it too (wet x%.2f)", v); check(v > 0.2, t); tz_free(f); }
        {   double lv[5], lo = 1e9, hi = 0;
            for (int m = 0; m < 5; m++) { WET(0.25f * m, 2); tz_set_rate(f, (float)RATE);
                double z = 0;
                for (int i = 0; i < RATE * 8; i++) { z = z * 0.98 + 0.02 * noise(); a[i] = (float)(2.0 * z); }
                RUN(0, RATE * 8);
                lv[m] = 20.0 * log10(rms(b + RATE * 5, RATE * 3) / rms(a, RATE * 8)); lo = fmin(lo, lv[m]); hi = fmax(hi, lv[m]); tz_free(f); }
            snprintf(t, sizeof t, "MORPH: one loudness all the way (%.1f %.1f %.1f %.1f %.1f dB)", lv[0], lv[1], lv[2], lv[3], lv[4]); check(hi - lo < 6.5, t); }
        {   WET(0.08f, 8); tz_param(f, P_TRAVEL, 0.9f); tz_param(f, P_MOD, 0.0f); tz_set_rate(f, (float)RATE);
            for (int i = 0; i < RATE * 3; i++) a[i] = 0.3f * sinf(2.0f * 3.14159265f * 1000.0f * (float)(i % 48) / 48000.0f);
            RUN(0, RATE * 7);
            double best = 0, at = 0;
            for (double ct = -200; ct <= 200; ct += 4) { double v = tone(b + RATE * 5, RATE / 4, 1000.0 * pow(2.0, ct / 1200.0)); if (v > best) { best = v; at = ct; } }
            snprintf(t, sizeof t, "TRAVEL: the tail stays in tune (%.0f cents after 2 s)", at); check(fabs(at) < 25, t); tz_free(f); }
        free(a); free(b); free(c);
#undef RUN
#undef WET
    }

    printf("the CPU\n");
    {
        tz_free(e); e = fresh();
        tz_param(e, P_MORPH, 0.5f); tz_param(e, P_ERA, ERA_STERNSTAUB); tz_param(e, P_X, 0.7f); tz_param(e, P_MOD, 0.8f);
        tz_param(e, P_ECHO, 0.4f);
        rs = 1;
        for (int i = 0; i < N; i++) { il[i] = 0.3f * noise(); ir[i] = 0.3f * noise(); }
        /* (all three reverbs at once: MORPH sweeping) */
        clock_t c0 = clock();
        int done = 0;
        for (int k = 0; k < 2; k++)
            for (int b = 0; b < N; b += 256) {
                tz_param(e, P_MORPH, 0.5f + 0.5f * sinf((float)b * 0.0001f));
                tz_process(e, il + b, ir + b, ol + b, or_ + b, 256);
                done += 256;
            }
        double sec = (double)(clock() - c0) / CLOCKS_PER_SEC, audio = (double)done / RATE;
        char t[100]; snprintf(t, sizeof t, "everything on: %.1f %% of one core (48 kHz, 2x inside)", 100.0 * sec / audio);
#if defined(__SANITIZE_ADDRESS__)
        printf("  (with the address sanitizer the time says nothing: %s)\n", t);
#else
        check(sec / audio < 0.4, t);
#endif
    }
    tz_free(e);
    free(il); free(ir); free(ol); free(or_); free(tmp); free(tmp2);
    /* clicks: every knob jumped while sound plays (each one up and down from its default). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of the loudest window before or after) - a click stands out */
    {
        static float kl_[8000], kr_[8000], ki_[64], kj_[64];
        float worst = 0.0f;
        char worstWhat[64] = "";
        int nanAt = -1;
        for (int p = 0; p < TZ_NPARAM; p++) {
            if (0) continue;
            for (int dir = 0; dir < 2; dir++) {
                const float mx = tz_param_max(p), def = tz_param_info(p)->def, to = dir ? (def > mx / 2 ? 0.0f : mx) : (def > mx / 2 ? mx * 0.2f : mx * 0.8f);
                tz_t *k_ = tz_new(48000.0f);
                for (int i = 0; i < TZ_NPARAM; i++) tz_param(k_, i, tz_param_info(i)->def);
                
                long ph_ = 0;
                int at = 0;
                #define GO(n_) for (int k = 0; k < (n_); k += 64) { int m = (n_) - k < 64 ? (n_) - k : 64; for (int i = 0; i < m; i++, ph_++) { double t_ = ph_ / 48000.0, a_ = 0, b_ = 0; for (int h = 1; h <= 30; h++) { a_ += sin(2 * M_PI * 110 * h * t_) / h; b_ += sin(2 * M_PI * 165 * h * t_) / h; } ki_[i] = (float)(0.1 * a_); kj_[i] = (float)(0.1 * b_); } tz_process(k_, ki_, kj_, kl_ + at, kr_ + at, m); at += m; }
                GO(1000); at = 0;
                (void)0;
                GO(3008); at = 0;
                GO(1792);
                tz_param(k_, p, to);
                GO(4800);
                #undef GO
                #define HF(w_) ({ double s_ = 0; for (int i_ = ((w_) * 64 > 2 ? (w_) * 64 : 2); i_ < ((w_) + 1) * 64; i_++) { float a_ = kl_[i_] - 2 * kl_[i_ - 1] + kl_[i_ - 2], b_ = kr_[i_] - 2 * kr_[i_ - 1] + kr_[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
                double bef[28], aft[38], burst = 0;
                for (int q = 0; q < 28; q++) bef[q] = HF(q);
                for (int q = 28; q < 40; q++) if (HF(q) > burst) burst = HF(q);
                for (int q = 50; q < 88; q++) aft[q - 50] = HF(q);
                #undef HF
                for (int i = 0; i < 28; i++) for (int j = i + 1; j < 28; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
                for (int i = 0; i < 38; i++) for (int j = i + 1; j < 38; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
                double usual = (bef[14] > aft[19] ? bef[14] : aft[19]) + 1e-9;
                if (bef[27] / 4 > usual) usual = bef[27] / 4;
                if (aft[37] / 4 > usual) usual = aft[37] / 4;
                float ratio = (float)(burst / usual);
                for (int i = 0; i < 6592; i++) if (!isfinite(kl_[i]) || !isfinite(kr_[i])) nanAt = p;
                if (ratio > worst) { worst = ratio; snprintf(worstWhat, sizeof worstWhat, "%s%s", tz_param_info(p)->name, dir ? " (all the way)" : ""); }
                tz_free(k_);
            }
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 25.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
        if (nanAt >= 0) { printf("FAIL: click test: NaN (parameter %d)\n", nanAt); fails++; }
    }
    /* idle: once the tail has died away, silence costs (almost) nothing - and a new sound comes back at once */
    {
        tz_t *z = tz_new(48000);
        static float il[256], ir[256], ol[256], orr[256];
        for (int i = 0; i < 64; i++) { il[i] = ir[i] = 0.5f * sinf((float)i * 0.3f); }
        tz_process(z, il, ir, ol, orr, 256);
        for (int i = 0; i < 256; i++) il[i] = ir[i] = 0.0f;
        for (int i = 0; i < 48000 * 60; i += 256) tz_process(z, il, ir, ol, orr, 256);   /* (the tail dies away) */
        clock_t c0 = clock();
        for (int i = 0; i < 48000 * 10; i += 256) tz_process(z, il, ir, ol, orr, 256);
        double idle = (double)(clock() - c0) / CLOCKS_PER_SEC / 10.0 * 100.0;
        for (int i = 0; i < 256; i++) il[i] = ir[i] = 0.5f * sinf((float)i * 0.3f);
        float pk = 0.0f;
        for (int b = 0; b < 8; b++) { tz_process(z, il, ir, ol, orr, 256); for (int i = 0; i < 256; i++) pk = fmaxf(pk, fabsf(ol[i])); }
        printf("  idle: %.2f %% of one core; after the silence the sound is back: peak %.3f\n", idle, pk);
        if (idle > 1.0) { printf("FAIL: idle costs %.2f %% of a core\n", idle); fails++; }
        if (!(pk > 0.01f)) { printf("FAIL: no sound after a long silence\n"); fails++; }
        tz_free(z);
    }
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
