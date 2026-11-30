/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* TIMEZONE's engine: a stereo reverb pedal in five eras. Everything inside runs in double precision; the reverb itself
 * at twice the sample rate below 64 kHz (so ~88-96 kHz inside at any host rate: the same sound at 44.1, 48, 96 or
 * 192 kHz, and the modulation and the pitch shifting clean).
 *
 *   in -> SWELL -> PRE-DELAY (with ECHO: its own feedback, a comb at short times, echoes at long ones)
 *      -> input diffusion -> three reverbs at once, MORPH crossfading them:
 *           PLATE  a plate (a figure-eight tank of allpasses and delays, dense from the first moment, no reflections)
 *           HALL   16 lines in a feedback network, the early reflections of a hall computed from its walls
 *           COSMIC 16 longer lines, nested diffusers in the loop, a slowly blooming input, sparse far reflections
 *         each line decaying in three bands (LOW and HIGH set the bass and treble decay, not only the tone), the lines
 *         mixed by a matrix that turns slowly (nothing rings metallic), every line moving its own way (spin and wander)
 *      -> the era's colour (NEON: 12-bit converters with gain ranging at 34 kHz; KONFETTI: a 90s rack's 16 bits at
 *         32 kHz, a little grain; CHROM: glassy and wide; STERNSTAUB: huge, the decay stretched) and its X:
 *           KLAR DENSITY, NEON GATE (the gated reverb), KONFETTI REVERSE, CHROM GLITCH, STERNSTAUB GLITTER (shimmer)
 *      -> LOW / HIGH -> DIVE (a tape stop of the whole tail) -> BREATHE (the tail ducks while you play, blooms after)
 *      -> WIDTH -> MIX -> out
 *
 * TRAVEL: while the tail dies away, the room moves on along MORPH (a plate becomes a cathedral). FREEZE: the tank holds
 * for ever, still moving. The eras crossfade (about half a second): the tail goes on through a change.
 * One tz_t per instance; no globals; no allocation in tz_process. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tz_s tz_t;

enum {
    P_MORPH, P_TRAVEL, P_BREATHE, P_DECAY, P_PREDELAY, P_LOW, P_HIGH, P_MOD, P_MIX, P_X,
    P_ERA,                        /* the five eras (a choice) */
    P_ECHO,                       /* PRE-DELAY's feedback */
    P_WIDTH, P_WAVE,              /* the stereo width; the modulation's shape (a choice) */
    P_SWELL_TIME,
    P_SWELL, P_FREEZE, P_DIVE,    /* the footswitches' functions (switches) */
    P_BYPASS,                     /* 1 = bypassed (the trails ring out) */
    TZ_NPARAM
};

enum { ERA_KLAR, ERA_NEON, ERA_KONFETTI, ERA_CHROM, ERA_STERNSTAUB, ERA_COUNT };
enum { WAVE_SINE, WAVE_TRIANGLE, WAVE_SQUARE, WAVE_RANDOM, WAVE_COUNT };
enum { PK_KNOB, PK_CHOICE, PK_SWITCH };

typedef struct {
    const char *name;
    uint8_t kind, count;
    float def;
    const char *const *choice;
} tz_param_t;

tz_t *tz_new(float rate);
void tz_free(tz_t *e);
void tz_set_rate(tz_t *e, float rate);        /* (allocates: not on the audio thread) */
void tz_reset(tz_t *e);                       /* the tank emptied */
void tz_param(tz_t *e, int p, float v);       /* knobs 0..1, choices their index, switches 0/1 */
void tz_cc(tz_t *e, int cc, float v);         /* MIDI CC (74: HIGH, around its knob) */
void tz_process(tz_t *e, const float *inL, const float *inR, float *outL, float *outR, int n);

/* for the panel */
float tz_in_level(const tz_t *e);             /* peak levels (linear) */
float tz_out_level(const tz_t *e);
float tz_tail_level(const tz_t *e);           /* the reverb's own level (linear) */
float tz_freeze_amount(const tz_t *e);        /* 0..1 */
float tz_dive_speed(const tz_t *e);           /* the tape's speed, 1 .. 0 */
float tz_duck(const tz_t *e);                 /* BREATHE's gain, 0..1 */
float tz_travel(const tz_t *e);               /* where TRAVEL has taken MORPH, 0..1 */
float tz_swell(const tz_t *e);                /* the swell's gain, 0..1 */
float tz_era_weight(const tz_t *e, int era);  /* the crossfade */

/* the parameters */
const tz_param_t *tz_param_info(int p);
float tz_param_max(int p);
void tz_value_text(int p, float v, char *out, int len);
void tz_x_name(int era, char *out, int len);  /* X's name in an era */

/* the knobs' units */
double tz_decay_s(float v);      /* 0.2 .. 60 s */
double tz_predelay_ms(float v);  /* 0 .. 1000 ms */
double tz_swell_s(float v);      /* 0.05 .. 4 s */

#ifdef __cplusplus
}
#endif
