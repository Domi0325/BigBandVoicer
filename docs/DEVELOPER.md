# Developer notes

| File | Role | JUCE |
|---|---|---|
| SectionRouting.h | players, channels, sections, CC numbers, ranges, lead stand-ins | no |
| VoiceEngine.h | key ownership, lead rules, chord detection, voicing, note lifecycle | no |
| JazzAttack.h, Dynamics.h | measured attack curve, adaptive attack, lead/ensemble dynamics | no |
| Organic.h / OrganicMotor.h | legacy / 2.0 CC automation | no |
| Plugin.cpp | parameters, block processing, bypass, A/B, state, CC output | yes |
| VoicerEditor.h | tabs, A/B, diagnostics | yes |

## Invariants
1. Parameters are only appended. IDs, ranges, defaults, host-visible names and choice order never change.
2. With all features newer than X off, output is byte-identical to X. Golden tests exist for v0.3.4 and v0.3.5a.
3. Note channel = PlayerID + 1; CC numbers come from ccFor(). tests/check_contract.py compares them with ROUTING_CONTRACT.json.
4. A voice whose source key is held and selected is never touched. Only exception: commonToneExceptions().
5. The audio thread reads parameters through raw() (one coherent copy per block), never directly; no allocation in the engine.
6. The OS MIDI port is used on the message thread only.
7. The working identity is PKey/BbO3. Each milestone has its own TEST identity: 035a BbT5, 035b BbTb, 036 BbT6, 037 BbT7, 038 BbT8. Never reuse one.
8. Every parameter must appear in editorPages(); a test fails otherwise.

## Testing
`tests/run_linux.sh` runs the JUCE-free tests, `tests/run_linux.sh <JUCE 8.0.6 path>` everything. The golden comparison needs the tags v0.3.4-baseline and release-v0.3.5a (in the delivered git bundle).
