# BBV Jazz v0.3.8a — Pianist Mode hotfix

A v0.3.8 eredeti forrására épül. A patch 4 fájlt cserél. Új GitHub ág
(v0.3.8a) a működő v0.3.8 ágból; a ZIP-ben lévő fájlokat azonos relatív
útvonalra kell feltölteni. A .github/workflows/build.yml változatlan.
A TEST VST3 új azonosítója BT8a, neve Big Band Voicer 038a TEST.
Az 1-TEST-side-by-side artifactot telepítsd.

FL: a működő Patcher másolatában csak a Voicert cseréld. A meglévő
MIDI-portokat, Bridge v4-et, Surface-et és SWAM beállításokat őrizd meg.
Lead fül: Independent Lead ON; Independent Voice Sustain ON;
Melody note = Pianist (top voice lock). Legato ON; Intelligent chord
detection ON (a Pianist mód önmagában is engedélyezi, hacsak nincs bypass).
Kezdő próba: Legato Overlap Tolerance 800 ms, Chord Detection Window 50 ms,
Minimum Notes for Chord 2. Ezek javasolt, nem kalibrált értékek.
Minden további beállítás egyezzen a v0.3.8-ban használtakkal.

A korábbi öt dallamstratégia megmaradt. Az új mód a felső tartott dallamot
nem engedi átadni egy új alsó hangnak. Az egyértelmű alsó akkordcsoport
harmónia, az elszigetelt, bizonytalan alsó hang a régi lead elengedéséig
vagy a tolerancia lejártáig várhat. Ereszkedő átfedésben az új lead a
korábbi felső hang elengedésekor indulhat; nem garantálható egyszerre a
szigorú felsőhang-szabály és az azonnali ereszkedő váltás egy MIDI-csatornán.
A teljesen azonos MIDI-eseménysor két szándéka nem különböztethető meg.
A hiba valódi MIDI-felvétele nem állt rendelkezésre; a tesztesetek
szintetikus reprodukciók. Az eredeti FL/SWAM reprodukció még szükséges.

Helyben futtatott tesztek (g++ C++17 -O2):
- LeadDetectTests: 39 634 721 ellenőrzés, 0 hiba.
- VoiceEngineTests: 28 301 726 ellenőrzés, 0 hiba.
- OrganicMotorTests: 25 250 442 ellenőrzés, 0 hiba.
- JazzAttackTests: sikeres.
- Bridge: 10/10; routing contract: 8 szekció, 42 CC.
Windows/JUCE VST3 build, FL Studio, SWAM és teljes JUCE regresszió nem futott.
A hangmotor, Dynamics, OrganicMotor, routing contract és Bridge forrása
nem változott. A meglévő teszt workflow futtatja a kibővített LeadDetectTests-et.
