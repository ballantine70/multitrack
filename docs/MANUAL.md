# FM-MultiTrack User Manual

2026-12-06 · Matt Ballantine

## 1. Introduction

FM-MultiTrack turns the M-VAVE FM-1 into a six-voice synthesiser with a six-track sequencer, modelled on the Sequential Circuits Multi-Trak. It plays the 100 factory programmes of the original (Set A, numbered 00 to 99), adds a stereo chorus and a tempo-synced delay, and records loops of up to 1,600 notes across four sequences (A to D).

The firmware also provides USB-MIDI and TRS MIDI input, MIDI clock sync, eight song slots in flash, and an on-screen layout styled after the original panel. It is built on the Dinghy platform for the FM-1.

**You need:** an FM-1 with this firmware installed (section 8). A USB cable and a MIDI keyboard or computer are optional.

**Status:** this is a work in progress, tested on one unit. Sound values (filter cutoff, envelope times) have not been calibrated against an original Multi-Trak, so programmes are close but not identical.

## 2. The panel

The FM-1's printed labels are used as they are. Each control has one main job; modifiers (a button held while another is pressed) are listed after the table.

| Control | What it does |
|---|---|
| Keys (27, F3 to G5) | Play notes. On the SAVE page, the first eight keys pick a song slot. |
| MASTER | Output volume. |
| SELECT | Tempo in beats per minute (30 to 300). |
| ALGO | Chooses track 1 to 6 (shown on the SEQ page). |
| PRESET | Programme 00 to 99: the keyboard's, or the selected track's on the SEQ page. |
| KNOB 1 to 4 | Depend on the page: see section 3. |
| HOME | Home page. |
| EDIT | Parameter page. Press again to step through matrix rows A to D. |
| ENV | Parameter page, row C (filter). |
| LFO | Parameter page, row B (LFO and oscillator envelope). |
| FX | Chorus on or off for the current programme. |
| ARP | Metronome on or off. |
| SEQ | Sequencer page. Press again to step through sequences A to D. |
| PLAY | Start or stop the sequence. |
| REC | Record switch. |
| GLO | Chorus page (KNOB 1 depth, KNOB 2 rate). Press GLO again for the delay page: KNOB 1 time (OFF, 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4), KNOB 2 feedback, KNOB 3 level. The delay follows the tempo (or the external MIDI clock); the right-hand echo is at half the left-hand time. Time is halved if it would exceed about one second, and the delay is off at power-up. Held, GLO turns the keys into track and sequence switches. |
| SAVE | Song page: save and load. |
| OCT- / OCT+ | Keyboard octave, down or up by three at most. Press both to reset. On the SAVE page, OCT+ loads. |
| SCL | Track select. Each press steps to the next track (1 to 6) and shows it as TRACK n. While recording, that track becomes the only armed track. |

### Modifiers

- **REC held, then PLAY:** erase the sequence and record a new first loop on the selected track.
- **REC held, then keys 1 to 6** (stopped): erase that track.
- **GLO held, then keys 1 to 6:** arm a track while recording, mute it while playing.
- **GLO held, then keys 7 to 10:** select sequence A to D.
- **SEQ held, then REC:** append the current sequence to the one chosen with KNOB 2 on the SEQ page.
- **OCT- and OCT+ together:** octave back to zero.

## 3. Playing

Turn PRESET to choose a programme from 00 to 99; its name shows under the big red number. Play the keys, set the volume with MASTER, and shift the keyboard with OCT- and OCT+. Up to six notes sound at once, and a seventh takes the voice that has been playing longest. The keyboard is not velocity sensitive (notes play at a fixed velocity); MIDI notes use their own velocity.

### Screen pages

| Page | Header | Reached by | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|---|---|
| Home | PROGRAM | HOME | Cutoff | Resonance | Filter envelope amount | Amplifier release |
| Edit | PARAM | EDIT, ENV, LFO | Row (A to D) | Column (0 to 9) | Value | Value, four steps at a time |
| Sequencer | SEQ | SEQ | Autocorrect | Append-to sequence | not used | not used |
| Chorus | CHORUS | GLO | Depth | Rate | not used | not used |
| Save | SAVE | SAVE | not used | not used | MIDI channel | Sync |

