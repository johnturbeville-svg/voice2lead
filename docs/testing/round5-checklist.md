# Round 5: recording in FL, Triggers, turns and trills, max note length

Tick each box as you go. If something's off, note the take and what you expected.

## Recording your voice in FL (the fix)
FL only sends the mic to a mixer track's plugins when that track's **Monitor external input** is **On**. Its default, **When armed**, sends Voice2Lead silence unless the track is armed for recording.
- [ ] In FL's Mixer, select the track your mic comes in on (the one Voice2Lead is on). Press **Ctrl+Enter** to open the track's properties, and under the input section set **Monitor external input** to **On**.
- [ ] Sing: Voice2Lead's input meter (the thin bar beside the Offset knob) moves. Wear headphones, because you'll now hear yourself through FL.
- [ ] Press **● Record**, sing about 4 seconds, then press **■ Stop**. Notes appear.
- [ ] Set Monitor external input back to **When armed** and press Record again. After about 1.5 seconds, the status says "No sound reached Voice2Lead..." and tells you the setting to change. Set it back to **On**.

## Triggers panel
- [ ] Click **Triggers...** (under Keyswitches...). A panel opens over the plugin with ten settings in two columns.
- [ ] Pick **Latin** in Style: Staccato changes to 250 ms and Growl to Off. Pick **Original**: they go back to 150 ms and When sung.
- [ ] Sing short, detached "ta ta ta" notes. Raise **Staccato** until they show **stac**, then lower it until they don't.
- [ ] Sing a long note with vibrato. Set **Vibrato (sung)** above the note's length: the note loses **vib**. Set **Add vibrato** to 1.0 s: long plain notes now show **vib**.
- [ ] Scoop up into a note. Lower **Rip** until it shows **rip** instead of **grace**.
- [ ] Set **Growl** to Off: no notes show **growl**.
- [ ] Save the FL project, close it and reopen it. The Triggers settings are kept.

## Turns and trills
- [ ] Sing a quick trill (alternate two neighbouring notes fast, 5 or more times), then hold the lower note. The trill notes come out evenly spaced and joined (legato), with no ragged lengths.
- [ ] Sing a turn into a note: the note above, the note, the note below, the note, then hold it. The four quick notes come out even.
- [ ] Sing a fast run up a scale. It is **not** changed.
- [ ] Optional: put **Sax Trill Semi** or **Sax Trill Whole** on a spare keyswitch slot (in Kontakt and in **Keyswitches...**). The trill now becomes one long **tr** note that plays Kontakt's trill samples.
- [ ] If a trill isn't picked up, raise **Turns & trills: notes under** (try 200 ms) or the **Sensitivity** knob. If normal quick notes are being evened out, lower it or untick **On**.

## Max note length
- [ ] Sing a long note that wobbles at the end. Set **Max note length** to 1.0 s: the note bar stops at 1 second. Set it to **Off** (all the way left): the note runs to the end again.
