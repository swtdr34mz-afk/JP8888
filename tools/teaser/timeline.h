/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The 30-second teaser's timeline, shared by its sound (teaser_audio.c) and its picture (teaser_video.cpp): 138 BPM,
 * the segments, the patch each one shows, where the camera looks, what is written, and the knobs that move. */
#pragma once
#include <math.h>
#include "../../dsp/jp.h"

#define TL_BPM 138.0
#define TL_BEAT (60.0 / TL_BPM)
#define TL_BAR (4.0 * TL_BEAT)
#define TL_LEN 30.0

typedef struct {
    double t0, t1;
    const char *patch;           /* the featured patch (the one the panel shows) */
    float cam0[4], cam1[4];      /* the camera: x, y, w (h = w * 9 / 16), in panel units, from .. to */
    const char *head, *sub;
    int wordsTop;                /* (1: the words at the top left, 2: top right - where nothing moves) */
} tl_seg_t;

enum { SEG_RISER, SEG_SAW, SEG_ARP, SEG_FILTER, SEG_FEEDBACK, SEG_DROP, SEG_END, TL_NSEG };

static const tl_seg_t TL_SEGS[TL_NSEG] = {
    { 0.0, 2 * TL_BAR, "Noise Sweep", { 0, -10, 2400 }, { 260, 120, 1880 }, "1998.", "the year trance found its sound" },
    { 2 * TL_BAR, 4 * TL_BAR, "Super Saw Pad", { 330, 230, 820 }, { 250, 190, 760 }, "SUPER SAW", "seven detuned saws in one oscillator" },
    { 4 * TL_BAR, 7 * TL_BAR, "Arp Trance", { 760, 450, 1560 }, { 810, 486, 1500 }, "ARPEGGIATOR", "16 beat patterns, locked to your DAW", 1 },
    { 7 * TL_BAR, 9 * TL_BAR, "Acid 8888", { 1270, 240, 740 }, { 1220, 200, 820 }, "THE FILTER", "-24 dB, resonance that sings, on faders" },
    { 9 * TL_BAR, 11 * TL_BAR, "Feedback Scream", { 120, 250, 1300 }, { 230, 300, 1180 }, "FEEDBACK OSC", "x-mod, ring, sync - the JP's wild side", 2 },
    { 11 * TL_BAR, 15 * TL_BAR, "Trance Lead 99", { 0, -10, 2400 }, { 320, 170, 1760 }, "PLAY IT LIKE 1999", "every knob, every fader - right there" },
    { 15 * TL_BAR, TL_LEN, "Trance Lead 99", { 0, -10, 2400 }, { 0, -10, 2400 }, "", "" },
};

static inline int tl_seg_at(double t)
{
    for (int i = 0; i < TL_NSEG; i++) if (t < TL_SEGS[i].t1) return i;
    return TL_NSEG - 1;
}
static inline double tl_ease(double x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static inline float tl_lerp(float a, float b, double x) { return a + (b - a) * (float)x; }

/* the knobs that move in the featured patch: up to three (param, value), -1 for none */
static inline int tl_moves(int seg, double t, int *p, float *v)
{
    double x = (t - TL_SEGS[seg].t0) / (TL_SEGS[seg].t1 - TL_SEGS[seg].t0);
    switch (seg) {
    case SEG_RISER: p[0] = P_F_CUT; v[0] = tl_lerp(0.22f, 0.72f, tl_ease(x)); return 1;
    case SEG_SAW: p[0] = P_O1_C1; v[0] = tl_lerp(0.08f, 0.9f, tl_ease(x * 1.15)); p[1] = P_F_CUT; v[1] = tl_lerp(0.72f, 0.96f, x); return 2;
    case SEG_ARP:
        p[0] = P_F_CUT; v[0] = tl_lerp(0.3f, 0.86f, tl_ease(x));
        p[1] = P_F_RES; v[1] = tl_lerp(0.25f, 0.62f, tl_ease((x - 0.35) / 0.65));
        return 2;
    case SEG_FILTER:
        p[0] = P_F_CUT; v[0] = 0.33f + 0.22f * (float)sin(x * 2.0 * 3.14159265 * 1.5 - 1.3);
        p[1] = P_F_RES; v[1] = tl_lerp(0.72f, 0.9f, x);
        return 2;
    case SEG_FEEDBACK: p[0] = P_O1_C1; v[0] = tl_lerp(0.55f, 1.0f, tl_ease(x)); p[1] = P_XMOD; v[1] = tl_lerp(0.0f, 0.42f, tl_ease((x - 0.4) / 0.6)); return 2;
    case SEG_DROP: p[0] = P_F_CUT; v[0] = tl_lerp(0.78f, 0.96f, tl_ease(x * 2)); p[1] = P_DLY_LEVEL; v[1] = tl_lerp(0.3f, 0.5f, x); return 2;
    default: return 0;
    }
}
