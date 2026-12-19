/* SPDX-License-Identifier: GPL-3.0-only */
/* throat.h: a Tuvan throat singing voice for the FM-1, in integers only (no FPU on the chip).
 *
 * The sound is Chowning's FM voice: one modulator at the fundamental f0 drives a few carriers placed on the
 * harmonics nearest each formant. A small modulation index gives a narrow formant, a big one a wide one.
 *
 *   body     a carrier on f0 itself, well modulated: the buzzy drone
 *   F1       the vowel formant (~350..700 Hz), wide
 *   whistle  the second formant, very narrow and loud: the overtone melody. It sits between harmonic n and n+1
 *            and crossfades between them, so it glides; LOCK pulls it onto the nearest harmonic, as a singer does
 *   growl    kargyraa: the false folds beat at f0/2. Amplitude modulation at f0/2 puts energy on the odd multiples
 *            of f0/2 under every formant: the sub-octave growl
 *
 * Everything shares one phase counter running at f0/2 (ph_sub); the main phase is ph_sub * 2 and harmonic n is
 * ph * n, all modulo 2^32, so the partials stay phase locked whatever glides.
 *
 * Styles:  KHOOMEI   the middle, "standard" style: soft whistle 700..2000 Hz over a full drone
 *          SYGYT     the whistle: thin pressed drone, very sharp and loud whistle 1400..3200 Hz
 *          KARGYRAA  the growl: f0/2 subharmonics, low open vowel, the "whistle" becomes a slow vowel sweep */
#ifndef THROAT_H
#define THROAT_H
#include <stdint.h>
#include "throat_fof.h"
#ifndef TH_FOF_GAIN
#define TH_FOF_GAIN 76                          /* the FOF voice's level, /256 */
#endif

enum { TH_KHOOMEI = 0, TH_SYGYT = 1, TH_KARGYRAA = 2, TH_NSTYLE = 3 };

#define TH_HZ(hz) ((uint32_t)(hz) * 97392u)     /* Hz -> phase step at 44.1 kHz (2^32 / 44100 = 97391.5) */
#define TH_IDX(i100) ((uint32_t)(i100) * 20861u / 100u)   /* index (radians x100) -> phase per Q15 of modulator */
#define TH_SUB 32u                              /* control rate: every 32 frames (0.73 ms) */

typedef struct {
    const char *name;
    uint16_t f1_hz, f1_idx, a1;                 /* vowel formant: centre, index, level (Q15) */
    uint16_t w_lo, w_hi, w_idx, a2;             /* whistle: range of the WHISTLE knob (Hz), index, level */
    uint16_t b_idx, a0;                         /* body on f0: index, level */
    uint8_t growl;                              /* default growl 0..127 */
    uint8_t lock;                               /* default lock 0..127 */
} th_style_t;

static const th_style_t TH_STYLE[TH_NSTYLE] = {
    /* name        F1 Hz idx          a1     whistle Hz  idx         a2     body idx      a0   growl lock */
    {"KHOOMEI",    500, TH_IDX(100),  9000,  700, 2000, TH_IDX(12),  9000, TH_IDX(160), 12000,  0,  80},
    {"SYGYT",      350, TH_IDX(80),   4500, 1400, 3200, TH_IDX(6),  11000, TH_IDX(110),  8500,  0, 100},
    {"KARGYRAA",   420, TH_IDX(160),  9500,  450, 1100, TH_IDX(60),  8000, TH_IDX(220), 11000, 100, 20},
};

