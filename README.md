# DIMMA for the M-VAVE FM-1

[![DIMMA](docs/img/social.jpg)](https://psjostrom.github.io/dimma/)

DIMMA turns the M-VAVE FM-1 into dark ambient that plays by itself. It plays a loop of chords in your key, in time,
and plays the loop a little differently on every pass. The sound can climb from a bare drone to a wide peak and fall
away again. There are no drums. Press SEL and it plays alone: it fills the middle, and a lead voice plays phrases
and answers yours. Without SEL, DIMMA stays low and dark at calm and leaves the middle free, for the keys or any
other instrument.

| Play | Chords | A climb | Bass | Pad |
|---|---|---|---|---|
| ![The Play page: the four knobs, large](docs/img/screen-play.png) | ![The Chords page: the loop Em A Bm](docs/img/screen-chords.png) | ![During a climb](docs/img/screen-climb.png) | ![The Bass page: Sound, Level, Pulse and Chorus](docs/img/screen-bass.png) | ![The Pad page: Sound, Level, Tone and Chorus](docs/img/screen-pad.png) |

- **Listen in your browser** (no FM-1 needed): <https://psjostrom.github.io/dimma/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://psjostrom.github.io/dimma/install/>
- **Read the manual**: <https://psjostrom.github.io/dimma/manual/> (source: [docs/MANUAL.md](docs/MANUAL.md))
- **Download the firmware file**: [releases](https://github.com/psjostrom/dimma/releases)

Installing it is at your own risk, though it's hard to get stuck: the web installer can put M-VAVE's own firmware
back, and an FM-1 that fails to start twice comes up in a safe mode the installer can reach.

DIMMA does not read a project that another firmware saved. It starts from its own defaults, and its first save
replaces that project.

## In short

| | |
|---|---|
| White keys | The lead voice, in your scale |
| HOME held + a key | The key's root |
| EDIT held + white keys | A loop of your own, one to four chords |
| ALGORITHM | The scale: Major, Dorian, Phrygian, Lydian, Mixolydian, Minor, pentatonic major or minor |
| PRESETS | The mood (eight of them), each with its own band of instruments, scale and chords. The key stays as you set it |
| PLAY · REC · SEL | Play / rest · a climb, now · alone on / off |
| HOME · EDIT · ARP · SEQ · ENV · LFO · FX · GLO | The pages: Play, Chords, Bass, Pad, Top, Lead, Space, Setup. KNOB 1–4 set their values |
| SELECT | The previous or next page |
| OCT− / OCT+ | The lead's octave |
| SAVE | Saves; held, puts the mood back to its recipe |

## Building and testing

DIMMA is an app on [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`, a git submodule); clone with
`--recursive`. The toolchain and prerequisites are in [BUILDING.md](BUILDING.md):

```
sh tests/run_tests.sh                                    # the instrument, the app in a simulator, the web build
./build.sh                                               # app/build/dimma.fwsc
python3 base/tools/fm1_install.py app/build/dimma.fwsc   # install it over USB
```

`app/build/host/dimma_host SCRIPT OUTDIR` runs the whole app on a computer from a script (`tests/scenarios/*.dim`),
with audio and screenshots coming out. `./build.sh --web` builds the same code for the browser (the emulator).

## Credits

DIMMA is a fork of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal: the plate reverb (Jon
Dattorro's), the scales, chords and voice leading, the transport and the app around the engine are AMB-1's. The
layers, the chord loop, the climb, the lead, the echo and the screen are DIMMA's. Both are built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from
[Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). The lead that answers a phrase
follows an idea in [NACHTFAHRT](https://github.com/FartyPants/fm1-nachtfahrt) by Cranky Man. MPL-2.0; see
[LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners. DIMMA is not affiliated with M-VAVE or Hügelton Instruments.
