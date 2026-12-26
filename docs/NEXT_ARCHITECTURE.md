# Prepared architecture for v0.3.9 - v0.4.2
Design only. Nothing below is implemented; names are proposals.

## Common rule
New modules are JUCE-free headers with their own pure tests. Data flows one way:

    keys -> VoiceEngine (roles) -> ChordRecognizer -> KeyTracker -> Arranger -> voices -> Dynamics -> MusicianProfile -> output

Until the Arranger is on, recognition and key detection only inform the display and never change a note.

## v0.3.9 Virtual Musicians
- `MusicianProfile` per PlayerID: attack multiplier, vibrato depth/rate/onset offsets, intonation in cents, timing bias, seed. Neutral profile = identity.
- Hooks that exist: `applyDynamics(player, ...)` (attack), `OrganicMotor::Player::personality` (becomes a profile value), `Performance::bend()` (intonation; must not fight the player's own pitch bend).
- Timing needs new code: a live plugin can only delay. Either non-negative delays per player, or a reported latency with bias around it. Default 0. Note offs must keep their order and must not be delayed past the next on.
- Adaptation to slow / fast / lyrical / rhythmic playing: one slow-moving context value from strike distance and note length, with hysteresis; can be switched off.

## v0.4.0 Chord Recognition
- Input: held harmony keys, lead key and lowest key from `VoiceEngine` (`role()`, `inputMask()`), at each committed chord.
- Output: `ChordGuess { root, quality, extensions, alterations, bass, confidence }`, best three. Template scoring on 12-bit pitch-class sets, with explicit penalties for missing root, third or seventh.
- Ambiguity is shown, not hidden: C6 and Am7 are the same pitch classes; the bass note and the previous chord only shift the confidence.
- Shown in the diagnostic strip first.

## v0.4.1 Key Detection
- `KeyTracker { tonic, mode, confidence, source: auto | manual | keyswitch }`. Auto mode uses a decaying pitch-class histogram plus recognised chords, with hysteresis against flicker.
- Keyswitches: configurable low range, taken out of the input before `VoiceEngine::noteOn`, so they never sound or join a chord. Same-sample order: keyswitch first, then notes. A held keyswitch must survive bypass and state recall.
- Default: a change applies from the next committed chord; option: at once (forces a new voicing).

## v0.4.2 Jazz Arrangement Engine
- Replaces `VoiceEngine::voicing()` behind a switch: `(harmony keys, lead pitch, ChordGuess, KeyTracker, seats, previous voicing) -> one target per seat`. Assignment, sustain ownership and lifecycle stay as they are.
- Strict Mode: only pitch classes of held keys. Can be enforced and tested as an invariant.
- Jazz Mode: may add extensions; each added note carries the rule and source that allowed it. Low confidence falls back to Strict.
- Today four keys already give up to six voices, but by octave doubling ("Fill Voices"), not by arranging.

### Sources to work from
Bibliographic data checked in catalogues on 2026-12-26. **The books themselves were not available, no rule has been taken from them, and none is claimed here.** Each implemented rule must later cite book and page.

| Source | Checked | Expected use |
|---|---|---|
| Rayburn Wright, *Inside the Score*, Kendor Music, 1982. Analyses eight charts by Sammy Nestico, Thad Jones and Bob Brookmeyer | https://discover.library.unt.edu/catalog/b6075829 | how real sax sections are voiced |
| Sammy Nestico, *The Complete Arranger*, Kendor Music, 1993, later revised editions | https://jazztheory.ssac.carleton.ca/view.php?id=413 , https://lib.ecu.edu/catalog-preview/catalog/4460886 | section writing, ranges, doubling |
| Bill Dobbins, *Jazz Arranging and Composing: A Linear Approach*, Advance Music. Chapters on writing for two to five horns | https://catalogosiidca.csuca.org/Record/CR.UNA01000288564/TOC | voice leading, two- to five-part writing |
| Dick Lowell and Ken Pullig, *Arranging for Large Jazz Ensemble*, Berklee Press, 2003. Contents list a chapter on spread voicings | https://lib.ecu.edu/catalog-preview/catalog/921358 , https://www.groove3.com/books/Arranging-for-Large-Jazz-Ensemble | spreads, concerted writing |

Still to be sourced with page numbers: four-way close, drop 2, drop 2 & 4, guide-tone voicing, low interval limits. The existing "Drop" modes are v0.3.4 behaviour, not checked against these books.
