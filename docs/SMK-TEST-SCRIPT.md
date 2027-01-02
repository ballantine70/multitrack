# FM-MultiTrack on the SMK-37 Elite: hardware test script

Firmware: `fm-multitrack-smk37-elite.fwsc` (SMK-37 Elite_990). Work through the sections in order; each test has an ID, steps, the
expected result and a box to tick. Write anything odd in the Notes column. Where a test says **RECORD**, note exactly what you saw,
because the behaviour is not yet known on real hardware.

Conventions used below:

- **K1** MASTER volume, **K2** SELECT (tempo), **K3** ALGORITHM, **K4** PRESETS, **K5..K8** the four app knobs ("KNOB 1..4" in the manual).
- **Keys 1..27** are the 27 keys from F3 upwards (the same keys as the FM-1 has). **Outer keys** are the five lowest (C3 to E3) and the four highest (G#5 to C6).
- **PATCH** = HOME, **PARA** = EDIT, **CHORD** = ENV, **NOTE REPEAT** = LFO, **SCALE** = SCL, **GLOBE** = GLO, **BT** = SAVE. **SEQ PLAY** = PLAY, **SEQ REC** = REC.
- "Top row" and "bottom row" are the pads as they sit on the unit; the first test records which hardware pad is which.

Before starting, keep the stock firmware package (M-Vave's updater) to hand, and keep the previous FM-MultiTrack package if you have one.

---

## 0. Install, start-up and recovery

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 0.1 | Install the package with the Firmware Hub or `python3 dinghy/tools/fm1_install.py fm-multitrack-smk37-elite.fwsc`. | Installer accepts the package and the unit restarts. | ☐ | |
| 0.2 | Watch the start-up. | The screen lights with the red FM-MULTITRACK look and the HOME page (PROGRAM). **RECORD** whether the screen works at all. | ☐ | |
| 0.3 | Play a few keys. | Sound from the outputs and USB audio if connected. | ☐ | |
| 0.4 | Power off, then on. | It starts again cleanly, twice in a row. | ☐ | |
| 0.5 | Hold **OCT-** while switching on. | USB rescue: no sound, updater only. Reinstall the package to leave it. | ☐ | |
| 0.6 | Leave the unit running for ten minutes, playing occasionally. | No crash, stuck note or restart. | ☐ | |

## 1. Buttons, knobs and LEDs

Go to the HOME page first (PATCH). Each row is one control.

| ID | Control | Expected | Result | Notes |
|---|---|---|---|---|
| 1.1 | PATCH | HOME page (PROGRAM). | ☐ | |
| 1.2 | PARA | PARAM page; press again steps the row A to D. | ☐ | |
| 1.3 | CHORD | PARAM page on row C. | ☐ | |
| 1.4 | NOTE REPEAT | PARAM page on row B. | ☐ | |
| 1.5 | SEQ | SEQ page; press again steps sequence A to D. | ☐ | |
| 1.6 | GLOBE | CHORUS page; press again switches to DELAY; again back. | ☐ | |
| 1.7 | BT | SAVE page. PATCH leaves it. | ☐ | |
| 1.8 | FX | On the HOME page: chorus indicator toggles. | ☐ | |
| 1.9 | ARP | Metronome indicator toggles. | ☐ | |
| 1.10 | OCT- / OCT+ | Keyboard octave down / up, shown on the HOME page; both together reset it. | ☐ | |
| 1.11 | SEQ PLAY / SEQ REC | Covered in section 5. Neither should do anything odd on the HOME page with an empty sequence except start WAIT on REC. | ☐ | |
| 1.12 | K1 | Output volume only. | ☐ | |
| 1.13 | K2 | Tempo 30 to 300 in the header. | ☐ | |
| 1.14 | K3 / K4 | K3 selects track (on the SEQ page), K4 selects programme 00 to 99. | ☐ | |
| 1.15 | K5..K8 on HOME | Cutoff, resonance, filter envelope amount, amplifier release; the readouts move. | ☐ | |
| 1.16 | LEFT | Toggles the drum page (TOM). | ☐ | |
| 1.17 | RIGHT | Toggles the step page (STEP). | ☐ | |
| 1.18 | KNOB BANK, FADER BANK | Nothing (not used). | ☐ | |
| 1.19 | Button LEDs | PLAY lights when running, REC when recording, ARP when the metronome is on, page buttons light for their page. **RECORD** any LED that is wrong or missing. | ☐ | |
| 1.20 | Turn each encoder quickly and slowly. | One step per click, no skipped or doubled steps. **RECORD** any encoder that double-steps or runs backwards. | ☐ | |

## 2. Keybed, wheel and outer keys

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 2.1 | Play the 27 inner keys softly, then hard. | Louder with harder touch (velocity). Lowest inner key is F3. | ☐ | |
| 2.2 | Play an inner key and the matching note on a tuner or the outer keys (C3 = note 48). | Pitches agree. | ☐ | |
| 2.3 | Play each outer key (C3, C#3, D3, D#3, E3 and G#5, A5, A#5, B5, C6). | Each sounds; the lowest plays C3. Velocity works. **RECORD** which outer keys do not sound. | ☐ | |
| 2.4 | Hold a chord of six notes, then a seventh. | Six sound; the seventh steals the oldest. | ☐ | |
| 2.5 | Move the pitch wheel while holding a note. | Bends up to two semitones each way; returns to pitch when released, no drift. | ☐ | |
| 2.6 | Move the mod wheel, the four faders and any pedal. | Nothing happens (not used). | ☐ | |
| 2.7 | OCT+ three times, OCT- six times. | The shift stops at three either way. | ☐ | |

## 3. Sound and editing

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 3.1 | Turn K4 through 00 to 99 playing a chord. | Name changes on screen; each programme sounds different. Programme 00 and 50 are usable. | ☐ | |
| 3.2 | PARA. K5 row, K6 column, K7 value, K8 value x4. | Cell name (for example C0) and value change; the sound changes with them. | ☐ | |
| 3.3 | Change C0 (cutoff) from 0 to 127 while holding a note. | Brightness sweeps smoothly. | ☐ | |
| 3.4 | FX on a programme, listen. | Stereo chorus in and out. | ☐ | |
| 3.5 | GLOBE: K5 depth, K6 rate. | Chorus changes. | ☐ | |
| 3.6 | GLOBE again (DELAY page): K5 time, K6 feedback, K7 level. | Echoes; time steps OFF, 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4; changing K2 (tempo) changes the echo time. | ☐ | |
| 3.7 | Delay at a fast and a slow tempo (300 and 30 BPM). | No crash; the time halves if it would exceed about a second. | ☐ | |
| 3.8 | Play a long passage with the delay on and a big chord. | No crackling or drop-outs. | ☐ | |
| 3.9 | Edit a programme, leave the page, return to it. | The edit is kept until power-off or a load. | ☐ | |

## 4. Screen

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 4.1 | Visit every page: HOME, PARAM, SEQ, CHORUS, DELAY, SAVE, TOM (LEFT), STEP (RIGHT). | Each draws cleanly, no tearing or missing bands. | ☐ | |
| 4.2 | Play continuously while changing pages. | No audio glitches caused by screen redraws. | ☐ | |
| 4.3 | Do pad LEDs and the screen update together while drums play (section 8)? | Pad lights do not flicker or blank the screen. | ☐ | |

## 5. Linear sequencer

Use programme 00, tempo 120, sequence A, metronome on (ARP).

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 5.1 | Tap REC, wait for WAIT, play four notes, tap REC. | Header goes WAIT, REC, then OVERDUB; the loop plays straight away; the length rounds to a quarter note. | ☐ | |
| 5.2 | PLAY (stop), PLAY (start). | It stops and restarts from the top. | ☐ | |
| 5.3 | While playing, tap REC, press SCL, play notes, tap REC. | SCL moves to track 2 and shows TRACK 2; notes overdub onto it and sound with its programme. **This is the test that failed before; confirm overdub records.** | ☐ | |
| 5.4 | SEQ page: K3 selects a track, K4 sets its programme. | That track plays with the new programme. | ☐ | |
| 5.5 | GLOBE held + keys 1 to 6 while playing. | Track n mutes / unmutes. | ☐ | |
| 5.6 | GLOBE held + keys 1 to 6 while overdubbing. | Arms that track. | ☐ | |
| 5.7 | Stopped: REC held, keys 1 to 6. | That track erases. | ☐ | |
| 5.8 | GLOBE held + keys 7 to 10. | Selects sequence A to D. | ☐ | |
| 5.9 | REC held then PLAY on a sequence with notes. | Erases and waits to record a new first loop. | ☐ | |
| 5.10 | During overdub, REC held then PLAY. | Truncates the sequence at that point. | ☐ | |
| 5.11 | SEQ page K5 through 8, 16, 8T, 16T, HI-RES; record and play. | Recorded notes snap to the grid; HI-RES keeps exact timing and length. | ☐ | |
| 5.12 | Record into B, choose K6 target A, hold SEQ and tap REC. | "APPENDED"; playing A then includes B's notes. | ☐ | |
| 5.13 | Change tempo with K2 while playing. | Playback follows; each sequence remembers its own. | ☐ | |
| 5.14 | Fill the note pool (hold a repeated note in overdub for a long while). | MEMORY FULL appears; nothing crashes. | ☐ | |
| 5.15 | Hold a key across the loop end. | No stuck note after stop. | ☐ | |

## 6. MIDI (USB only on the SMK)

Connect the SMK to a computer or USB host. The SMK has no TRS MIDI.

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 6.1 | Send notes from the computer. | The synth plays; velocity works. | ☐ | |
| 6.2 | Play keys on the SMK with MIDI monitoring on the computer. | Note on / off arrive on channel 1 (OMNI) or the channel set on the SAVE page (K7). | ☐ | |
| 6.3 | Play the sequencer. | Its notes also arrive on the computer. | ☐ | |
| 6.4 | Send programme change 0 to 99 and above 99. | Selects the programme; above 99 ignored. | ☐ | |
| 6.5 | Send pitch bend, sustain (CC 64), all notes off (CC 123). | Bend ±2 semitones, sustain holds, all-notes-off silences MIDI notes. | ☐ | |
| 6.6 | SAVE page: set MIDI channel to 5 with K7; send notes on 5 and on 1. | Only channel 5 plays; set OMNI again afterwards. | ☐ | |
| 6.7 | Send MIDI clock at 100 BPM with START. | Header tempo turns amber at about 100; sequencer and the drum / step patterns start with it. | ☐ | |
| 6.8 | Send STOP; send CONTINUE. | Stops; CONTINUE restarts from the top. | ☐ | |
| 6.9 | Set sync to INTERNAL (SAVE page K8), send clock. | Clock is ignored. Reset to AUTO afterwards. | ☐ | |
| 6.10 | Drum and step patterns while the external clock runs. | They follow the external tempo and stay in time with the linear sequencer. | ☐ | |
| 6.11 | Stop the external clock while a drum or step pattern is running. | Decide and **RECORD** whether the patterns keep running, stop, or hang notes. | ☐ | |

## 7. Songs: save and load

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 7.1 | Record a short sequence, edit one programme, stop. Press BT. | SAVE page shows eight slots with note counts or EMPTY. | ☐ | |
| 7.2 | Press key 1 (F3), then BT again. | "SAVED" after a short pause (about a quarter of a second of silence). Slot 1 shows the note count. | ☐ | |
| 7.3 | Erase the sequence and reset the programme edit; BT, key 1, OCT+. | "LOADED": sequence and programme edit return. | ☐ | |
| 7.4 | Power off and on. | The last song comes back automatically. | ☐ | |
| 7.5 | Save different songs in slots 1, 2 and 8; load each. | Each restores its own content. | ☐ | |
| 7.6 | Try saving and loading while the sequencer runs. | "STOP FIRST" and nothing changes. | ☐ | |
| 7.7 | Try saving and loading while a drum or step pattern runs (sequencer stopped). | **RECORD** what happens: refused, works, or glitches. It should not hang or corrupt. | ☐ | |
| 7.8 | Load an empty slot. | "SLOT EMPTY". | ☐ | |
| 7.9 | On the SAVE page, press keys 1 to 8. | They pick slots and do not play notes. | ☐ | |
| 7.10 | Set K7 MIDI channel and K8 sync, leave the page, power-cycle. | Both settings are kept. | ☐ | |
| 7.11 | Save slot 1 with a 64-step step pattern and a full drum pattern (sections 8 and 9), power-cycle, check both after the start-up load. | Everything is back. Repeat with a manual load. | ☐ | |
| 7.12 | Make a very dense song (all steps on in all eight step patterns, many drum events) and save. | Either saves, or says "SONG TOO BIG" with nothing written. No crash. | ☐ | |

## 8. TOM drum machine (LEFT)

Tempo 120. Press LEFT. The screen should show TOM, the pattern number (00), STOP, bars 1, CORRECT 1/16 and eight sounds.

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 8.1 | Hit every pad once, top row then bottom row. Write down which physical pad plays which sound. | Top row: bass, snare, tom 1, tom 2, open hat, closed hat, crash, claps. Bottom row: the same, reversed. **RECORD** the physical left-to-right order and any pad that sounds wrong. | ☐ | |
| 8.2 | Hit a pad lightly and hard. | Volume follows touch. | ☐ | |
| 8.3 | Hit several pads quickly. | Up to four sounds play at once; a fifth cuts the oldest. No clicks. | ☐ | |
| 8.4 | Hit a pad, then turn K7 (tuning), K8 (volume) and K3 (pan). | The last-hit sound's tuning (0 to 31; 16 is original pitch), volume (0 to 7) and pan (L, C, R) change on screen and in the sound. | ☐ | |
| 8.5 | Pads light. | Top row amber, bottom row blue; the last-hit sound's pads brighter. | ☐ | |
| 8.6 | Tap REC. | Screen shows REC, the metronome clicks on every quarter (accent on the bar), pad lights go red for the selected sound. | ☐ | |
| 8.7 | Record a four-on-the-floor bass drum and a snare on 2 and 4, slightly off time. | Hits snap to the 1/16 grid. They loop after the bar. | ☐ | |
| 8.8 | Tap REC again. | Switches to PLAY; the metronome stops; the pattern keeps looping. | ☐ | |
| 8.9 | PLAY. | Stops; PLAY again starts from the top. | ☐ | |
| 8.10 | K6 error correct through 1/4 to 1/96; record hi-hats at each. | The grid coarsens / refines accordingly. | ☐ | |
| 8.11 | PRESETS (K4) to 2, 3, 4 bars; record across them. | Pattern length changes; shortening drops notes beyond the end. | ☐ | |
| 8.12 | K5 or OCT+ / OCT- to pattern 01, record something different, go back to 00. | Patterns are separate, 00 to 97. | ☐ | |
| 8.13 | NOTE REPEAT on (ERASE ON), record, hit the snare pad where a snare is. | That snare is removed; other sounds stay. Turn it off again. | ☐ | |
| 8.14 | FX on (IMPROV ON), record a clap. | The clap plays on some loops and not others. | ☐ | |
| 8.15 | ARP. | Metronome on / off (LED follows). | ☐ | |
| 8.16 | REC held then PLAY. | "PATTERN ERASED". | ☐ | |
| 8.17 | Change tempo with K2 while the pattern plays. | The drums follow. | ☐ | |
| 8.18 | Play synth keys while the drum pattern plays. | Both sound together. | ☐ | |
| 8.19 | Record 400 or more events (fast hi-hats across 8 bars, several patterns). | No crash. Screen may show nothing special when full; **RECORD** behaviour at the limit. | ☐ | |
| 8.20 | Sound quality: compare to your original samples. | Clean, no aliasing beyond what tuning causes; crash and hats tail out fully. | ☐ | |
| 8.21 | LEFT again. | Returns to HOME. Pads still play drums from any page. | ☐ | |

## 9. Step sequencer (RIGHT)

Tempo 120. Press RIGHT. The screen shows STEP, pattern 1, a 14-track grid (S1 to S6, D1 to D8), and the hints line.

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 9.1 | Track S1 selected (K3). Tap top-row pads 1, 3, 5, 7. | Those steps light amber on the pads and appear in the S1 row. The selected step has a frame. | ☐ | |
| 9.2 | Tap a lit pad. | It turns off. | ☐ | |
| 9.3 | PLAY. | A white playhead runs across the pads (light) and the grid; S1 plays its notes (default C4 on programme 00). | ☐ | |
| 9.4 | Tap a pad (step), then K6. | The step's note changes by one semitone; the note name on screen follows. | ☐ | |
| 9.5 | K7. | Velocity changes in steps of four; quieter and louder notes. | ☐ | |
| 9.6 | K8. | Gate longer or shorter; a long gate overlaps into the next note without sticking. | ☐ | |
| 9.7 | Tap a new step after editing one. | It starts with the values you last used on this track. | ☐ | |
| 9.8 | K5 to 32, 48, 64, back to 16. | Length changes; grid shows only active pages; the playhead wraps at the end. | ☐ | |
| 9.9 | SCL. | Steps to the next page of 16; pads now show steps 17 to 32, and so on, wrapping. | ☐ | |
| 9.10 | Select S1; the cursor on step 1; play keys. | Each key enters a note into the cursor step and moves to the next; on the last step it stays. The pattern plays them. | ☐ | |
| 9.11 | K4 (PRESETS) with a synth track selected. | The track's programme changes (two-digit number on screen) and the track sounds different. | ☐ | |
| 9.12 | Program S1, S2 and S3 with different programmes and a chord at step 1. | All three tracks play together; up to six tracks at once. | ☐ | |
| 9.13 | K3 to D2 (snare). Tap pads. | Steps light red; tapping a step plays the snare; PLAY plays the lane. | ☐ | |
| 9.14 | On a drum lane: K7. | Step velocity changes; the drum volume follows it. | ☐ | |
| 9.15 | Make a drum beat across D1, D2, D6 and a synth bassline. | They play in sync with each other. | ☐ | |
| 9.16 | NOTE REPEAT on a track. | "TRACK MUTED"; the track goes quiet and its row greys; again unmutes. | ☐ | |
| 9.17 | REC held then PLAY. | "TRACK CLEARED" for the selected track only. | ☐ | |
| 9.18 | OCT+ / OCT-. | Pattern 1 to 8; each has its own steps, length and mutes. | ☐ | |
| 9.19 | Change pattern while running. | It switches at once without stuck notes. | ☐ | |
| 9.20 | PLAY to stop while a long note is sounding. | The note ends. | ☐ | |
| 9.21 | Change tempo with K2 while running. | Follows; no stuck notes. | ☐ | |
| 9.22 | Run the step pattern and the linear sequencer together. | **RECORD** what you hear. They share the six synth voices, so expect clashes; it must not crash. | ☐ | |
| 9.23 | Run a 64-step pattern full of synth and drum steps. | No audio glitches or slow screen. | ☐ | |
| 9.24 | RIGHT again. | Returns to HOME. The pattern keeps running in the background. | ☐ | |
| 9.25 | Go to other pages while it runs; use keys to play live. | Keys play live on pages other than STEP and SAVE. | ☐ | |
| 9.26 | On the STEP page with a drum track selected, play keys. | Nothing (keys only enter notes for synth tracks). | ☐ | |

## 10. Stress and combinations

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 10.1 | Run a linear sequence with six tracks, a drum pattern, a step pattern, the delay on and play six notes live. | No crackle, stalls or resets. **RECORD** any drop-out. | ☐ | |
| 10.2 | The same with an external MIDI clock at 200 BPM. | Holds together. | ☐ | |
| 10.3 | Switch pages rapidly (PATCH, PARA, SEQ, GLOBE, LEFT, RIGHT, BT) while all of the above plays. | No crash; audio continues. | ☐ | |
| 10.4 | Twist every encoder and hammer every pad at once. | No crash, no stuck notes. | ☐ | |
| 10.5 | Leave everything running for 30 minutes. | No crash, drift in timing or stuck notes. | ☐ | |
| 10.6 | Save, power off in the middle of a save (try once, at your own risk). | The slot may be unlisted until saved again; the unit still starts. | ☐ | |

## 11. Going back

| ID | Steps | Expected | Result | Notes |
|---|---|---|---|---|
| 11.1 | Install M-Vave's stock package with their updater. | The unit returns to stock behaviour and its stock sounds. | ☐ | |
| 11.2 | Reinstall FM-MultiTrack. | It starts; saved songs may still be there (the store is kept under its own owner tag). | ☐ | |

---

## Reporting a problem

For each failure, tell me:

1. The test ID and what you did, in order.
2. What you expected and what happened (a photo of the screen helps).
3. Whether it happens every time, and whether it depends on tempo, the page, or what else is running.
4. For audio problems, whether it happened with the delay on, the drums playing or the step pattern running.

If a build does not start, hold **OCT-** at power-on for the USB rescue and reinstall.
