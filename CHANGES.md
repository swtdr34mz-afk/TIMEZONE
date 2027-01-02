# TIMEZONE – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased
- Much less memory: the big pictures of the eras are only unpacked when they are shown (about 180 MB less) <!-- no-announce -->

## 2.0
- Fix: closing the window while the save dialog is open no longer crashes the DAW <!-- no-announce -->

## 1.9
- Switching the ERA no longer makes the window stutter: everything that takes long is made in the background, the window only draws.
- The first switch after opening the window is much quicker, and TIMEZONE needs about half the memory.

## 1.8
- STERNSTAUB: the pearl knobs have black pointers now, easy to read.
- Switching the ERA no longer hangs for seconds now and then (going back to an era traced its knobs again).

## 1.7
- The window opens a little smaller the first time, so it leaves room for the DAW. The size you set yourself stays. <!-- no-announce -->

## 1.6
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->
- A knob that turns is drawn the quick way and in full the moment it rests; the pictures of the eras you are not looking at are made on one core instead of all. <!-- no-announce -->

## 1.5
- STUDIO view: the lettering inside the buttons (ERA, MOD WAVE, ON / OFF) is about a third larger, the values too. The buttons stay as big as they were.

## 1.4
- Easier to read and to hit: the lettering on the pedal is about a third larger, all small controls (PREV, NEXT, SAVE, STUDIO, ERA, X) are bigger, the MORPH knob a little smaller.
- The preset menu keeps its normal size, however small you make the window.
- STUDIO view: larger names, values and buttons.
- The first window opens smaller (at most 70 % of the screen width), so there is room for the DAW.

## 1.3
- Fix: with a long PRE-DELAY (above about half a second) a short note got no reverb at all - the tail showed up under the next note instead. Now it always comes.
- Fix: after holding DIVE for two seconds or more the tail stayed gone. It spins up again now.
- Fix: TRAVEL and MORPH no longer pull the tail out of tune (it sank by more than a semitone).
- MORPH keeps its loudness: COSMIC was about 10 dB quieter than PLATE. Presets far up on MORPH sound fuller now.
- MOD: the vibrato at the top is musical now instead of seasick, and comes in without a click.
- Every era remembers its own X: turn the era and X stands where you left it there. NEON, KONFETTI and CHROM start as a clean reverb (X at 0) - no sudden gate, reverse or glitches just from switching.
- FREEZE really holds: the frozen tail no longer sinks away.
- NEON: GATE opens for quiet playing too, and never lets an old tail out with the next note.
- Turning MORPH while you play is smoother, without small clicks.

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.2
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.1.14
- New: a small Ko-fi button in front of STUDIO. <!-- no-announce -->

## 0.1.13
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.1.12
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.1.11
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.1.10
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.1.9
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.1.8
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.1.7
- Lighter on the CPU: when nothing comes in and the tail has died away, the pedal rests instead of computing silence <!-- no-announce -->

## 0.1.6
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.1.5
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.1.4
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 0.1.3
- The Mac download is back (0.1.2 came out for Windows and Linux only)

## 0.1.2
- Larger small print on the panel in all five eras (knob scales, footswitch notes, era names, preset buttons), easier to read on 1080p screens
- KONFETTI: the confetti keeps clear of the labels

## 0.1.1
- New footswitches: real nickel 3PDT switches, traced in 3D - washer, hex nut, threaded bushing, a cap scratched by shoes.
- The knobs turn for real: knurl, scratches and the pattern on the caps turn with them, the light stays where it is.
- The window fits the screen when it first opens, also in FL Studio on a scaled Windows display (it opened far too big).
- New knobs, traced in 3D in every era: black anodized with a diamond-cut edge (KLAR), polished spun aluminium (NEON), coloured plastic (KONFETTI), frosted ice (CHROM), chrome with a mother-of-pearl top (STERNSTAUB).
- The Mac download is here: built on Apple Silicon, still one universal installer for Apple Silicon and Intel Macs.

## 0.1.0
- First version: a stereo reverb pedal in five eras - KLAR (modern), NEON (80s), KONFETTI (90s), CHROM (2000s), STERNSTAUB (ambient) - each its own sound and its own pedal, crossfading in half a second while the tail rings on.
- Three reverbs at once, MORPH crossfading them: a plate, a hall of 16 lines with early reflections from a computed room, and a blooming cosmos of 16 longer lines.
- 64-bit inside, twice the sample rate below 64 kHz: the same sound at 44.1, 48, 96 or 192 kHz; each line decays in three bands, mixed by a slowly turning matrix, every line moving its own way.
- TRAVEL: as the tail dies away the room moves on along MORPH (a plate becomes a cathedral). BREATHE: the tail ducks while you play and blooms in the pauses.
- X changes with the era: DENSITY, GATE (the 80s gated reverb), REVERSE, GLITCH (frozen, the tail stutters and falls apart), GLITTER (shimmer up an octave, or two).
- NEON's 12-bit converters with gain ranging at 34 kHz, KONFETTI's 90s rack at 16 bits and 32 kHz.
- Three footswitches: BYPASS (trails), SWELL / FREEZE (tap: swell, hold: freeze), DIVE (hold: the whole tail stops like tape).
- PRE-DELAY up to 1 s with its own feedback (ECHO), WIDTH, MOD WAVE, SWELL TIME - in the STUDIO view, every parameter on a fader.
- 20 presets (ZEITZONE, MIAMI 1986, GATED DRUMS, RUECKWAERTS, BLUESCREEN, STERNSTAUB, UNENDLICH ...), your own saved, imported, in a folder.
- MIDI CC 74 moves HIGH around its knob; right-click any control for the host's menu (MIDI learn, automation).
- VST3 for Windows, VST3 / AU / Standalone for the Mac (with an installer), VST3 / LV2 / Standalone for Linux.
