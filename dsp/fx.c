/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
#include "fx.h"
#include "jp.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TWO_PI 6.28318530718f
#define PI_F 3.14159265359f

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float tanh_s(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

int jp_fx_init(jp_fx_t *f, float sr)
{
    memset(f, 0, sizeof *f);
    f->sr = sr;
    f->mdn = 1;
    while (f->mdn < (int)(sr * 0.06f)) f->mdn <<= 1;
    f->dln = (int)(sr * 2.6f);
    for (int c = 0; c < 2; c++) {
        f->md[c] = (float *)calloc((size_t)f->mdn, sizeof(float));
        f->dl[c] = (float *)calloc((size_t)f->dln, sizeof(float));
        if (!f->md[c] || !f->dl[c]) { jp_fx_free(f); return 0; }
    }
    f->tone_bass = f->tone_treble = -99.0f;
    f->last_type = -1;
    f->dtime = -1.0f;
    return 1;
}

void jp_fx_free(jp_fx_t *f)
{
    for (int c = 0; c < 2; c++) { free(f->md[c]); free(f->dl[c]); f->md[c] = f->dl[c] = 0; }
}

void jp_fx_clear(jp_fx_t *f)
{
    for (int c = 0; c < 2; c++) {
        if (f->md[c]) memset(f->md[c], 0, sizeof(float) * (size_t)f->mdn);
        if (f->dl[c]) memset(f->dl[c], 0, sizeof(float) * (size_t)f->dln);
        f->lo[c].z1 = f->lo[c].z2 = f->hi[c].z1 = f->hi[c].z2 = 0;
        f->mfb[c] = f->mhp[c] = f->mlp[c] = f->apfb[c] = f->dlp[c] = f->dlpf[c] = 0;
        memset(f->ap[c], 0, sizeof f->ap[c]);
    }
}

/* ---------------------------------------------------------------------------------- the tone --- */
static void shelf(jp_bq_t *q, float sr, float fc, float db, int high)
{
    /* (RBJ's shelves, S = 1) */
    float A = powf(10.0f, db / 40.0f), w = TWO_PI * fc / sr, cw = cosf(w), sw = sinf(w);
    float al = sw / 2.0f * sqrtf(2.0f), sa = 2.0f * sqrtf(A) * al;
    float b0, b1, b2, a0, a1, a2;
    if (!high) {
        b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
        a0 = (A + 1) + (A - 1) * cw + sa; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sa;
    } else {
        b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
        a0 = (A + 1) - (A - 1) * cw + sa; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sa;
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0;
}
static inline float bq(jp_bq_t *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

/* --------------------------------------------------------------------------------- multi-fx --- */
static inline float tap(const float *b, int n, int w, float d)
{
    /* d samples back from the newest */
    float rp = (float)w - d;
    while (rp < 0) rp += (float)n;
    int a = (int)rp; float fr = rp - (float)a;
    int a1 = (a + 1) & (n - 1);
    a &= n - 1;
    return b[a] + (b[a1] - b[a]) * fr;
}

typedef struct { float rate, depth_ms, base_ms, fb, hp; int voices; } chorus_t;
static const chorus_t CHO[4] = {
    { 0.32f, 5.5f, 9.0f, 0.0f, 0, 3 },     /* slow */
    { 0.85f, 4.0f, 8.0f, 0.0f, 0, 3 },     /* mid */
    { 3.2f, 1.6f, 6.0f, 0.0f, 0, 3 },      /* fast */
    { 0.5f, 3.0f, 12.0f, 0.0f, 1, 2 },     /* clear */
};
typedef struct { float rate, lo_ms, hi_ms, fb; } flanger_t;
static const flanger_t FLA[3] = { { 0.14f, 0.6f, 4.5f, 0.55f }, { 0.22f, 0.4f, 6.0f, 0.86f }, { 1.4f, 0.5f, 3.0f, 0.6f } };
typedef struct { float rate, lo, hi, fb; int stages; } phaser_t;
static const phaser_t PHA[5] = {
    { 0.18f, 180.0f, 3200.0f, 0.55f, 8 },   /* deep phasing */
    { 0.10f, 120.0f, 6000.0f, 0.82f, 12 },  /* jet phasing */
    { 3.8f, 300.0f, 2600.0f, 0.65f, 6 },    /* twisting */
    { 0.0f, 640.0f, 640.0f, 0.6f, 8 },      /* freeze phase 1 */
    { 0.0f, 2100.0f, 2100.0f, 0.7f, 10 },   /* freeze phase 2 */
};

static void mfx_run(jp_fx_t *f, const float *pv, float *l, float *r, int n)
{
    const int type = (int)lrintf(pv[P_MFX_TYPE]);
    const float level = pv[P_MFX_LEVEL];
    const float sr = f->sr;
    if (type != f->last_type) {
        /* (another effect: its memory clean) */
        for (int c = 0; c < 2; c++) { memset(f->ap[c], 0, sizeof f->ap[c]); f->apfb[c] = f->mfb[c] = 0; }
        f->last_type = type;
    }
    const float mix_to = level;
    if (mix_to <= 0.0001f && f->mix_s <= 0.0001f) { f->mix_s = 0; return; }
    const float sm = 1.0f - expf(-1.0f / (0.02f * sr));
    float *x[2] = { l, r };
    if (type <= MFX_CHO_CLEAR) {
        const chorus_t *c = &CHO[type];
        const float inc = c->rate / sr;
        const float hpc = 1.0f - expf(-TWO_PI * 300.0f / sr);
        for (int i = 0; i < n; i++) {
            f->mix_s += sm * (mix_to - f->mix_s);
            float in[2] = { l[i], r[i] };
            for (int ch = 0; ch < 2; ch++) f->md[ch][f->mdw] = in[ch];
            float out[2] = { 0, 0 };
            for (int ch = 0; ch < 2; ch++) {
                for (int v = 0; v < c->voices; v++) {
                    float ph = f->mph + (float)v / (float)c->voices + (ch ? 0.25f : 0.0f);
                    float m = sinf(TWO_PI * ph);
                    float d = (c->base_ms + c->depth_ms * 0.5f * (1.0f + m)) * 0.001f * sr;
                    out[ch] += tap(f->md[ch], f->mdn, f->mdw, d);
                }
                out[ch] /= (float)c->voices * 0.8f;
                if (c->hp) { f->mhp[ch] += hpc * (out[ch] - f->mhp[ch]); out[ch] -= f->mhp[ch]; }
            }
            f->mdw = (f->mdw + 1) & (f->mdn - 1);
            f->mph += inc; if (f->mph >= 1.0f) f->mph -= 1.0f;
            float w = f->mix_s;
            /* (the super chorus: wide - each side hears a little of the other's voices, inverted) */
            l[i] = in[0] * (1.0f - 0.35f * w) + w * (out[0] - 0.3f * out[1]);
            r[i] = in[1] * (1.0f - 0.35f * w) + w * (out[1] - 0.3f * out[0]);
        }
        return;
    }
    if (type <= MFX_FL_FAST) {
        const flanger_t *fl = &FLA[type - MFX_FL_SLOW];
        const float inc = fl->rate / sr;
        for (int i = 0; i < n; i++) {
            f->mix_s += sm * (mix_to - f->mix_s);
            float m = 0.5f - 0.5f * cosf(TWO_PI * f->mph);
            float out[2];
            for (int ch = 0; ch < 2; ch++) {
                float mm = ch ? 0.5f - 0.5f * cosf(TWO_PI * (f->mph + 0.08f)) : m;
                float d = (fl->lo_ms + (fl->hi_ms - fl->lo_ms) * mm * mm) * 0.001f * sr;
                float y = tap(f->md[ch], f->mdn, f->mdw, d);
                f->md[ch][f->mdw] = x[ch][i] + tanh_s(y * fl->fb);
                out[ch] = y;
            }
            f->mdw = (f->mdw + 1) & (f->mdn - 1);
            f->mph += inc; if (f->mph >= 1.0f) f->mph -= 1.0f;
            float w = f->mix_s * 0.6f;
            l[i] = l[i] * (1.0f - w) + out[0] * w;
            r[i] = r[i] * (1.0f - w) + out[1] * w;
        }
        return;
    }
    if (type <= MFX_FREEZE2) {
        const phaser_t *p = &PHA[type - MFX_PH_DEEP];
        const float inc = p->rate / sr;
        for (int i = 0; i < n; i++) {
            f->mix_s += sm * (mix_to - f->mix_s);
            float out[2];
            for (int ch = 0; ch < 2; ch++) {
                float m = p->rate > 0 ? 0.5f - 0.5f * cosf(TWO_PI * (f->mph + (ch ? 0.12f : 0.0f))) : 0.5f;
                float fc = p->lo * powf(p->hi / p->lo, m);
                float t = tanf(PI_F * clampf(fc, 20.0f, sr * 0.45f) / sr);
                float a = (t - 1.0f) / (t + 1.0f);
                float y = x[ch][i] + tanh_s(f->apfb[ch] * p->fb);
                for (int s = 0; s < p->stages; s++) {
                    float z = f->ap[ch][s];
                    float o = a * y + z;
                    f->ap[ch][s] = y - a * o;
                    y = o;
                }
                f->apfb[ch] = y;
                out[ch] = y;
            }
            f->mph += inc; if (f->mph >= 1.0f) f->mph -= 1.0f;
            float w = f->mix_s * 0.5f;
            l[i] = l[i] * (1.0f - w) + out[0] * w;
            r[i] = r[i] * (1.0f - w) + out[1] * w;
        }
        return;
    }
    /* distortion: the level is its drive; a tone filter after it */
    const float lpc = 1.0f - expf(-TWO_PI * 5200.0f / sr);
    for (int i = 0; i < n; i++) {
        f->mix_s += sm * (mix_to - f->mix_s);
        float drive = 1.0f + 40.0f * f->mix_s * f->mix_s;
        float comp = 1.0f / (1.0f + 0.12f * (drive - 1.0f));
        for (int ch = 0; ch < 2; ch++) {
            float y = tanh_s(x[ch][i] * drive);
            y = y * 0.85f + 0.15f * y * y * y;
            f->dlp[ch] += lpc * (y - f->dlp[ch]);
            float wet = f->dlp[ch] * (0.5f + 0.5f * comp) * 0.9f;
            x[ch][i] = x[ch][i] * (1.0f - f->mix_s) + wet * f->mix_s * 0.55f;
        }
    }
}

/* ------------------------------------------------------------------------------------ delay --- */
static void delay_run(jp_fx_t *f, const float *pv, float bpm, float *l, float *r, int n)
{
    const float level = pv[P_DLY_LEVEL];
    const int type = (int)lrintf(pv[P_DLY_TYPE]);
    const int sy = (int)lrintf(pv[P_DLY_SYNC]);
    const float sr = f->sr;
    float secs;
    int longer = type == DT_PAN_LR || type == DT_PAN_RL || type == DT_PAN_LONG || type == DT_MONO_LONG;
    if (sy > 0 && bpm > 0) secs = JP_SYNC_BEATS[sy] * 60.0f / bpm;
    else if (longer) secs = 0.02f * powf(62.5f, pv[P_DLY_TIME]);      /* 20 ms .. 1.25 s */
    else secs = 0.001f * powf(400.0f, pv[P_DLY_TIME]);                 /* 1 ms .. 400 ms */
    float target = clampf(secs * sr, 4.0f, (float)(f->dln - 4));
    if (f->dtime < 0) f->dtime = target;
    if (level <= 0.0001f && f->dmix_s <= 0.0001f) {
        /* (silent: keep writing, so a delay turned up starts clean) */
        for (int i = 0; i < n; i++) { f->dl[0][f->dlw] = 0; f->dl[1][f->dlw] = 0; f->dlw = (f->dlw + 1) % f->dln; }
        f->dmix_s = 0; f->dtime = target;
        return;
    }
    const float fb = pv[P_DLY_FB] * 0.92f;
    const float dc = 1.0f - expf(-TWO_PI * 4800.0f / sr);
    const float sm = 1.0f - expf(-1.0f / (0.03f * sr)), ts = 1.0f - expf(-1.0f / (0.12f * sr));
    const int pan = type <= DT_PAN_LONG;
    for (int i = 0; i < n; i++) {
        f->dmix_s += sm * (level - f->dmix_s);
        f->dtime += ts * (target - f->dtime);
        float rp = (float)f->dlw - f->dtime;
        while (rp < 0) rp += (float)f->dln;
        int a = (int)rp; float fr = rp - (float)a; int a1 = (a + 1) % f->dln;
        float yl = f->dl[0][a] + (f->dl[0][a1] - f->dl[0][a]) * fr;
        float yr = f->dl[1][a] + (f->dl[1][a1] - f->dl[1][a]) * fr;
        f->dlpf[0] += dc * (yl - f->dlpf[0]);
        f->dlpf[1] += dc * (yr - f->dlpf[1]);
        float in = (l[i] + r[i]) * 0.5f;
        float wl, wr;
        if (pan) {
            /* ping-pong: the first repeat on one side, then across */
            int rl = type == DT_PAN_RL;
            float inl = rl ? 0.0f : in, inr = rl ? in : 0.0f;
            wl = inl + tanh_s(f->dlpf[1] * fb);
            wr = inr + tanh_s(f->dlpf[0] * fb);
            if (type >= DT_PAN_SHORT) { wl = in * 0.7f + tanh_s(f->dlpf[1] * fb); wr = tanh_s(f->dlpf[0] * fb); }
        } else {
            wl = in + tanh_s(f->dlpf[0] * fb);
            wr = wl;
        }
        f->dl[0][f->dlw] = wl;
        f->dl[1][f->dlw] = wr;
        f->dlw = (f->dlw + 1) % f->dln;
        l[i] += f->dlpf[0] * f->dmix_s * 0.85f;
        r[i] += f->dlpf[1] * f->dmix_s * 0.85f;
    }
}

void jp_fx_run(jp_fx_t *f, const float *pv, float bpm, float *l, float *r, int n)
{
    /* tone */
    float b = jp_bip(pv[P_BASS]) * 12.0f, t = jp_bip(pv[P_TREBLE]) * 12.0f;
    if (b != f->tone_bass) { for (int c = 0; c < 2; c++) shelf(&f->lo[c], f->sr, 180.0f, b, 0); f->tone_bass = b; }
    if (t != f->tone_treble) { for (int c = 0; c < 2; c++) shelf(&f->hi[c], f->sr, 4500.0f, t, 1); f->tone_treble = t; }
    if (b != 0.0f) for (int i = 0; i < n; i++) { l[i] = bq(&f->lo[0], l[i]); r[i] = bq(&f->lo[1], r[i]); }
    if (t != 0.0f) for (int i = 0; i < n; i++) { l[i] = bq(&f->hi[0], l[i]); r[i] = bq(&f->hi[1], r[i]); }
    mfx_run(f, pv, l, r, n);
    delay_run(f, pv, bpm, l, r, n);
}
