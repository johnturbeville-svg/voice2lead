# Milestone 1: FL Studio checklist

Build and install the VST3 first ([BUILDING.md](../../BUILDING.md)). Tick each box, and write down anything odd next to it.

## In FL Studio
- [ ] Voice2Lead shows up after *Find installed plugins* and loads on a **mixer insert** of your vocal track.
- [ ] With the plugin on the insert, your voice still sounds exactly the same (no level change, no delay).
- [ ] Click **Arm**, press **Play**, sing about 4 seconds, press **Stop**. The status shows "Recording..." then "Analyzing...", and the notes appear. **Arm switches itself off**, so pressing Play again to listen won't record over your take. Click Arm again for a new take.
- [ ] Notes outlined in **amber** are the ones the plugin was unsure about. Check whether they're actually wrong.
- [ ] Open a **Session Horns Pro, Solo Tenor Sax** channel. **Drag MIDI** onto its piano roll: the notes appear.
- [ ] Drag MIDI onto the **playlist** at the bar where you started recording: the clip lines up with your vocal.
- [ ] **Live singing:** if the clip lands slightly late, raise **Offset ms**, record again, and repeat until it lines up. Note the value here: ____ ms
- [ ] **Recorded vocal:** play back a vocal clip that's already on the playlist into the armed plugin: the clip lines up with Offset at 0.
- [ ] **Sensitivity:** turn it up and the notes split into more, shorter notes; turn it down and they merge. It updates when you let go of the knob.
- [ ] Try projects at **48 kHz**, **96 kHz** and **192 kHz** (Options → Audio settings): same notes each time.
- [ ] Save the FL project, close FL, reopen it: the take and notes come back.
- [ ] **Save .mid...** writes a file that opens in FL (and PADLAB once it hosts MIDI).
- [ ] Start recording **mid-bar** (e.g. on beat 2): drop the clip at the start of that bar and it still lines up.
- [ ] Pattern loop: when the loop wraps, recording stops (Arm again, then Stop and Play to record a new take).

## Standalone app
- [ ] The first time, click **Settings...** on the yellow bar, pick your mic, and untick **Mute audio input**.
- [ ] **Record**, sing, **Stop**: the notes appear.
- [ ] **Load...** a WAV, then **Save .mid...**

## Tuning takes (please send these)
- [ ] Record **5–10 takes** (hum, sing "doo/dah", scat; 4–10 s each). Export each one as a WAV from FL.
- [ ] For each, write what you meant to sing, even roughly (e.g. "C D E G, last note held with vibrato").
- [ ] Put them in the repo under `test-takes/`, or send them here.
