# Indítás (Dominik)
1. ZIP teljes kibontása külön mappába, például C:\Projects\BigBandVoicer-Jazz. Ne a működő Patcher vagy a VST3 telepítési mappájába.
2. Claude Code-ban ezt a projektmappát nyisd meg, a másik két projekt mappáját ne használd.
3. Küldd el neki az alábbi indító promptot (a fájlok a mappában vannak):

Olvasd el a CLAUDE.md fájlt és a handoff/START_HERE.md dokumentumot, majd az összes hivatkozott specifikációt. A Big Band Voicer Jazz Edition v0.3.4 működő forráskódjára építve csak a v0.3.5a mérföldkövet valósítsd meg: 7 fizikai SWAM hangszer, 8 szekciókonfiguráció, 42 CC, független szólamkitartás és lead. Őrizd meg a régi négyhangszeres működést és a stabil 24 CC-t. Először készíts helyi állapotfelmérést és futtasd a meglévő teszteket, utána implementálj és tesztelj. Ne módosíts másik projektet, globális FL/Arturia beállítást, telepített VST3-at vagy távoli repót. A végén adj magyar nyelvű változáslistát, tényleges teszteredményeket, buildet ha lefordítható és pontos FL ellenőrzőlépéseket. Csak az első mérföldkő után állj meg ellenőrzésre.

4. Az első eredményt / reportot másold vissza ide; közösen ellenőrizzük.
A Patcherben most ne változtass semmit. Az új MIDI-csatornák/CC-k még nincsenek működésre igazolva.
