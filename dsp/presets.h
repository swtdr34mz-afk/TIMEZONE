/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (TIMEZONE) */
#pragma once
#include "timezone.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct { const char *name; const char *group; } tz_preset_t;
#define TZ_NPRESETS 20
extern const tz_preset_t TZ_PRESETS[TZ_NPRESETS];
/* a preset's values (every parameter; v has TZ_NPARAM) */
void tz_preset(int index, float *v);
#ifdef __cplusplus
}
#endif
