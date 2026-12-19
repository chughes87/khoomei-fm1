/* SPDX-License-Identifier: GPL-3.0-only */
/* KHOOMEI: Tuvan throat singing on the M-VAVE FM-1. Built on Dinghy (zvenson), on Felucca's platform.
 * The voice is in throat.h: an FM drone with a vowel formant and a sharp "whistle" formant that picks out one
 * harmonic, plus kargyraa's f0/2 growl.
 *
 *   keys       DRONE mode: the last key held sets the drone (mono, glides)
 *              OVERTONE mode: the lowest key held is the drone; any key above it plays a harmonic of that drone
 *              (a scale over the drone walks harmonics 4..16: +7 = 6th, +12 = 8th, +14 = 9th, +16 = 10th, +19 = 12th)
 *   SEL        DRONE / OVERTONE mode
 *   SELECT     turned: SUB, a true sub-octave under the drone (kargyraa's); 0 = off
 *   ENV        WHISTLE LATCH: a released harmonic key leaves the whistle where it was, until the next one
 *   ARP        HOLD: the next note latches as the drone; after it the keys are the harmonics in a row, one key one
 *              harmonic: OCT-2's leftmost key the 3rd (the whistle's lowest), each key up the next; ARP again = off
 *   PRESETS    STYLE: KHOOMEI, SYGYT, KARGYRAA (any page)
 *   KNOB 1     STYLE too
 *   (OVERTONE and HOLD: the whistle sounds only while a harmonic plays, a second key or a latched one; DRONE: always)
 *   KNOB 2     WHISTLE: where the whistle formant sits (the melody when you play it by hand); mod wheel, CC 74 too
 *   KNOB 3     LOCK: 0 = the whistle glides freely between harmonics, 127 = it snaps onto the nearest one
 *   KNOB 4     GROWL: the f0/2 subharmonic (kargyraa)
 *   ALGORITHM  VOWEL: 64 = THROAT, the style's own; either side MonkSynth's FOF voice takes over the drone: U .. O .. A
 *              below, A .. E .. I above
 *   FX         the FX page: KNOB 1 BREATH, KNOB 2 REVERB (a wide hall, reverb.h), KNOB 3 GRAVEL (a rough, rasping
 *              drone; the whistle stays clear); all 0 by default; SELECT pressed = all off / a little breath and
 *              reverb; FX again = back
 *   LFO        the LFO page: KNOB 1 VIBRATO depth (0 = off, the default), KNOB 2 its rate (1 .. 9 Hz), KNOB 3
 *              VOWEL DRIFT (0 = off), KNOB 4 its speed; SELECT pressed = off / gentle ones; LFO again = back
 *   OCT- OCT+  the octave (kept in flash)
 *   PLAY       starts / stops the transport (our own tempo; with a MIDI clock coming in, the master leads)
 *   GLO        the GLOBAL page: KNOB 1 MIDI channel, KNOB 2 SYNC AUTO / INTERNAL, KNOB 3 tempo, KNOB 4 the click,
 *              REC tapped = tap tempo, SELECT pressed = VIBE LINK OFF > ON > CONTROL (FM-1); GLO or HOME = back
 *   MASTER     the volume (platform.c); MIDI CC 7 too
 *   MIDI in    notes from USB or the TRS jack; pitch bend (+-2), the mod wheel (whistle), CC 74 (whistle), the
 *              sustain pedal, all notes off; a MIDI clock runs the transport
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division.
 * tests/host.c runs this file on a computer: the screen as a PNG, the sound as a WAV. */
#include <stdint.h>
#define APP_NAME "KHOOMEI"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

/* ---- the sound (runs in the audio ISR: keep it short, no flash, no screen) */
#include "throat.h"
#include "reverb.h"
static th_t th;                                 /* one voice: a throat singer is mono */
static rv_t rv;                                 /* REVERB (the FX page): off by default */
static volatile int32_t wheel_q12;              /* the SMK-37's pitch wheel, 1/4096 semitone (MIDI's bend: kit_midi.h) */
static volatile uint32_t click_on;              /* the click on the beat (the GLOBAL page) */
static volatile uint32_t drone_inc;             /* the drone, unbent (main loop) */
static uint32_t click_left, click_wait, click_inc, click_ph;
#define sine th_sine

/* 24 times a quarter while the transport runs (kit_clock.h, in the ISR): a beat clicks, the bar's first one higher */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    if (tick % 24u || !click_on) return;
    click_wait = ofs;
    click_left = 265;                           /* 6 ms */
    click_ph = 0;
    click_inc = tick % 96u ? 155826907u : 233740360u;   /* 1.6 kHz, 2.4 kHz */
}
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

