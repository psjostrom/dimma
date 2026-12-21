# DIMMA

DIMMA turns your M-VAVE FM-1 into dark ambient that plays by itself. Switch it on and it plays a loop of chords
in your key, in time. The loop stays the same, so you can learn it by ear, and DIMMA plays it a little differently on
every pass. The sound can climb from a bare drone to a wide peak and fall away again. There are no drums.

Press SEL and DIMMA plays alone: it fills the middle too, and a lead voice plays phrases and answers yours. Without
SEL, DIMMA stays low and dark at calm and leaves the middle free, for the keys or any other instrument.

---

## Contents

1. Install
2. Getting started
3. Controls
4. The screen
5. The sound
6. The climb
7. The moods
8. The pages
9. MIDI
10. Saving
11. Troubleshooting
12. Credits

---

## 1. Install

To try DIMMA first, open the [DIMMA emulator](https://psjostrom.github.io/dimma/emu/). It runs the same code in
your browser, with sound.

To install it, open the [web installer](https://psjostrom.github.io/dimma/install/) in Chrome or Edge. Connect the
FM-1 with a USB data cable and press Install. Don't unplug it while it's writing. When it's done, the FM-1 restarts
into DIMMA.

To go back to M-VAVE's firmware, use "Back to the stock firmware" at the bottom of the same page. M-VAVE's own
updater, M-UPGRADE, works too.

> Installing other firmware is at your own risk. If the FM-1 ever won't start, see
> [Recovering an FM-1 that won't start](#recovering-an-fm-1-that-won-t-start).

<details><summary>Install from the command line</summary>

Download the firmware file (for example `dimma-X.Y.fwsc`) from the
[releases page](https://github.com/psjostrom/dimma/releases), get the source
(`git clone --recursive https://github.com/psjostrom/dimma`), install Python 3 with
`pip3 install mido python-rtmidi`, and run:

```
python3 base/tools/fm1_install.py dimma-X.Y.fwsc
```

</details>

---

## 2. Getting started

DIMMA starts playing in E minor as soon as you switch it on: Em, C, G, D, two bars each.

1. **Listen.** Turn MASTER to set the volume.
2. **Set your key.** Hold HOME and press a key: its note is the new root. Turn ALGORITHM for the scale.
3. **Choose the chords.** Press EDIT. KNOB 3 steps through thirteen loops, shown as the chords they are in your key.
   KNOB 4 sets how many bars each chord lasts.
4. **Listen, or play along.** The chord playing is at the top right of the screen. The line under it shows how far through
   the chord the loop is.
5. **Let it climb.** Press REC. The sound climbs to a peak over the next loops, holds, and falls back. Press REC
   during a climb and it falls at once. Or turn ARC (HOME, KNOB 2) and it climbs by itself now and then.
6. **Change the mood.** Turn PRESETS. Each mood has its own band, scale and chords. Your key stays as it is.
7. **Set the balance.** ARP, SEQ, ENV and LFO open the bass, the pad, the top and the lead. KNOB 2 is the level on
   all four.

To write a loop of your own, hold EDIT and press one to four white keys. The first white key is the key's own chord,
the second the chord on the scale's second note, and so on. Let go of EDIT and the loop plays from the next bar.

---

## 3. Controls

| | |
|---|---|
| White keys | The lead voice, in your scale. The first white key is the root. Black keys do nothing |
| HOME held + any key | The key's root |
| EDIT held + white keys | A loop of your own, one to four chords |
| ALGORITHM | The scale: Major, Dorian, Phrygian, Lydian, Mixolydian, Minor, pentatonic major or minor |
| PRESETS | The mood |
| PLAY | Plays / rests |
| REC | A climb starts now. During a climb: it falls now |
| SEL (press SELECT) | ALONE on / off |
| HOME · EDIT · ARP · SEQ · ENV · LFO · FX · GLO | The pages: Play, Chords, Bass, Pad, Top, Lead, Space, Setup |
| KNOB 1–4 | The values on the screen, top to bottom |
| SELECT (turn) | The previous or next page |
| OCT− / OCT+ | The lead's octave |
| SAVE | Saves. Held 1.5 s: the mood back to its recipe |

---

## 4. The screen

![The Play page](img/screen-play.png "The Play page") ![The Chords page](img/screen-chords.png "The Chords page") ![During a climb](img/screen-climb.png "During a climb")

The four rows are the four knobs, top to bottom: the knob's name and its value. The row of the knob you turn lights
up for a moment. The Setup page has three values, and its last row is empty.

Above them:

- The page's name, top left.
- The build bar under it. It fills as the sound climbs. The small tick marks where the BUILD knob sits. The bar is
  orange while a climb is under way or ARC is on.
- ALONE, when DIMMA plays alone. A dot means there are unsaved changes. A red mark means the battery is low.
- The chord playing, top right. A long name such as Ab7sus4 is drawn smaller.
- The loop, along the bottom: one segment for each chord, and the segment of the chord playing fills as it plays.

On the Chords page the third row shows the loop's chords, and the one playing is lit.

The lit white keys are the notes of the scale. The brighter ones are the notes of the chord playing. With ALONE on,
the key of the note the lead plays by itself lights fully.

---

## 5. The sound

There are five layers. Four of them have a choice of instruments, and a mood picks one of each: its band. Each of the
four has a page: ARP opens the bass, SEQ the pad, ENV the top and LFO the lead. On all four, KNOB 1 swaps the
instrument and KNOB 2 is its level. All of them are the same family: saws, pulses and sines through dark
filters. None of them has noise in it.

![The Bass page](img/screen-bass.png "The Bass page") ![The Pad page](img/screen-pad.png "The Pad page")

| Layer | Instruments |
|---|---|
| Bass | **Sub**: a deep sine on the chord's root. **Pulse**: a low note that repeats in time, its filter opening on each one. **Reese**: two detuned saws that beat slowly. **Pluck**: a plucked low note in time, on the root and its octave in turn |
| Pad | **Saw**: four notes of the chord through a dark filter. **Hollow**: the same notes as pulse waves whose width drifts. **Strings**: saws that a slow and a fast wobble detune, like a string machine. **Organ**: sines with their octave and twelfth, like drawbars. **Choir**: saws through two vowel filters, "oo" at calm and "ah" at the peak |
| Growl | Saws on the bass's root and its fifth through a drive. It comes in as the sound climbs. The mood sets how much of it there is, and it follows the bass's level |
| Top | **Shimmer**: soft sines an octave over the pad, mostly in the reverb. **Arp**: the chord's notes plucked one at a time, in eighths. **Bells**: the chord's notes struck one at a time and left to ring, as triangle waves with a higher one that dies away first. They walk up and down through the chord and seldom strike one note twice in a row. A note every half bar, and every beat near the peak |
| Lead | **Saw**: one gliding voice. **Bowed**: it comes in slowly and is darker. **Whistle**: a sine. **Brass**: each note opens its filter, like a horn |

Each new chord swells in. The bass, the pad, the top and the lead each have a chorus of their own that makes them
wider and thicker. The lowest part of the bass goes past its chorus, and the growl has none, so the bottom stays
still. Then an echo on the tempo, its repeats falling left and right in
turn, and a plate reverb.

**The levels.** A mood sets the bass, the pad and the top to 65 or under and the lead to 80 or under, so every level
has room above it: 100 is about 6 dB louder than 70 and 10 dB louder than 56.

**The tempo** is in the bass and the top. PULSE (ARP, KNOB 3) sets how hard the bass pulses in time: on the beat or
in eighths, by the mood. The Pulse and Pluck basses and the Arp and Bells tops play notes in time, so the tempo is easiest to hear with
them. A delay pedal set to the same tempo locks to it.

**With you** (ALONE off), the pad and the growl stay below about 500 Hz at calm, and the lead plays only what
you play. **Alone** (SEL), their filters open into the middle at calm too. The lead plays phrases of its own with
long rests between them. Play three notes or more and pause for two beats: it answers with your rhythm and its own
notes, ending on the chord's root or fifth, and it keeps your phrase as its theme.

### Vary

VARY (HOME, KNOB 4) is how much one pass through the loop differs from the pass before it. At 0 every pass is the
same. The first pass after PLAY is always the loop as it is written. As you turn VARY up, more kinds of change come
in, one after another, and each happens more often the higher VARY is:

| From | |
|---|---|
| 1 | The bass goes to the chord's fifth half way through a chord, or steps to the next chord's root over the last beat. The arpeggio changes direction, leaves a note out, or puts one an octave up. The pad plays the same chords higher or lower, so their notes are stacked in another order |
| 10 | A chord gains a seventh or a ninth, or holds its fourth or its second in place of its third (Dsus4, Csus2) |
| 20 | A chord gives way to a close relative: the chord a third above or below it, which shares two of its notes. The first chord of the loop never does. One chord in a pass, two from 70 |
| 30 | A pass plays without the bass. In a mood with the Arp on top, it may play without the pad instead |
| 40 | A pass plays the loop on other chords of your scale: Em C G D becomes Bm G D Am, or C Am Em Bm. The loop comes back on the next pass |
| 40 | The bells and the phrases the lead plays by itself borrow a note from a neighbouring scale now and then: in E minor a C# or an F. A borrowed note comes only where no note of the pad is a semitone from it |

From 1 the bells also strike a note twice now and then, and from 10 a note of the scale beside the chord's.

The screen always shows the chord that plays. Apart from the borrowed notes, every note stays in your scale. A loop you change plays as you set it
the first time. Passes without a layer and passes on other chords happen at calm only, not during a climb. In the
pentatonic scales the chords themselves never change.

---

## 6. The climb

BUILD (HOME, KNOB 1) is how far up the climb the sound rests. At 0 it's a bare drone. At 100 everything is in.

A climb takes the sound from there to the peak and back: calm, climb, peak, fall. Each part lasts a whole number
of loops, at least eight bars, so the peak arrives where a loop starts. REC starts one climb. ARC makes them come
by themselves: Short, Medium or Long is how long the calm and the climb last.

On the way up the sound gets brighter, higher and denser. Its level changes little: the peak is 2 dB stronger than the
calm, so the volume you set at calm suits the peak too.

- The pad opens to about 2.3 kHz, its chords move up by as much as a fifth, and a voice an octave higher joins it.
- The growl comes in and opens.
- From about half way up, the pulse and the arpeggio gain notes between their notes, one at a time, the end of the
  bar first. At the peak they play twice as fast.
- In Rise, Summit, March and Static the pad trembles in sixteenths at the peak.
- The lead gets brighter. In ALONE it plays more often, and an octave higher near the peak.

---

## 7. The moods

| | | Band: bass, pad, top, lead | Scale and chords, in E | |
|---|---|---|---|---|
| 1 | Hollow | Sub, Hollow, Shimmer, Saw | Dorian: Em A Bm, two bars each | Warm and slow: a dark pad that swells, a soft sub. 60 bpm |
| 2 | Halo | Sub, Choir, Shimmer, Whistle | Major: E A C#m A, two bars each | The lightest: a choir over major chords. 66 bpm |
| 3 | Rise | Pulse, Saw, Arp, Saw | Minor: Em C G D, two bars each | A pulsing bass and an arpeggio in eighths. Climbs by itself to a trembling peak. 76 bpm |
| 4 | Summit | Reese, Strings, Shimmer, Bowed | Minor: C D Em Em, two bars each | A long climb to a wide, trembling peak with growl. 68 bpm |
| 5 | March | Pluck, Hollow, Arp, Brass | Minor: Em D C D, two bars each | A plucked bass in eighths and a brass lead, short climbs. 92 bpm |
| 6 | Ember | Reese, Organ, Bells, Whistle | Minor: Em Bm C Am, two bars each | Dark: an organ, slow bells, growl. 56 bpm |
| 7 | Abyss | Sub, Choir, Bells, Bowed | Minor: Em C, four bars each | Darkest: a heavy sub and growl, a low choir, a pulse like a slow heartbeat. 50 bpm |
| 8 | Static | Pluck, Organ, Bells, Brass | Dorian: Em G D A, a bar each | Tense: quick chords, growl, a trembling peak, climbs by itself. 62 bpm |

A mood sets the band, the scale, the chords, the levels, the sound, the chorus, the growl, the lead's glide, the tempo, the pulse, the climb and VARY. You can
change any of them, and each mood remembers how you left it. A mood never changes your key, your own chords, the
lead's octave, the tuning or ALONE.

---

## 8. The pages

A button opens a page. The four knobs set the four values on the page, top to bottom. Turn SELECT for the previous
or the next page.

### Play (HOME)

- **Build** (KNOB 1): how much of the sound is in while it rests. At 0 it is a bare drone. At 100 everything is in.
  A climb starts from here and comes back to here.
- **Arc** (KNOB 2): climbs that come by themselves. Off: the sound climbs only when you press REC. Short, Medium
  or Long: how long the calm and the climb last.
- **Tempo** (KNOB 3): 50 to 140 beats a minute.
- **Vary** (KNOB 4): how much one pass through the loop differs from the pass before it. At 0 every pass is the
  same.

### Chords (EDIT)

- **Key** (KNOB 1): the key's root. No mood changes it.
- **Scale** (KNOB 2): the scale. ALGORITHM sets it too.
- **The loop** (KNOB 3): one of thirteen loops, shown as the chords they are in your key. The last step is the loop
  you entered yourself.
- **Bars** (KNOB 4): how many bars each chord lasts: 1, 2, 4 or 8.

### Bass (ARP)

- **Sound** (KNOB 1): the instrument that plays the bass. Section 5 lists them.
- **Level** (KNOB 2): how loud it is. The growl follows it.
- **Pulse** (KNOB 3): how hard the bass throbs in time. At 0 it is steady.
- **Chorus** (KNOB 4): the bass's own chorus. In most moods it starts at 0.

### Pad (SEQ)

- **Sound** (KNOB 1): the instrument that plays the pad.
- **Level** (KNOB 2): how loud it is.
- **Tone** (KNOB 3): how open the pad's filter is at calm. Low is dark, high is brighter.
- **Chorus** (KNOB 4): the pad's own chorus. Up to 50 more and more of it comes in, as in a Juno. From there to
  100 it goes deeper and faster, and near 100 the pitch starts to sway. At 0 there is none. A bright sound shows it more than a dark one, so turn Tone up to hear more of it. The
  other layers' choruses work the same way.

### Top (ENV)

- **Sound** (KNOB 1): the instrument that plays the top.
- **Level** (KNOB 2): how loud it is.
- **Tone** (KNOB 3): how bright the top is. At 50 it is as the mood has it. Turn it down if something sounds shrill.
- **Chorus** (KNOB 4): the top's own chorus.

### Lead (LFO)

- **Sound** (KNOB 1): the instrument that plays the lead.
- **Level** (KNOB 2): how loud it is.
- **Tone** (KNOB 3): how bright the lead is.
- **Chorus** (KNOB 4): the lead's own chorus.

OCT− and OCT+ set the lead's octave on every page.

### Space (FX)

- **Echo** (KNOB 1): the level of the echo.
- **Time** (KNOB 2): the time between repeats, as a note value at the tempo: 1/8, 1/8., 1/4, 1/4. or 1/2.
- **Repeats** (KNOB 3): how many times the echo repeats before it has died away.
- **Reverb** (KNOB 4): the level of the reverb.

### Setup (GLO)

- **Tune** (KNOB 1): the tuning, 50 cents down to 50 cents up.
- **Lights** (KNOB 2): On lights the keys of the scale and makes the unlit buttons glow. Keys lights the keys only.
  Off lights neither.
- **CPU**, the third row, shows the audio load in percent. No knob sets it.

---

## 9. MIDI

MIDI comes in over USB and the TRS jack, and goes out over USB.

- Notes coming in play the lead, with their velocity.
- When MIDI clock comes in, DIMMA follows its beat, and start and stop start and stop it.
- The pad's notes go out on channel 1, the sub's on 2 and the lead's on 3. While DIMMA runs on its own tempo, it
  also sends clock, start and stop.

---

## 10. Saving

DIMMA keeps all eight moods in the FM-1's memory, each as you left it, plus your key, your own chords and the setup.

- DIMMA saves by itself a few seconds after a change, but only while it rests. Writing to the memory interrupts
  the sound for a moment, so it never saves while it plays. A dot at the top of the screen means there are unsaved
  changes.
- Press SAVE to save now, whether it's playing or not.
- Hold SAVE for 1.5 s to put the mood back to its recipe. That isn't saved until the next save.
- DIMMA does not read a project that another firmware saved. It starts from its own defaults, and its first save
  replaces that project.

---

## 11. Troubleshooting

To put the FM-1 in update mode, hold OCT− and OCT+ for 5 seconds, or hold REC while you switch it on. If you
installed m-bootloader with the web installer, holding PLAY while you switch it on opens m-bootloader's recovery
menu.

If a button or knob does the wrong thing, calibrate the panel. Hold OCT− and OCT+ while you switch the FM-1 on, and
the screen asks you to press each button and turn each knob in turn.

If DIMMA crashes, it shows a red CRASH screen and restarts by itself a few seconds later. If it crashes twice in a
row while starting, it starts in SAFE MODE instead. There's no sound, but USB works, so the web installer can reach
it. Reinstall DIMMA, or put the stock firmware back from the same page.

If the sound crackles at the top of a climb, the FM-1 is out of time. Check CPU on the Setup page.

### Recovering an FM-1 that won't start

An FM-1 in the chip's own update mode shows a blank screen, and neither the web installer nor M-VAVE's updater can
see it. A script can put M-VAVE's firmware back, on a Mac, with the USB cable you already have. Open Terminal, paste
this line and press Return:

```
bash -c "$(curl -fsSL https://raw.githubusercontent.com/hugelton/felucca-bsp/main/tools/fm1_rescue.sh)"
```

When it says it's waiting, plug the FM-1 in and switch it on while you hold REC. The script checks the chip, saves a
backup of the FM-1's memory in the `fm1-rescue` folder in your home folder, and asks before it writes anything. Type
**yes** and press Return, and don't unplug anything until it says it's restarting the FM-1. It then starts into its
original firmware, and you can install DIMMA again from there.

---

## 12. Credits

DIMMA is a fork of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal. The plate reverb (Jon
Dattorro's, "Effect Design, Part 1", JAES 1997), the scales, chords and voice leading, the transport and the app
around the engine are AMB-1's. The layers, the chord loop, the climb, the lead, the echo and the screen are DIMMA's.
Both are built on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp), from [Felucca](https://github.com/hugelton/Felucca) by Leo
Kuroshita (Hügelton Instruments). The lead that answers a phrase you play follows an idea in
[NACHTFAHRT](https://github.com/FartyPants/fm1-nachtfahrt) by Cranky Man; no code is taken from it. MPL-2.0.

M-VAVE and FM-1 are trademarks of their owners. DIMMA is not affiliated with M-VAVE or Hügelton Instruments.
