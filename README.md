# Big Band Voicer v0.3.5a - seven-player routing, independent sustain and lead
Adds eight sax sections, 42 CCs, independent voice sustain and independent lead.
All new features are off by default; with ATTB and both features off the v0.3.4
code path runs unchanged. Not yet built on Windows or tested in FL Studio.
- Report and known limits (Hungarian): OVERNIGHT_REPORT.md
- Build, install, FL checklist, rollback (Hungarian): FL_TESZT_UTMUTATO.md
- Tests: tests/run_linux.sh [path to a JUCE 8.0.6 checkout]
- `-DBBV_SIDE_BY_SIDE=ON` builds a separate TEST identity next to the working plugin.

# Big Band Voicer v0.3.4 – Jazz Adaptive Attack (experimental source)
Based on the uploaded BigBandVoicer-0.3.3.zip. This is stage 1 of the performance engine.
The VST3 manufacturer code, plugin code and PRODUCT_NAME are unchanged intentionally
(the host may still display “v0.3.3 Organic CC”). CMake project version is 0.3.4.
Back up the working VST3 and FLP before installing; use a separate test project.
Do not install two builds with the same plugin identity concurrently.

## New controls (all appended to the existing parameter layout)
- Jazz adaptive attack (Vel. Hard): OFF by default; active only for four-voice configuration,
  supported jazz presets and nonzero strength.
- Adaptive attack strength: blends original incoming velocity with calibrated attack mapping.
- Soft-context velocity outlier protection: rolling 12 input event-group averages; after four
  groups, compresses upper outliers in a soft/medium context. Not an intent classifier.
- Per-player adaptive attack switch and attack time multiplier: 0.5–1.5, default 1.
- New presets appended: Cool Jazz, Fast Swing, Modern Big Band. Prior preset indices preserved;
  host automation that stores normalized preset selection may need verification.

## Calibration and assumptions
JazzAttack.h contains separate instrument profiles and the measured Alto 0 Flat Vel. Hard,
Attack Start 2 velocity-to-RMS-rise curve. Tenor and baritone inherit the Alto curve unchanged
as an explicit unvalidated estimate. Instrument trim is not a measured correction.
Jazz style attack ranges are provisional musical choices informed by the research,
not established statistical style constants or orchestra-specific measurements.
Solo is defined as exactly one sounding desired voice; otherwise ensemble.
The current engine changes only velocities on newly started notes; unchanged notes stay held.
No added note delay, note length, CC, pitch bend, expression or articulation commands.
The existing Organic.h and 24 CC timer/bridge remain unchanged.
The historic Organic rate normalization is not verified against actual SWAM range;
the next stage must verify that before applying new calibrated CC profiles.
Old pitch humanizer is not redesigned; leave it off for comparison.
The offline loopMIDI automation path is unchanged and is not proven sample accurate.

## FL Studio test
1. Create a separate branch v0.3.4 and upload contents at repository root, including .github/workflows.
2. Run the existing Windows VST3 workflow; it now also builds and runs JazzAttackTests.
3. Back up the installed VST3 bundle, close FL, replace bundle, reopen and rescan if necessary.
4. Open a copy of the stable FL project / Patcher. Keep note output port 10, bigband
   input port 50 and the existing Python Bridge v3 unchanged.
5. For controlled attack comparison set the saxes to Vel. Hard, Attack Start 2.
   Keep the same manual Expression. Turn Organic and pitch humanizer OFF temporarily
   to isolate the new function. Do not overwrite the stable preset.
6. Verify existing routing with Jazz adaptive attack OFF.
7. Turn it ON, strength 1, all player trims 1. Compare same MIDI phrase with
   Jazz Ballad and Fast Swing. Then use strength 0.7 and try isolated hard accents.
8. Test held common tones and Lead mode. Restore Organic and confirm all 24 CCs still work.
9. Use the per-player OFF switch or disable the feature to compare with legacy behavior.

## Build and verification limits
The new standalone C++ unit test was compiled and run successfully with g++ C++17.
Full JUCE/Windows VST3 compilation and FL Studio host regression have NOT been performed here.
Source code is not an installed binary. The included historical research JSON files record
prior analyses; they were not re-derived from all audio in this implementation turn.
Next steps: calibrated CC depth/rate and dynamic pitch, release/attack-start routing,
sample-clock MIDI scheduling, explicit articulation commands and keyswitches.
No new bridge or Patcher wiring in this stage.

## Previous documentation (historical)
# v0.3.2.2 Direct MIDI Test

Windows diagnostic: create a loopMIDI port named `bigband` before enabling CC20 TEST. The plugin opens that exact device (case insensitive), retrying once per second if unavailable. A message-thread timer sends only channel 1 CC20, a 3-second triangle sweep, even with transport stopped while the host services timers. No notes are sent to loopMIDI. Disable the test to close the device. If the device is recreated, toggle the test off/on. Use only one test instance.

