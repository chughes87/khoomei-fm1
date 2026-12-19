# Changelog

Khoomei releases. Identity: FM-1_946640 (SMK-37 Pro_946640) from 1.2 on, in every release; 1.0 and 1.1 were FM-1_959, before them FM-1_95Y for 0.Y.

## 1.2 – 2026-12-19 (FM-1_946640)

**Its own package identity: FM-1_946640**, in every release from now on. FM-1_959 turned out to be another firmware's
(textura) on the Firmware Hub. The sound and the controls are 1.1's.

## 1.1 – 2026-12-19 (FM-1_959)

**The whistle waits for a second key.** In OVERTONE (the default) and HOLD, one key alone is the bare drone: the
whistle fades in (~12 ms) when a second key plays a harmonic, and out when it is let go (unless the latch on ENV
holds it). In DRONE mode the whistle always sounds, where KNOB 2 puts it, as before.

## 1.0 – 2026-12-19 (FM-1_959)

**The first public release**: 0.9.9's sound and controls. The package identity is FM-1_959 for good (the hub's
catalogue has it free; 950, which dev builds used, is CS-1's). The Firmware Hub's metadata (`fmhub.json`) and a
screenshot (`docs/screen.png`).

## 0.9.9 – 2026-12-19 (FM-1_959)

**Clearer drift on the LFO page.** K3 DRIFT shows how far the vowel sways, in ALGORITHM's steps either way, to a
tenth ("+-18.9 STEPS"); K4 SWAY shows the seconds for one sway, to a tenth ("4.1 S"). The sound is unchanged.

## 0.9.8 – 2026-12-19 (FM-1_959)

**VOWEL DRIFT on the LFO page** (KNOB 3, KNOB 4 its speed): the vowel sways by itself, slowly, up to 40 steps either
way, through the FOF vowels and back. **SUB on the SELECT knob** (turned): a true sub-octave under the drone, as
kargyraa's ventricular folds make it: a reedy voice at f0/2 and every other glottal pulse weaker. Both 0 by default:
the voice is exactly as before. Saved settings start fresh once (SET_VER 6).

## 0.9.7 – 2026-12-19 (FM-1_959)