The header always shows the sequencer state (STOP, PLAY, WAIT, REC or OVERDUB) and the tempo. The tempo turns amber when an external MIDI clock is leading.

### Home page

The home page shows the programme number, the CHORUS, UNISON and METRO indicators, the octave shift, the programme name, sequences A to D with the current one lit, six track keys, and four readouts for the knobs. Each track key shows its number and its programme.

## 4. Editing sounds

Every programme is a matrix of 41 values in four rows, A to D, with ten columns each (0 to 9), plus a chorus switch. Edits apply at once to the current programme.

1. Press EDIT. The PARAM page opens on row A. Press EDIT again to move down a row; ENV jumps to row C and LFO to row B.
2. Turn KNOB 1 to choose the row and KNOB 2 to choose the column. The page shows the cell name, such as C0, and its value.
3. Turn KNOB 3 to change the value by one, or KNOB 4 to change it by four.
4. Press FX to switch the chorus on or off for the programme. Chorus depth and rate are shared by all programmes and set on the GLO page.

On the home page, the four knobs reach the most-used values directly: cutoff (C0), resonance (C1), filter envelope amount (C4) and amplifier release (D9).

Edits are held in memory. They survive power-off only if you save them in a song (section 6). Loading a song replaces every edit.

### Parameter reference

Names follow the original matrix. See the Multi-Trak owner's manual for the sound each one shapes.

| Cell | Name | Range |
|---|---|---|
| A0 | Coarse tune | 0 to 48 |
| A1 | Fine tune | 0 to 31 |
| A2 | LFO to frequency | off, on |
| A3 | Sawtooth | off, on |
| A4 | Triangle | off, on |
| A5 | Pulse | off, on |
| A6 | Pulse width | 0 to 63 |
| A7 | Pulse width modulation | off, on |
| A8 | Glide | 0 to 15 |
| A9 | Noise | 0 to 31 |
| B0 | LFO frequency | 0 to 15 |
| B1 | LFO amount | 0 to 31 |
| B2 | LFO triangle | off, on |
| B3 | LFO square | off, on |
| B4 | Oscillator envelope amount | 0 to 15 |
| B5 | Oscillator envelope invert | off, on |
| B6 | Oscillator envelope attack | 0 to 31 |
| B7 | Oscillator envelope decay | 0 to 31 |
| B8 | Oscillator envelope sustain | 0 to 15 |
| B9 | Oscillator envelope release | 0 to 31 |
| C0 | Filter cutoff | 0 to 127 |
| C1 | Resonance | 0 to 63 |
| C2 | LFO to filter | off, on |
| C3 | Oscillator to filter | 0 to 63 |
| C4 | Filter envelope amount | 0 to 15 |
| C5 | Filter envelope invert | off, on |
| C6 | Filter envelope attack | 0 to 31 |
| C7 | Filter envelope decay | 0 to 31 |
| C8 | Filter envelope sustain | 0 to 15 |
| C9 | Filter envelope release | 0 to 31 |
| D0 | Keyboard tracking | 0 to 2 |
| D1 | Velocity to amplifier | 0 to 15 |
| D2 | Velocity to filter | 0 to 15 |
| D3 | Velocity to LFO | 0 to 15 |
| D4 | Unison | off, on |
| D5 | Volume | 0 to 15 |
| D6 | Amplifier attack | 0 to 31 |
| D7 | Amplifier decay | 0 to 31 |
| D8 | Amplifier sustain | 0 to 15 |
| D9 | Amplifier release | 0 to 31 |
| Chorus | Chorus (FX button) | off, on |

## 5. The sequencer

The sequencer has four sequences (A to D). Each holds up to six tracks, and all four share a pool of 1,600 notes. A sequence has one length, one tempo and a programme for each track. MEMORY FULL appears when the pool runs out.

### Recording a first loop

