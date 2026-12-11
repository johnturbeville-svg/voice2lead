# Round 6: horns and saxes

Do round 5 first (`round5-checklist.md`): recording in FL needs **Monitor external input = On** on your vocal mixer track.

## Octave (new, under Snap)
**Auto** moves your whole line up or down by whole octaves so it sits in the horn's comfortable range. The status line says what it did, e.g. "up 1 octave for the Trumpet".
- [ ] Tenor Sax, sing a phrase in your normal voice: no octave note in the status (it's left as sung).
- [ ] Switch Instrument to **Trumpet**: the notes jump up an octave and the status says "up 1 octave for the Trumpet".
- [ ] Switch to **Tuba**: the notes drop, and the status says "down 1 octave" (or 2).
- [ ] Set Octave to **0**: the notes go back to exactly what you sang, and any notes the horn can't play turn red.
- [ ] Try **+1** and **-1** on Tenor Sax: the whole line moves by an octave.

## Trumpet 2 (new)
- [ ] Instrument menu: **Trumpet 2** is at the bottom. In Kontakt, load Session Horns Pro's Trumpet 2 solo patch on the channel you drag MIDI to.

## Six new styles
Each one sets Feel, Swing and Snap, plus the Triggers (when staccato, rips, vibrato etc. happen). You can change any of them afterwards.
- [ ] **Delta Blues:** loose (no feel grid), blues scale, lots of scoops and growls.
- [ ] **Afro-Cuban:** tight sixteenths, punchy staccato and marcato, no growl.
- [ ] **Salsa:** locked sixteenths, bright stabs, rips from 1.5 semitones.
- [ ] **Reggaeton:** tight sixteenths, staccato stabs, straight tone.
- [ ] **Funk:** sixteenths with a hair of swing, short punches, rips.
- [ ] **Big Band:** swing eighths, vibrato on held notes, shout-chorus rips.

## Save your voice take as a WAV (new)
- [ ] The **Save...** button (was "Save .mid...") now opens a menu: **MIDI clip (.mid)...** or **Voice take (.wav), for tuning...**.
- [ ] Save a take as WAV and play it in Windows: it's your voice, mono.

## Tuning takes for Claude
Right now everything is tuned on synthesized voices. Eight short takes of your real voice will tune the note and articulation detection to you. Record each one with Voice2Lead's own Record button and save it with **Save... → Voice take (.wav)** into one folder, e.g. `Documents\Voice2Lead takes`. Use these file names:

1. `01-held-notes.wav`: three or four long notes, straight tone, then the same with vibrato.
2. `02-staccato.wav`: short, detached "ta ta ta" notes, then a "da-da-da" legato run.
3. `03-scoops.wav`: notes you scoop up into: small scoops, then big ones (rips).
4. `04-falls.wav`: long notes that fall off at the end.
5. `05-trill.wav`: a quick trill between two neighbouring notes, then hold the lower one.
6. `06-turns.wav`: two or three turns (note above, note, note below, note) into a held note.
7. `07-accents.wav`: hard "TAH!" attacks on medium and long notes, then a growl.
8. `08-phrase.wav`: a real horn line you'd want, about 10 seconds, in whatever style you like.

Then either add that folder in the Claude desktop app (**+ → Add folder**) so Claude can read it, or attach the WAVs in this chat. For each take, say in a line what you meant ("note 3 should be a rip"; "the trill should be on E").

## Kontakt screenshots still needed
Voice2Lead uses Kontakt's factory keyswitch layout for these horns until you confirm them. For each one, load its solo patch and send one screenshot of the keyswitch panel with the keyboard visible (the blue keys show the range):
- [ ] Alto Sax
- [ ] Flugelhorn
- [ ] Tenor Trombone
- [ ] Bass Trombone
- [ ] Tuba
- [ ] Trumpet 2

## Legato
Voice2Lead joins slurred notes by overlapping them slightly. In Session Horns, overlapping notes give legato transitions when the patch's **Legato** play mode is on.
- [ ] In the Tenor Sax patch, find the Legato switch (play-mode or voicing settings) and turn it on. Play two overlapping notes: you hear a smooth slur, not two attacks. Tell Claude where the switch is, or send a screenshot if you can't find it.

## Copy MIDI
- [ ] Make a take, click **Copy MIDI**. The button says "Copied ✓" for a moment.
- [ ] Open the Kontakt channel's piano roll and press **Shift+Ctrl+V** (piano roll menu → File → Paste from MIDI clipboard). Plain Ctrl+V won't work: it only pastes notes copied inside FL. FL shows its MIDI import box. Click Accept, and the notes and keyswitches appear.
- [ ] If FL says there's nothing to paste, or the menu item is greyed out, tell me. I'll read which clipboard format FL itself uses (from your PC, after you use **Copy to MIDI clipboard** in one of FL's piano rolls) and match it exactly.
- [ ] After Copy MIDI, press Ctrl+V in an Explorer folder: Voice2Lead_clip.mid lands there.