FL MIDI settings: bigband input enabled, generic controller, port 50; output unassigned. Keep Voicer wrapper output 10 and existing note routing. Link the Surface test fader to port 50/channel 1/CC20. Check loopMIDI total data first. No preset-driven external CC automation yet. No device selector in this diagnostic; exact port name chosen to match current setup. Windows build and host test required.

# Big Band Voicer v0.3 – Smart Voice Leading
Experimental source based on v0.2. Separate VST3 identity BbV3. Build using the included Windows GitHub Actions workflow. Not compiled or tested in FL Studio here.

Keep a copy of the v0.2 Patcher. Set MIDI output port 10 on the new plugin. Channels 1–4: Alto, Tenor 1, Tenor 2, Baritone. Maximum voices 4, first output channel 1.

Smart Voice Leading searches assignments for up to six voices, favouring retained notes and small movements; it can change voice order relative to strict Drop voicing. Disable for strict ranked assignment. Sax Range Protection uses conservative concert MIDI ranges 49–80, 44–75, 44–75, 36–67, only with maximum voices 4. Octave correction may cause crossings or doublings. Legato Mode sends new note-on before old note-off at the same sample; actual legato depends on SWAM settings. Lead mode routes a single held note to the selected voice, bypassing Fill Voices; selector is relative to first output channel. Two or more notes restore harmony. Input notes at different sample positions are processed separately, so rolled chords may cause intermediate voicings. No sustain-pedal note holding added.

Tests in FL: close mode, play C4 E4 G4; change E4 to F4 while retaining C4/G4. Check unchanged channel/pitch pairs do not retrigger. Test high chords with range protection on/off. Test lead voice 4, one note then chord, release all keys. Test legato on/off and all drop modes. Check expression and vibrato automation remain functional. Disable Smart and Range for original ranked voicing; disable Legato for original note ordering.

## v0.3.1 arrangement engine
Arrangement: Manual / legacy restores v0.3 assignment; Classic sax, Soul / Motown and Open gospel use fixed ranked pitch classes with octave optimisation for four active parts. Soul favours tighter gaps; Gospel permits wider gaps and encourages lower separation. Lead stays at the played top pitch unless range protection requires octave correction. Range Protection is optional. Smart Voice Leading controls movement cost. Existing Drop modes still define the seed. These are spacing heuristics, not chord recognition or full big-band orchestration; no missing chord tones are invented. For best results play four distinct chord tones. More than four input notes still select the highest four as in v0.3. Include Arranger.h alongside Plugin.cpp. New plugin ID allows side-by-side installation. Windows/FL/SWAM integration requires testing.

## v0.3.2 experimental partial build
Separate plugin ID Bb32. Existing arrangement engine retained. Lead two-note overlap tolerance and optional pitch-wheel humanizer with 20 heuristic presets. Pitch humanizer defaults OFF; expression remains untouched. Match receiver pitch bend range and disable other pitch automation / SWAM vibrato when testing to avoid conflicts. Pitch modulation updated once per audio block; not sample-accurate. Research JSON included as reference; 5.25 Hz candidate median informs defaults, orchestra presets are estimates, not measured orchestra profiles. Generic JUCE editor retained. No timing humanization, custom tabs, automatic CC mapping, virtual breath, chord-aware tuning, A/B or per-player editor yet. Standalone performance math smoke test passed; full JUCE build and FL/SWAM testing not performed. Test lead overlap, sustained dyads, note releases, pitch routing and host state before use.

## v0.3.2.1 CC diagnostic
Enable CC20 TEST in the generic editor. Sends a 0–127–0 triangle every three seconds on the first output MIDI channel, even without notes while the host processes blocks. OFF stops sending and leaves the receiver at its last value. Keep pitch humanizer off during testing. CC20 is a proposed mapping, not a SWAM default. FL Surface internal MIDI linking is unverified. Separate VST3 identity. No AUTO CC mode yet. Windows build and host testing required.

## v0.3.3 Organic CC preview
Enable Organic CC automation, disable CC20 TEST. The direct bigband device sends channel 1 CC20–43, parameter-major order (Alto, Tenor 1, Tenor 2, Bari). Depth and rate enabled by default; other groups opt-in. Min/max are normalized Surface limits, not physical units. Presets are heuristic; native SWAM mapping must be calibrated. Expression is untouched. Organic mode disables legacy generated pitch bend. Test mode takes precedence. Disable a group to stop sending it (last value remains). Use only one active Voicer instance per loopMIDI port. Generic editor retained; six-tab UI, per-player range editing, device selection and individual test buttons are not implemented. Windows build and FL integration not verified.
