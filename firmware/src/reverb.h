/* SPDX-License-Identifier: GPL-3.0-only */
/* KHOOMEI's REVERB: a wide, open hall for the steppe. Integer only.
 * The structure is Freeverb's (Jezar at Dreampoint, public domain): per side eight damped comb filters in parallel,
 * then four allpasses in series, the right side's delays 23 samples longer than the left's so the two decorrelate.
 * The lines are int16 in the pool (50 KB). Amount 0 = off: nothing runs and the sound is the dry voice, bit for bit. */
#pragma once
#include <stdint.h>

#define RV_SPREAD 23u
static const uint16_t RV_COMB[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
static const uint16_t RV_AP[4] = {556, 441, 341, 225};
#define RV_CLEN (1116 + 1188 + 1277 + 1356 + 1422 + 1491 + 1557 + 1617 + 8 * RV_SPREAD)
#define RV_ALEN (556 + 441 + 341 + 225 + 4 * RV_SPREAD)

#ifdef DINGHY_HOST
#define RV_POOL
#else
#define RV_POOL __attribute__((section(".pool")))
#endif
static int16_t rv_cbuf[2][RV_CLEN] RV_POOL;     /* (each side's lines one after the other) */
static int16_t rv_abuf[2][RV_ALEN] RV_POOL;

typedef struct {
    volatile uint32_t amount;                   /* 0..127, from the main loop */
    int32_t wet;                                /* the wet level now, Q15 (eases to the amount: no zipper) */
    uint32_t live;                              /* running (its lines hold a tail) */
    uint32_t cpos[2][8], apos[2][4];            /* where each line is */
    int32_t filt[2][8];                         /* each comb's damping state */
} rv_t;

#define RV_FB 30470                             /* comb feedback, Q15 (0.93: a long hall, ~3 s) */
#define RV_DAMP 6550                            /* damping, Q15 (0.2: open, the highs ring on a while) */

static void rv_clear(rv_t *r)
{
    uint32_t i, s;
    for (s = 0; s < 2u; s++) {
        for (i = 0; i < RV_CLEN; i++) rv_cbuf[s][i] = 0;
        for (i = 0; i < RV_ALEN; i++) rv_abuf[s][i] = 0;
        for (i = 0; i < 8u; i++) { r->cpos[s][i] = 0; r->filt[s][i] = 0; }
        for (i = 0; i < 4u; i++) r->apos[s][i] = 0;
    }
}

/* p / 2^sh rounded towards zero: a product that feeds back must not floor (a floor's bias never dies away: the tail
 * would hum on at a small offset for ever) */
static inline int32_t rv_tz(int32_t p, uint32_t sh) { return p < 0 ? -((-p) >> sh) : p >> sh; }
static inline int16_t rv_sat(int32_t x) { return (int16_t)(x > 32767 ? 32767 : x < -32767 ? -32767 : x); }

/* the voice (dry, mono: v[0..n)) -> the wet added to out (stereo, interleaved) */
static void rv_process(rv_t *r, const int32_t *v, int32_t *out, uint32_t n)
{
    int32_t tgt = (int32_t)r->amount * 258;     /* 0..32766 */
    uint32_t i, s, k;
    if (!r->amount && !r->live) return;         /* off: nothing at all */
    if (!r->live) { rv_clear(r); r->live = 1; }
    for (i = 0; i < n; i++) {
        int32_t x = rv_tz(v[i], 5), w;               /* (Freeverb's input gain ~0.015, x2 here: the lines keep more bits) */
        r->wet += tgt > r->wet ? 8 : tgt < r->wet ? -8 : 0;   /* (~90 ms to full) */
        if (r->wet < 0) r->wet = 0;
        for (s = 0; s < 2u; s++) {
            int16_t *cb = rv_cbuf[s], *ab = rv_abuf[s];
            int32_t acc = 0, y;
            uint32_t base = 0;
            for (k = 0; k < 8u; k++) {          /* the combs, in parallel */
                uint32_t len = RV_COMB[k] + s * RV_SPREAD, p = r->cpos[s][k];
                y = cb[base + p];
                r->filt[s][k] = rv_tz(y * (32768 - RV_DAMP) + r->filt[s][k] * RV_DAMP, 15);
                cb[base + p] = rv_sat(x + rv_tz(r->filt[s][k] * RV_FB, 15));
                r->cpos[s][k] = p + 1u >= len ? 0u : p + 1u;
                acc += y;
                base += len;
            }
            base = 0;
            for (k = 0; k < 4u; k++) {          /* the allpasses, in series */
                uint32_t len = RV_AP[k] + s * RV_SPREAD, p = r->apos[s][k];
                int32_t b = ab[base + p];
                ab[base + p] = rv_sat(acc + rv_tz(b, 1));
                acc = b - acc;
                r->apos[s][k] = p + 1u >= len ? 0u : p + 1u;
                base += len;
            }
            w = (acc * r->wet) >> 15;
            w = (w * 3) >> 2;                   /* (the wet's level against the dry: see the clip) */
            out[2u * i + s] += w;
        }
    }
    if (!r->amount && !r->wet) r->live = 0;     /* faded out: stop (its lines are cleared when it starts again) */
}