/* the kit's MIDI in (kit_midi.h) plays the same voices: the pedal and the channel are already applied */
static void play(uint32_t note, uint32_t vel);
static void stop(uint32_t note);
static void all_off(void);
#define MIDI_NOTE(on, note, vel) ((on) ? play(note, vel) : stop(note))
#define MIDI_PANIC() all_off()
static volatile uint32_t cc74 = 255;          /* CC 74 (brightness): the whistle, 255 = not sent */
#define MIDI_CC(n, v) do { if ((n) == 74u) cc74 = (v); } while (0)
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t pitch;
    clock_audio(n);                             /* the transport first: its ticks for this block */
    pitch = bend_q12() + wheel_q12;
    th.inc_tgt = (uint32_t)(((uint64_t)drone_inc * pitch_q16(pitch)) >> 16);   /* (int64 multiply: fine) */
    {                                           /* the voice, then the reverb on it (off: added to out as before) */
        static int32_t vb[512], mono[256];
        uint32_t done, k, m;
        for (done = 0; done < n; done += m) {
            m = n - done > 256u ? 256u : n - done;
            for (k = 0; k < 2u * m; k++) vb[k] = 0;
            th_render(&th, vb, m, midi_vol_q15());
            for (k = 0; k < m; k++) {
                out[2u * (done + k)] += vb[2u * k];
                out[2u * (done + k) + 1u] += vb[2u * k + 1u];
                mono[k] = vb[2u * k];
            }
            rv_process(&rv, mono, out + 2u * done, m);
        }
    }
    for (i = 0; i < n && click_left; i++) {     /* the click */
        int32_t s;
        if (click_wait) { click_wait--; continue; }
        click_ph += click_inc;
        s = sine(click_ph) * (int32_t)click_left / 1060;   /* (fades out) */
        out[2u * i] += s;
        out[2u * i + 1u] += s;
        click_left--;
    }
}

