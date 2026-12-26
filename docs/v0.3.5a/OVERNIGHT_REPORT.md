# Big Band Voicer Jazz Edition: v0.3.5a fejlesztési és tesztelési jelentés

2026. december 26.

## Összefoglaló

A v0.3.5a forráskódja elkészült, és minden Linux alatt futtatható teszten átment.
**Windows-build és FL Studio-teszt még nem volt.** Ezekhez a te közreműködésed kell, a lépések az `FL_TESZT_UTMUTATO.md` fájlban vannak.

| Terület | Állapot |
|---|---|
| 7 fizikai hangszer, 8 szekciókonfiguráció | Kész, tesztelve |
| 42 automatikus CC (CC20–61) | Kész, szimulált FL-környezetben tesztelve |
| Független szólamkitartás és független lead | Kész, tesztelve, külön kapcsolhatók |
| v0.3.4 működésének megőrzése | A kimenet bájtra azonos 1500 véletlen próbában |
| Windows VST3 | **Nincs lefordítva.** A GitHub-workflow készen áll |
| FL Studio, SWAM, VFX Color Mapper | **Nincs kipróbálva** |

Nem nyúltam a GitHub-repóhoz, az FL Studio-beállításaidhoz, az Arturia-konfigurációhoz és a másik két projektedhez. Minden egy elkülönített munkamappában készült.

## Mit nyersz vele?

