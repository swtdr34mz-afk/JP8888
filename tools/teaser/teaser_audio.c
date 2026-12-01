/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The teaser's sound: 30 seconds at 138 BPM, played by JP8888's own engine (several instances, one patch each), a kick,
 * hats, the synths ducking under the kick. The featured patch of each segment moves as the timeline says - the same
 * moves the picture shows. An original tune (no one else's riff).
 *   cc -O2 -o teaser_audio teaser_audio.c ../../dsp/[a-z]*.c -lm && ./teaser_audio teaser.wav                     */
#include "../../dsp/jp.h"
#include "../../dsp/presets.h"
#include "timeline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 48000
#define BLK 64

enum { I_RISER, I_SAW, I_ARP, I_ACID, I_FB, I_LEAD, I_BASS, NI };
static const char *const PATCH[NI] = { "Noise Sweep", "Super Saw Pad", "Arp Trance", "Acid 8888", "Feedback Scream", "Trance Lead 99", "Saw Bass" };
static const float MIX[NI] = { 0.9f, 0.62f, 0.8f, 0.85f, 0.7f, 0.85f, 0.75f };
static const int FEATURED[TL_NSEG] = { I_RISER, I_SAW, I_ARP, I_ACID, I_FB, I_LEAD, -1 };

typedef struct { double t; int inst, note; float vel; } ev_t;
static ev_t ev[4096];
static int nev = 0;
static double kicks[256]; static int nkick = 0;
static double hats[256]; static int nhat = 0;

static void note(int inst, double t, double len, int n, float vel)
{
    ev[nev++] = (ev_t){ t, inst, n, vel };
    ev[nev++] = (ev_t){ t + len, inst, n, 0.0f };
}
static int cmp(const void *a, const void *b) { double d = ((const ev_t *)a)->t - ((const ev_t *)b)->t; return d < 0 ? -1 : d > 0 ? 1 : 0; }

static void load(jp_t *u, const char *name)
{
    float v[JP_NPARAM];
    int idx = 1;
    for (int i = 0; i < JP_NPRESETS; i++) if (!strcmp(JP_PRESETS[i].name, name)) idx = i;
    jp_preset_values(idx, v);
    for (int i = 0; i < JP_NPARAM; i++) jp_param(u, i, v[i]);
}

static void write_wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    int hdr[11] = { 0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, SR, SR * 4, 0x00100004, 0x61746164, bytes };
    fwrite(hdr, 4, 11, f);
    for (int i = 0; i < n; i++) {
        short s[2] = { (short)lrintf(fmaxf(-1, fminf(1, l[i])) * 32767), (short)lrintf(fmaxf(-1, fminf(1, r[i])) * 32767) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "teaser.wav";
    const double B = TL_BEAT, BAR = TL_BAR, S16 = B / 4, S8 = B / 2;
    /* ------------------------------------------------------------------ the score */
    /* the riser: a held noise, its cutoff opening */
    note(I_RISER, 0.0, 2 * BAR - 0.05, 45, 0.9f); note(I_RISER, 0.0, 2 * BAR - 0.05, 57, 0.9f);
    /* the super saw: Am, G */
    { const int ch[2][4] = { { 57, 60, 64, 69 }, { 55, 59, 62, 67 } };
      for (int b = 0; b < 2; b++) for (int k = 0; k < 4; k++) note(I_SAW, 2 * BAR + b * BAR, BAR - 0.03, ch[b][k], 0.85f); }
    /* the arpeggio: Am, F, G held (it plays them), bass on the off-beats */
    { const int ch[3][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 } }, root[3] = { 45, 41, 43 };
      for (int b = 0; b < 3; b++) {
          for (int k = 0; k < 3; k++) note(I_ARP, 4 * BAR + b * BAR, BAR - 0.02, ch[b][k], 0.85f);
          for (int q = 0; q < 4; q++) note(I_BASS, 4 * BAR + b * BAR + q * B + S8, S8 * 0.8, root[b], 0.9f);
      } }
    /* the filter: an acid line */
    { const int seq[16] = { 45, 45, 57, 45, 48, 45, 55, 45, 45, 57, 45, 52, 50, 45, 55, 57 };
      const float acc[16] = { 1, .6f, .9f, .6f, .8f, .6f, 1, .6f, .9f, .7f, .6f, 1, .8f, .6f, .9f, 1 };
      for (int s = 0; s < 32; s++) note(I_ACID, 7 * BAR + s * S16, S16 * (s % 4 == 3 ? 1.05 : 0.7), seq[s % 16], acc[s % 16]); }
    /* the feedback osc: a screaming line, gliding */
    { const int st[7] = { 0, 3, 6, 8, 10, 12, 14 }, nt[7] = { 76, 79, 81, 84, 83, 81, 79 }, ln[7] = { 3, 3, 2, 2, 2, 2, 2 };
      for (int k = 0; k < 7; k++) note(I_FB, 9 * BAR + st[k] * S8, ln[k] * S8 + 0.02, nt[k], 0.9f);
      for (int b = 0; b < 2; b++) for (int q = 0; q < 4; q++) note(I_BASS, 9 * BAR + b * BAR + q * B + S8, S8 * 0.8, 45, 0.9f); }
    /* the drop: the lead, the chords, the bass - Am F C G */
    { const int st[20] = { 0, 2, 4, 6, 7, 8, 10, 12, 15, 16, 18, 20, 22, 23, 24, 26, 28, 30, 31, 32 };
      const int nt[20] = { 69, 72, 76, 74, 72, 72, 69, 77, 76, 76, 79, 76, 74, 72, 74, 71, 67, 71, 74, 0 };
      const int ln[20] = { 2, 2, 2, 1, 1, 2, 2, 3, 1, 2, 2, 2, 1, 1, 2, 2, 2, 1, 1, 0 };
      for (int k = 0; k < 19; k++) note(I_LEAD, 11 * BAR + st[k] * S8, ln[k] * S8 * 0.92, nt[k], 0.9f);
      const int ch[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } }, root[4] = { 45, 41, 48, 43 };
      for (int b = 0; b < 4; b++) {
          for (int k = 0; k < 3; k++) note(I_SAW, 11 * BAR + b * BAR, BAR - 0.02, ch[b][k], 0.8f);
          for (int q = 0; q < 4; q++) note(I_BASS, 11 * BAR + b * BAR + q * B + S8, S8 * 0.8, root[b], 0.95f);
      } }
    /* the end: Am, the lead's A held and let go */
    { const int ch[4] = { 57, 60, 64, 69 };
      for (int k = 0; k < 4; k++) note(I_SAW, 15 * BAR, 2.6, ch[k], 0.85f);
      note(I_LEAD, 15 * BAR, 1.2, 81, 0.9f); }
    /* the beat: four to the floor from the arpeggio to the end; hats on the off-beats in the drop */
    for (double t = 4 * BAR; t < 15 * BAR + 0.01; t += B) kicks[nkick++] = t;
    for (double t = 11 * BAR + S8; t < 15 * BAR; t += B) hats[nhat++] = t;
    qsort(ev, (size_t)nev, sizeof(ev_t), cmp);

    /* ------------------------------------------------------------------ the instruments */
    jp_t *u[NI];
    for (int i = 0; i < NI; i++) { u[i] = jp_new(SR); load(u[i], PATCH[i]); }
    jp_param(u[I_SAW], P_A_A, 0.18f); jp_param(u[I_SAW], P_A_R, 0.42f); jp_param(u[I_SAW], P_F_A, 0.2f);
    jp_param(u[I_SAW], P_DLY_LEVEL, 0.15f);
    jp_param(u[I_LEAD], P_DLY_SYNC, 6.0f);
    const int N = (int)(TL_LEN * SR);
    float *L = calloc((size_t)N, sizeof(float)), *R = calloc((size_t)N, sizeof(float));
    float bl[BLK], br[BLK];
    int e = 0;
    for (int pos = 0; pos < N; pos += BLK) {
        double t = (double)pos / SR;
        int n = N - pos < BLK ? N - pos : BLK;
        while (e < nev && ev[e].t <= t) {
            if (ev[e].vel > 0) jp_note_on(u[ev[e].inst], ev[e].note, ev[e].vel); else jp_note_off(u[ev[e].inst], ev[e].note);
            e++;
        }
        int seg = tl_seg_at(t), p[3]; float v[3];
        int m = tl_moves(seg, t, p, v);
        if (FEATURED[seg] >= 0) for (int k = 0; k < m; k++) jp_param(u[FEATURED[seg]], p[k], v[k]);
        /* the kick's duck */
        double last = -10;
        for (int k = 0; k < nkick; k++) if (kicks[k] <= t) last = kicks[k];
        float duck = 1.0f - 0.55f * expf((float)(-(t - last) / 0.11));
        for (int i = 0; i < NI; i++) {
            jp_transport(u[i], TL_BPM, t / TL_BEAT, 1);
            for (int k = 0; k < n; k++) bl[k] = br[k] = 0;
            jp_render(u[i], bl, br, n);
            float g = MIX[i] * (i == I_RISER ? 1.0f : duck);
            if (i == FEATURED[seg] && seg != SEG_DROP && seg != SEG_RISER) g *= 1.7f;   /* (the one being shown: in front) */
            for (int k = 0; k < n; k++) { L[pos + k] += bl[k] * g; R[pos + k] += br[k] * g; }
        }
    }
    /* the kick: a sine falling in pitch, a click; the hats: noise, high, short */
    for (int k = 0; k < nkick; k++) {
        int s0 = (int)(kicks[k] * SR);
        double ph = 0;
        for (int i = 0; i < SR / 2 && s0 + i < N; i++) {
            double tt = (double)i / SR;
            double f = 46.0 + 120.0 * exp(-tt / 0.028);
            ph += 2 * 3.14159265358979 * f / SR;
            float y = (float)(sin(ph) * exp(-tt / 0.26) * 0.95 + (i < 60 ? 0.25 * (1.0 - i / 60.0) : 0.0));
            y = tanhf(y * 1.3f) * 0.82f;
            L[s0 + i] += y; R[s0 + i] += y;
        }
    }
    unsigned rs = 12345;
    for (int k = 0; k < nhat; k++) {
        int s0 = (int)(hats[k] * SR);
        float prev = 0;
        for (int i = 0; i < SR / 12 && s0 + i < N; i++) {
            rs = rs * 1664525u + 1013904223u;
            float w = (float)((rs >> 9) & 0x7fff) / 16384.0f - 1.0f;
            float y = (w - prev) * expf(-(float)i / (SR * 0.028f)) * 0.16f;
            prev = w;
            L[s0 + i] += y * 0.8f; R[s0 + i] += y;
        }
    }
    /* the master: soft above -2 dB, up to -1 dB peak, a fade at the very end */
    float pk = 0;
    for (int i = 0; i < N; i++) { pk = fmaxf(pk, fmaxf(fabsf(L[i]), fabsf(R[i]))); }
    float gain = 1.15f / pk;
    for (int i = 0; i < N; i++) {
        float f = (float)i / SR > TL_LEN - 0.8 ? (float)((TL_LEN - (double)i / SR) / 0.8) : 1.0f;
        L[i] = tanhf(L[i] * gain) * 0.89f * f;
        R[i] = tanhf(R[i] * gain) * 0.89f * f;
    }
    write_wav(out, L, R, N);
    printf("wrote %s (%.1f s, peak before the master %.2f)\n", out, TL_LEN, pk);
    return 0;
}