/* ---- notes (main loop) */
static const uint32_t INC_C9[12] = {            /* MIDI 120..131 (C9..B9); lower octaves shift right */
    815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
static uint32_t last_note = 255, last_harm;
static uint8_t held[16];                        /* the notes held, in the order they came */
static uint32_t nheld, ot_mode;                 /* ot_mode: 0 DRONE, 1 OVERTONE */
static uint32_t sub_t = 0x80000000u;             /* when SUB was last turned (the voice line shows it 1.5 s) */
static uint32_t vowel_t = 0x80000000u;           /* when VOWEL was last turned (the voice line shows it 1.5 s) */
static uint32_t wlatch_on, wlatched;             /* WHISTLE LATCH (the ENV button): a released harmonic stays */
static uint32_t hold_fresh, hold_on, hold_drone = 255;      /* HOLD (the ARP button): the first note latches as the drone, every note
                                                 * after it is a harmonic at its own pitch, whatever the octave */
static uint32_t note_inc(uint32_t note) { return INC_C9[note % 12u] >> (10u - note / 12u); }

/* HOLD: the keys laid straight onto the harmonics, one key (black or white) one harmonic up: the lowest key of the
 * keyboard (F1: OCT-2, the leftmost key) is the lowest the whistle can sing, the 3rd harmonic, and each key after it
 * the next one, up to the 32nd or as high as keeps the whistle under 8 kHz over this drone. */
#define HOLD_KEY0 29                            /* F1: key 0 at OCT-2 */
static uint32_t hold_harm(uint32_t note, uint32_t inc)
{
    int32_t n = 3 + (int32_t)note - HOLD_KEY0;
    int32_t top = (int32_t)(TH_HZ(8000) / (inc ? inc : 1u));
    if (top > 32) top = 32;
    if (n > top) n = top;
    return (uint32_t)(n < 3 ? 3 : n);
}

static void voice_update(void)                  /* the held notes -> drone, harmonic, gate */
{
    uint32_t i, drone, mel = 255;
    if (hold_on && hold_drone < 128u) {         /* HOLD: the latched drone; the newest key the harmonic nearest its pitch */
        drone = hold_drone;
        for (i = nheld; i-- > 0;) if (!hold_fresh || held[i] != drone) { mel = held[i]; break; }
        if (mel < 128u) {
            th.harm = hold_harm(mel, note_inc(drone));
            wlatched = th.harm;
        } else th.harm = wlatch_on ? wlatched : 0u;
        drone_inc = note_inc(drone);
        last_harm = th.harm;
        th.gate = 20000;
        last_note = drone;
        return;
    }
    if (!nheld) { th.gate = 0; th.harm = 0; return; }
    if (!ot_mode) drone = held[nheld - 1u];     /* DRONE: the last one */
    else {                                      /* OVERTONE: the lowest is the drone, the newest above it the melody */
        drone = held[0];
        for (i = 1; i < nheld; i++) if (held[i] < drone) drone = held[i];
        for (i = nheld; i-- > 0;) if (held[i] != drone) { mel = held[i]; break; }
    }
    drone_inc = note_inc(drone);
    th.harm = mel < 128u ? th_harm_for((int32_t)mel - (int32_t)drone) : 0u;
    if (mel < 128u) wlatched = th.harm;
    else if (wlatch_on) th.harm = wlatched;     /* WHISTLE LATCH: the last harmonic stays */
    last_harm = th.harm;
    th.gate = 20000;
    last_note = drone;
}
static void play(uint32_t note, uint32_t vel)
{
    uint32_t i;
    if (note > 127u || !vel) return;
    for (i = 0; i < nheld; i++) if (held[i] == note) return;
    if (hold_on && hold_drone > 127u) { hold_drone = (uint8_t)note; hold_fresh = 1; }   /* HOLD: the first note is the drone */
    if (nheld == sizeof held) { for (i = 1; i < nheld; i++) held[i - 1u] = held[i]; nheld--; }
    held[nheld++] = (uint8_t)note;
    voice_update();
}
static void stop(uint32_t note)
{
    uint32_t i, j;
    for (i = j = 0; i < nheld; i++) if (held[i] != note) held[j++] = held[i];
    nheld = j;
    if (note == hold_drone) hold_fresh = 0;     /* (the drone's own key let go: from now on it is a harmonic key too) */
    voice_update();
}
static void all_off(void)
{
    nheld = 0;
    hold_drone = 255;
    wlatched = 0;
    voice_update();
}
static int quiet(void)                          /* nothing sounds, not even a release */
{
    return !th.gate && !th.amp && hold_drone > 127u;
}

#include "kit_link.h"                           /* the FM-1 as the VIBE FM's controller */
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() (all_off(), clock_stop())
#include "kit_backup.h"                         /* the backup page: settings, blobs, slots to a file and back */

/* ---- what survives a power-off (add yours, up to SECTOR_MAX bytes) */
#define SET_VER 6u                              /* (Khoomei's own store: STORE_MAGIC "KHOM") */
static struct {
    uint8_t oct, ch, ver, sync_int, tempo, click, link, mode;
    uint8_t style, wpos, lock, growl, vowel, breath, wobble, jitter;   /* the voice and the FX page, 0..127 */
    uint8_t gravel, vdepth, vrate, reverb;      /* GRAVEL, VIBRATO depth and rate (the LFO page), REVERB; 0 = the plain voice
                                                 * (wobble and jitter: 0.9.7 dropped them, their bytes stay unused) */
    uint8_t drift, drate, sub, pad3;            /* VOWEL DRIFT depth and rate (the LFO page), SUB (SELECT turned) */
} set, SET_DEFAULT = {0, 0, SET_VER, 0, 120, 0, 0, 1, TH_KHOOMEI, 50, 80, 0, 64, 0, 0, 0, 0, 0, 57, 0, 0, 40, 0, 0};
                                                /* (everything off: the voice as 0.1 had it; OVERTONE mode) */

static void set_check(void)
{
    if ((int8_t)set.oct < -2 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.click &= 1u; set.mode &= 1u;
    if (!set.vrate) set.vrate = 57;             /* (VIBRATO's rate, ~5 Hz) */
    set.drift &= 127u; set.drate &= 127u; set.sub &= 127u;
    if (set.link > 1u) set.link = 0;            /* (CONTROL is never where a power-on starts) */
    if (set.style >= TH_NSTYLE) set.style = TH_KHOOMEI;
    set.wpos &= 127u; set.lock &= 127u; set.growl &= 127u; set.vowel &= 127u;
    set.breath &= 127u; set.wobble &= 127u; set.jitter &= 127u; set.gravel &= 127u; set.reverb &= 127u;
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) set = SET_DEFAULT;
    set_check();
}
/* VOWEL DRIFT (the LFO page): the vowel sways by itself, slowly (one sway every 20 .. 2 s), up to +-40 steps; 0 = off */
static uint32_t vowel_now(void)
{
    static uint32_t ph, t_last;
    int32_t v = set.vowel;
    uint32_t dt = fm1_ms - t_last;
    t_last = fm1_ms;
    if (!set.drift) return set.vowel;
    if (dt > 100u) dt = 100u;
    ph += dt * (214748u + set.drate * 16910u);  /* (0.05 .. 0.5 Hz: 2^32 / 1000 per Hz per ms = 4294967) */
    v += (th_sine(ph) * (int32_t)set.drift * 40) / (32767 * 127);
    return (uint32_t)(v < 0 ? 0 : v > 127 ? 127 : v);
}

static void voice_params(void)                  /* the settings -> the ISR's voice (one 32-bit store each) */
{
    uint32_t w = cc74 < 128u ? cc74 : set.wpos;
    w += midi_mod;                              /* the mod wheel pushes the whistle up */
    if (w > 127u) w = 127u;
    th.style = set.style; th.wpos = w * 1023u / 127u; th.lock = set.lock; th.growl = set.growl; th.vowel = vowel_now();
    th.breath = set.breath; th.wobble = 0; th.jitter = 0;   /* (dropped in 0.9.7) */
    rv.amount = set.reverb; th.gravel = set.gravel;
    th.vdepth = set.vdepth; th.vrate = set.vrate; th.sub = set.sub;
    ot_mode = set.mode;
    th.wgate = (!set.mode && !hold_on) || th.harm ? 1u : 0u;   /* OVERTONE and HOLD: the whistle only with a second key
                                                 * (a harmonic, or one latched); DRONE: always, where KNOB 2 puts it */
}

/* ---- the screen: the name, the last note big, the keyboard with what sounds, the octave; or the GLOBAL page */
#define C_ACC RGB(232, 176, 48)                 /* gold */
#define C_KEY RGB(210, 210, 210)
#define C_OFF RGB(90, 90, 90)
#define C_TXT RGB(200, 200, 200)
#define KEY0 53u                                /* key 0 = F3 */
static int black(uint32_t note) { return (0x54Au >> (note % 12u)) & 1u; }

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
/* ---- the look: the steppe under a night sky, the Sayan mountains, gold, and the khee (the meander of Tuvan and
 * Mongolian ornament) as borders */
#define C_GOLD RGB(232, 176, 48)
#define C_KHEE_BG RGB(140, 24, 28)                  /* red, as on a Tuvan robe's border */
#define C_SKY_TOP RGB(10, 16, 48)
#define C_SKY_LOW RGB(34, 62, 128)
#define C_RANGE_FAR RGB(52, 66, 104)
#define C_RANGE_NEAR RGB(22, 30, 52)

static int32_t ridge(int32_t x, const int16_t *pk, uint32_t n)   /* the highest of the peaks (x, top, slope x4) at x */
{
    uint32_t i;
    int32_t y = 64;
    for (i = 0; i < n; i++) {
        int32_t d = x - pk[3u * i], t = pk[3u * i + 1u] + ((d < 0 ? -d : d) * pk[3u * i + 2u] >> 2);
        if (t < y) y = t;
    }
    return y;
}

static void draw_khee(uint32_t y)               /* a strip of meander, 8 px, gold on red */
{
    static const uint8_t TILE[8] = {0xFF, 0x80, 0xBE, 0xA2, 0xAA, 0x8A, 0xFA, 0x02};   /* one hook, 8 x 8 */
    int32_t x, r;
    cv_begin(240, 8, C_KHEE_BG);
    for (r = 0; r < 8; r++)
        for (x = 0; x < 240; x++)
            if (TILE[r] >> (7 - (x & 7)) & 1u) cv_pset(x, r, C_GOLD);
    cv_blit(0, y);
}

static void draw_head(void)
{
    static const int16_t FAR[] = {20, 30, 3, 70, 22, 2, 128, 28, 3, 176, 18, 2, 228, 26, 3};
    static const int16_t NEAR[] = {0, 44, 2, 52, 36, 3, 104, 46, 2, 150, 40, 3, 205, 34, 2};
    static const char SUB[] = "TUVAN THROAT SINGING  v" APP_VER;
    int32_t x, y, h;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    cv_begin(240, 64, C_SKY_TOP);
    for (y = 0; y < 64; y++) {                  /* the sky, darker up high */
        uint32_t a = (uint32_t)y * 31u / 63u, r = (10u * (31u - a) + 34u * a) / 31u, g = (16u * (31u - a) + 62u * a) / 31u,
                 b = (48u * (31u - a) + 128u * a) / 31u;
        cv_rect(0, y, 240, 1, RGB(r, g, b));
    }
    for (x = 0; x < 240; x++) {                 /* two ranges, the far one paler */
        h = ridge(x, FAR, 5);
        cv_rect(x, h, 1, 64 - h, C_RANGE_FAR);
        h = ridge(x, NEAR, 5);
        cv_rect(x, h, 1, 64 - h, C_RANGE_NEAR);
    }
    cv_pset(30, 8, C_WHITE); cv_pset(61, 14, C_GOLD); cv_pset(200, 6, C_WHITE); cv_pset(222, 17, C_WHITE);
    cv_pset(150, 4, C_GOLD); cv_pset(12, 22, C_WHITE);   /* a few stars */
    cv_text((240 - text_w(&FONT_L, APP_NAME)) / 2, 4, &FONT_L, APP_NAME, C_GOLD);
    cv_text((240 - text_w(&FONT_S, SUB)) / 2, 42, &FONT_S, SUB, RGB(200, 210, 235));
    cv_blit(0, 0);
    draw_khee(64);
    draw_khee(232);
}

static void draw_note(void)                     /* the style, big */
{
    draw_text_box(0, 82, 240, &FONT_L, TH_STYLE[set.style % TH_NSTYLE].name, C_WHITE, 1);
}

static void draw_voice(void)                    /* the drone and where the whistle is */
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char s[40], *p = s;
    *p = 0;
    if (last_note < 128u) {
        p = put(p, NAME[last_note % 12u]);
        if (last_note >= 12u) *p++ = (char)('0' + last_note / 12u - 1u), *p = 0;
        p = put(p, " DRONE   ");
    }
    if (fm1_ms - sub_t < 1500u) { p = put(s, "SUB "); put_u(p, set.sub); draw_text_box(0, 120, 240, &FONT_S, s, C_ACC, 1); return; }
    if (fm1_ms - vowel_t < 1500u) {
        uint32_t v = set.vowel;
        p = put(s, "VOWEL ");
        p = put(p, v == 64u ? "THROAT " : v < 16u ? "U " : v < 48u ? "O " : v < 80u ? "A " : v < 112u ? "E " : "I ");
        put_u(p, v);
        draw_text_box(0, 120, 240, &FONT_S, s, C_ACC, 1);
        return;
    }
    if (hold_on && hold_drone > 127u) { draw_text_box(0, 120, 240, &FONT_S, "HOLD: PLAY A DRONE NOTE", C_ACC, 1); return; }
    if ((nheld || hold_drone < 128u) && th.harm) { p = put(p, "HARMONIC "); put_u(p, th.harm); }
    else { p = put(p, "WHISTLE "); put_u(p, set.wpos); }
    draw_text_box(0, 120, 240, &FONT_S, s, C_TXT, 1);
}