1. Stop the sequencer and choose an empty sequence: press SEQ, then SEQ again to step A to D (or hold GLO and press keys 7 to 10).
2. Choose a programme with PRESET and set the tempo with SELECT. ARP turns the metronome on or off.
3. Press SCL until TRACK shows the track you want (track 1 at start-up), then tap REC. The header shows WAIT, and the metronome clicks if it is on. To re-record a sequence that already has notes, hold REC and tap PLAY instead; that erases it first.
4. Play. Recording starts on your first note.
5. Tap REC to finish. The loop starts playing at once and the header shows OVERDUB.

The loop's length rounds up to a whole quarter note by default. Set KNOB 1 on the SEQ page to HI-RES to keep the exact length.

### Overdubbing

1. While in OVERDUB, press SCL to move recording to the next track, or hold GLO and press keys 1 to 6 to arm several tracks.
2. Play. Notes go onto the armed tracks, and each track sounds with its own programme (set on the SEQ page; track 1 takes the keyboard's programme when the first loop is recorded).
3. Tap REC to leave overdub. The loop carries on playing.
4. Tap PLAY to stop.

Hold REC and tap PLAY during overdub to truncate the sequence at that point.

### Tracks and sequences

- **Track programme:** on the SEQ page, choose a track with ALGO and set its programme with PRESET.
- **Mute:** while playing, hold GLO and press keys 1 to 6.
- **Erase a track:** stop, hold REC and press its key (1 to 6).
- **Autocorrect:** KNOB 1 on the SEQ page sets the timing grid for recorded notes: 8, 16, 8T, 16T or HI-RES.
- **Append:** choose a target sequence with KNOB 2 on the SEQ page, then hold SEQ and tap REC to append the current sequence to it.
- **Tempo:** SELECT sets it (30 to 300). Each sequence remembers its own.
- **Playing an empty sequence** does nothing.

### External clock

When a MIDI clock arrives over USB or the TRS jack, it takes over from the internal tempo. The header tempo turns amber, and the sequencer starts and stops with the master's START and STOP (section 7).

## 6. Songs and settings

A song is everything you have made: the programmes you changed, all four sequences with their notes, and the chorus and sequencer settings (not the delay). There are eight slots. The 100 factory programmes stay in the firmware, so a song stores only the ones that differ.

### Saving and loading

1. Stop the sequencer. Saving and loading are refused while it runs (the screen says STOP FIRST).
2. Press SAVE to open the SAVE page. The eight slots show their note counts, or EMPTY.
3. Press a key from 1 to 8 to choose a slot.
4. To save, press SAVE again. To load, press OCT+. Loading replaces your current edits and sequences.
5. Press HOME to leave.

A save pauses the sound for about a quarter of a second while the flash is erased. Saving over a slot replaces it with no undo.

On the SAVE page the keys do not play notes.

### At power-on

The last song you saved or loaded comes back when the FM-1 starts. The MIDI channel and sync setting come back too.

### Settings on the SAVE page

| Knob | Setting | Values |
|---|---|---|
| KNOB 3 | MIDI channel | OMNI, or 1 to 16 |
| KNOB 4 | Clock sync | AUTO, or INTERNAL |

Both are stored when you leave the page, or when you save a song.

### If a song will not load

The screen says LOAD FAILED when the stored data fails its check. SONG TOO BIG means the song, with every programme edited and a very full note pool, would not fit a slot; this should not happen in normal use. SAVE FAILED means the flash write did not succeed. Try again, and if it repeats, use another slot.

## 7. MIDI

MIDI works over USB (class compliant, no driver needed) and through the TRS MIDI IN jack. Output goes over USB only.

### Receiving

| Message | Effect |
|---|---|
| Note on, note off | Plays the keyboard voices, on every channel by default. Velocity is used. |
| Pitch bend | Plus or minus two semitones. |
| Programme change | Selects programme 0 to 99. Higher numbers are ignored. |
| Sustain pedal (CC 64) | Holds released notes while down. |
| All notes off (CC 120, 123) | Silences notes held from MIDI. |
| MIDI clock, start, continue, stop | Drives the sequencer (below). |

Channel messages obey the MIDI channel setting: OMNI listens on all 16 channels, and a number listens on that channel only. The mod wheel and volume (CC 7) are not used yet.

### Sending

Notes you play on the keys, and notes the sequencer plays, go out over USB on the chosen channel (channel 1 when set to OMNI). Notes received over MIDI are not sent back out. MIDI clock is not sent.

### Clock sync

With sync on AUTO, an incoming MIDI clock takes over from the internal tempo and the header tempo turns amber. START begins the sequence from its start, STOP stops it, and CONTINUE also starts from the top (there is no song position). While the master is stopped, the PLAY button does nothing until its START arrives. If the clock stops arriving, the internal tempo returns.

Set sync to INTERNAL on the SAVE page to ignore incoming clock and transport messages.

Recording while synced works, but timing is quantised to a 24th of a quarter note (about 20 ms at 120 BPM).

### Settings

The MIDI channel and sync setting are on the SAVE page (section 6).

## 8. Installing, updating and recovering

The firmware is a package file, `fm-multitrack.fwsc`, installed over USB. Keep a copy of a package you know works (for example, the one you are running now) before trying a new build.

### Installing a package

1. Connect the FM-1 to a computer by USB and switch it on.
2. Install with the Firmware Hub in a browser, or from a terminal: `python3 dinghy/tools/fm1_install.py fm-multitrack.fwsc` (needs the Python packages mido and python-rtmidi). Add `--info` to read the device first.
3. Wait for the update to finish. The FM-1 restarts into FM-MultiTrack.

FM-MultiTrack identifies itself to the installer as `FM-1_960`. Updates from one FM-MultiTrack build to the next go through the running firmware, with no button presses.

### If it will not start

Hold **OCT-** while switching on. The FM-1 enters the USB rescue: no sound, only the updater. Install a package as above. If the firmware crashes twice during start-up, the FM-1 enters the rescue by itself.

### Building from source

The source is at github.com/ballantine70/multitrack. `fw/README-dinghy.md` lists the tools needed (the JieLi compiler and SDK) and the command: `fw/build_dinghy.sh`. A second build, `fw/build_dinghy.sh --perf`, shows the audio render time on the screen, which is useful when changing the sound engine.

## 9. Troubleshooting and limitations

### Troubleshooting

| Symptom | What to try |
|---|---|
| STOP FIRST appears when saving or loading | Press PLAY to stop the sequencer, then try again. |
| PLAY does nothing | The sequence may be empty, or an external MIDI clock is present and its master is stopped. Set sync to INTERNAL on the SAVE page to ignore it. |
| MEMORY FULL | The 1,600-note pool is full. Erase a track (REC held, then keys 1 to 6) or a whole sequence. |
| MIDI notes do nothing | Check the MIDI channel on the SAVE page. OMNI receives all channels. |
| Keys are silent | You may be on the SAVE page, where the keys choose slots. Press HOME. |
| A click or short silence when saving | Normal: the flash erase stalls the audio for about a quarter of a second. |
| The FM-1 will not start | Hold OCT- while switching on for the USB rescue (section 8). |

### Not built yet

- A step sequencer.
- Clock output, mod wheel and MIDI volume (CC 7).
- Key velocity from the panel keys (they play at a fixed velocity).

### Known limitations

- **Sound values are not calibrated** against an original Multi-Trak: cutoff and envelope times are approximations.
- **Pitch** is about 0.7 cent sharp, because the FM-1's codec runs very slightly above 44.1 kHz.
- **Some programme values are doubtful**: the factory bank was transcribed from the handwritten sheets in the owner's manual, and nine programmes (14, 37, 46, 69, 76, 83, 86, 94 and 99) have cells that were hard to read.
- **Some parameter names** in section 4 are inferred from the original matrix layout; check them against the owner's manual where it matters.
- **Processor load:** at full polyphony the audio takes up to about 2.9 ms of each 5.8 ms block. That figure was measured before the delay was added.
- **Power cuts during a save** can leave the slot unlisted until it is saved again.