typedef struct {
    /* set from the main loop (one writer each; 32-bit stores are atomic) */
    volatile uint32_t inc_tgt;                  /* f0 as a phase step (bend applied by the caller per block) */
    volatile int32_t gate;                      /* target level, Q15; 0 = released */
    volatile uint32_t style;                    /* TH_* */
    volatile uint32_t wpos;                     /* WHISTLE 0..1023 across the style's range */
    volatile uint32_t harm;                     /* 0 = follow wpos; else glide the whistle onto this harmonic */
    volatile uint32_t lock;                     /* 0..127 */
    volatile uint32_t growl;                    /* 0..127 */
    volatile uint32_t vowel;                    /* 0..127, 64 = the style's own F1 */
    volatile uint32_t breath, wobble, jitter;
    volatile uint32_t vdepth, vrate;            /* LFO page: the drone's VIBRATO, depth (0 = off, the default) and rate */
    volatile uint32_t gravel;
    volatile uint32_t wgate;                    /* the whistle sounds (1) or fades out (0): the app's choice */
    volatile uint32_t sub;                      /* SUB 0..127: a true sub-octave voice at f0/2 (kargyraa's false folds); 0 = off */                   /* GRAVEL 0..127 (0 by default: the voice as it was) */   /* the FX page, 0..127, all 0 by default: then the sound is 0.1's, bit for bit */
    /* the ISR's own */
    uint32_t inc;                               /* f0 now (glides to inc_tgt) */
    uint32_t ph_sub;                            /* phase at f0/2 */
    int32_t amp;
    int32_t r_w, r_1, r_ws;                     /* whistle and F1 position in harmonics, Q8 (glide); r_ws: locked, slewed */
    int32_t jit, jit_tgt;                       /* pitch jitter, Q16 deviation */
    uint32_t rnd, jcount;
    uint32_t frnd, fcount, nrnd, wph1, wph2, wph3;   /* FX: their own random numbers and counters (the voice's stay as 0.1's) */
    int32_t jt, jt1, jt2, lp1, lp2, amod;
    uint32_t gph, grnd, gcyc, gburst;           /* GRAVEL: the last phase, its random numbers, odd/even cycle, crackle left */
    int32_t ga, gt;                             /* GRAVEL: this cycle's level (smoothed) and its target */
    int32_t fmix, fmix_now;                     /* VOWEL: the FOF voice's share (0 at the middle: the voice as before) */
    uint32_t fof_live, g_vowel, frp;            /* FOF: running, the vowel its grain was made for, the read position */
    int32_t grain[TH_GRAIN];                    /* FOF: one pitch period's grain, three formants and breath */
    int32_t obuf[2048];                         /* FOF: the grains overlapped, read one sample a frame */
    uint32_t vph; int32_t vd;                   /* VIBRATO: its phase, its depth now (eases in and out, no jump) */
    int32_t wg;                                 /* the whistle's level now, Q15 (eases to wgate: no click) */
    uint32_t left;                              /* frames to the next control step */
    /* control values for the current sub block */
    uint32_t n1, n2;                            /* lower harmonic of each formant */
    int32_t w1, w2;                             /* crossfade to the upper one, Q15: the target for this sub block */
    int32_t w1_now, w2_now, dw1, dw2;           /* the crossfade per frame: ramps to w1, w2 over the sub block */
    uint32_t step;                              /* f0/2 phase step with jitter */
} th_t;

#include "throat_sine.h"
static int32_t th_sine(uint32_t ph)             /* a full cycle over 2^32 -> -32767..32767: a table, linear between steps
                                                 * (~-100 dB of error; a parabola's -65 dB was audible as grit on the whistle) */
{
    uint32_t i = ph >> 22, fr = (ph >> 7) & 32767u;
    int32_t a = TH_SINE[i], b = TH_SINE[i + 1u];
    return a + (((b - a) * (int32_t)fr) >> 15);
}

static void th_init(th_t *t)
{
    uint32_t i;
    uint8_t *p = (uint8_t *)t;
    for (i = 0; i < sizeof *t; i++) p[i] = 0;
    t->inc = t->inc_tgt = TH_HZ(130);
    t->wpos = 400; t->lock = TH_STYLE[0].lock; t->vowel = 64;
    t->wgate = 1; t->wg = 32767;
    t->r_w = t->r_ws = 8 << 8; t->r_1 = 4 << 8;
    t->rnd = 0x1234567u; t->frnd = 0x13579BDu; t->nrnd = 0x2468ACEu; t->amod = 32767; t->grnd = 0x5A5A5A5u; t->ga = t->gt = 32767;
}