static void draw_ladder(void)                   /* the overtone ladder: harmonics 1..16 of the drone, the whistle in gold */
{
    int32_t h, rw = th.r_ws, r1 = th.r_1, on = th.amp > 200;   /* (the ISR's values: 32-bit reads) */
    int32_t nh = hold_on ? 32 : 16, sp = 224 / nh;   /* (HOLD reaches the 32nd: thinner bars) */
    cv_begin(240, 56, C_BLACK);
    for (h = 1; h <= nh; h++) {
        int32_t x = 9 + (h - 1) * sp, d, wv, fv, bar;
        uint16_t c;
        d = h * 256 - rw; d = d < 0 ? -d : d;
        wv = d < 256 ? 256 - d : 0;             /* the whistle's share of this harmonic, /256 */
        d = h * 256 - r1; d = d < 0 ? -d : d;
        fv = d < 384 ? 384 - d : 0;             /* the vowel's, /384 */
        bar = 4 + (h <= 2 ? 14 : 0) + fv * 20 / 384 + wv * 48 / 256;
        if (bar > 54) bar = 54;
        if (!on) bar = 3;
        c = wv > 64 && on ? C_GOLD : fv > 96 && on ? RGB(110, 150, 220) : RGB(60, 70, 96);
        cv_rect(x, 56 - bar, sp - 3, bar, c);
    }
    cv_blit(0, 140);
}

