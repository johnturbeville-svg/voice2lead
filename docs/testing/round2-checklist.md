# Round 2: scat syllables and growl, beatbox drums, comping

Tick each box as you go. If something's off, note the take and what you expected.

## Scat syllables → articulation
- [ ] Sing a phrase on **"ta ta ta"**: each note gets an accent (a marcato keyswitch) and a hard attack.
- [ ] Sing the same phrase on **"da da da"**: softer attacks, no accents.
- [ ] Sing a phrase on **"ah"** (no consonants): the notes after the first come out slurred (legato), like a breath phrase on sax.
- [ ] Mix them: **"ta-ah"**. Only the "ah" note is slurred.

## Growl
- [ ] Hum a note with a throaty rattle (a growl, or a gargle-like buzz): the note gets the **Growl** articulation.
- [ ] Sing a normal note with wide vibrato: it stays **Vibrato**, not Growl.
- [ ] Check the Growl keyswitch lands on the growl patch in Session Horns Pro (F-1, MIDI 17, in `SoloTenorSax.json` under "Growl"). If it's wrong, change it there and reload the plugin.

## Beatbox → drums
- [ ] Set **Mode** to **Drums**. Beatbox **"boom – tss – kah – tss"**: you get Kick, Hat, Snare, Hat in the note view.
- [ ] Drag the clip onto an FL drum plugin (FPC or a drum kit): kick on C1 (36), snare on D1 (38), closed hat on F#1 (42).
- [ ] Louder hits come out with higher velocity.
- [ ] **Preview** in Drums mode plays simple drum sounds.
- [ ] Key, Snap and Lead sheet are greyed out in Drums mode. Switching back to **Lead** turns the same take back into notes.
- [ ] Your kit uses other notes? Edit `DrumMap.json` (next to `SoloTenorSax.json` in `%APPDATA%\VR.FX\Voice2Lead`) and reload the plugin.

## Comping across takes
- [ ] Turn on **Keep takes**. Sing the same 4 bars three times, starting at the same bar each time. The status says "take 3 of 3".
- [ ] Right-click a note in a phrase you liked better earlier: **Use this phrase from ▸ Take 1**. Just that phrase (notes with gaps under 0.3 s between them) switches; the rest stays.
- [ ] **Undo** puts the phrase back.
- [ ] Sing a 9th take: still 8 kept (the oldest goes).
- [ ] Save the FL project, close and reopen it: all kept takes are still there, and the menu still works.
- [ ] Turn **Keep takes** off and record again: you're back to one take.
