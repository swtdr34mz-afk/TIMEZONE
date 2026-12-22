/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* TIMEZONE's engine (see timezone.h for the chain). Double precision throughout. */
#include "timezone.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define NL 16                     /* lines per network */
#define NAP 4                     /* input diffusers per side */
#define MAX_RATE 192000.0
#define HB_TAPS 63                /* the halfband filters of the oversampling */
#define NER 24                    /* the hall's early reflections per side */
#define NCER 10                   /* the cosmic ones (sparse) */
#define NGRAIN 4

/* ----------------------------------------------------------------------------------- pieces --- */
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double smooth01(double a, double b, double x) { double t = clampd((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
static double lp1(double a, double s, double x) { return s + a * (x - s); }
static double onepole(double hz, double rate) { return 1.0 - exp(-2.0 * PI * hz / rate); }

/* a random number generator (xorshift), one per instance */
static double rnd(uint64_t *s)
{
    uint64_t x = *s;
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    *s = x;
    return (double)(x >> 11) * (1.0 / 9007199254740992.0);     /* 0..1 */
}
static double rnds(uint64_t *s) { return rnd(s) * 2.0 - 1.0; }
/* sin(pi x) for x in 0..1 (Bhaskara: within 0.2 %) */
static double sinpi01(double x) { double p = x * (1.0 - x); return 16.0 * p / (5.0 - 4.0 * p); }

/* a delay line (power of two, read with a cubic between the samples) */
typedef struct { double *b; int mask, w; } dl_t;
static int dl_alloc(dl_t *d, int len)
{
    int n = 1;
    while (n < len + 8) n <<= 1;
    double *b = (double *)calloc((size_t)n, sizeof(double));
    if (!b) return 0;
    free(d->b);
    d->b = b; d->mask = n - 1; d->w = 0;
    return 1;
}
static void dl_free(dl_t *d) { free(d->b); d->b = 0; }
static void dl_clear(dl_t *d) { if (d->b) memset(d->b, 0, sizeof(double) * (size_t)(d->mask + 1)); }
static void dl_write(dl_t *d, double x) { d->b[d->w] = x; d->w = (d->w + 1) & d->mask; }
static double dl_tap(const dl_t *d, int k) { return d->b[(d->w - 1 - k) & d->mask]; }   /* k samples back (0: newest) */
/* delay >= 1 sample: read before this sample's write (4-point Hermite) */
static double dl_read(const dl_t *d, double delay)
{
    if (delay < 1.0) delay = 1.0;
    double fi = floor(delay);
    int i = (int)fi;
    double f = delay - fi;
    double xm1 = d->b[(d->w - i + 1) & d->mask], x0 = d->b[(d->w - i) & d->mask];
    double x1 = d->b[(d->w - i - 1) & d->mask], x2 = d->b[(d->w - i - 2) & d->mask];
    double c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

/* a Schroeder allpass (fixed length) */
typedef struct { dl_t d; int len; } ap_t;
static double ap_run(ap_t *a, double x, double g)
{
    double z = dl_tap(&a->d, a->len - 1);
    double w = x + g * z;
    dl_write(&a->d, w);
    return z - g * w;
}
/* an allpass whose length moves (the plate's modulated ones) */
static double apm_run(dl_t *d, double x, double len, double g)
{
    double z = dl_read(d, len);
    double w = x + g * z;
    dl_write(d, w);
    return z - g * w;
}

/* a state-variable filter (TPT, Simper): lowpass, highpass, shelves - calm when its frequency moves */
typedef struct { double ic1, ic2; } svf_t;
typedef struct { double a1, a2, a3, m0, m1, m2; } svfc_t;
enum { SV_LP, SV_HP, SV_LOSHELF, SV_HISHELF, SV_BP };
static void svf_coef(svfc_t *c, int type, double hz, double q, double db, double rate)
{
    hz = clampd(hz, 5.0, rate * 0.49);
    double g = tan(PI * hz / rate), k = 1.0 / q, A = pow(10.0, db / 40.0);
    if (type == SV_LOSHELF) g /= sqrt(A);
    if (type == SV_HISHELF) g *= sqrt(A);
    c->a1 = 1.0 / (1.0 + g * (g + k));
    c->a2 = g * c->a1;
    c->a3 = g * c->a2;
    switch (type) {
    case SV_LP: c->m0 = 0; c->m1 = 0; c->m2 = 1; break;
    case SV_HP: c->m0 = 1; c->m1 = -k; c->m2 = -1; break;
    case SV_BP: c->m0 = 0; c->m1 = 1; c->m2 = 0; break;
    case SV_LOSHELF: c->m0 = 1; c->m1 = k * (A - 1.0); c->m2 = A * A - 1.0; break;
    default: c->m0 = A * A; c->m1 = k * (1.0 - A) * A; c->m2 = 1.0 - A * A; break;
    }
}
static double svf_run(svf_t *s, const svfc_t *c, double x)
{
    double v3 = x - s->ic2;
    double v1 = c->a1 * s->ic1 + c->a2 * v3;
    double v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
    s->ic1 = 2.0 * v1 - s->ic1;
    s->ic2 = 2.0 * v2 - s->ic2;
    return c->m0 * x + c->m1 * v1 + c->m2 * v2;
}

/* the loops' soft ceiling: transparent below 1.5, never above 3 */
static double soft(double x)
{
    double a = fabs(x);
    if (a < 1.5) return x;
    double y = 1.5 + 1.5 * tanh((a - 1.5) / 1.5);
    return x < 0 ? -y : y;
}

/* a granular pitch shifter: four grains sliding through a window, each restarted with a little jitter (smooth, no
   flutter to hear); sin^2 windows a quarter apart add up to two */
typedef struct { dl_t d; double phase[NGRAIN], len[NGRAIN], base[NGRAIN]; double win; } gs_t;
static double gs_run(gs_t *p, double x, double ratio, uint64_t *rs)
{
    dl_write(&p->d, x);
    double y = 0.0;
    for (int k = 0; k < NGRAIN; k++) {
        p->phase[k] += 1.0 / p->len[k];
        if (p->phase[k] >= 1.0) {
            p->phase[k] -= 1.0;
            p->len[k] = p->win * (0.85 + 0.3 * rnd(rs));
            p->base[k] = 2.0 + 0.004 * p->win * rnd(rs);
        }
        double ph = p->phase[k];
        double span = fabs(1.0 - ratio) * p->len[k];
        double dly = p->base[k] + (ratio > 1.0 ? (1.0 - ph) : ph) * span;
        double w = sinpi01(ph);
        y += dl_read(&p->d, dly) * w * w;
    }
    return 0.5 * y;
}
static void gs_init(gs_t *p, double win)
{
    p->win = win;
    for (int k = 0; k < NGRAIN; k++) { p->phase[k] = (double)k / NGRAIN; p->len[k] = win; p->base[k] = 2.0; }
}

/* the halfband filters for the oversampling (a windowed sinc, Kaiser) */
static double bessel_i0(double x)
{
    double s = 1.0, t = 1.0;
    for (int k = 1; k < 30; k++) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; }
    return s;
}
static void halfband(double *h)
{
    const int M = HB_TAPS - 1;
    const double beta = 8.0;
    for (int n = 0; n < HB_TAPS; n++) {
        double m = n - M / 2.0;
        double sinc = fabs(m) < 1e-9 ? 0.5 : sin(PI * m * 0.5) / (PI * m);
        double r = 2.0 * n / M - 1.0;
        h[n] = sinc * bessel_i0(beta * sqrt(fmax(0.0, 1.0 - r * r))) / bessel_i0(beta);
    }
}

/* ---------------------------------------------------------------------------- the networks --- */
/* FREEZE: moving reads lose a little treble on every round, so the held tail sank by 2 dB in ten seconds. Its level is
   measured when it is caught, and the loop given back just what it loses (never more than 0.05 dB a round) */
static void hold_trim(double energy, double *esm, double *eref, double *trim, double hold, double a, double settled)
{
    *esm = lp1(a, *esm, energy);
    if (hold < 0.99) { *eref = 0.0; *trim = 1.0; return; }
    if (settled < 1.0) *eref = *esm;            /* (the first second and a half: the measuring itself settles) */
    *trim = *esm > 1e-12 ? 1.0 + clampd(0.03 * log(*eref / *esm), 0.0, 0.006) : 1.0;
}

typedef struct {
    dl_t line[NL];
    ap_t diff[NL];                /* a diffuser in each line's loop */
    double base[NL];              /* the lines' lengths at size 1 (samples) */
    double lo[NL], hs[NL], dc[NL];
    double gl[NL], gm[NL], gh[NL];   /* the three bands' gains */
    double spin[NL], spin_inc[NL];
    double wander[NL], wtarget[NL], wstep[NL]; int wcount[NL];
    double rot[NL / 2], rot_inc[NL / 2], rc[NL / 2], rsn[NL / 2];
    double mcur[NL], mstep[NL];   /* (the modulation, worked out every 16 samples and ramped between) */
    int mctr;
    double o[NL];
    double energy;
    double esm, eref, trim;       /* FREEZE: the level when it was caught, kept (hold_trim) */
} fdn_t;

static void fdn_alloc(fdn_t *f, const double *ms, const double *dms, double rate, double maxsize, uint64_t *rs)
{
    for (int i = 0; i < NL; i++) {
        f->base[i] = ms[i] * rate / 1000.0;
        dl_alloc(&f->line[i], (int)(f->base[i] * maxsize + 0.006 * rate + 16.0));
        f->diff[i].len = (int)(dms[i] * rate / 1000.0);
        if (f->diff[i].len < 2) f->diff[i].len = 2;
        dl_alloc(&f->diff[i].d, f->diff[i].len + 4);
        f->spin[i] = rnd(rs) * 2.0 * PI;
        f->spin_inc[i] = 2.0 * PI * (0.13 + 1.1 * rnd(rs)) / rate;
        f->wander[i] = f->wtarget[i] = 0.0; f->wstep[i] = 0.0; f->wcount[i] = 0;
    }
    for (int k = 0; k < NL / 2; k++) {
        f->rot[k] = rnd(rs) * 2.0 * PI;
        f->rot_inc[k] = 2.0 * PI * (0.021 + 0.05 * rnd(rs)) / rate;
    }
}
static void fdn_free(fdn_t *f) { for (int i = 0; i < NL; i++) { dl_free(&f->line[i]); dl_free(&f->diff[i].d); } }
static void fdn_clear(fdn_t *f)
{
    for (int i = 0; i < NL; i++) {
        dl_clear(&f->line[i]); dl_clear(&f->diff[i].d);
        f->lo[i] = f->hs[i] = f->dc[i] = f->o[i] = 0.0;
        f->mcur[i] = 0.0; f->mstep[i] = 0.0;
    }
    f->mctr = 0;
    f->energy = f->esm = f->eref = 0.0; f->trim = 1.0;
}
/* the three bands' gains for a decay (rt: mid, lo/hi: their multiples); hold: 0..1 (1: nothing lost) */
static void fdn_gains(fdn_t *f, double size, double diffuse, double rt, double lom, double him, double hold, double rate)
{
    for (int i = 0; i < NL; i++) {
        double len = f->base[i] * size + (double)f->diff[i].len * diffuse;   /* (the diffuser lengthens the loop) */
        double k = -6.907755278982137 * len / (rt * rate);
        double gm = exp(k), gl = exp(k / lom), gh = exp(k / him);
        f->gm[i] = (gm + (1.0 - gm) * hold) * f->trim;
        f->gl[i] = (gl + (1.0 - gl) * hold) * f->trim;
        f->gh[i] = (gh + (1.0 - gh) * hold) * f->trim;
    }
}
/* the modulation of one line: spin (a wave) and wander (a slow random walk) */
static double modwave(double ph, int wave)
{
    switch (wave) {
    case WAVE_TRIANGLE: { double t = ph / (2.0 * PI); t -= floor(t); return 4.0 * fabs(t - 0.5) - 1.0; }
    case WAVE_SQUARE: return tanh(4.0 * sin(ph));
    case WAVE_RANDOM: return 0.0;
    default: return sin(ph);
    }
}
typedef struct {
    double size, depth, spinrate, diffg;   /* depth in samples */
    double alo, ahi;                       /* the band splits */
    int wave;
    double wanderamt;
} fdn_set_t;
static void fdn_run(fdn_t *f, const fdn_set_t *s, double inl, double inr, double *outl, double *outr, uint64_t *rs,
                    double dca)
{
    double y[NL];
    if (f->mctr-- <= 0) {
        f->mctr = 15;
        for (int i = 0; i < NL; i++) {
            f->spin[i] += 16.0 * f->spin_inc[i] * s->spinrate;
            if (f->spin[i] > 2.0 * PI) f->spin[i] -= 2.0 * PI;
            f->wcount[i] -= 16;
            if (f->wcount[i] <= 0) {
                f->wcount[i] = 2000 + (int)(rnd(rs) * 30000.0);
                f->wtarget[i] = rnds(rs);
                f->wstep[i] = (f->wtarget[i] - f->wander[i]) / (double)f->wcount[i];
            }
            f->wander[i] += 16.0 * f->wstep[i];
            double m = s->wave == WAVE_RANDOM ? f->wander[i] : (1.0 - s->wanderamt) * modwave(f->spin[i], s->wave) + s->wanderamt * f->wander[i];
            double d = f->base[i] * s->size + s->depth * (1.0 + m);
            f->mstep[i] = f->mcur[i] > 0.0 ? (d - f->mcur[i]) / 16.0 : 0.0;
            if (f->mcur[i] <= 0.0) f->mcur[i] = d;
        }
        for (int k = 0; k < NL / 2; k++) {
            f->rot[k] += 16.0 * f->rot_inc[k];
            if (f->rot[k] > 2.0 * PI) f->rot[k] -= 2.0 * PI;
            double a = 0.35 * sin(f->rot[k]);
            f->rc[k] = cos(a); f->rsn[k] = sin(a);
        }
    }
    for (int i = 0; i < NL; i++) {
        f->mcur[i] += f->mstep[i];
        double o = dl_read(&f->line[i], f->mcur[i]);
        f->o[i] = o;
        /* three bands, each losing its own way */
        f->lo[i] = lp1(s->alo, f->lo[i], o);
        f->hs[i] = lp1(s->ahi, f->hs[i], o);
        double hi = o - f->hs[i];
        double v = f->gm[i] * o + (f->gl[i] - f->gm[i]) * f->lo[i] + (f->gh[i] - f->gm[i]) * hi;
        if (s->diffg > 0.001) v = ap_run(&f->diff[i], v, s->diffg);
        else dl_write(&f->diff[i].d, v);
        y[i] = v;
    }
    /* the matrix: pairs turned by slowly moving angles, then a Hadamard (orthogonal: the loop loses nothing to it) */
    for (int k = 0; k < NL / 2; k++) {
        double c = f->rc[k], sn = f->rsn[k];
        double p = y[2 * k], q = y[2 * k + 1];
        y[2 * k] = c * p - sn * q;
        y[2 * k + 1] = sn * p + c * q;
    }
    for (int h = 1; h < NL; h <<= 1)
        for (int i = 0; i < NL; i += h << 1)
            for (int j = i; j < i + h; j++) { double a = y[j], b = y[j + h]; y[j] = a + b; y[j + h] = a - b; }
    double e = 0.0;
    for (int i = 0; i < NL; i++) {
        double v = 0.25 * y[i] + ((i & 1) ? inr : inl) * ((i & 2) ? -0.35 : 0.35) * ((i & 4) ? 0.8 : 1.0);
        f->dc[i] = lp1(dca, f->dc[i], v);
        v = soft(v - f->dc[i]);
        dl_write(&f->line[i], v);
        e += v * v;
    }
    f->energy = e;
    /* the outputs: two different sign patterns over the lines (decorrelated, mono-compatible) */
    static const double pl[NL] = { 1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, -1, 1 };
    static const double pr[NL] = { 1, 1, -1, 1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1, -1, -1 };
    double l = 0.0, r = 0.0;
    for (int i = 0; i < NL; i++) { l += pl[i] * f->o[i]; r += pr[i] * f->o[i]; }
    *outl = l * 0.25;
    *outr = r * 0.25;
}

/* the plate: Dattorro's figure-eight tank (its lengths at 29761 Hz, scaled) */
typedef struct {
    ap_t in[4];
    dl_t mapl, mapr, d1l, d2l, d1r, d2r;
    ap_t a2l, a2r;
    double lol, hsl, lor, hsr, dcl, dcr;
    double gl, gm, gh;
    double lfo, lfo_inc;
    double scale;
    double fbl, fbr;
    double energy;
    double esm, eref, trim;
} plate_t;
static const int PL_IN[4] = { 142, 107, 379, 277 };
static void plate_alloc(plate_t *p, double rate, uint64_t *rs)
{
    double sc = rate / 29761.0;
    p->scale = sc;
    for (int k = 0; k < 4; k++) { p->in[k].len = (int)(PL_IN[k] * sc); dl_alloc(&p->in[k].d, p->in[k].len + 4); }
    double mx = 1.3 * sc;
    dl_alloc(&p->mapl, (int)((672 + 40) * mx)); dl_alloc(&p->mapr, (int)((908 + 40) * mx));
    dl_alloc(&p->d1l, (int)(4453 * mx)); dl_alloc(&p->d2l, (int)(3720 * mx));
    dl_alloc(&p->d1r, (int)(4217 * mx)); dl_alloc(&p->d2r, (int)(3163 * mx));
    p->a2l.len = (int)(1800 * sc); dl_alloc(&p->a2l.d, p->a2l.len + 4);
    p->a2r.len = (int)(2656 * sc); dl_alloc(&p->a2r.d, p->a2r.len + 4);
    p->lfo = rnd(rs) * 2.0 * PI;
    p->lfo_inc = 2.0 * PI * 0.9 / rate;
}
static void plate_free(plate_t *p)
{
    for (int k = 0; k < 4; k++) dl_free(&p->in[k].d);
    dl_free(&p->mapl); dl_free(&p->mapr); dl_free(&p->d1l); dl_free(&p->d2l); dl_free(&p->d1r); dl_free(&p->d2r);
    dl_free(&p->a2l.d); dl_free(&p->a2r.d);
}
static void plate_clear(plate_t *p)
{
    for (int k = 0; k < 4; k++) dl_clear(&p->in[k].d);
    dl_clear(&p->mapl); dl_clear(&p->mapr); dl_clear(&p->d1l); dl_clear(&p->d2l); dl_clear(&p->d1r); dl_clear(&p->d2r);
    dl_clear(&p->a2l.d); dl_clear(&p->a2r.d);
    p->lol = p->hsl = p->lor = p->hsr = p->dcl = p->dcr = p->fbl = p->fbr = p->energy = p->esm = p->eref = 0.0; p->trim = 1.0;
}
/* (gains per half of the figure eight) */
static void plate_gains(plate_t *p, double psize, double rt, double lom, double him, double hold, double rate)
{
    double half = (672 + 4453 + 1800 + 3720) * p->scale * psize;
    double k = -6.907755278982137 * half / (rt * rate);
    double gm = exp(k), gl = exp(k / lom), gh = exp(k / him);
    p->gm = (gm + (1.0 - gm) * hold) * p->trim; p->gl = (gl + (1.0 - gl) * hold) * p->trim; p->gh = (gh + (1.0 - gh) * hold) * p->trim;
}
static void plate_run(plate_t *p, double x, double psize, double excursion, double indiff, double alo, double ahi,
                      double dca, double *outl, double *outr)
{
    const double sc = p->scale * psize;
    for (int k = 0; k < 4; k++) x = ap_run(&p->in[k], x, k < 2 ? 0.75 * indiff : 0.625 * indiff);
    p->lfo += p->lfo_inc;
    if (p->lfo > 2.0 * PI) p->lfo -= 2.0 * PI;
    double ml = excursion * sin(p->lfo), mr = excursion * cos(p->lfo * 1.13);
    /* left half */
    double l = x + p->fbr;
    l = apm_run(&p->mapl, l, 672.0 * sc + excursion + ml, -0.7);
    dl_write(&p->d1l, l);
    double t = dl_read(&p->d1l, 4453.0 * sc);
    p->lol = lp1(alo, p->lol, t); p->hsl = lp1(ahi, p->hsl, t);
    t = p->gm * t + (p->gl - p->gm) * p->lol + (p->gh - p->gm) * (t - p->hsl);
    t = ap_run(&p->a2l, t, 0.5);
    dl_write(&p->d2l, t);
    double fl = dl_read(&p->d2l, 3720.0 * sc);
    p->dcl = lp1(dca, p->dcl, fl);
    /* right half */
    double r = x + p->fbl;
    r = apm_run(&p->mapr, r, 908.0 * sc + excursion + mr, -0.7);
    dl_write(&p->d1r, r);
    double u = dl_read(&p->d1r, 4217.0 * sc);
    p->lor = lp1(alo, p->lor, u); p->hsr = lp1(ahi, p->hsr, u);
    u = p->gm * u + (p->gl - p->gm) * p->lor + (p->gh - p->gm) * (u - p->hsr);
    u = ap_run(&p->a2r, u, 0.5);
    dl_write(&p->d2r, u);
    double fr = dl_read(&p->d2r, 3163.0 * sc);
    p->dcr = lp1(dca, p->dcr, fr);
    p->fbl = soft(fl - p->dcl);
    p->fbr = soft(fr - p->dcr);
    p->energy = p->fbl * p->fbl + p->fbr * p->fbr;
    /* the output taps */
#define TAP(d, n) dl_read(&(d), (double)(n) * sc)
#define TAPA(a, n) dl_read(&(a).d, (double)(n) * sc + 1.0)
    *outl = 0.6 * (TAP(p->d1r, 266) + TAP(p->d1r, 2974) - TAPA(p->a2r, 1913) + TAP(p->d2r, 1996) - TAP(p->d1l, 1990)
                   - TAPA(p->a2l, 187) - TAP(p->d2l, 1066));
    *outr = 0.6 * (TAP(p->d1l, 353) + TAP(p->d1l, 3627) - TAPA(p->a2l, 1228) + TAP(p->d2l, 2673) - TAP(p->d1r, 2111)
                   - TAPA(p->a2r, 335) - TAP(p->d2r, 121));
#undef TAP
#undef TAPA
}

/* ------------------------------------------------------------------------------ the engine --- */
struct tz_s {
    double rate, ir;              /* the host's rate, the rate inside */
    int os;                       /* 1 or 2 */
    float target[TZ_NPARAM];
    double cc74;
    uint64_t rs;
    /* smoothed (base rate) */
    double s_morph, s_travel, s_breathe, s_rt, s_pre, s_low, s_high, s_mod, s_mix, s_x, s_echo, s_width;
    double s_freeze, s_byp, s_swell_on;
    double s_size;                /* (slow: the lines' lengths) */
    double era_w[ERA_COUNT];
    double a20, a80, a300, a_era, k_elp, k_ehp, k_f30, k_f8, k_f3, k_f20, k_d25, k_d12, k_fa, k_fs;
    int ctr;
    /* the oversampling */
    double hb[HB_TAPS];
    double up_hist[2][HB_TAPS], dn_hist[2][HB_TAPS];
    int up_pos, dn_pos;
    /* inside */
    dl_t vib[2]; double vib_ph;
    dl_t pre[2]; double echo_lp[2], echo_hp[2];
    ap_t idiff[2][NAP];
    dl_t erbuf[2];
    double er_d[2][NER], er_g[2][NER];
    double cer_d[NCER], cer_g[NCER]; int cer_c[NCER];
    ap_t bloom[2][4];
    fdn_t hall, cosmic;
    plate_t plate;
    gs_t glit[2], glit2[2];
    svf_t glit_hp[2], glit_lp[2]; svfc_t c_glit_hp, c_glit_lp;
    double glit_fb[2];
    /* the eras' converters */
    svf_t aa[2][2], rc[2][2]; svfc_t c_aa13, c_aa15, c_rc13, c_rc14;
    svf_t aa2[2][2], rc2[2][2];
    double sh_ph[2], sh_ph2[2], sh_val[2][2], gr_env[2];
    /* the coefficients (inside) */
    fdn_set_t hs, cs;
    double bloom_g, cer_w, p_size, p_exc, p_size_t, p_exc_t, h_size, c_size, v_plate, v_hall, v_cos, k_w, k_esm, k_in, act, hold_n, i_plate, i_hall, i_cos, alo, ahi, dca, dens, w_plate, w_hall, w_cos, w_er, morph_eff, glitter;
    /* base rate: the tone */
    svf_t lo_hp[2], lo_sh[2], hi_lp[2], hi_sh[2];
    svfc_t c_lo_hp, c_lo_sh, c_hi_lp, c_hi_sh;
    /* detectors */
    double env_fast, env_slow, env_rms, env_db;
    double gate_ref;                      /* the gate: how loud you have been playing (dB) */
    long quiet_n;                         /* samples in a row: nothing in, nothing left in the tanks and the pre-delay */
    double age, travel_ph;
    double duck, duck_t;
    double swell_g;
    /* the gate (NEON) */
    double gate_open, gate_g;
    /* reverse (KONFETTI) */
    dl_t rev[2]; double rev_ph; int rev_len;
    /* glitch (CHROM) */
    dl_t gbuf[2];
    int g_state, g_left, g_slice, g_rep, g_pos; double g_start, g_amp, g_decim, g_crush, g_fade, g_ph, g_hold[2];
    double g_decay;
    /* dive (the tape) */
    dl_t tape[2]; double t_speed, t_lag, t_xf, t_lp[2][2];
    int t_mode;                   /* 0 live, 1 tape */
    /* meters */
    double m_in, m_out, m_tail, m_a;
};

static const double HALL_MS[NL] = { 23.13, 26.41, 29.71, 33.07, 37.13, 41.11, 43.73, 47.93, 53.29, 59.91, 63.37, 67.13, 71.83, 79.07, 87.91, 97.31 };
static const double HALL_DMS[NL] = { 1.31, 1.73, 2.11, 2.53, 2.87, 3.19, 3.61, 4.07, 1.49, 1.97, 2.29, 2.71, 3.07, 3.43, 3.89, 4.31 };
static const double COS_MS[NL] = { 47.3, 53.9, 61.1, 67.9, 73.7, 83.3, 91.1, 101.9, 109.3, 121.7, 131.9, 143.3, 157.1, 167.9, 181.7, 199.3 };
static const double COS_DMS[NL] = { 7.13, 9.37, 11.71, 13.93, 16.07, 18.89, 21.13, 23.71, 8.29, 10.43, 12.97, 15.11, 17.53, 19.79, 22.37, 25.91 };

/* the hall's early reflections: a shoebox 26 x 17 x 10 m, the images of the source in its walls up to the second
   order, heard by two microphones 1.2 m apart; times after the direct sound */
static void early_reflections(tz_t *e)
{
    const double Lx = 26.0, Ly = 17.0, Lz = 10.0, c = 343.0;
    const double sx = 9.0, sy = 5.5, sz = 1.6;
    double mic[2][3] = { { 16.4, 10.5, 1.8 }, { 17.6, 10.5, 1.8 } };
    for (int ch = 0; ch < 2; ch++) {
        double cd[200], cg[200]; int n = 0;
        double direct = sqrt((mic[ch][0] - sx) * (mic[ch][0] - sx) + (mic[ch][1] - sy) * (mic[ch][1] - sy) + (mic[ch][2] - sz) * (mic[ch][2] - sz));
        for (int a = -2; a <= 2; a++)
            for (int b = -2; b <= 2; b++)
                for (int d = -1; d <= 1; d++) {
                    int order = abs(a) + abs(b) + abs(d);
                    if (order == 0 || order > 3 || n >= 200) continue;
                    double ix = (a & 1) ? (a + 1) * Lx - sx : a * Lx + sx;
                    double iy = (b & 1) ? (b + 1) * Ly - sy : b * Ly + sy;
                    double iz = (d & 1) ? (d + 1) * Lz - sz : d * Lz + sz;
                    double dx = ix - mic[ch][0], dy = iy - mic[ch][1], dz = iz - mic[ch][2];
                    double dist = sqrt(dx * dx + dy * dy + dz * dz);
                    double t = (dist - direct) / c;
                    if (t <= 0.002 || t > 0.13) continue;
                    cd[n] = t;
                    cg[n] = pow(0.82, order) * direct / dist * (d != 0 ? 0.8 : 1.0);
                    n++;
                }
        /* the strongest NER */
        for (int k = 0; k < NER; k++) {
            int best = -1;
            for (int i = 0; i < n; i++) if (cg[i] > 0 && (best < 0 || cg[i] > cg[best])) best = i;
            if (best < 0) { e->er_d[ch][k] = 0.01; e->er_g[ch][k] = 0; continue; }
            e->er_d[ch][k] = cd[best];
            e->er_g[ch][k] = cg[best] * ((k & 1) ? -1.0 : 1.0);
            cg[best] = -1.0;
        }
    }
    /* the cosmic ones: few, far, wide */
    uint64_t r = 0x9E3779B97F4A7C15ull;
    for (int k = 0; k < NCER; k++) {
        e->cer_d[k] = 0.06 + 0.36 * (double)k / NCER + 0.02 * rnd(&r);
        e->cer_g[k] = (0.55 - 0.03 * k) * (rnd(&r) < 0.5 ? -1.0 : 1.0);
        e->cer_c[k] = k & 1;
    }
}

void tz_reset(tz_t *e)
{
    memset(e->up_hist, 0, sizeof e->up_hist); memset(e->dn_hist, 0, sizeof e->dn_hist);
    for (int c = 0; c < 2; c++) {
        dl_clear(&e->vib[c]); dl_clear(&e->pre[c]); dl_clear(&e->erbuf[c]);
        for (int k = 0; k < NAP; k++) dl_clear(&e->idiff[c][k].d);
        for (int k = 0; k < 4; k++) dl_clear(&e->bloom[c][k].d);
        dl_clear(&e->glit[c].d); dl_clear(&e->glit2[c].d);
        memset(&e->glit_hp[c], 0, sizeof(svf_t)); memset(&e->glit_lp[c], 0, sizeof(svf_t));
        e->glit_fb[c] = e->echo_lp[c] = e->echo_hp[c] = 0;
        for (int k = 0; k < 2; k++) {
            memset(&e->aa[c][k], 0, sizeof(svf_t)); memset(&e->rc[c][k], 0, sizeof(svf_t));
            memset(&e->aa2[c][k], 0, sizeof(svf_t)); memset(&e->rc2[c][k], 0, sizeof(svf_t));
            e->sh_val[c][k] = 0; e->t_lp[c][k] = 0;
        }
        e->sh_ph[c] = e->sh_ph2[c] = 0; e->gr_env[c] = 0;
        memset(&e->lo_hp[c], 0, sizeof(svf_t)); memset(&e->lo_sh[c], 0, sizeof(svf_t));
        memset(&e->hi_lp[c], 0, sizeof(svf_t)); memset(&e->hi_sh[c], 0, sizeof(svf_t));
        dl_clear(&e->rev[c]); dl_clear(&e->gbuf[c]); dl_clear(&e->tape[c]);
        e->g_hold[c] = 0;
    }
    fdn_clear(&e->hall); fdn_clear(&e->cosmic); plate_clear(&e->plate);
    e->env_fast = e->env_slow = e->env_rms = 0; e->env_db = -120; e->quiet_n = 0; e->age = 10; e->travel_ph = 0;
    e->duck = 0; e->swell_g = 1; e->gate_open = 0; e->gate_g = 1; e->gate_ref = -120; e->rev_ph = 0;
    e->g_state = 0; e->g_left = 0; e->g_amp = 0; e->g_decay = 0;
    e->t_speed = 1; e->t_lag = 0; e->t_xf = 0; e->t_mode = 0;
    e->m_in = e->m_out = e->m_tail = 0;
}

static void snap(tz_t *e)
{
    const float *t = e->target;
    e->s_morph = t[P_MORPH]; e->s_travel = t[P_TRAVEL]; e->s_breathe = t[P_BREATHE];
    e->s_rt = tz_decay_s(t[P_DECAY]); e->s_pre = tz_predelay_ms(t[P_PREDELAY]);
    e->s_low = t[P_LOW]; e->s_high = t[P_HIGH]; e->s_mod = t[P_MOD]; e->s_mix = t[P_MIX]; e->s_x = t[P_X];
    e->s_echo = t[P_ECHO]; e->s_width = t[P_WIDTH];
    e->s_freeze = t[P_FREEZE] > 0.5f; e->s_byp = t[P_BYPASS] > 0.5f; e->s_swell_on = t[P_SWELL] > 0.5f;
    e->s_size = 1.0;
    e->p_size = e->p_size_t = e->h_size = e->c_size = 0.0;   /* (set at once) */
    int era = (int)lroundf(t[P_ERA]);
    for (int k = 0; k < ERA_COUNT; k++) e->era_w[k] = k == era ? 1.0 : 0.0;
    e->ctr = 0;
}

void tz_set_rate(tz_t *e, float rate)
{
    double r = rate < 8000.0f ? 8000.0 : rate > MAX_RATE ? MAX_RATE : rate;
    e->rate = r;
    e->os = r < 64000.0 ? 2 : 1;
    e->ir = r * e->os;
    const double ir = e->ir, ms = ir / 1000.0;
    halfband(e->hb);
    uint64_t rs = 0x2545F4914F6CDD1Dull;
    for (int c = 0; c < 2; c++) {
        dl_alloc(&e->vib[c], (int)(8.0 * ms));
        dl_alloc(&e->pre[c], (int)(1010.0 * ms));
        static const double apms[2][NAP] = { { 4.71, 3.59, 12.73, 9.31 }, { 5.13, 3.17, 11.87, 8.63 } };
        for (int k = 0; k < NAP; k++) { e->idiff[c][k].len = (int)(apms[c][k] * ms); dl_alloc(&e->idiff[c][k].d, e->idiff[c][k].len + 4); }
        dl_alloc(&e->erbuf[c], (int)(450.0 * ms));
        static const double bms[2][4] = { { 47.3, 71.9, 97.1, 127.3 }, { 51.7, 67.3, 103.9, 131.1 } };
        for (int k = 0; k < 4; k++) { e->bloom[c][k].len = (int)(bms[c][k] * ms); dl_alloc(&e->bloom[c][k].d, e->bloom[c][k].len + 4); }
        dl_alloc(&e->glit[c].d, (int)(0.2 * ir)); gs_init(&e->glit[c], 0.085 * ir);
        dl_alloc(&e->glit2[c].d, (int)(0.3 * ir)); gs_init(&e->glit2[c], 0.07 * ir);
        dl_alloc(&e->rev[c], (int)(3.2 * r));
        dl_alloc(&e->gbuf[c], (int)(2.2 * r));
        dl_alloc(&e->tape[c], (int)(4.5 * r));
    }
    fdn_alloc(&e->hall, HALL_MS, HALL_DMS, ir, 1.6, &rs);
    fdn_alloc(&e->cosmic, COS_MS, COS_DMS, ir, 1.8, &rs);
    plate_alloc(&e->plate, ir, &rs);
    early_reflections(e);
    svf_coef(&e->c_glit_hp, SV_HP, 280.0, 0.707, 0, ir);
    svf_coef(&e->c_glit_lp, SV_LP, 9000.0, 0.707, 0, ir);
    svf_coef(&e->c_aa13, SV_LP, 13000.0, 0.6, 0, ir);   /* (two in a row: a 4-pole filter) */
    svf_coef(&e->c_rc13, SV_LP, 13000.0, 0.6, 0, ir);
    svf_coef(&e->c_aa15, SV_LP, 15500.0, 0.6, 0, ir);
    svf_coef(&e->c_rc14, SV_LP, 14000.0, 0.6, 0, ir);
    e->a20 = 1.0 - exp(-1.0 / (0.02 * r));
    e->a80 = 1.0 - exp(-1.0 / (0.08 * r));
    e->a300 = 1.0 - exp(-1.0 / (0.3 * r));
    e->a_era = 1.0 - exp(-1.0 / (0.12 * r));
    e->dca = onepole(4.0, ir);
    e->k_in = 1.0 - exp(-1.0 / (0.03 * ir)); e->k_w = 1.0 - exp(-1.0 / (0.002 * ir)); e->k_esm = 1.0 - exp(-32.0 / (0.4 * r));
    e->k_elp = onepole(6500.0, ir); e->k_ehp = onepole(90.0, ir);
    e->k_f30 = onepole(30.0, r); e->k_f8 = onepole(8.0, r); e->k_f3 = onepole(3.0, r); e->k_f20 = onepole(20.0, r);
    e->k_d25 = onepole(25.0, r); e->k_d12 = onepole(1.2, r); e->k_fa = onepole(300.0, r); e->k_fs = onepole(3.0, r);
    e->m_a = 1.0 - exp(-1.0 / (0.3 * r));
    tz_reset(e);
    snap(e);
}

tz_t *tz_new(float rate)
{
    tz_t *e = (tz_t *)calloc(1, sizeof(tz_t));
    if (!e) return 0;
    e->rs = 0x853C49E6748FEA9Bull;
    for (int p = 0; p < TZ_NPARAM; p++) e->target[p] = tz_param_info(p)->def;
    tz_set_rate(e, rate);
    return e;
}

void tz_free(tz_t *e)
{
    if (!e) return;
    for (int c = 0; c < 2; c++) {
        dl_free(&e->vib[c]); dl_free(&e->pre[c]); dl_free(&e->erbuf[c]);
        for (int k = 0; k < NAP; k++) dl_free(&e->idiff[c][k].d);
        for (int k = 0; k < 4; k++) dl_free(&e->bloom[c][k].d);
        dl_free(&e->glit[c].d); dl_free(&e->glit2[c].d);
        dl_free(&e->rev[c]); dl_free(&e->gbuf[c]); dl_free(&e->tape[c]);
    }
    fdn_free(&e->hall); fdn_free(&e->cosmic); plate_free(&e->plate);
    free(e);
}

void tz_param(tz_t *e, int p, float v)
{
    if (p < 0 || p >= TZ_NPARAM || isnan(v)) return;
    e->target[p] = v < 0.0f ? 0.0f : v > tz_param_max(p) ? tz_param_max(p) : v;
}

void tz_cc(tz_t *e, int cc, float v)
{
    if (cc == 74) e->cc74 = clampd(v, 0.0, 1.0) * 2.0 - 1.0;   /* (64: the knob as it is) */
}

float tz_in_level(const tz_t *e) { return (float)e->m_in; }
float tz_out_level(const tz_t *e) { return (float)e->m_out; }
float tz_tail_level(const tz_t *e) { return (float)e->m_tail; }
float tz_freeze_amount(const tz_t *e) { return (float)e->s_freeze; }
float tz_dive_speed(const tz_t *e) { return (float)e->t_speed; }
float tz_duck(const tz_t *e) { return (float)(1.0 - e->duck); }
float tz_travel(const tz_t *e) { return (float)e->morph_eff; }
float tz_swell(const tz_t *e) { return (float)e->swell_g; }
float tz_era_weight(const tz_t *e, int era) { return era < 0 || era >= ERA_COUNT ? 0.0f : (float)e->era_w[era]; }

/* the rooms change their size slowly - a line getting longer bends the pitch of what goes round in it, a little more
   each round (TRAVEL and MORPH bent the tail by more than a semitone): 5 cents a second at most; an empty room at once */
static double slew_size(double cur, double target, double energy, double per_s, double rate)
{
    if (cur <= 0.0 || energy < 1e-11) return target;
    double d = per_s * 32.0 / rate;
    return cur + clampd(target - cur, -d, d);
}

/* the coefficients (every 32 base samples, from the smoothed values) */
static void coefs(tz_t *e)
{
    const double ir = e->ir, r = e->rate;
    const double *w = e->era_w;
    /* where the room is: MORPH, carried on by TRAVEL as the tail dies away */
    double m = clampd(e->s_morph + e->s_travel * (1.0 - e->s_morph) * e->travel_ph * 0.95, 0.0, 1.0);
    e->morph_eff = m;
    double wp = 1.0 - smooth01(0.0, 0.5, m);
    double wh = m < 0.5 ? smooth01(0.0, 0.5, m) : 1.0 - smooth01(0.5, 1.0, m);
    double wc = smooth01(0.5, 1.0, m);
    e->w_plate = sqrt(wp); e->w_hall = sqrt(wh); e->w_cos = sqrt(wc);
    e->w_er = sqrt(wh) * (0.55 + 0.45 * (1.0 - fabs(m - 0.5) * 2.0));
    /* the eras' own character */
    double stern = w[ERA_STERNSTAUB];
    double rtmul = (1.0 + 1.6 * stern) * (1.0 + 1.2 * e->s_travel * e->travel_ph);
    double rt = e->s_rt * rtmul;
    double hi = clampd(e->s_high + 0.35 * e->cc74 + 0.08 * w[ERA_NEON] + 0.08 * w[ERA_CHROM] - 0.04 * w[ERA_KONFETTI], 0.0, 1.0);
    double lom = 0.55 + 0.9 * e->s_low;
    double him = (0.12 + 0.88 * fmin(1.0, hi * 1.3)) * (1.0 + 0.25 * w[ERA_CHROM]);
    double hold = e->s_freeze;
    e->hold_n = hold < 0.99 ? 0.0 : fmin(1.0, e->hold_n + 32.0 / (1.5 * r));
    double dens = w[ERA_KLAR] * (0.2 + 0.8 * e->s_x) + w[ERA_NEON] * 0.8 + w[ERA_KONFETTI] * 0.45 + w[ERA_CHROM] * 0.97 + stern * 0.85;
    e->dens = dens;
    double modmul = w[ERA_KLAR] + 1.9 * w[ERA_NEON] + 1.0 * w[ERA_KONFETTI] + 0.45 * w[ERA_CHROM] + 1.5 * stern;
    double mod = e->s_mod * modmul * (1.0 - 0.55 * hold);
    double size = e->s_size;
    /* the plate */
    double psize = slew_size(e->p_size_t, 0.82 + 0.3 * smooth01(0.0, 0.5, m), e->plate.energy, 0.003, r);
    if (e->p_size <= 0.0 || fabs(psize - e->p_size_t) > 0.001) e->p_size = psize;
    e->p_size_t = psize;
    e->p_exc_t = (2.0 + 16.0 * mod) * e->plate.scale;
    hold_trim(e->plate.energy, &e->plate.esm, &e->plate.eref, &e->plate.trim, hold, e->k_esm, e->hold_n);
    plate_gains(&e->plate, psize, rt * 0.9, lom, him, hold, ir);
    /* the hall */
    double hsize = (0.78 + 0.42 * smooth01(0.1, 0.75, m)) * (1.0 + 0.15 * e->s_travel * e->travel_ph) * (1.0 + 0.18 * stern) * size;
    hsize = e->h_size = slew_size(e->h_size, hsize, e->hall.energy, 0.003, r);
    e->hs.size = hsize;
    e->hs.depth = mod * 0.0009 * ir;
    e->hs.spinrate = 0.6 + 0.8 * e->s_mod;
    e->hs.diffg = 0.12 + 0.3 * dens * smooth01(0.3, 1.0, m);
    e->hs.wave = (int)lroundf(e->target[P_WAVE]);
    e->hs.wanderamt = 0.35;
    hold_trim(e->hall.energy, &e->hall.esm, &e->hall.eref, &e->hall.trim, hold, e->k_esm, e->hold_n);
    fdn_gains(&e->hall, hsize, e->hs.diffg > 0.001 ? 1.0 : 0.0, rt, lom, him, hold, ir);
    /* the cosmos */
    double csize = (0.85 + 0.35 * smooth01(0.5, 1.0, m)) * (1.0 + 0.2 * stern) * size;
    csize = e->c_size = slew_size(e->c_size, csize, e->cosmic.energy, 0.003, r);
    e->cs.size = csize;
    e->cs.depth = mod * 0.0028 * ir;
    e->cs.spinrate = 0.35 + 0.5 * e->s_mod;
    e->cs.diffg = 0.42 + 0.2 * dens;
    e->cs.wave = e->hs.wave;
    e->cs.wanderamt = 0.55;
    /* (a short cosmos: less bloom, fewer far echoes - else it rings on longer than DECAY asks) */
    e->bloom_g = 0.25 + 0.37 * smooth01(0.8, 4.0, rt);
    e->cer_w = 0.3 + 0.7 * smooth01(0.8, 4.0, rt);
    hold_trim(e->cosmic.energy, &e->cosmic.esm, &e->cosmic.eref, &e->cosmic.trim, hold, e->k_esm, e->hold_n);
    fdn_gains(&e->cosmic, csize, 1.0, rt, lom, him, hold, ir);
    e->alo = onepole(250.0, ir);
    e->ahi = onepole(3800.0, ir);
    /* GLITTER: the shimmer fed back (not while frozen) */
    e->glitter = stern * e->s_x * (1.0 - hold);
    /* the tone at the base rate */
    double lo = e->s_low;
    svf_coef(&e->c_lo_hp, SV_HP, lo < 0.5 ? 20.0 * pow(30.0, 1.0 - 2.0 * lo) : 18.0, 0.707, 0, r);
    svf_coef(&e->c_lo_sh, SV_LOSHELF, 140.0, 0.707, lo > 0.5 ? (lo - 0.5) * 12.0 : 0.0, r);
    svf_coef(&e->c_hi_lp, SV_LP, hi < 0.5 ? 1200.0 * pow(20000.0 / 1200.0, 2.0 * hi) : r * 0.45, 0.707, 0, r);
    svf_coef(&e->c_hi_sh, SV_HISHELF, 5200.0, 0.707, hi > 0.5 ? (hi - 0.5) * 12.0 : 0.0, r);
}

/* NEON: a 12-bit converter with gain ranging at 34 kHz, its anti-aliasing and reconstruction filters */
static double neon_conv(tz_t *e, int c, double x)
{
    x = svf_run(&e->aa[c][1], &e->c_aa13, svf_run(&e->aa[c][0], &e->c_aa13, x));
    e->sh_ph[0 + c] += 34000.0 / e->ir;
    if (e->sh_ph[c] >= 1.0) {
        e->sh_ph[c] -= 1.0;
        double a = fabs(x);
        e->gr_env[c] = a > e->gr_env[c] ? a : e->gr_env[c] * 0.9995;
        double range = pow(2.0, ceil(log2(fmax(e->gr_env[c], 1.0 / 64.0))));   /* (the gain ranging: 6 dB steps) */
        double step = range / 2048.0;
        e->sh_val[c][0] = floor(x / step + 0.5) * step;
    }
    double y = e->sh_val[c][0];
    return svf_run(&e->rc[c][1], &e->c_rc13, svf_run(&e->rc[c][0], &e->c_rc13, y));
}
/* KONFETTI: a 90s rack's 16 bits at 32 kHz, gentler filters, a little grain riding on the signal */
static double konf_conv(tz_t *e, int c, double x)
{
    x = svf_run(&e->aa2[c][1], &e->c_aa15, svf_run(&e->aa2[c][0], &e->c_aa15, x));
    e->sh_ph2[c] += 32000.0 / e->ir;
    if (e->sh_ph2[c] >= 1.0) {
        e->sh_ph2[c] -= 1.0;
        const double step = 1.0 / 32768.0;
        double v = floor(x / step + 0.5 + (rnd(&e->rs) - rnd(&e->rs))) * step;
        e->sh_val[c][1] = v + fabs(x) * 0.004 * rnds(&e->rs);   /* (a little grain riding on the signal) */
    }
    double y = e->sh_val[c][1];
    return svf_run(&e->rc2[c][1], &e->c_rc14, svf_run(&e->rc2[c][0], &e->c_rc14, y));
}

/* one sample inside (at the inner rate): in -> wet */
static void inner(tz_t *e, double inl, double inr, double *outl, double *outr)
{
    const double ms = e->ir / 1000.0;
    const double *w = e->era_w;
    double in[2] = { inl, inr };
    /* the vibrato before the hall (MOD above 60 %) */
    double vib = clampd((e->s_mod - 0.6) / 0.4, 0.0, 1.0);
    const double vdep = e->hs.wave == WAVE_SQUARE ? 0.25 : 0.6;
    e->vib_ph += 2.0 * PI * 4.7 / e->ir;
    /* (MORPH's crossfade and the plate's size, glided from step to step) */
    e->v_plate = lp1(e->k_w, e->v_plate, e->w_plate); e->v_hall = lp1(e->k_w, e->v_hall, e->w_hall); e->v_cos = lp1(e->k_w, e->v_cos, e->w_cos);
    e->p_size = lp1(e->k_w, e->p_size, e->p_size_t); e->p_exc = lp1(e->k_w, e->p_exc, e->p_exc_t);
    if (e->vib_ph > 2.0 * PI) e->vib_ph -= 2.0 * PI;
    for (int c = 0; c < 2; c++) {
        dl_write(&e->vib[c], in[c]);
        /* (always through the line, from no depth at all: no click coming in; at most about 30 cents) */
        in[c] = dl_read(&e->vib[c], 1.0 + vdep * vib * (1.0 + modwave(e->vib_ph + c * 0.6, e->hs.wave)) * ms);
    }
    /* GLITTER: the last wet sample, an octave up (and two, above 60 %), fed back in */
    double gl[2] = { 0, 0 };
    if (e->glitter > 0.0005) {
        double x2 = clampd((e->s_x - 0.6) / 0.4, 0.0, 1.0);
        for (int c = 0; c < 2; c++) {
            double s = gs_run(&e->glit[c], e->glit_fb[c], 2.0, &e->rs);
            if (x2 > 0.001) s += 0.35 * x2 * gs_run(&e->glit2[c], e->glit_fb[c], 4.0, &e->rs);
            else dl_write(&e->glit2[c].d, e->glit_fb[c]);
            s = svf_run(&e->glit_lp[c], &e->c_glit_lp, svf_run(&e->glit_hp[c], &e->c_glit_hp, s));
            gl[c] = s * e->glitter * 0.9;
        }
    } else {
        for (int c = 0; c < 2; c++) { dl_write(&e->glit[c].d, 0.0); dl_write(&e->glit2[c].d, 0.0); }
    }
    /* PRE-DELAY with its ECHO, the early reflections' buffer, the input diffusion */
    double pre[2], dif[2];
    const double fb = e->s_echo * 0.88;
    const double elp = e->k_elp, ehp = e->k_ehp;
    double dg = 0.35 + 0.4 * e->dens;
    for (int c = 0; c < 2; c++) {
        double d = dl_read(&e->pre[c], 1.0 + e->s_pre * ms);
        e->echo_lp[c] = lp1(elp, e->echo_lp[c], d);
        e->echo_hp[c] = lp1(ehp, e->echo_hp[c], e->echo_lp[c]);
        dl_write(&e->pre[c], in[c] + soft(fb * (e->echo_lp[c] - e->echo_hp[c])));
        pre[c] = d;
        dl_write(&e->erbuf[c], d);
        double x = d + gl[c];
        for (int k = 0; k < NAP; k++) x = ap_run(&e->idiff[c][k], x, k < 2 ? dg : dg * 0.85);
        dif[c] = x;
    }
    double hold_in = 1.0 - e->s_freeze;
    /* the early reflections (hall), and the cosmos' far ones */
    double er[2] = { 0, 0 }, cer[2] = { 0, 0 };
    if (e->w_er > 0.001)
        for (int c = 0; c < 2; c++)
            for (int k = 0; k < NER; k++) er[c] += e->er_g[c][k] * dl_tap(&e->erbuf[c], (int)(e->er_d[c][k] * e->ir));
    if (e->v_cos > 0.001)
        for (int k = 0; k < NCER; k++) cer[e->cer_c[k]] += e->cer_g[k] * dl_tap(&e->erbuf[e->cer_c[k] ^ (k & 2 ? 1 : 0)], (int)(e->cer_d[k] * e->ir));
    double ol = 0, orr = 0, cl = 0, cr = 0;
    /* (a reverb MORPH brings in or lets go: its input faded, not switched - that clicked) */
    e->i_plate = lp1(e->k_in, e->i_plate, e->w_plate > 0.001 ? 1.0 : 0.0);
    e->i_hall = lp1(e->k_in, e->i_hall, e->w_hall > 0.001 ? 1.0 : 0.0);
    e->i_cos = lp1(e->k_in, e->i_cos, e->w_cos > 0.001 ? 1.0 : 0.0);
    /* PLATE */
    if (e->v_plate > 0.001 || e->i_plate > 0.0001 || e->plate.energy > 1e-12) {
        double l, r;
        plate_run(&e->plate, 0.5 * (pre[0] + pre[1] + gl[0] + gl[1]) * hold_in * e->i_plate, e->p_size, e->p_exc,
                  0.6 + 0.4 * e->dens, e->alo, e->ahi, e->dca, &l, &r);
        ol += l * e->v_plate * 0.9; orr += r * e->v_plate * 0.9;
    }
    /* HALL */
    if (e->v_hall > 0.001 || e->i_hall > 0.0001 || e->hall.energy > 1e-12) {
        double l, r, g = hold_in * e->i_hall;
        double erm = 0.45 * e->w_er;
        fdn_run(&e->hall, &e->hs, (dif[0] + erm * er[0]) * g, (dif[1] + erm * er[1]) * g, &l, &r, &e->rs, e->dca);
        ol += (l + er[0] * 0.55 * hold_in) * e->v_hall * 0.85;
        orr += (r + er[1] * 0.55 * hold_in) * e->v_hall * 0.85;
    }
    /* COSMIC: the input blooming through long diffusers first */
    if (e->v_cos > 0.001 || e->i_cos > 0.0001 || e->cosmic.energy > 1e-12) {
        double b[2];
        for (int c = 0; c < 2; c++) {
            double x = dif[c];
            for (int k = 0; k < 4; k++) x = ap_run(&e->bloom[c][k], x, e->bloom_g);
            b[c] = 0.55 * x + 0.25 * dif[c] + 0.35 * e->cer_w * cer[c];
        }
        double l, r, g = hold_in * e->i_cos;
        fdn_run(&e->cosmic, &e->cs, b[0] * g, b[1] * g, &l, &r, &e->rs, e->dca);
        cl = l * e->v_cos * 0.8; cr = r * e->v_cos * 0.8;
        ol += cl; orr += cr;
    }
    e->glit_fb[0] = ol; e->glit_fb[1] = orr;
    /* (the cosmos as loud as the hall: its input blooms, so its tail came out 10 dB too quiet; not in GLITTER's loop) */
    ol += cl * 1.45; orr += cr * 1.45;
    e->act = fmax(e->act, fmax(fmax(fabs(ol), fabs(orr)), fmax(fabs(pre[0]), fabs(pre[1]))));
    /* the eras' converters */
    double y[2] = { ol, orr };
    double wn = w[ERA_NEON], wk = w[ERA_KONFETTI];
    for (int c = 0; c < 2; c++) {
        double x = y[c], v = x * (1.0 - wn - wk);
        if (wn > 1e-4) v += wn * neon_conv(e, c, x);
        if (wk > 1e-4) v += wk * konf_conv(e, c, x);
        y[c] = v;
    }
    *outl = y[0]; *outr = y[1];
}

/* ------------------------------------------------------------------- the eras' X, at the base rate --- */
/* NEON: the gated reverb - open while you play and for X after, then shut in a few ms */
static double gate_gain(tz_t *e, double xamt)
{
    if (xamt < 0.02 || e->s_freeze > 0.02) { e->gate_g = lp1(0.01, e->gate_g, 1.0); return e->gate_g; }   /* (frozen: open) */
    double hold_s = 0.06 + 0.8 * xamt;
    /* (open down to 36 dB under your playing, at most -42 dB: quiet playing opened it never) */
    e->gate_ref = fmax(e->env_db, e->gate_ref - 6.0 / e->rate);
    if (e->env_db > clampd(e->gate_ref - 36.0, -66.0, -42.0)) e->gate_open = hold_s * e->rate;
    else if (e->gate_open > 0) e->gate_open -= 1.0;
    double target = e->gate_open > 0 ? 1.0 : 0.0;
    e->gate_g = lp1(target > e->gate_g ? 0.02 : 0.004, e->gate_g, target);
    return e->gate_g;
}

/* KONFETTI: the tail played backwards - two heads reading backwards through windows half a window apart */
static void reverse(tz_t *e, double *l, double *r)
{
    dl_write(&e->rev[0], *l); dl_write(&e->rev[1], *r);
    double len = clampd(e->s_rt * 0.45, 0.25, 1.4) * e->rate;
    e->rev_ph += 1.0 / len;
    if (e->rev_ph >= 1.0) e->rev_ph -= 1.0;
    double out[2] = { 0, 0 };
    for (int h = 0; h < 2; h++) {
        double ph = e->rev_ph + 0.5 * h; ph -= floor(ph);
        double d = 2.0 + 2.0 * ph * len;      /* (the head runs back at the speed the writing runs forward) */
        double win = sin(PI * ph);
        out[0] += dl_read(&e->rev[0], d) * win * win;
        out[1] += dl_read(&e->rev[1], d) * win * win;
    }
    *l = out[0]; *r = out[1];
}

/* CHROM: glitches - a slice caught and repeated, dropouts, the sample rate falling; frozen, the tail stutters and
   falls apart */
static void glitch(tz_t *e, double amt, double *l, double *r)
{
    dl_write(&e->gbuf[0], *l); dl_write(&e->gbuf[1], *r);
    double frozen = e->s_freeze;
    if (e->g_state == 0) {
        double rate_hz = amt * (1.2 + 5.0 * frozen);
        if (rnd(&e->rs) < rate_hz / e->rate) {
            static const double slices[6] = { 0.023, 0.041, 0.062, 0.093, 0.125, 0.187 };
            e->g_slice = (int)(slices[(int)(rnd(&e->rs) * 6.0) % 6] * e->rate);
            e->g_rep = 2 + (int)(rnd(&e->rs) * (3.0 + 5.0 * amt));
            e->g_left = e->g_slice * e->g_rep;
            e->g_pos = 0;
            e->g_start = (double)e->g_slice;
            int kind = (int)(rnd(&e->rs) * 4.0);
            e->g_state = 1 + kind;          /* 1 repeat, 2 drop, 3 crush-repeat, 4 reverse-repeat */
            if (frozen > 0.5) e->g_decay = fmin(1.0, e->g_decay + 0.07);
        }
        if (frozen < 0.5) e->g_decay *= 0.99999;
    }
    if (e->g_state) {
        int p = e->g_pos % e->g_slice;
        int rep = e->g_pos / e->g_slice;
        double fade = fmin(1.0, fmin((double)p, (double)(e->g_slice - p)) / (0.003 * e->rate));
        double gain = pow(0.85, rep);
        double a, b;
        if (e->g_state == 2) { a = b = 0.0; }
        else {
            double pos = e->g_state == 4 ? (double)(p + 1) : (double)(e->g_slice - p);
            double back = e->g_start + (double)e->g_pos - pos + 1.0;   /* (the slice stays where it was caught) */
            a = dl_read(&e->gbuf[0], back);
            b = dl_read(&e->gbuf[1], back);
            if (e->g_state == 3) {
                e->g_ph += 0.12;
                if (e->g_ph >= 1.0) { e->g_ph -= 1.0; e->g_hold[0] = a; e->g_hold[1] = b; }
                const double st = 1.0 / 64.0;
                a = floor(e->g_hold[0] / st + 0.5) * st; b = floor(e->g_hold[1] / st + 0.5) * st;
            }
        }
        double mixg = fade * gain;
        *l = *l * (1.0 - fade) + a * mixg;
        *r = *r * (1.0 - fade) + b * mixg;
        e->g_pos++;
        if (--e->g_left <= 0) e->g_state = 0;
    }
    /* frozen and glitching: it falls apart - the bits and the rate going down */
    if (e->g_decay > 0.01) {
        double bits = 16.0 - 12.0 * e->g_decay;
        double st = pow(2.0, -bits);
        e->g_ph += 1.0 - 0.9 * e->g_decay;
        if (e->g_ph >= 1.0) {
            e->g_ph -= 1.0;
            e->g_hold[0] = floor(*l / st + 0.5) * st;
            e->g_hold[1] = floor(*r / st + 0.5) * st;
        }
        double k = e->g_decay;
        *l = *l * (1.0 - k) + e->g_hold[0] * k * (1.0 - 0.4 * k);
        *r = *r * (1.0 - k) + e->g_hold[1] * k * (1.0 - 0.4 * k);
    }
}

/* DIVE: the tape stops - the whole tail slowing down to nothing (held), spun up again when let go */
static void dive(tz_t *e, double *l, double *r)
{
    dl_write(&e->tape[0], *l); dl_write(&e->tape[1], *r);
    int held = e->target[P_DIVE] > 0.5f;
    const double r_ = e->rate;
    if (held) {
        if (e->t_mode == 0) {
            e->t_mode = 1; e->t_lag = 1.0; e->t_xf = 0.0;
            /* (the filters start where the tail is: no click) */
            e->t_lp[0][0] = e->t_lp[0][1] = *l; e->t_lp[1][0] = e->t_lp[1][1] = *r;
        }
        e->t_speed = fmax(0.0, e->t_speed - (0.45 + 1.5 * e->t_speed) / r_);   /* (slowing as a reel does: about a second) */
    } else if (e->t_mode) {
        e->t_speed = fmin(1.0, e->t_speed + 1.0 / (0.32 * r_));
    }
    if (e->t_mode == 0) return;
    e->t_lag += 1.0 - e->t_speed;
    double maxlag = 4.3 * r_;
    if (e->t_lag > maxlag) e->t_lag = maxlag;
    double a = dl_read(&e->tape[0], e->t_lag), b = dl_read(&e->tape[1], e->t_lag);
    /* the slower the tape, the duller */
    double fc = 200.0 + 19000.0 * e->t_speed * e->t_speed;
    double k = onepole(fc, r_);
    e->t_lp[0][0] = lp1(k, e->t_lp[0][0], a); e->t_lp[0][1] = lp1(k, e->t_lp[0][1], e->t_lp[0][0]);
    e->t_lp[1][0] = lp1(k, e->t_lp[1][0], b); e->t_lp[1][1] = lp1(k, e->t_lp[1][1], e->t_lp[1][0]);
    double g = smooth01(0.0, 0.12, e->t_speed);
    a = e->t_lp[0][1] * g; b = e->t_lp[1][1] * g;
    /* back at speed: crossfade to the live tail */
    if (!held && e->t_speed >= 1.0) {
        e->t_xf += 1.0 / (0.08 * r_);
        if (e->t_xf >= 1.0) { e->t_mode = 0; e->t_xf = 0.0; return; }
    }
    double x = e->t_xf;
    *l = a * (1.0 - x) + *l * x;
    *r = b * (1.0 - x) + *r * x;
}

/* ---------------------------------------------------------------------------- the process --- */
void tz_process(tz_t *e, const float *inL, const float *inR, float *outL, float *outR, int n)
{
    const float *t = e->target;
    const double a20 = e->a20, a80 = e->a80, a300 = e->a300, r = e->rate;
    const int era = (int)lroundf(t[P_ERA]);
    const double fa_env = e->k_fa, fs_env = e->k_fs;
    const double rt_t = tz_decay_s(t[P_DECAY]), pre_t = tz_predelay_ms(t[P_PREDELAY]), sw_t = tz_swell_s(t[P_SWELL_TIME]);
    /* silence: nothing coming in, the tanks long empty (and not frozen) - nothing to compute, the output is silent */
    int in_silent = 1;
    for (int s = 0; s < n && in_silent; s++)
        if (fabsf(inL[s]) > 1e-9f || (inR && fabsf(inR[s]) > 1e-9f)) in_silent = 0;
    const int resting = e->quiet_n >= (long)(3.5 * r);
    if (in_silent && resting && t[P_FREEZE] <= 0.5f && t[P_DIVE] <= 0.5f) {
        for (int s = 0; s < n; s++) { outL[s] = 0.0f; if (outR) outR[s] = 0.0f; }
        e->age += (double)n / r;
        e->m_in = e->m_out = e->m_tail = 0.0;
        return;
    }
    if (resting) snap(e);   /* (woken: the knobs as they stand now, no glide from before the rest) */
    e->act = 0.0;
    for (int s = 0; s < n; s++) {
        /* the smoothed values */
        e->s_morph = lp1(a80, e->s_morph, t[P_MORPH]);
        e->s_travel = lp1(a20, e->s_travel, t[P_TRAVEL]);
        e->s_breathe = lp1(a20, e->s_breathe, t[P_BREATHE]);
        e->s_rt = lp1(a20, e->s_rt, rt_t);
        e->s_pre = lp1(a300, e->s_pre, pre_t);
        e->s_low = lp1(a20, e->s_low, t[P_LOW]);
        e->s_high = lp1(a20, e->s_high, t[P_HIGH]);
        e->s_mod = lp1(a20, e->s_mod, t[P_MOD]);
        e->s_mix = lp1(a20, e->s_mix, t[P_MIX]);
        e->s_x = lp1(a20, e->s_x, t[P_X]);
        e->s_echo = lp1(a20, e->s_echo, t[P_ECHO]);
        e->s_width = lp1(a20, e->s_width, t[P_WIDTH]);
        e->s_freeze = lp1(a80, e->s_freeze, t[P_FREEZE] > 0.5f ? 1.0 : 0.0);
        e->s_byp = lp1(a20, e->s_byp, t[P_BYPASS] > 0.5f ? 1.0 : 0.0);
        e->s_swell_on = lp1(a20, e->s_swell_on, t[P_SWELL] > 0.5f ? 1.0 : 0.0);
        for (int k = 0; k < ERA_COUNT; k++) e->era_w[k] = lp1(e->a_era, e->era_w[k], k == era ? 1.0 : 0.0);

        double dry[2] = { inL[s], inR ? inR[s] : inL[s] };
        if (isnan(dry[0]) || isnan(dry[1]) || fabs(dry[0]) > 1e6 || fabs(dry[1]) > 1e6) dry[0] = dry[1] = 0.0;
        /* the detectors: level (fast, slow, RMS), the time since you last played */
        double a = fmax(fabs(dry[0]), fabs(dry[1]));
        e->env_fast = a > e->env_fast ? lp1(fa_env, e->env_fast, a) : lp1(e->k_f30, e->env_fast, a);
        e->env_slow = lp1(fs_env, e->env_slow, a);
        e->env_rms = lp1(e->k_f8, e->env_rms, a * a);
        e->env_db = 20.0 * log10(e->env_fast + 1e-9);
        int playing = e->env_db > -45.0;
        if (playing && e->env_fast > e->env_slow * 1.5) e->age = 0.0;
        else e->age += 1.0 / r;
        /* TRAVEL: how far the room has moved on - over about half the decay; back quickly when you play again */
        double ph_t = 1.0 - exp(-e->age / fmax(0.15, 0.45 * e->s_rt));
        e->travel_ph = playing && e->age < 0.05 ? lp1(e->k_f3, e->travel_ph, 0.0) : lp1(e->k_f20, e->travel_ph, ph_t);
        /* SWELL: each new note fades the reverb's input in */
        if (e->s_swell_on > 0.01) {
            if (playing && e->env_fast > e->env_slow * 2.2 && e->swell_g > 0.35) e->swell_g = 0.0;
            e->swell_g = fmin(1.0, e->swell_g + 1.0 / (sw_t * r));
        } else e->swell_g = 1.0;
        double sw = e->swell_g * e->swell_g;
        double feed = (1.0 - e->s_byp) * (1.0 - e->s_swell_on + e->s_swell_on * sw);
        /* BREATHE: the tail ducks under what you play (level and attack apart), blooms back in the pauses */
        double lev = 10.0 * log10(e->env_rms + 1e-12);
        double tgt = e->s_breathe * clampd((lev + 48.0) / 30.0, 0.0, 1.0);
        double att = clampd((e->env_fast - e->env_slow * 1.2) * 8.0, 0.0, 1.0) * e->s_breathe * 0.3;
        tgt = fmin(0.95, tgt + att);
        e->duck = tgt > e->duck ? lp1(e->k_d25, e->duck, tgt) : lp1(e->k_d12, e->duck, tgt);

        if ((e->ctr++ & 31) == 0) {
            e->s_size = lp1(1.0 - exp(-32.0 / (0.35 * r)), e->s_size, 1.0);
            coefs(e);
        }

        /* in: up to the inner rate, the reverb, back down */
        double x[2] = { dry[0] * feed, dry[1] * feed }, wet[2];
        if (e->os == 2) {
            double u[2][2], v[2][2];
            for (int c = 0; c < 2; c++) {
                double *h = e->up_hist[c];
                memmove(h + 1, h, sizeof(double) * (HB_TAPS - 1));
                h[0] = x[c];
                /* (zero-stuffed: the even taps make one phase, the odd the other) */
                double p0 = 0, p1 = 0;
                for (int k = 0, j = 0; k < HB_TAPS; k += 2, j++) p0 += e->hb[k] * h[j];
                for (int k = 1, j = 0; k < HB_TAPS; k += 2, j++) p1 += e->hb[k] * h[j];
                u[c][0] = 2.0 * p0; u[c][1] = 2.0 * p1;
            }
            for (int ph = 0; ph < 2; ph++) inner(e, u[0][ph], u[1][ph], &v[0][ph], &v[1][ph]);
            for (int c = 0; c < 2; c++) {
                double *h = e->dn_hist[c];
                memmove(h + 2, h, sizeof(double) * (HB_TAPS - 2));
                h[1] = v[c][0]; h[0] = v[c][1];
                double acc = 0;
                for (int k = 0; k < HB_TAPS; k++) acc += e->hb[k] * h[k];
                wet[c] = acc;
            }
        } else {
            inner(e, x[0], x[1], &wet[0], &wet[1]);
        }

        /* the eras' X */
        const double *w = e->era_w;
        double xamt = e->s_x;
        if (w[ERA_NEON] > 1e-4) {
            double g = gate_gain(e, xamt);
            double k = w[ERA_NEON];
            wet[0] *= 1.0 - k + k * g; wet[1] *= 1.0 - k + k * g;
        }
        if (w[ERA_KONFETTI] * xamt > 1e-4) {
            double l = wet[0], rr = wet[1];
            reverse(e, &l, &rr);
            double k = w[ERA_KONFETTI] * xamt;
            wet[0] = wet[0] * (1.0 - k) + l * k * 1.1; wet[1] = wet[1] * (1.0 - k) + rr * k * 1.1;
        } else { dl_write(&e->rev[0], wet[0]); dl_write(&e->rev[1], wet[1]); }
        if (w[ERA_CHROM] * xamt > 1e-4) glitch(e, w[ERA_CHROM] * xamt, &wet[0], &wet[1]);
        else { dl_write(&e->gbuf[0], wet[0]); dl_write(&e->gbuf[1], wet[1]); e->g_state = 0; e->g_decay = 0; }

        /* LOW, HIGH */
        for (int c = 0; c < 2; c++) {
            double v = svf_run(&e->lo_hp[c], &e->c_lo_hp, wet[c]);
            v = svf_run(&e->lo_sh[c], &e->c_lo_sh, v);
            v = svf_run(&e->hi_lp[c], &e->c_hi_lp, v);
            wet[c] = svf_run(&e->hi_sh[c], &e->c_hi_sh, v);
        }
        /* DIVE */
        dive(e, &wet[0], &wet[1]);
        /* BREATHE */
        double dg = 1.0 - e->duck;
        wet[0] *= dg; wet[1] *= dg;
        /* WIDTH (mid / side) */
        double mid = 0.5 * (wet[0] + wet[1]), side = 0.5 * (wet[0] - wet[1]) * (2.0 * e->s_width);
        wet[0] = mid + side; wet[1] = mid - side;
        e->m_tail = lp1(e->m_a, e->m_tail, fmax(fabs(wet[0]), fabs(wet[1])));
        /* MIX (a pedal's: the dry stays full up to the middle); bypassed: the dry at full, the trails ring out */
        double m = e->s_mix;
        double gd = m < 0.5 ? 1.0 : 2.0 * (1.0 - m), gw = m > 0.5 ? 1.0 : 2.0 * m;
        gd = gd + (1.0 - gd) * e->s_byp;
        double o0 = dry[0] * gd + wet[0] * gw, o1 = dry[1] * gd + wet[1] * gw;
        if (isnan(o0) || isnan(o1)) { o0 = o1 = 0.0; tz_reset(e); }
        outL[s] = (float)o0;
        if (outR) outR[s] = (float)o1;
        e->m_in = a > e->m_in ? a : e->m_in * (1.0 - e->m_a);
        double ao = fmax(fabs(o0), fabs(o1));
        e->m_out = ao > e->m_out ? ao : e->m_out * (1.0 - e->m_a);
    }
    /* rest only when nothing is left inside - not when only the output is silent (a long PRE-DELAY, DIVE holding the tape,
       NEON's gate shut): the tail still to come was lost, or stuck until the next note. (3.5 s: longer than any buffer) */
    const int empty = e->act < 1e-6 && e->plate.energy < 1e-11 && e->hall.energy < 1e-11 && e->cosmic.energy < 1e-11;
    e->quiet_n = in_silent && empty && e->t_mode == 0 && t[P_FREEZE] <= 0.5f ? (e->quiet_n < (1L << 30) ? e->quiet_n + n : e->quiet_n) : 0;
}