static void draw_status(int32_t oct)
{
    char s[40], *p = put(s, "OCT");
    *p++ = oct < 0 ? '-' : '+';
    *p++ = (char)('0' + (oct < 0 ? -oct : oct));
    if (wlatch_on)                              /* short labels: it must fit */
        p = put(p, hold_on ? " HOLD+LAT L" : set.mode ? " OVTN+LAT L" : " DRN+LAT L");
    else
        p = put(p, hold_on ? " HOLD L" : set.mode ? " OVERTONE L" : " DRONE L");
    p = put_u(p, set.lock);
    p = put(p, " G"); p = put_u(p, set.growl);
    p = put(p, " V"); put_u(p, set.vowel);
    draw_text_box(0, 212, 240, &FONT_S, s, C_OFF, 1);
}

static void draw_fx(void)                       /* the FX page: the realism */
{
    char s[40], *p;
    lcd_fill(0, 82, 240, 130, C_BLACK);
    draw_text_box(0, 82, 240, &FONT_S, "FX", C_ACC, 1);
    p = put(s, "K1 BREATH  "); put_u(p, set.breath);
    draw_text_box(0, 112, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "K2 REVERB  "); put_u(p, set.reverb);
    draw_text_box(0, 136, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "K3 GRAVEL  "); put_u(p, set.gravel);
    draw_text_box(0, 160, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 194, 240, &FONT_S, "SELECT = OFF / ON   FX = BACK", C_OFF, 1);
}