/* where a formant at phase step f sits over f0 (step inc), in harmonics Q8: f / inc * 256, 32-bit only */
static int32_t th_ratio(uint32_t f, uint32_t inc)
{
    uint32_t d = inc >> 8;
    int32_t r;
    if (!d) d = 1;
    r = (int32_t)(f / d);
    return r < (1 << 8) ? (1 << 8) : r > (40 << 8) ? (40 << 8) : r;
}

/* the lower harmonic and the crossfade Q15, with LOCK (0..127) pulling the crossfade to 0 or 1 */
static void th_split(int32_t r, uint32_t lock, uint32_t *n, int32_t *w)
{
    int32_t f = r & 255, s = 16 + (int32_t)lock * 2;   /* steepness x16: 1 .. ~17 */
    f = (((f - 128) * s) >> 4) + 128;
    if (f < 0) f = 0;
    if (f > 255) f = 255;
    *n = (uint32_t)r >> 8;
    *w = f << 7;
}

static void th_control(th_t *t)                 /* every TH_SUB frames */
{
    const th_style_t *st = &TH_STYLE[t->style % TH_NSTYLE];
    uint32_t tgt = t->inc_tgt, f1, fw;
    int32_t rw_t, r1_t;
    /* f0 glides (~20 ms); a slow drift (+-0.05 %) keeps it from sounding frozen */
    if (t->inc < tgt) t->inc += ((tgt - t->inc) >> 4) + 1u;
    else if (t->inc > tgt) t->inc -= ((t->inc - tgt) >> 4) + 1u;
    if (++t->jcount >= 128u) {                  /* a new drift target every ~94 ms (the LCG's top bits: its low ones repeat) */
        t->jcount = 0;
        t->rnd = t->rnd * 1664525u + 1013904223u;
        t->jit_tgt = ((int32_t)(t->rnd >> 24) - 128) << 6;   /* +-8192: Q16 of (inc >> 8) = +-0.05 % */
    }
    t->jit += (t->jit_tgt - t->jit) >> 7;       /* slewed over ~90 ms: a slow drift, no steps */
    t->step = (t->inc + (uint32_t)(((int32_t)(t->inc >> 12) * (t->jit >> 4)) >> 8)) >> 1;   /* (at f0/2) */
    if (t->wobble || t->jitter || t->jt2) {    /* FX: WOBBLE (slow sines on pitch and level) and JITTER (smoothed twice) */
        int32_t wob, dev;
        t->wph1 += 1153000u; t->wph2 += 1901000u; t->wph3 += 717000u;
        wob = (th_sine(t->wph1) * 2 + th_sine(t->wph2)) / 3;
        dev = t->jit + ((wob * (int32_t)t->wobble * 24) >> 10);   /* 1/2^24 of f0: up to +-0.6 % */
        t->amod = 32767 - (int32_t)t->wobble * 26 + ((th_sine(t->wph3) * (int32_t)t->wobble) >> 10);
        if (++t->fcount % 64u == 0u) {
            t->frnd = t->frnd * 1664525u + 1013904223u;
            t->jt = (((int32_t)(t->frnd >> 24) - 128) * (int32_t)t->jitter * 10) >> 2;   /* up to +-0.24 % */
        }
        t->jt1 += (t->jt - t->jt1) >> 4;
        t->jt2 += (t->jt1 - t->jt2) >> 4;
        dev += t->jt2;
        t->step = (t->inc + (uint32_t)(((int32_t)(t->inc >> 12) * (dev >> 4)) >> 8)) >> 1;
    } else t->amod = 32767;
    if (t->vdepth || t->vd) {                   /* VIBRATO on f0 (the whole voice follows, as a singer's does): rate
                                                 * 1 .. 9 Hz, depth up to +-60 cents; 0 = off, the voice as before */
        int32_t tgt = (int32_t)t->vdepth << 8, x;
        t->vd += tgt > t->vd ? 16 : tgt < t->vd ? -16 : 0;   /* (to full depth in ~1.5 s: it blooms) */
        if (t->vd < 0) t->vd = 0;
        t->vph += (1000u + t->vrate * 8000u / 127u) * 3117u;   /* (mHz x 2^32 / 1378 Hz control rate / 1000) */
        x = (th_sine(t->vph) * (t->vd >> 8)) >> 7;            /* +-32767 at full depth */
        t->step += (uint32_t)((((int32_t)(t->step >> 12) * x) >> 15) * 143);   /* (143/4096 = 3.5 %: 60 cents) */
        if (!t->vdepth && t->vd == 0) t->vph = 0;
    }

    /* F1: the style's vowel, moved +-40 % by VOWEL (away from the middle the FOF vowels below take over) */
    f1 = TH_HZ(st->f1_hz);
    f1 = (uint32_t)((int32_t)f1 + (int32_t)(f1 >> 8) * ((int32_t)t->vowel - 64) * 8 / 5);   /* f1 (1 + 0.4 (v-64)/64) */
    {                                           /* VOWEL away from 64: how much of the FOF voice (full 16 steps out) */
        int32_t d = (int32_t)(t->vowel > 127u ? 127u : t->vowel) - 64;
        d = d < 0 ? -d : d;
        t->fmix = d >= 16 ? 32767 : d * 2048;
    }
    r1_t = th_ratio(f1, t->inc);
    if (r1_t < (2 << 8)) r1_t = 2 << 8;
    t->r_1 += (r1_t - t->r_1) >> 4;
    {
        uint32_t n0 = t->n1;
        th_split(t->r_1, 0, &t->n1, &t->w1);
        t->dw1 = t->n1 == n0 ? (t->w1 - t->w1_now) / (int32_t)TH_SUB : 0;   /* (a new pair: the old one ended where */
        if (t->n1 != n0) t->w1_now = t->w1;                                   /*  this one starts, no ramp needed) */
    }

    /* the whistle: a harmonic asked for, or the WHISTLE knob across the style's range */
    if (t->harm) rw_t = (int32_t)(t->harm << 8);
    else {
        fw = TH_HZ(st->w_lo) + (uint32_t)(((uint64_t)(TH_HZ(st->w_hi) - TH_HZ(st->w_lo)) * (t->wpos & 1023u)) >> 10);
        rw_t = th_ratio(fw, t->inc);
    }
    if (rw_t < (3 << 8)) rw_t = 3 << 8;
    t->r_w += (rw_t - t->r_w) >> 5;             /* ~25 ms: a singer's tongue, not a jump */
    if (!t->wg) t->r_w = rw_t;                  /* (silent: it waits where it will sound, no glide in from elsewhere) */
    {                                           /* LOCK shapes where the whistle is; then it may move at most ~1
                                                 * harmonic in 23 ms, so a snap is a quick glide, never a splatter */
        uint32_t n0 = t->n2, nn;
        int32_t ww, shaped, d;
        th_split(t->r_w, t->lock, &nn, &ww);
        shaped = (int32_t)(nn << 8) + (ww >> 7);
        d = shaped - t->r_ws;
        t->r_ws += t->wg ? (d > 8 ? 8 : d < -8 ? -8 : d) : d;
        th_split(t->r_ws, 0, &t->n2, &t->w2);
        t->w2 = (t->r_ws & 255) << 7;
        t->dw2 = t->n2 == n0 ? (t->w2 - t->w2_now) / (int32_t)TH_SUB : 0;
        if (t->n2 != n0) t->w2_now = t->w2;
    }
}

