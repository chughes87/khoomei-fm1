# Khoomei

**Tuvan throat singing for the M-VAVE FM-1.** One voice, the way a throat singer has one: a buzzing drone, a vowel,
and a narrow, loud "whistle" formant that singles out one harmonic of the drone and lets you play melodies on the
overtone series.

<p align="center"><img src="docs/screen.png" width="240" alt="Khoomei's screen in overtone mode: KHOOMEI, F2 DRONE, HARMONIC 8"></p>

> **Status: 1.2.** Played on a real FM-1 throughout its development. Installing firmware is at your own risk; hold
> **OCT-** while switching on for the USB rescue. Package identity `FM-1_946640` (every release from 1.2).

**Try it in your browser**, no FM-1 needed, in Joakim Eriksson's [FM-1 emulator](https://joakimeriksson.github.io/fm1-emu/?package=https://chughes87.github.io/khoomei-fm1/install/khoomei.fwsc&name=Khoomei).

**Install it** from Chrome or Edge, phone or computer, with the FM-1 plugged in by USB:
<https://chughes87.github.io/khoomei-fm1/install/>, or from the releases page with any FM-1 installer.

## Playing it

| | |
| --- | --- |
| **Keys** | OVERTONE mode (the default): the lowest key held is the drone and any key above it plays one of its harmonics: +7 = 6th, +12 = 8th, +14 = 9th, +16 = 10th, +19 = 12th, up to the 16th. DRONE mode: the last key held is the drone (mono, it glides) and KNOB 2 moves the whistle |
| **SELECT** (press) | OVERTONE / DRONE mode. In OVERTONE (the default) and in HOLD the whistle is silent until a second key plays a harmonic (or the latch keeps one); one key alone is the bare drone. In DRONE the whistle always sounds, where KNOB 2 puts it |
| **SELECT** (turn) | SUB: a true sub-octave under the drone, as in kargyraa (a reedy voice an octave down, and every other pulse of the drone weaker); 0 = off |
| **ENV** | WHISTLE LATCH: when you let go of a harmonic key the whistle stays on that harmonic (instead of returning to the KNOB 2 position) until the next key. ENV again turns it off |
| **ARP** | HOLD: the next note latches as the drone and keeps sounding. After it the keys are the harmonics in a row, one key (black or white) one harmonic: at OCT-2 the leftmost key is the 3rd harmonic (the lowest the whistle can sing), the next key the 4th, and so on up, to the 32nd (or as high as keeps the whistle under 8 kHz). OCT+ moves 12 harmonics up. ARP again turns it off |
| **PRESETS** | STYLE: KHOOMEI, SYGYT, KARGYRAA |
| **KNOB 1** | STYLE too |
| **KNOB 2** | WHISTLE: where the whistle sits; turn it to play melodies by hand. The mod wheel and CC 74 move it too |
| **KNOB 3** | LOCK: 0 = the whistle glides freely between harmonics, 127 = it snaps onto the nearest one (as singers do) |
| **KNOB 4** | GROWL: kargyraa's sub-octave |
| **ALGORITHM** | VOWEL. The middle (64) is THROAT, the style's own sound. Turn either way and the drone becomes MonkSynth's FOF voice (the one MONK-1 sings with: three formants and breath in a grain at every pitch period): down through O to U, up through A and E to I. The whistle, growl and gravel stay on top. The screen names the vowel as you turn |
| **LFO** | The LFO page: KNOB 1 VIBRATO depth (0 = off; up to +-60 cents), KNOB 2 its rate (1 to 9 Hz), KNOB 3 DRIFT (the vowel sways by itself; the screen shows how far, in ALGORITHM's steps either way, up to +-40.0; 0 = off), KNOB 4 SWAY (the seconds one sway takes, 20.0 to 2.0). SELECT there: all off / a gentle vibrato and drift. The LFO light stays on while either is on. LFO again returns |
| **FX** | The FX page: KNOB 1 BREATH (breath noise pulsing with the voice), KNOB 2 REVERB (a wide, open hall, about 2.5 s), KNOB 3 GRAVEL (a rough, rasping drone; the whistle stays clear). All off by default (the pure voice); press SELECT there for a little breath and reverb / all off again. FX again returns |
| **OCT- OCT+**, **GLO**, **PLAY** | octave, the GLOBAL page (MIDI channel, tempo, sync, VIBE LINK), transport, as in Dinghy |

MIDI in over USB and the TRS jack: notes, pitch bend, mod wheel (whistle), CC 74 (whistle), sustain, CC 7.

## The sound

Chowning's FM voice, in integers (the chip has no FPU): one modulator at the fundamental drives carriers placed on
the harmonics nearest each formant; a small index gives a narrow formant. The whistle crossfades between two
neighbouring harmonics, so it glides; LOCK shapes that crossfade toward one harmonic, slew-limited so a snap is a
quick glide rather than a click. Kargyraa's growl is amplitude modulation at f0/2, which puts the sub-octave's odd
partials under every formant. All in [firmware/src/throat.h](firmware/src/throat.h).

| Style | Drone | Whistle range |
| --- | --- | --- |
| KHOOMEI | full | 700–2000 Hz, soft |
| SYGYT | thin, pressed | 1400–3200 Hz, sharp and loud |
| KARGYRAA | f0/2 growl, open low vowel | 450–1100 Hz, a vowel sweep |

## Build

Exactly as Dinghy: Linux x86-64 (or Docker / WSL), Python 3 with Pillow, the JieLi toolchain
(`tools/get_toolchain.sh`) and three files of the JieLi AC79 SDK (see [LICENSING.md](LICENSING.md)).

```sh
tests/run_host.sh                       # the sound as build/host/dinghy.wav, the screen as PNGs, no FM-1 needed
./build.sh                              # -> build/khoomei.fwsc, identity FM-1_946640
sh tests/run_tests.sh                   # the template's tests
python3 tools/fm1_install.py build/khoomei.fwsc    # over USB; asks before it writes
```

A tag `vX.Y` builds and releases the packages on GitHub with a build attestation (`.github/workflows/release.yml`).

## Saved data

Khoomei keeps its settings under its own store tag ("KHOM"); it neither reads nor overwrites other firmwares'
projects or settings.

## Credits and licence

GPL-3.0-only. Built on [Dinghy](https://github.com/zvenson/dinghy) by zvenson, itself on the platform of
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) and
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89), with genkigenki's SMK-37 layer. Details in
[LICENSING.md](LICENSING.md).