static void draw_lfo(void)                      /* the LFO page: the drone's vibrato */
{
    char s[40], *p;
    uint32_t mhz = 1000u + set.vrate * 8000u / 127u;
    lcd_fill(0, 82, 240, 130, C_BLACK);
    draw_text_box(0, 82, 240, &FONT_S, "LFO", C_ACC, 1);
    p = put(s, "K1 VIBRATO  ");
    if (set.vdepth) put_u(p, set.vdepth); else put(p, "OFF");
    draw_text_box(0, 106, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "K2 VIB RATE  "); p = put_u(p, mhz / 1000u); *p++ = '.'; p = put_u(p, mhz / 100u % 10u); put(p, " HZ");
    draw_text_box(0, 128, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "K3 DRIFT  ");                  /* (how far the vowel sways, in ALGORITHM's steps, either way) */
    if (set.drift) {
        uint32_t t10 = (set.drift * 400u + 63u) / 127u;   /* tenths of a step */
        p = put(p, "+-"); p = put_u(p, t10 / 10u); *p++ = '.'; p = put_u(p, t10 % 10u); put(p, " STEPS");
    } else put(p, "OFF");
    draw_text_box(0, 150, 240, &FONT_S, s, C_TXT, 1);
    mhz = 50u + set.drate * 450u / 127u;        /* (as vowel_now) */
    p = put(s, "K4 SWAY  ");                   /* (seconds for one sway, there and back) */
    {
        uint32_t t10 = (10000u + mhz / 2u) / mhz;
        p = put_u(p, t10 / 10u); *p++ = '.'; p = put_u(p, t10 % 10u); put(p, " S");
    }
    draw_text_box(0, 172, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 194, 240, &FONT_S, "SELECT = OFF / ON  LFO = BACK", C_OFF, 1);
}

static void draw_global(void)                   /* the GLOBAL page, all of it */
{
    char s[40], *p;
    lcd_fill(0, 82, 240, 130, C_BLACK);
    draw_text_box(0, 82, 240, &FONT_S, "GLOBAL", C_ACC, 1);
    p = put(s, "K1 MIDI CH   ");
    if (set.ch) put_u(p, set.ch); else put(p, "OMNI");
    draw_text_box(0, 106, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 124, 240, &FONT_S, set.sync_int ? "K2 SYNC  INTERNAL" : "K2 SYNC  AUTO", C_TXT, 1);
    p = put(s, "K3 TEMPO  ");
    put_u(p, set.tempo);
    draw_text_box(0, 142, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 160, 240, &FONT_S, set.click ? "K4 CLICK  ON" : "K4 CLICK  OFF", C_TXT, 1);
#if !BOARD_SMK37
    p = put(s, "SEL VIBE LINK  ");
    put(p, LINK_NAME[link_mode % 3u]);
    draw_text_box(0, 178, 240, &FONT_S, s, C_TXT, 1);
#endif
    draw_text_box(0, 196, 240, &FONT_S, "REC = TAP   GLO = BACK", C_OFF, 1);
}

/* ---- MIDI in: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t idle_ok;
static void app_idle(void)
{
    if (idle_ok) midi_poll(1);
}

static void app_main(void)
{
    uint32_t prev = 0, k, t_change = 0, dirty = 0, lit_drawn = ~0u, note_drawn = ~0u, status_drawn = ~0u;
    uint32_t midi_drawn = ~0u, page = 0, page_drawn = ~0u;   /* page: 0 the keyboard, 1 GLOBAL, 2 FX */
    uint8_t keyheld[27] = {0};                  /* the note each key plays */
#if BOARD_SMK37
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
    uint8_t pad_note[16] = {0}, ext_note[FM1_NKEY] = {0};
    smk_pw_t wheel = {0};
    smk_pad_events = 1;                         /* the pads as events (smk_pad_take): they play here, lit while they sound */
#endif
    th_init(&th);
    set_load();
    voice_params();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    click_on = set.click;
    link_set(set.link);

    draw_head();

    for (;;) {
        uint32_t keys, down, up, rel, b, lit = 0, st;
        int32_t oct = (int8_t)set.oct, e;
        uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * oct);
        if (mirror_poll()) {                    /* FM-1 Mirror opened (or rows were lost): everything drawn again */
            draw_head();
            lit_drawn = note_drawn = status_drawn = midi_drawn = page_drawn = ~0u;
        }
        if (backup_poll()) { platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        platform_poll();
        clock_poll();

        if (link_mode == 2u) {                  /* VIBE LINK CONTROL: the panel is the VIBE's */
            int32_t o = oct;
            if (link_control(&o)) { draw_head(); lit_drawn = note_drawn = status_drawn = midi_drawn = page_drawn = ~0u; prev = fm1_in.notes; }
            if (o != oct) { set.oct = (uint8_t)o; dirty = 1; t_change = fm1_ms; }
            set.link = link_mode;
            midi_poll(0);                       /* (MIDI in still plays nothing here: the voices were stopped) */
            all_off();
            continue;
        }

        keys = fm1_in.notes;                    /* bit k: key k (0 = F3 .. 26 = G5) */
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {             /* (a key stops the note it started: the octave may change meanwhile) */
#if BOARD_SMK37
            uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];   /* the SMK's keys feel the velocity */
#else
            uint32_t vel = 100;
#endif
            if (down >> k & 1u) { keyheld[k] = (uint8_t)(base + k); key_note(1, keyheld[k], vel); }
            if (up >> k & 1u) key_note(0, keyheld[k], 0);
        }