Azonos próba mindkét változattal: kitartott G4–E4–C4–G3 akkord, fölötte nyolchangos legato dallam, 20 ms átfedéssel. A táblázat az újraindított hangokat mutatja (alapértelmezett „Classic sax" hangszerelés).

| | Alt (dallam) | Tenor 1 | Tenor 2 | Bariton |
|---|---|---|---|---|
| v0.3.4 | 8 | 16 | 16 | 16 |
| v0.3.5a, lead és kitartás bekapcsolva | 8 | **0** | **0** | **0** |

## Új beállítások

Minden új funkció **alapból kikapcsolva** van, ezért a régi projekt ugyanúgy szól, amíg nem kapcsolsz be valamit.

| Beállítás a pluginban | Alapérték | Mire való |
|---|---|---|
| Sax section | ATTB | A 8 konfiguráció |
| Independent voice sustain | ki | A változatlan szólam nem indul újra |
| Independent lead (highest held note) | ki | A dallam nem mozdítja a kíséretet |
| Independent lead overlap tolerance ms | 60 | Meddig számít egy átfedés dallamnak |
| Chord settle ms | 0 | Szétcsúszott akkordok összevárása. Az akkordot ennyivel késlelteti, a leadet kitartott akkord fölött nem |
| Repeated note re-attacks | be | Az újra leütött azonos hang újraindul |
| Soprano range low / high (ESTIMATE) | 56 / 87 | A szoprán becsült hangterjedelme |
| Alto 2, Alto 3, Soprano adaptive attack és time multiplier | be / 1.0 | Hangszerenkénti attack |
| CC TEST target | CC20 | Melyik CC-t mozgassa a teszt; az utolsó elem mind a 42-n végigmegy |

A lead hangszerét a meglévő „Lead voice (1-16)" választja ki. Az 1 a szekció legfelső hangszere.

A plugin tetején új állapotsáv mutatja az aktív szekciót, hangszerenként a csatornát és a szóló hangot, a leadet, valamint a bigband port állapotát.

## Hogyan működik?

**Kitartás.** Minden hangszer külön nyilvántartja, melyik lenyomott billentyűhöz tartozik a hangja. Amíg azt tartod, a hangszer nem kap új NoteOn vagy NoteOff üzenetet, és a vibrátója sem indul újra.

**Lead.**
- A legmagasabb új hang lesz a lead, a többi a kíséret.
- Ha a dallam átfed, az új hang azonnal szól, a régi elengedése nem szakítja meg.
- Ha a teljes akkord szól, és a lead éppen szünetel, a kíséret alá lépő dallamhang is a leadhez kerül.
- 35 ms-on belül leütött hangok egy akkordnak számítanak.
- A billentyűzet-osztás és a külön MIDI-csatorna logikája a motorban már működik és tesztelt, de a felületen még nincs kapcsolója.

**Konfigurációváltás.**
- A távozó hangszerek hangja azonnal lezárul.
- A maradók megtartják a hangjukat, ha a szerepük engedi.
- Az újonnan belépők az első hangjuk előtt megkapják az utolsó Expression-, moduláció- és pitch bend-értéket, különben némák vagy hamisak lehetnének.

## Teszteredmények

Parancs: `tests/run_linux.sh <JUCE 8.0.6 mappa>`, kilépési kód: **0**. Környezet: Ubuntu 24.04, g++ 13.3, JUCE 8.0.6.

| Tesztcsoport | Eredmény |
|---|---|
| Eredeti v0.3.4 attack-teszt, változatlan fájl | Sikeres, egyezik az alapjelentéssel |
| Routing: 8 konfiguráció és 42 CC a szerződéssel szemben | Sikeres |
| Bridge v4 szimulált FL-ben | 10/10 sikeres |
| Szólammotor | 28 304 087 ellenőrzés, 0 hiba |
| Szólammotor memória- és viselkedéshiba-keresővel | 28 304 087 ellenőrzés, 0 hiba |
| Régi és új plugin összevetése, 1500 véletlen próba | 2 159 089 kimeneti sor, **bájtra azonos** |
| Teljes plugin valódi JUCE-ban | 7 002 621 ellenőrzés, 0 hiba |

Az ellenőrzések nagy száma főleg véletlen próbákból adódik: minden hangeseménynél több feltételt vizsgálok.

A kért területek lefedettsége:
- **Konfigurációváltás:** mind a 64 váltás szóló akkord közben, a lead és a kitartás minden kapcsolásával.
- **42 CC:** mindegyik csak a saját vezérlőjét írja. Hallgató hangszer nem kap CC-t. Hiányzó vagy kétértelmű címkére a Bridge nem ír.
- **Lead:** emelkedő és ereszkedő átfedés, ismételt hang, szünet, keresztezés, közben akkordváltás; mind a 8 konfigurációban, minden lead-hangszerrel.
- **Beragadt hang elleni védelem:** 4000 motor- és 3000 plugin-próba menet közbeni átállításokkal, pánik, bypass, újraindítás, állapot-visszatöltés.
- **Blokkméret-függetlenség:** azonos kimenet 64, 256, 512, 1 vagy 33, valamint véletlen blokkmérettel, 44,1 és 48 kHz-en.
- **Sebesség:** átlag 0,01 ms, legrosszabb 0,33 ms egy szándékosan túlterhelt, 1,33 ms-os blokkban.

A TEST-változat Linux alatt teljes VST3-ként lefordult és betöltődött. A normál névvel a Linux-build utolsó lépése, a leírófájl készítése elakad a terméknévben lévő pontokon. Ez a v0.3.4 óta használt név, a kompatibilitás miatt nem írtam át.

### A tesztek által talált és javított hibák
1. Fill Voices mellett a motor néha az eredeti szólamot mozdította el az oktávkettőzés helyett.
2. Ha a funkciók kikapcsolása és egy billentyű elengedése ugyanabba a blokkba esett, a hang beragadhatott. Külön regressziós tesztet kapott.
3. Az akkord-összevárásnál rövidebb hang nulla hosszúságú lett volna. Most megtartja a lejátszott hosszát.

Mindhárom az új kódban volt, a v0.3.4-et nem érintette.

## Önállóan meghozott döntések
Mindegyik visszafordítható.

1. **Két külön build készül.** A TEST-változat saját nevet és azonosítót kap, így a működő plugin mellé telepíthető. Az UPGRADE-változat a v0.3.4 azonosítóját viszi tovább, és **lecseréli** azt.
2. **Kitartott hang elsőbbsége.** Ha egy új legfelső hangot egyik szabad hangszer sem ér el, a legközelebbi alkalmas hangszer átveszi. Ez az egyetlen kivétel a kitartás alól, az állapotsáv számolja.
3. **Fill Voices kitartással.** Oktávkettőzés csak billentyű leütésekor indul, elengedéskor soha.
4. **Több billentyű, mint hangszer.** Az új hang a hozzá legközelebbi kitartott hang helyére lép; ha elengeded, a régi visszatér.
5. **Host-bypass.** A saját hangjait lezárja, a bejövő MIDI-t változatlanul átengedi, és nem küld automatikus CC-t. Ez a régi ATTB-módra is érvényes, ott korábban hang ragadhatott be.
6. **Külön Bridge-fájl.** A v4 új fájl, a v3 bájtra változatlan maradt.

## Ismert korlátok

- **Ereszkedő legato:** ha az új, mélyebb dallamhangot a régi elengedése előtt ütöd le, az új csak az elengedéskor szólal meg. Ez a „legmagasabb hang" szabály következménye. Zongoratekercsben elkerülhető, ha nincs átfedés.
- **Kitartott lead alatt hozzáadott akkordhang** legfeljebb 60 ms késéssel lép be. Ennyi idő kell, hogy a motor eldöntse, dallam vagy kíséret. Ezt a tolerancia csökkentésével rövidítheted.
- **Hosszú, 60 ms fölötti átfedés** új kísérőhangnak számíthat, ha van szabad vagy csak kettőző hangszer.
- **Szólamkeresztezés** előfordulhat, mert a kitartott hang fontosabb a sorrendnél.
- **Lassan, alulról építkező akkordnál** a lead végiglépked a hangokon. Élő játéknál 10–15 ms Chord settle segít.
- **Kitartópedál (CC64):** változatlanul továbbmegy a SWAM-hoz, a motor nem tart vele hangot.
- **Az új motorban** a „Maximum voices" és a „First output channel" nem számít, mert a csatornák rögzítettek.
- **Kalibráció:** csak az Alto 1 attack-görbéje mért, a többi ennek a másolata. A szoprán hangterjedelme becslés.
- **Expression:** a presetben az Alto 1 CC2-t, a többi CC11-et használ. Ehhez nem nyúltam; a plugin minden aktív hangszernek mindkettőt továbbítja.
- **A CC-automatika** továbbra is időzítővel, a loopMIDI-n át megy, ezért nem mintapontos, és offline rendernél eltérhet.
- **A plugin neve** az UPGRADE-változatban továbbra is „v0.3.3 Organic CC", hogy a projektjeid megtalálják.

## Ami rád vár
Részletes lépések: `FL_TESZT_UTMUTATO.md`.

1. Windows-build elindítása GitHubon, új ágon.
2. A TEST-plugin telepítése a működő mellé.
3. Próba a **Patcher másolatán**: 7 csatorna, 42 vezérlő, lead, kitartás.
4. A Bridge v4 átmeneti kiválasztása.
5. Az észrevételeid visszaküldése. A v0.3.5b csak ezután következik.

## Módosított és új fájlok

| Fájl | Változás |
|---|---|
| `SectionRouting.h` | Új: hangszerek, konfigurációk, CC-k, hangterjedelmek |
| `VoiceEngine.h` | Új: a szólammotor, JUCE nélkül |
| `Plugin.cpp` | Bővült; a v0.3.4 feldolgozása külön függvényben megmaradt |
| `JazzAttack.h` | Hangszerenként hívható; a régi hívás eredménye azonos |
| `Organic.h` | 4 helyett 7 hangszer |
| `integration/BBV_Bridge_v4/` | Új: 42 CC-s Bridge |
| `CMakeLists.txt`, `build.yml` | 0.3.5 verzió, TEST-változat, új tesztek |
| `tests/` | Új motor-, plugin-, Bridge- és regressziós tesztek |

A `handoff/SHA256SUMS.txt` az eredeti v0.3.4-es átadás ellenőrzőösszegeit őrzi, ezért a fent módosított fájloknál szándékosan nem egyezik.
