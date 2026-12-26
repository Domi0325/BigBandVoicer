# Changelog

## v0.3.8 - Organic Performance Engine 2.0
- New engine next to the old one ("Organic engine": Legacy / Organic 2.0; Legacy is the default). Same 42 CCs, same Bridge v4, same Surface names.
- Every value is a continuous seeded curve plus musical context, low-passed in time. Minimum and maximum are hard limits in controller steps. Independent of the audio buffer size.
- Per parameter: automation on/off, minimum, maximum, variation speed, smoothing, intensity, expression dependency (-1..1). Vibrato depth also has its value at lowest and highest expression and a curve.
- Breath noise and vibrato rate drift slowly; vibrato depth opens after the onset and with the phrase; growl is an event on heated notes only; key noise changes only with key actions.
- Players are partly independent, partly coupled. Seed 0 = new every time, 1-9999 = reproducible from the moment automation starts.
- Hysteresis and a minimum pause limit traffic: 115 instead of 201 messages/s for six saxophones in the test ballad.
- Expression input is selectable and shown live. If nothing arrives, a fixed value is used and the strip says so.
- Limits: CCs are sent by a 60 Hz timer through loopMIDI, not sample-accurate and not guaranteed in an offline render. Key noise reaches SWAM after the attack that caused it and colours the following ones. All shapes and defaults are provisional.

## v0.3.7 - Selectable lead and intelligent chord detection
- Lead instrument by name (Soprano 1 ... Baritone 1), separate from how the melody note is found. An instrument that is not in the section is replaced by its closest relative; the strip says so.
- Melody note: Highest, Lowest, Intelligent, Keyboard split (either side), Separate MIDI channel. With a separate channel lead and chord may hold the same pitch.
- Chord detection: overlap tolerance 0-1000 ms, chord window 0-150 ms, minimum notes 2-6. Off = exact v0.3.5a rules.
- Harmony position: Auto / Above / Below / Around lead, best effort inside each instrument's range. Applied when harmony is struck; a held chord never moves because the lead moves.

### Resolution rules (chord detection on)
1. A lead strike is never delayed, and a timer never moves the lead.
2. Keys within the chord window form a chord when they start from rest, are within 15 ms, or are at least three.
3. Outside the window a new key is melody. The previous one stays silent in reserve; only after the tolerance can it become harmony.
4. Over a held chord every key above its top tone is melody, upward or downward.
5. A key close to a chord tone that was just let go takes that tone's place.
6. A key among the chord tones under a held lead is undecided: if the lead ends first it was the melody, otherwise it joins the chord after the chord window (default 50 ms, not the tolerance). If the lead still ends within the tolerance, the key is handed back to the melody.

### Known ambiguous cases
- A chord rolled more slowly than the window sounds as melody first.
- Two notes of a very fast run from rest inside the window start the ensemble.
- With a rolled chord the lead briefly follows the rising notes. "Chord settle" does not delay the lead in this mode.
- Rule 6 can touch one accompaniment voice briefly in a crossing legato with a long overlap.
- "Intelligent" is a scoring heuristic (top voice 30, bottom 10, near the last melody note up to 24, clear accent 14), NOT an arranging rule.

## v0.3.6 - Lead / Ensemble performance separation
- Separate intensity, velocity scaling, velocity range and attack time for the lead and for the ensemble. Works in the v0.3.4 path and in the section engine.
- Attack is computed as a rise time on the measured SWAM Alto "Vel. Hard" curve, then converted to velocity. Velocity is not treated as loudness.
- Eight loadable starting points. "Ensemble: Jazz Ballad" maps the playing range into velocity 20-52 (about 106-31 ms rise). PROVISIONAL until a listening test; the lead is not touched.
- Limits: only Alto 1 was measured, the others inherit its curve. Nothing below velocity 20 was measured. Adaptive attack and dynamics add up when both are on.
- Lead means the selected lead voice, also while independent lead is off.

## v0.3.5b - Bypass and A/B
- Full MIDI bypass: input leaves unchanged; no voicing, no organic CC, no CC test. Held keys are handed over in both directions, controllers are brought level on return.
- Performance bypass: voicing stays, generated attack, organic CC and humanizer stop. CCs hold their last value, the Surface stays free for manual use.
- Six module bypasses that override a module without changing its settings.
- A/B: complete parameter snapshots, copy both ways, stored with the project. A switch reaches the audio thread as one step, never as a mixture.
- Copy/Paste settings as text between differently named builds.
- Tabbed editor with live diagnostics.
- Fixed: the CC test kept running under host bypass.
- Not in a snapshot on purpose: Full MIDI bypass, CC test, CC test target.