/* VOWEL's FOF voice, as MonkSynth (and MONK-1) sing: at every pitch period a grain of three decaying formant sines
 * and a breath is added in, the grains overlapping. Crossfaded with the FM body and F1 (s) by fmix: the whistle,
 * growl and gravel stay as they are. */
static void th_fof_grain(th_t *t)
{
    uint32_t i, v = t->vowel > 127u ? 127u : t->vowel;
    uint32_t k0 = TH_HZ(TH_FOF_HZ[v][0]), k1 = TH_HZ(TH_FOF_HZ[v][1]), k2 = TH_HZ(TH_FOF_HZ[v][2]);
    for (i = 0; i < TH_GRAIN; i++)
        t->grain[i] = ((th_sine(i * k0) * TH_FOF_ENV[0][i]) >> 15) + ((th_sine(i * k1) * TH_FOF_ENV[1][i]) >> 15) +
                      ((th_sine(i * k2) * TH_FOF_ENV[2][i]) >> 15) + TH_FOF_ASP[i];
    t->g_vowel = v;
}
static int32_t th_fof(th_t *t, int32_t s, uint32_t ph)
{
    int32_t d = t->fmix - t->fmix_now, y;
    uint32_t i, rp = t->frp;
    t->fmix_now += d > 16 ? 16 : d < -16 ? -16 : d;   /* (~90 ms across: no zipper on the knob's steps) */
    if (!t->fof_live) {                         /* starting: an empty overlap, a fresh grain */
        for (i = 0; i < 2048u; i++) t->obuf[i] = 0;
        th_fof_grain(t);
        t->fof_live = 1;
    }
    if (ph < t->gph) {                          /* a new pitch period: the next grain */
        if (t->g_vowel != (t->vowel > 127u ? 127u : t->vowel)) th_fof_grain(t);
        for (i = 0; i < TH_GRAIN; i++) t->obuf[(rp + i) & 2047u] += t->grain[i];
    }
    y = t->obuf[rp]; t->obuf[rp] = 0; t->frp = (rp + 1u) & 2047u;
    y = (y * TH_FOF_GAIN) >> 8;
    y = y > 32000 ? 32000 : y < -32000 ? -32000 : y;
    if (!t->fmix_now && !t->fmix) t->fof_live = 0;
    return s + (((y - s) * t->fmix_now) >> 15);
}

