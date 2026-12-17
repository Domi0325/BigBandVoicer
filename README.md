# Big Band Voicer v0.2 – Fill Voices prototype

Experimental source, not compiled or tested in FL Studio. Separate VST3 identity (BbV2) and product name preserve v0.1.

Fill Voices (default on) fills unused channels with octave doublings of held notes, preferring lower octaves. Turning it off restores the original maximum-voices behavior. Drop modes are applied after filling. No range constraints, intelligent voice leading, or orchestration presets yet.

Build using the existing Windows GitHub Actions workflow. In FL Studio set MIDI Output Port to 10, and use the existing Patcher routing. Save a copy of the working Patcher before replacing the node with v0.2.

Test: maximum voices 4, first output channel 1, close mode. C4 E4 G4 should yield G4 E4 C4 G3 on channels 1–4. Release all keys: all channels must stop. Toggle Fill Voices off: only three channels should play. Test one and two notes, chord changes and drop modes.
