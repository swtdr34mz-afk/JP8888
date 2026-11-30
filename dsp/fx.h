/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The effects, one after the other as on the JP-8080: TONE (bass, treble), MULTI-FX (super chorus slow / mid / fast /
 * clear, flanger slow / deep / fast, deep phasing, jet phasing, twisting, freeze phase 1 / 2, distortion), DELAY
 * (panning L>R, R>L, short, long; mono short, long). Each reads its parameters straight from the patch's. */
#pragma once

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } jp_bq_t;

typedef struct {
    float sr;
    /* tone */
    jp_bq_t lo[2], hi[2]; float tone_bass, tone_treble;
    /* multi-fx */
    float *md[2]; int mdn, mdw;
    float mph, mph2, mfb[2], mhp[2], mlp[2];
    float ap[2][12], apfb[2];
    float dlp[2];
    float mix_s;                 /* (the multi-fx's level, smoothed) */
    int last_type;
    /* delay */
    float *dl[2]; int dln, dlw;
    float dtime, dlpf[2], dmix_s;
} jp_fx_t;

int jp_fx_init(jp_fx_t *f, float sr);              /* 0: no memory */
void jp_fx_free(jp_fx_t *f);
void jp_fx_clear(jp_fx_t *f);
/* pv: the patch's parameters; bpm the tempo (synced delay); l, r in place */
void jp_fx_run(jp_fx_t *f, const float *pv, float bpm, float *l, float *r, int n);