/* adds the voice to out (stereo, interleaved), n frames; vol Q15 */
static void th_render(th_t *t, int32_t *out, uint32_t n, int32_t vol)
{
    const th_style_t *st = &TH_STYLE[t->style % TH_NSTYLE];
    uint32_t i, ph_sub = t->ph_sub;
    int32_t amp = t->amp, g = t->gate;
    int32_t growl = (int32_t)t->growl * 258;    /* 0..32766 */
    int32_t sub = (int32_t)t->sub;
    int32_t breath = (int32_t)t->breath * 200, amod = t->amod, wob_on = t->wobble != 0u, gv = (int32_t)t->gravel;
    uint32_t bi = st->b_idx, i1 = st->f1_idx, i2 = st->w_idx;
    int32_t a0 = st->a0, a1 = st->a1, a2 = st->a2;
    if (!amp && !g) { t->left = 0; return; }    /* silent: costs nothing */
    for (i = 0; i < n; i++) {
        uint32_t ph, pm;
        int32_t m, s, c1, c2, x;
        if (!t->left) { th_control(t); t->left = TH_SUB; }
        t->left--;
        t->w1_now += t->dw1; t->w2_now += t->dw2;   /* no zipper: the crossfades move a little every frame */
        if (amp < g) { amp += 12; if (amp > g) amp = g; }          /* attack ~60 ms */
        else if (amp > g) { amp -= 4; if (amp < g) amp = g; }     /* release ~180 ms */
        ph_sub += t->step;
        ph = ph_sub << 1;
        m = th_sine(ph);                        /* the modulator at f0 */
        pm = (uint32_t)m;
        s = (th_sine(ph + pm * bi) * a0) >> 15; /* body */
        c1 = th_sine(ph * t->n1 + pm * i1);     /* F1: harmonic n1 .. n1+1 */
        c2 = th_sine(ph * (t->n1 + 1u) + pm * i1);
        s += ((c1 + (((c2 - c1) * t->w1_now) >> 15)) * a1) >> 15;
        if (t->fmix || t->fmix_now) s = th_fof(t, s, ph);   /* VOWEL away from the middle: MonkSynth's FOF voice */
        if (sub) {                              /* SUB: kargyraa's ventricular folds close every other cycle: a voice at
                                                 * f0/2 (a little FM: reedy, not a pure sine) and every other glottal
                                                 * pulse of the drone weaker (period doubling), both by SUB */
            int32_t m2 = th_sine(ph_sub);
            s = (s * (32767 - ((m2 > 0 ? m2 : 0) * sub >> 8))) >> 15;          /* (up to -50 % on alternate cycles) */
            s += (th_sine(ph_sub + (uint32_t)m2 * TH_IDX(120)) * (sub * 95)) >> 15;   /* (up to ~12000) */
        }
        if (gv) {                               /* GRAVEL, on the drone only (body + vowel; the whistle stays clear): each
                                                 * glottal cycle its own random level, every other one weaker (period
                                                 * doubling: the rough f0/2 of a rasping voice), a crackle at each closure */
            if (ph < t->gph) {                  /* a new cycle */
                int32_t r;
                t->grnd = t->grnd * 1664525u + 1013904223u;
                r = (int32_t)(t->grnd >> 17);   /* 0..32767 */
                t->gt = 32767 - ((((r * gv) >> 7) * 3) >> 2);
                t->gcyc ^= 1u;
                if (t->gcyc) t->gt = (t->gt * (32767 - gv * 160)) >> 15;
                t->gburst = 40u;
            }
            t->ga += (t->gt - t->ga) >> 4;
            s = (s * t->ga) >> 15;
            if (t->gburst) {
                int32_t nz;
                t->grnd = t->grnd * 1664525u + 1013904223u;
                nz = (int32_t)t->grnd >> 17;    /* +-16384 */
                s += (((nz * gv) >> 9) * (int32_t)t->gburst) / 40;
                t->gburst--;
            }
        }
        t->gph = ph;
        c1 = th_sine(ph * t->n2 + pm * i2);     /* the whistle: n2 .. n2+1 */
        c2 = th_sine(ph * (t->n2 + 1u) + pm * i2);
        if (t->wg == 32767 && t->wgate)         /* (on: exactly as before) */
            s += ((c1 + (((c2 - c1) * t->w2_now) >> 15)) * a2) >> 15;
        else {                                  /* fading in or out over ~12 ms, or silent */
            t->wg += t->wgate ? 64 : -64;
            t->wg = t->wg < 0 ? 0 : t->wg > 32767 ? 32767 : t->wg;
            s += ((((c1 + (((c2 - c1) * t->w2_now) >> 15)) * a2) >> 15) * t->wg) >> 15;
        }
        if (breath) {                           /* FX breath: noise, band-passed ~400 Hz..3 kHz, pulsing with the glottis */
            int32_t nz, bp;
            t->nrnd = t->nrnd * 1664525u + 1013904223u;
            nz = (int32_t)t->nrnd >> 17;
            t->lp1 += ((nz - t->lp1) * 11400) >> 15;
            t->lp2 += ((t->lp1 - t->lp2) * 1815) >> 15;
            bp = t->lp1 - t->lp2;
            s += ((((bp * ((32767 + m) >> 1)) >> 15) * breath) >> 15);
        }
        if (growl) {                            /* kargyraa: AM at f0/2, 1 + g sin */
            x = th_sine(ph_sub);
            s += (((s * x) >> 15) * growl) >> 15;
        }
        s = (s * amp) >> 15;
        if (wob_on) s = (s * amod) >> 15;       /* (FX wobble's level) */
        s = (s * vol) >> 15;
        s = s > 32000 ? 32000 : s < -32000 ? -32000 : s;
        out[2u * i] += s;
        out[2u * i + 1u] += s;
    }
    t->ph_sub = ph_sub;
    t->amp = amp;
}

/* overtone mode: a key i semitones over the drone plays the harmonic nearest 4 * 2^(i/12), two octaves up,
 * so a scale over the drone walks the throat singer's harmonics 4..16 */
static uint32_t th_harm_for(int32_t i)
{
    static const uint8_t H[25] = {4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 8, 8, 8, 9, 10, 10, 11, 11, 12, 13, 13, 14, 15, 16};
    if (i < 0) return 0;
    return H[i > 24 ? 24 : i];
}
#endif
