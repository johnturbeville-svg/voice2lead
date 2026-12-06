# Milestone 2: articulations, dynamics, bends and snap to key

Do the [milestone 1 checklist](milestone1-fl-checklist.md) first.

## 1. Match the keyswitches to your Session Horns Pro patch (one-time)
- [ ] In Voice2Lead, click **Profile...**. A folder opens showing `SoloTenorSax.json` (it lives in `%APPDATA%\VR.FX\Voice2Lead\`).
- [ ] Open it in Notepad. Under `"keyswitches"`, set each articulation to the MIDI note of its key on your Solo Tenor keyswitch panel:
  - **12 = C-1** in Kontakt, 13 = C#-1, 14 = D-1 … 24 = C0.
  - Use **-1** for any articulation your patch doesn't have.
- [ ] If the keyswitches only stay active while held down, set `"keyswitchMode": "momentary"`.
- [ ] Set `"confirmed": true` and save. Reload the plugin (or reopen the project). The status line no longer says "keyswitches not confirmed yet".
- [ ] In Kontakt, set Session Horns Pro's **dynamics to CC11** and the **pitch wheel to Normal (±2)**, then save that as your default patch.

If the file gets mangled, the status line says "Profile file unreadable: using defaults". Delete the file and the plugin writes a fresh one.

## 2. Articulations
Sing each of these, then drag the clip onto Session Horns Pro Solo Tenor:
- [ ] A long note **with vibrato** → tagged `vib`, and it plays the vibrato samples.
- [ ] A long note **without vibrato** → no tag, a straight sustain.
- [ ] Short detached "dit dit dit" notes → `stac` / `stacc`.
- [ ] A punchy, hard-attacked note → `marc`.
- [ ] A big scoop up into a note → `rip`. A small (about half-step) scoop → `grace`. A tiny scoop → a pitch bend at the start.
- [ ] Falling off the end of a note → `fall` (big drop) or a pitch bend (small drop).
- [ ] Two notes sung legato (no new "d" or "t") → the notes overlap slightly, so Session Horns plays a smooth connection.
- [ ] The swells and fades in your voice come through as volume changes (CC11).

## 3. Notes only
- [ ] Tick **Notes only** and drag again: just plain notes, with no keyswitches, CC11 or bends.

## 4. Snap to key
- [ ] Sing a line a bit out of tune. Set **Key** to your song's key and **Snap** to **Major** (or Minor, Pentatonic or Blues): the notes jump onto the scale.
- [ ] Set **Snap** to a chord (e.g. **Chord: m7**): every note lands on a chord tone.
- [ ] Set **Snap** back to **Off**: your original notes come back.

Write down anything that sounds wrong (which phrase, what it did, what you expected), and save the WAV of that take.