#if BOARD_SMK37
        while ((e = smk_extkey_take()) >= 0) {  /* the keys left and right of the FM-1's 27: key << 8 | velocity */
            uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
            if (key >= FM1_NKEY) continue;
            if (vel) { ext_note[key] = (uint8_t)(base + key - SMK_KEY_F3); key_note(1, ext_note[key], vel); }
            else if (ext_note[key]) { key_note(0, ext_note[key], 0); ext_note[key] = 0; }
        }
        while ((e = smk_pad_take()) >= 0) {     /* a pad: hardware pad << 8 | velocity (0 = let go) */
            uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu;
            uint32_t w = pad < 8u ? pad + 8u : pad - 8u;   /* bottom row = white keys 1-8, top row 9-16 */
            if (vel) { pad_note[pad] = (uint8_t)(base + WHITE[w]); key_note(1, pad_note[pad], vel); }
            else if (pad_note[pad]) { key_note(0, pad_note[pad], 0); pad_note[pad] = 0; }
        }
        wheel_q12 = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms);   /* 1/4096 semitone */
#endif

        b = fm1_input_edges(&rel);              /* buttons pressed since the last call (bit = button id) */
        link_buttons(b, rel);                   /* (VIBE LINK ON: they go out as well) */
        link_master();
        if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_PLAY)) clock_toggle();
        if (b & (1u << BTN_GLO)) page = page == 1u ? 0u : 1u;
        if (b & (1u << BTN_FX)) page = page == 2u ? 0u : 2u;
        if (b & (1u << BTN_LFO)) page = page == 3u ? 0u : 3u;
        if (b & (1u << BTN_ENV)) {              /* WHISTLE LATCH on / off (off: back to the WHISTLE knob) */
            wlatch_on ^= 1u; if (!wlatch_on) wlatched = 0; voice_update(); status_drawn = midi_drawn = ~0u;
        }
        if (b & (1u << BTN_ARP)) {              /* HOLD on (waits for a drone) / off (the drone stops) */
            hold_on ^= 1u; hold_drone = 255; voice_update(); status_drawn = midi_drawn = ~0u;
        }
        if (b & (1u << BTN_HOME)) page = 0;
        if ((e = link_enc_take(ENC_PRESETS)) != 0) {   /* STYLE: each detent the next one; its own lock and growl */
            set.style = (uint8_t)(((int32_t)set.style + (e > 0 ? 1 : TH_NSTYLE - 1)) % TH_NSTYLE);
            set.lock = TH_STYLE[set.style].lock; set.growl = TH_STYLE[set.style].growl;
            dirty = 1; t_change = fm1_ms; page_drawn = note_drawn = midi_drawn = status_drawn = ~0u;
        }
        if (page == 1u) {                       /* GLOBAL */
            int32_t c;
            uint32_t chg = 0;
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.tempo + e; set.tempo = (uint8_t)(c < 40 ? 40 : c > 240 ? 240 : c); clk_tempo = set.tempo; chg = 1; }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { set.click = e > 0; click_on = set.click; chg = 1; }
            if (b & (1u << BTN_REC)) { clock_tap(); set.tempo = (uint8_t)clk_tempo; chg = 1; }
            if (b & (1u << BTN_SEL)) { link_set(link_mode + 1u); set.link = link_mode; chg = 1; }
            if (chg) { dirty = 1; t_change = fm1_ms; page_drawn = ~0u; }
            if (link_mode == 2u) { all_off(); continue; }
        } else if (page == 3u) {                /* LFO: the drone's vibrato */
            int32_t c;
            uint32_t chg = 0;
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.vdepth + e * 4; set.vdepth = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { c = (int32_t)set.vrate + e * 2; set.vrate = (uint8_t)(c < 1 ? 1 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.drift + e * 4; set.drift = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { c = (int32_t)set.drate + e * 2; set.drate = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if (b & (1u << BTN_SEL)) {          /* SELECT: all off / a gentle vibrato and drift */
                if (set.vdepth || set.drift) set.vdepth = set.drift = 0; else { set.vdepth = 40; set.drift = 60; }
                chg = 1;
            }
            if (chg) { dirty = 1; t_change = fm1_ms; page_drawn = ~0u; }
        } else if (page == 2u) {                /* FX: the realism */
            int32_t c;
            uint32_t chg = 0;
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.breath + e * 4; set.breath = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { c = (int32_t)set.reverb + e * 4; set.reverb = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.gravel + e * 4; set.gravel = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if (b & (1u << BTN_SEL)) {          /* SELECT pressed: all off, or a little breath and reverb (no gravel) */
                if (set.breath || set.reverb || set.gravel) set.breath = set.reverb = set.gravel = 0;
                else { set.breath = 45; set.reverb = 40; }   /* (off is the default: 0.1's voice) */
                chg = 1;
            }
            if (chg) { dirty = 1; t_change = fm1_ms; page_drawn = ~0u; }
        } else {                                /* the voice */
            int32_t c;
            uint32_t chg = 0;
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { c = (int32_t)set.wpos + e; set.wpos = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); cc74 = 255; chg = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.lock + e * 4; set.lock = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { c = (int32_t)set.growl + e * 4; set.growl = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); chg = 1; }
            if ((e = link_enc_take(ENC_SELECT)) != 0) {   /* SUB: the true sub-octave (kargyraa's), on the voice line a moment */
                c = (int32_t)set.sub + e * 4; set.sub = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); sub_t = fm1_ms; chg = 1;
            }
            if ((e = link_enc_take(ENC_KNOB1)) != 0) {    /* STYLE (as PRESETS): the next one; its own lock and growl */
                set.style = (uint8_t)(((int32_t)set.style + (e > 0 ? 1 : TH_NSTYLE - 1)) % TH_NSTYLE);
                set.lock = TH_STYLE[set.style].lock; set.growl = TH_STYLE[set.style].growl;
                chg = 1; note_drawn = ~0u;
            }
            if ((e = link_enc_take(ENC_ALGORITHM)) != 0) { c = (int32_t)set.vowel + e * 2; set.vowel = (uint8_t)(c < 0 ? 0 : c > 127 ? 127 : c); vowel_t = fm1_ms; chg = 1; }
            if (b & (1u << BTN_SEL)) { set.mode ^= 1u; all_off(); chg = 1; }
            if (chg) { dirty = 1; t_change = fm1_ms; midi_drawn = ~0u; status_drawn = ~0u; }
        }
        voice_params();
        midi_ch = set.ch;

        midi_poll(0);

        oct = (int8_t)set.oct;
        base = (uint32_t)((int32_t)KEY0 + 12 * oct);
        for (k = 0; k < nheld; k++)             /* what is held, on the keys of this octave */
            if (held[k] >= base && held[k] < base + 27u)
                lit |= 1u << (held[k] - base);
        for (k = 0; k < 27u; k++)
            fm1_led_key(KEY_LED(k), lit >> k & 1u);
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        fm1_led_key(BTN_GLO, page == 1u);
        fm1_led_key(BTN_FX, page == 2u);
        fm1_led_key(BTN_LFO, page == 3u || set.vdepth || set.drift);
        fm1_led_key(BTN_ARP, hold_on);
        fm1_led_key(BTN_ENV, wlatch_on);
        {
            static uint32_t beat_seen, beat_t;   /* PLAY: lit while it runs, out for a moment on each beat */
            if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
            fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
        }
#if BOARD_SMK37
        for (k = 0; k < 16u; k++) {             /* a pad glows lilac while its key sounds */
            uint32_t w = k < 8u ? k + 8u : k - 8u, on = lit >> WHITE[w] & 1u;
            padled_set(k, on ? 90 : 4, on ? 60 : 2, on ? 128 : 8);
        }
        padled_flush();                         /* (sends only what changed) */
#endif

        idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
        if (page != (page_drawn & 0xFFu) || page_drawn == ~0u) {
            page_drawn = page;
            if (page == 1u) draw_global();
            else if (page == 2u) draw_fx();
            else if (page == 3u) draw_lfo();
            else { lcd_fill(0, 82, 240, 130, C_BLACK); lit_drawn = note_drawn = midi_drawn = ~0u; }
        }
        if (page == 0u) {                       /* redraw only what changed */
            {                                   /* the ladder, when the whistle or the vowel moved (25 a second at most) */
                static uint32_t lad_t;
                uint32_t k2 = ((uint32_t)th.r_ws >> 4) | ((uint32_t)th.r_1 >> 5) << 12 | (uint32_t)(th.amp > 200) << 24;
                if ((k2 != lit_drawn && fm1_ms - lad_t >= 40u) || lit_drawn == ~0u) { lit_drawn = k2; lad_t = fm1_ms; draw_ladder(); }
            }
            if (last_note != note_drawn) { note_drawn = last_note; draw_note(); }
            if ((st = (last_note | (nheld || hold_drone < 128u ? th.harm : 0u) << 8 | (uint32_t)set.wpos << 16 | (nheld != 0u) << 24 | hold_on << 25 |
                      (hold_drone < 128u) << 26 | (uint32_t)(fm1_ms - vowel_t < 1500u || fm1_ms - sub_t < 1500u) << 27 | (uint32_t)set.vowel << 28)
                      ^ (uint32_t)set.sub * 2654435761u) != midi_drawn) {
                midi_drawn = st; draw_voice();
            }
        }
        if ((st = (uint32_t)(oct + 2) | set.mode << 3 | (uint32_t)set.lock << 4 | (uint32_t)set.growl << 11 | (uint32_t)set.vowel << 18) != status_drawn) { status_drawn = st; draw_status(oct); }
        idle_ok = 0;

        if (dirty && quiet() && !clk_run && fm1_ms - t_change > 2000u) {   /* 2 s after the change, silent and stopped (an
                                                 * erase stalls the sound and the clock) */
            set_check();
            settings_save(&set, sizeof set);
            dirty = 0;
        }
    }
}
