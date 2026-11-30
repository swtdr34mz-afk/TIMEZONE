/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
/* The factory presets: each the defaults with a few knobs turned, its era with it. (The footswitches' functions -
 * SWELL, FREEZE, DIVE, BYPASS - are never set by a preset.) */
#include "presets.h"

const tz_preset_t TZ_PRESETS[TZ_NPRESETS] = {
    { "ZEITZONE", "KLAR" },        { "STUDIO PLATTE", "KLAR" },  { "KATHEDRALE", "KLAR" },     { "MIAMI 1986", "NEON" },
    { "GATED DRUMS", "NEON" },     { "RAVE KELLER", "KONFETTI" }, { "RUECKWAERTS", "KONFETTI" }, { "Y2K GLAS", "CHROM" },
    { "BLUESCREEN", "CHROM" },     { "STERNSTAUB", "STERNSTAUB" }, { "DAEMMERUNG", "STERNSTAUB" }, { "ZEITREISE", "KLAR" },
    { "ATEMZUG", "KLAR" },         { "ECHOKAMMER", "KLAR" },     { "VIBRATO HALL", "KLAR" },   { "NEONREGEN", "NEON" },
    { "MIXTAPE", "KONFETTI" },     { "CHROMHERZ", "CHROM" },     { "UNENDLICH", "STERNSTAUB" }, { "KLEINER RAUM", "KLAR" },
};

typedef struct { int p; float v; } kv_t;
#define END { -1, 0 }

static const kv_t P0[] = { END };
static const kv_t P1[] = { { P_MORPH, 0.04f }, { P_DECAY, 0.36f }, { P_PREDELAY, 0.12f }, { P_HIGH, 0.66f }, { P_MIX, 0.3f }, END };
static const kv_t P2[] = { { P_MORPH, 0.8f }, { P_DECAY, 0.7f }, { P_PREDELAY, 0.26f }, { P_LOW, 0.56f }, { P_HIGH, 0.5f },
                           { P_MOD, 0.35f }, { P_MIX, 0.4f }, { P_X, 0.8f }, END };
static const kv_t P3[] = { { P_ERA, ERA_NEON }, { P_MORPH, 0.12f }, { P_DECAY, 0.48f }, { P_PREDELAY, 0.15f }, { P_HIGH, 0.68f },
                           { P_MOD, 0.55f }, { P_X, 0.0f }, { P_MIX, 0.34f }, END };
static const kv_t P4[] = { { P_ERA, ERA_NEON }, { P_MORPH, 0.3f }, { P_DECAY, 0.58f }, { P_PREDELAY, 0.0f }, { P_HIGH, 0.62f },
                           { P_X, 0.32f }, { P_MIX, 0.45f }, { P_LOW, 0.55f }, END };
static const kv_t P5[] = { { P_ERA, ERA_KONFETTI }, { P_MORPH, 0.45f }, { P_DECAY, 0.5f }, { P_PREDELAY, 0.2f }, { P_X, 0.0f },
                           { P_MOD, 0.4f }, { P_MIX, 0.35f }, END };
static const kv_t P6[] = { { P_ERA, ERA_KONFETTI }, { P_MORPH, 0.55f }, { P_DECAY, 0.55f }, { P_X, 0.9f }, { P_MIX, 0.5f },
                           { P_PREDELAY, 0.05f }, END };
static const kv_t P7[] = { { P_ERA, ERA_CHROM }, { P_MORPH, 0.35f }, { P_DECAY, 0.5f }, { P_HIGH, 0.74f }, { P_X, 0.12f },
                           { P_WIDTH, 0.7f }, { P_MOD, 0.2f }, { P_MIX, 0.35f }, END };
static const kv_t P8[] = { { P_ERA, ERA_CHROM }, { P_MORPH, 0.6f }, { P_DECAY, 0.62f }, { P_X, 0.7f }, { P_MIX, 0.45f },
                           { P_HIGH, 0.7f }, END };
static const kv_t P9[] = { { P_ERA, ERA_STERNSTAUB }, { P_MORPH, 0.92f }, { P_DECAY, 0.6f }, { P_PREDELAY, 0.22f }, { P_X, 0.45f },
                           { P_MOD, 0.45f }, { P_LOW, 0.42f }, { P_MIX, 0.45f }, END };
static const kv_t P10[] = { { P_ERA, ERA_STERNSTAUB }, { P_MORPH, 0.7f }, { P_TRAVEL, 0.6f }, { P_DECAY, 0.55f }, { P_X, 0.2f },
                            { P_HIGH, 0.48f }, { P_MIX, 0.4f }, END };
static const kv_t P11[] = { { P_MORPH, 0.08f }, { P_TRAVEL, 0.9f }, { P_DECAY, 0.62f }, { P_PREDELAY, 0.1f }, { P_MIX, 0.4f }, END };
static const kv_t P12[] = { { P_MORPH, 0.55f }, { P_BREATHE, 0.75f }, { P_DECAY, 0.6f }, { P_MIX, 0.45f }, { P_PREDELAY, 0.2f }, END };
static const kv_t P13[] = { { P_MORPH, 0.4f }, { P_ECHO, 0.55f }, { P_PREDELAY, 0.5f }, { P_DECAY, 0.45f }, { P_MIX, 0.38f },
                            { P_HIGH, 0.52f }, END };
static const kv_t P14[] = { { P_MORPH, 0.5f }, { P_MOD, 0.85f }, { P_WAVE, WAVE_TRIANGLE }, { P_DECAY, 0.5f }, { P_MIX, 0.38f }, END };
static const kv_t P15[] = { { P_ERA, ERA_NEON }, { P_MORPH, 0.82f }, { P_DECAY, 0.62f }, { P_MOD, 0.6f }, { P_X, 0.0f },
                            { P_MIX, 0.4f }, END };
static const kv_t P16[] = { { P_ERA, ERA_KONFETTI }, { P_MORPH, 0.15f }, { P_DECAY, 0.42f }, { P_X, 0.3f }, { P_LOW, 0.6f },
                            { P_MIX, 0.35f }, END };
static const kv_t P17[] = { { P_ERA, ERA_CHROM }, { P_MORPH, 0.9f }, { P_DECAY, 0.66f }, { P_X, 0.35f }, { P_MIX, 0.42f }, END };
static const kv_t P18[] = { { P_ERA, ERA_STERNSTAUB }, { P_MORPH, 1.0f }, { P_DECAY, 0.95f }, { P_X, 0.7f }, { P_MOD, 0.5f },
                            { P_MIX, 0.5f }, { P_LOW, 0.4f }, END };
static const kv_t P19[] = { { P_MORPH, 0.35f }, { P_DECAY, 0.18f }, { P_PREDELAY, 0.04f }, { P_MIX, 0.28f }, { P_X, 0.7f }, END };

static const kv_t *const TABLE[TZ_NPRESETS] = { P0, P1, P2, P3, P4, P5, P6, P7, P8, P9, P10, P11, P12, P13, P14, P15, P16, P17, P18, P19 };

void tz_preset(int index, float *v)
{
    for (int p = 0; p < TZ_NPARAM; p++) v[p] = tz_param_info(p)->def;
    if (index < 0 || index >= TZ_NPRESETS) return;
    for (const kv_t *k = TABLE[index]; k->p >= 0; k++) v[k->p] = k->v;
}
