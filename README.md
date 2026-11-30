# TIMEZONE

A stereo reverb pedal by **swtdr34mz** in five eras – each one its own sound **and** its own pedal:
**KLAR** (modern), **NEON** (80s), **KONFETTI** (90s), **CHROM** (2000s) and **STERNSTAUB** (ambient). Turn the ERA
switch and the pedal fades into the next one in half a second; the tail rings on through it.
Inside, everything runs in 64-bit at twice the sample rate (the same sound at 44.1, 48, 96 or 192 kHz): three reverbs
at once – a **plate**, a **hall** of 16 lines with early reflections from a computed room, and a **cosmos** of 16
longer lines that blooms – and **MORPH** crossfades them. Inspired by the Meris Mercury7, Native Instruments RAUM and
the Walrus Slöer. VST3 for Windows, VST3 / AU / Standalone for the Mac (with an installer), VST3 / LV2 / Standalone for
Linux.

![TIMEZONE](docs/panel.png)

![the five eras and the studio view](docs/eras.jpg)

## Download

[Releases](https://github.com/swtdr34mz-afk/TIMEZONE/releases) → the newest → **TIMEZONE-…-Windows.zip**,
**TIMEZONE-…-macOS.pkg** (or .zip) or **TIMEZONE-…-Linux.tar.gz** – or with one click in
[P0RT4L](https://swtdr34mz-afk.github.io/#p0rt4l).

## Installieren

- **Windows:** Zip entpacken, den Ordner `TIMEZONE.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in der
  DAW die Plugins neu einlesen. Hersteller: swtdr34mz.
- **Mac:** die `.pkg` doppelklicken – VST3, AU und die App landen in den richtigen Ordnern, kein Terminal-Schritt.
  Beim ersten Mal fragt macOS einmal nach: Systemeinstellungen → Datenschutz & Sicherheit → *Trotzdem öffnen*.
- **Linux:** `tar xzf TIMEZONE-…-Linux.tar.gz`; `TIMEZONE.vst3` nach `~/.vst3/`, `TIMEZONE.lv2` nach `~/.lv2/`.
  `TIMEZONE` ist die Standalone-App.

## Die Regler

- **MORPH** (der große): stufenlos PLATE → HALL → COSMIC. Alle drei Hallräume laufen gleichzeitig, MORPH blendet.
- **SPACE:** **DECAY** (0,2–60 s), **PRE-DELAY** (0–1 s), **TRAVEL** (Zeitreise: beim Ausklingen wandert der Raum auf
  der MORPH-Achse weiter – aus einer Platte wird eine Kathedrale), **BREATHE** (Atem: der Hall duckt sich, während du
  spielst, und blüht in den Pausen auf).
- **TONE:** **LOW** und **HIGH** (links von der Mitte schneiden sie, rechts heben sie an – und sie ändern auch, wie
  lange Bass und Höhen nachklingen), **MOD** (Bewegung im Hall; ab 60 % kommt ein Vibrato vor dem Hall dazu), **MIX**
  (wie bei einem Pedal: bis zur Mitte bleibt das trockene Signal voll).
- **X:** wechselt mit der Epoche – KLAR **DENSITY**, NEON **GATE** (der Gated Reverb der 80er), KONFETTI **REVERSE**
  (die Fahne rückwärts), CHROM **GLITCH** (die Fahne stottert; eingefroren zerfällt sie), STERNSTAUB **GLITTER**
  (Shimmer eine Oktave höher, über 60 % auch zwei).
- MIDI CC 74 verschiebt HIGH um die Knopfstellung herum (64 = so wie der Knopf steht).

## Die Epochen

- **KLAR:** sauberer Studiohall, in den swtdr34mz-Farben.
- **NEON:** 12-Bit-Wandler mit Gain-Ranging bei 34 kHz wie die Digitalhalls der 80er, mehr Chorus, helle Plates.
- **KONFETTI:** 16 Bit bei 32 kHz wie ein Rack der 90er, etwas Körnung, weniger Diffusion.
- **CHROM:** glasklar, breit, wenig Bewegung.
- **STERNSTAUB:** riesig – die Fahne gut zweieinhalbmal so lang, der Raum größer, mehr Bewegung.

## Die Fußschalter

- **BYPASS:** ein Klick schaltet aus und an (auch der Bypass der DAW). Aus: das trockene Signal geht unverändert
  durch, der Hall klingt natürlich aus (Trails).
- **SWELL / FREEZE:** antippen schaltet **SWELL** an oder aus (jeder neue Ton blendet den Hall langsam ein, SWELL TIME
  in der Studio-Ansicht). Gedrückt halten: **FREEZE**, solange du hältst – der Raum steht für immer, bewegt sich aber.
- **DIVE:** gedrückt halten – die ganze Hallfahne bremst ab wie ein Tonband und steht; loslassen: sie läuft wieder an.

## Allgemein

- **Regler:** ziehen (Shift: fein), Doppelklick: Grundwert, Mausrad. **Rechtsklick:** das Menü der DAW (MIDI Learn,
  Automation …), auch auf den Fußschaltern und dem ERA-Schalter.
- **ERA:** ein Klick auf den Namen einer Epoche (oder auf den Schalter: eine weiter).
- **Presets:** PREV / NEXT, ein Klick aufs Display öffnet die Liste (nach Epochen, und deine eigenen); SAVE speichert
  (`Dokumente/TIMEZONE/Presets`); im Menü auch **Import** und **den Ordner öffnen**. Ein Preset lässt die Fußschalter,
  wie sie sind.
- **STUDIO** (der kleine Knopf unten rechts): jeder Parameter als Fader, auch die ohne eigenen Knopf (ECHO – das
  Feedback des PRE-DELAY, kurze Zeiten: ein Kammfilter, lange: Echos –, WIDTH, MOD WAVE, SWELL TIME).
- **Fenster:** an der Ecke ziehen (bleibt gespeichert); ein Klick auf SPACE, MORPH oder TONE zoomt die Sektion heran.

## The engine

- `dsp/timezone.h` — the interface and the chain: one `tz_t` per instance (no globals, no allocation while it plays).
- `dsp/timezone.c` — double precision, 2x oversampled below 64 kHz: the plate (a figure-eight tank of allpasses and
  delays), the hall and the cosmos (16-line feedback networks, each line decaying in three bands, mixed by a slowly
  turning orthogonal matrix, every line modulated its own way, a diffuser in each loop for the cosmos), the hall's early
  reflections (a 26 x 17 x 10 m room's image sources), the eras' converters, the gate, the reverse, the glitches, the
  granular shimmer, the tape stop.
- `dsp/params.c` — the parameters; `dsp/presets.c` — the presets.
- `tools/art/tz_art.py` — the five panel pictures (traced offline); `tools/art/make_layout.py` — `src/Layout.h`.

Test it: `cd tests && mkdir -p out && cc -O2 -o demo demo.c ../dsp/timezone.c ../dsp/params.c ../dsp/presets.c -lm && ./demo`

Unofficial and independent – not affiliated with Meris, Native Instruments or Walrus Audio.

Questions, bugs or ideas: the Discord – the link is on [swtdr34mz-afk.github.io](https://swtdr34mz-afk.github.io).