**REVERB on the FX page, and a shorter FX page.** FX is now KNOB 1 BREATH, KNOB 2 REVERB (a wide, open hall of about
2.5 s, stereo: Freeverb's eight combs and four allpasses a side, in integers), KNOB 3 GRAVEL. WOBBLE and JITTER are
gone. All off by default; SELECT there: all off / a little breath and reverb. With the reverb at 0 the sound is the
dry voice exactly as before.

## 0.9.6 – 2026-12-19 (FM-1_959)

**A new VOWEL voice (ALGORITHM), after MONK-1.** Away from the middle the drone crossfades into MonkSynth's FOF voice,
built as MONK-1 builds it: at every pitch period a 20 ms grain of three decaying formant sines (F1, F2 and F3, with
MonkSynth's bandwidths and window) and its breath, the grains overlapping, the five vowels on Catmull-Rom splines.
Below the middle U .. O .. A, above A .. E .. I; fully over 16 steps out. The whistle, growl and gravel stay on top.
At 64 (THROAT) the voice is exactly as before. 0.9.3's second FM formant is gone.

## 0.9.5 – 2026-12-19 (FM-1_959)

**VIBRATO on the LFO page.** LFO opens it: KNOB 1 DEPTH (0 = off, the default, up to +-60 cents), KNOB 2 RATE (1 to 9
Hz, ~4.5 by default). The drone sways, and the whistle with it. Depth eases in and out over about a second. SELECT:
off / a gentle one. The LFO light stays lit while it is on. Off, the voice is exactly as before (checked by rendering).

## 0.9.4 – 2026-12-19 (FM-1_959)

**HOLD lays the harmonics on the keys in a row.** After the drone, each key (black or white) is one harmonic: the
leftmost key at OCT-2 is the 3rd, the lowest the whistle can sing, the next key the 4th, and so on up to the 32nd (or
as high as keeps the whistle under 8 kHz over the drone). OCT+ is 12 harmonics up. The drone's own key is a harmonic
key too once you let go of it. The overtone ladder shows 32 harmonics in HOLD. The voice is unchanged.

## 0.9.3 – 2026-12-19 (FM-1_959)

**A wider VOWEL (ALGORITHM).** It now walks the mouth from U through O to THROAT (the middle, 64: the style's own
sound, exactly as before) and on through A, E and I, with the five vowels' formants from MonkSynth (JonET, MIT; as in
MONK-1). Away from the middle a second vowel formant joins the first. The screen names the vowel as you turn.

## 0.9.2 – 2026-12-19 (FM-1_959)

**GRAVEL on the FX page, KNOB 4**, beside BREATH, WOBBLE and JITTER. SELECT there turns all four off (and back on
turns on the gentle realism, without gravel). KNOB 1 on the main page is STYLE again, as well as PRESETS. The voice is
unchanged.

## 0.9.1 – 2026-12-19 (FM-1_959)

**STYLE on the PRESETS knob, GRAVEL on KNOB 1.** Turn PRESETS for KHOOMEI / SYGYT / KARGYRAA (it works on every
page); KNOB 1 is now GRAVEL; turning SELECT does nothing. The MIDI channel is on the GLOBAL page (KNOB 1) only.
The voice is unchanged.

## 0.9 – 2026-12-19 (FM-1_959)

**HOLD follows the octave.** In HOLD each key now plays the harmonic nearest its own pitch over the drone, from the
3rd to the 24th, so OCT+ doubles the harmonic and OCT- halves it (the same key: 3rd, 6th, 12th, 24th). Before, three
octaves of keys gave the same harmonics. Keys too close to the drone for the whistle (under the 3rd harmonic) go up
an octave; keys over the 24th come down one. The voice is unchanged.

## 0.8 – 2026-12-19 (FM-1_958)

**WHISTLE LATCH on ENV.** Press ENV (it lights, the status line shows +LAT): when you let go of a harmonic key the
whistle stays on that harmonic instead of sliding back to the KNOB 2 position. The next key moves it. Works in
OVERTONE, DRONE and HOLD. ENV again: off, and the whistle returns to KNOB 2. The voice is unchanged.

## 0.7 – 2026-12-19 (FM-1_957)

**GRAVEL on the SELECT knob.** Turn SELECT for a rough, rasping drone: each glottal cycle at its own random level,
every other one weaker (period doubling, the rough sub-octave of a rasping voice), and a small crackle at each closure.
Only the drone gets it: the whistle stays clear. 0 (the default) is the voice exactly as before, checked by rendering.
Saved settings start fresh once.

## 0.6 – 2026-12-19 (FM-1_956)

**HOLD on ARP.** Press ARP (it lights): the next note latches as the drone and keeps sounding after you let go. Every
key after it plays the harmonic nearest its own pitch (two octaves over the drone = the 4th, three = the 8th, up to
the 16th), so you can move OCT+ / OCT- between the drone and the melody. ARP again: off, the drone stops. The voice is
unchanged.

## 0.5 – 2026-12-19 (FM-1_955)

**OVERTONE mode by default.** Hold a low key for the drone and play keys above it for the whistle, from power-on.
0.4's settings reset had put it back in DRONE mode, where the newest key moves the drone. SELECT still switches.
The voice is unchanged.

## 0.4 – 2026-12-19 (FM-1_954)

**The voice is 0.1's again.** 0.2's realism, on by default, took the throat singing out of it. The engine is back to
the first build's, bit for bit (checked by rendering both). The FX page stays, off by default: with BREATH, WOBBLE
and JITTER at 0 the sound is exactly 0.1's. Saved settings start fresh once, with FX off.

## 0.3 – 2026-12-19 (FM-1_953)

**A Tuvan look.** A night sky over the Sayan mountains behind the name, gold, and the khee meander (the border
ornament of Tuvan and Mongolian dress) above and below. The keyboard picture gives way to an overtone ladder:
harmonics 1 to 16 of the drone, the vowel in blue, the whistle in gold, moving as you play.

## 0.2 – 2026-12-19 (FM-1_952)

**Realism on FX.** Breath noise (band-passed, pulsing with the glottis), a slow wobble of the drone's pitch and level,
and a smoothed pitch jitter, each on a knob of the new FX page and saved. On by default at gentle settings; SELECT on the
FX page switches them off and on. Settings from 0.1 start fresh once.

## 0.1 – 2026-12-17

The first Khoomei: Tuvan throat singing on Dinghy 0.6.1. Three styles (khoomei, sygyt, kargyraa), DRONE and OVERTONE
modes, whistle, lock, growl and vowel on the knobs, mod wheel and CC 74 on the whistle. Untested on hardware.

# Dinghy's changelog (the template Khoomei started from)

## 0.6.1 – 2026-11-26

**The newer FM-1s' screen.** The units with the FM-1 / M-VAVE logo under the screen (most with the UC25HQ80 flash,
0xB36014) showed washed-out colours, no reds, or a blank screen. Until now Dinghy sent the ST7789V only a reset, the
colour format, the scan direction and inversion; everything else stayed at the panel's own defaults, which the first
FM-1s happen to get right and the newer panels do not.

- **M-VAVE's own register values, in M-VAVE's order** (`firmware/src/lcd.c`): display off, sleep out, porch, gate,
  VCOM, the supplies (LCM, VDV/VRH), 60 Hz, both gamma curves, then pixel format, scan, one data line (E7) and full
  brightness (51), inversion, normal mode. The display clock stays at 12 MHz, M-VAVE's own.
- Found and measured by **Jake Handy** for h1 ([jakehandy/h1](https://github.com/jakehandy/h1), 0.3.1) – thank you.
- **Your fork:** take `lcd.c`'s new `LCD_SEQ` (the FM-1 branch). Nothing else changes; the first FM-1s look as before.
- **Any other FM-1 firmware** (fm1-base, Felucca forks): [docs/NEWER-FM1-SCREEN.md](docs/NEWER-FM1-SCREEN.md).

## 0.6 – 2026-11-24

The basics OberVave has grown, brought over as the kit: headers you include after `platform.c` when you want them.
`dinghy.c` uses all of them, so a fork starts with an instrument that behaves like one.

- **MIDI clock sync** (`kit_clock.h`): the clock and transport are taken where they arrive (`MIDI_RT_HOOK` in
  `usb.c` and `midi_uart.c`), never when the main loop gets round to them, so a redraw cannot move a beat. The master's
  tempo is measured in rendered frames and our beat held on its quarters by OberVave 3.5.4's PI loop: 5 minutes at odd
  tempos with jitter, no drift (`tests/clock_sync_test.py`). A tick 24 times a quarter in the audio ISR, to the
  frame (`CLOCK_TICK`). SYNC AUTO (a clock that comes in leads) or INTERNAL. START / CONTINUE from the top, STOP.
- **Our own tempo and transport**: PLAY starts and stops it, tap tempo, 40..240 BPM, kept in flash.
- **MIDI basics** (`kit_midi.h`): the channel (OMNI or 1..16, in and out), pitch bend (slewed, +-2 semitones),
  the mod wheel (a vibrato in Dinghy), the sustain pedal (CC 64), volume (CC 7), all notes off (CC 120 / 123),
  program change and every other CC handed to the app.
- **FM-1 Mirror** (`kit_mirror.h`, Patrick F. Kellogg's `screen_mirror`, MIT): the screen live and big on a computer.
- **Backup** (`kit_backup.h`): settings, blobs and slots to a file and back over SysEx, OberVave's protocol with a tag
  of the firmware's own (Dinghy: `DY`).
- **VIBE LINK** (`kit_link.h`, FM-1): the FM-1 as the VIBE FM's controller, beside the sound (ON) or instead of it
  (CONTROL).
- **The GLOBAL page** in `dinghy.c` (GLO): MIDI channel, SYNC, tempo, a click on the beat, REC = tap tempo, SELECT =
  VIBE LINK. 0.5's settings (octave, channel) come over.
- Tests: `tests/scripts/basics.txt`, `tests/clock_sync_test.py`, `tests/backup_test.c` in `tests/run_tests.sh`.
- USB audio is unchanged: the FM-1 is a 16-bit stereo audio input at 44.1 or 48 kHz for any DAW or phone.

## 0.5 – 2026-11-07

- Newer FM-1s' flash chip, the UC25HQ80 (JEDEC 0xB36014), beside the Puya (0x856014): before, a firmware built on
  Dinghy saved to RAM only on them.
- CI: only the release builds are attached and attested; the `.fwsc` files reach the release again.

## 0.4 – 2026-10-23

OberVave's platform: the TRS MIDI IN, clock and transport to the app, the MIDI channel, blobs and slots, `LCD_IDLE`,
the update loader's screen, the SMK-37 (Pro, Elite, MKE-P37), the test suite, and a CI release with attestation.
The README's "Build your own", step by step.

## 0.3 – 2026-10-09

A key stops the note it started (an octave change while it was held left it hanging); host mode runs a script file
and films at a frame rate. Tested on the FM-1: install, MIDI in, USB audio at 44.1 / 48 kHz, keys, screen, the octave
in flash, and back to another firmware through the hub.

## 0.2 – 2026-10-09

The logo (the designburg signet in dark purple) and lilac as the screen's accent; the credits (based on Felucca, its
platform as SLOOP carries it).

## 0.1 – 2026-10-09

The first: a 4-voice sine on Felucca's platform, as SLOOP carries it.
