# Big Band Voicer Jazz Edition: v0.3.5b – v0.3.8 jelentés

2026. december 26.

## Összefoglaló
Mind a négy mérföldkő elkészült, külön visszaállítható pillanatképpel. Minden Linux alatt futtatható teszt sikeres.
**Windows-build, FL Studio- és SWAM-teszt nem futott**, ezek rád várnak (`FL_TESZT_UTMUTATO.md`). A v0.3.8 után megálltam.

- Minden új funkció alapból ki van kapcsolva. Kikapcsolva a kimenet **bájtra azonos** a v0.3.4 és a v0.3.5a kimenetével.
- A MIDI-csatornák, a 42 CC, a Bridge v4 és a Surface nevei nem változtak.
- A GitHub-repóhoz, az FL Studióhoz és a többi projektedhez nem nyúltam.

## A visszajelzéseid és a válaszok

| Amit írtál | Ami készült | Verzió |
|---|---|---|
| A kíséret attackja balladában túl kemény | Külön lead- és kíséretdinamika, betölthető Jazz Ballad kiindulással | 0.3.6 |
| Bármelyik szaxofon lehessen lead | Hangszerválasztó menü, a dallamhang keresésétől függetlenül | 0.3.7 |
| Lassú legatónál kevés az overlap tolerancia | 0–1000 ms, és az új dallamhangot nem késlelteti | 0.3.7 |
| A Breath Noise és társai ugrálnak | Organic 2.0: folyamatos, lassú változás | 0.3.8 |
| Négy hangból hat szólam, valódi hangszereléssel | Előkészítve a v0.4.2-höz. Ma a Fill Voices oktávkettőzéssel ad hat szólamot | terv |

## v0.3.5b: Bypass és A/B
- **Full bypass:** a bejövő MIDI változatlanul megy tovább. Nincs voicing, automatika és CC-teszt. Kitartott akkord közben is kapcsolható.
- **Performance bypass:** a szólamok maradnak, a generált előadásmód kikapcsol.
- **Modulonkénti bypass** a beállítások elvesztése nélkül.
- **A/B:** teljes pillanatképek, másolás mindkét irányba, a projekttel együtt mentve. A Full bypass és a CC-teszt szándékosan nem része.
- **Új, füles kezelőfelület** és a beállítások másolása a verziók között.
- **Javított régi hiba:** a CC-teszt korábban a host saját bypassa alatt is futott.

## v0.3.6: Lead és kíséret külön
A korábbi SWAM-mérések szerint Vel. Hard módban a velocity az **attack idejét** állítja, nem a hangerőt. 20 és 127 között a felfutás kb. 106 ms-ról 2,5 ms-ra rövidül, a kitartott hang szintje viszont csak kb. 0,4 dB-t változik. Ezért a felfutási időből számolok vissza velocityre.

**Ensemble: Jazz Ballad (ideiglenes):**

| Leütött velocity | Kísérő kapott értéke | Becsült felfutás |
|---|---|---|
| 40 | 30 | 40 → 73 ms |
| 60 | 35 | 25 → 57 ms |
| 80 | 40 | 10 → 40 ms |
| 100 | 45 | 5 → 36 ms |
| 127 | 52 | 3 → 31 ms |

A lead értéke változatlan. Minden szám állítható, és addig ideiglenes, amíg zenei próbával jóvá nem hagyod.

## v0.3.7: Választható lead és akkordfelismerés
- **Dallamhang:** legmagasabb, legmélyebb, intelligens, billentyűzet-osztás vagy külön MIDI-csatorna.
- **Kíséret helye:** automatikus, a lead fölött, alatt vagy körül, a hangterjedelem határain belül.
- **Az új dallamhang a leütés pillanatában szól.** Kitartott akkord fölött lefelé haladó legatónál is, ami a v0.3.5a-ban még késett.

**A bizonytalan esetek feloldása:**
1. Az akkordablakon (50 ms) belüli hangok akkordot alkotnak, az azon kívüliek dallamot.
2. Az elengedett akkordhanghoz közeli új hang annak a helyére lép.
3. Kitartott lead alatt, az akkord hangjai közé leütött hang kétértelmű. Ha előbb a lead ér véget, az új hang dallam volt. Különben 50 ms után belép az akkordba.

**Ami nem dönthető el biztosan:**
- Az ablaknál lassabban felfuttatott akkord először dallamként szól.
- Nagyon gyors, csendből induló futam első két hangja elindíthatja a kíséretet.
- Az „Intelligent" mód pontozásos becslés, **nem hangszerelési szabály**.

## v0.3.8: Organic Performance Engine 2.0
Tízperces ballada, egy hangszer:

| Paraméter | Legnagyobb ugrás, régi | Legnagyobb ugrás, új |
|---|---|---|
| Vibrato Depth | 71 | 9 |
| Vibrato Rate | 11 | 1 |
| Dynamic Pitch | 15 | 1 |
| Breath Noise | 14 | 1 |

- **Határok:** a minimum és a maximum átléphetetlen.
- **Paraméterenként** állítható a sebesség, a simítás, az intenzitás és az Expressiontől való függés.
- **Growl** csak heves hangokon szólalhat meg, a **Key Noise** csak hangváltáskor változik.
- **Forgalom:** hat szaxofonnál 115 üzenet másodpercenként a korábbi 201 helyett.
- **Ismétlődés:** 40 másodperc és 30 perc között nem találtam felismerhető mintázatot.
- **Legacy** módként a régi motor is megmaradt.

## Teszteredmények (v0.3.8, tiszta másolatból)

| Tesztcsoport | Eredmény |
|---|---|
| Eredeti v0.3.4 attack-teszt | Sikeres, egyezik az alapjelentéssel |
| 8 konfiguráció, 7 csatorna, 42 CC a szerződéssel szemben | Sikeres |
| Bridge v4 szimulált FL-ben | 10/10 |
| Szólammotor | 28 301 726 ellenőrzés, 0 hiba |
| Lead és akkordfelismerés | 39 705 660 ellenőrzés, 0 hiba |
| Organic 2.0 | 25 250 442 ellenőrzés, 0 hiba |
| Azonosság a v0.3.4-gyel, 1500 próba | 2 159 089 sor, bájtra azonos |
| Azonosság a v0.3.5a-val, 1500 próba | 1 782 715 sor, bájtra azonos |
| Teljes plugin valódi JUCE-ban | 18 685 194 ellenőrzés, 0 hiba |

A három motor a memória- és viselkedéshiba-kereső alatt is hibátlan. Mind a négy verzió saját teljes tesztkört kapott, a naplók a csomagban vannak.

- **CPU:** egy 64 mintás blokk (1,33 ms) átlagosan kb. 0,007 ms, a legrosszabb kb. 0,1 ms processzoridő. A terhelt tesztgépen egyszer 2,8 ms-os falióra-idő is előfordult, azonos terhelés megismétlésekor nem.
- **Pufferméret:** azonos kimenet 64, 256, 1024 és véletlen méretnél, 44,1 és 48 kHz-en.
- **Offline render:** a hangok kimenete azonos. Az automatikus CC-ké nem garantált, mert azok időzítővel, a loopMIDI-n át mennek.

### Fejlesztés közben talált és javított hibák
Mind az új kódban volt.
1. A kíséret legfelső hangjának cseréjét a motor dallamnak vélte.
2. Kért helyzetnél (fölötte/alatta) a kíséret a szólamkeresztezés elkerülése miatt rossz oldalra kerülhetett.
3. A v0.3.7 felületéről eltűntek a feliratok. A pillanatképet javítottam, és újra végigteszteltem.

## Fennmaradó bizonytalanságok
- **Windows:** a kód Linuxon két fordítóval ellenőrizve, Windowson még nem fordult le.
- **Expression:** nem tudom, eljut-e hozzád a plugin bemenetére. Az állapotsáv megmutatja; ha nem, az Organic 2.0 állandó értékkel számol.
- **Kalibráció:** csak az Alto 1 mért, a többi hangszer ennek a görbéjét használja. 20 alatti velocity nem volt mérve.
- **Minden új alapérték ideiglenes**, a füledé a döntés.
- **Key Noise:** a CC az attack után ér a SWAM-hoz, ezért a következő hangokat színezi.
- **Kettős lágyítás:** az Adaptive attack és a kíséretdinamika összeadódik.
- **Régi tolerancia:** akkordfelismerés nélkül továbbra is a v0.3.5a 60 ms-os szabálya él.
- **Új TEST-azonosító:** a mostani plugin beállításait egyszer kézzel kell átvinni.

## Előkészített, de meg nem valósított részek
A v0.3.9–v0.4.2 terve a `docs/NEXT_ARCHITECTURE.md` és a `docs/ROADMAP.md` fájlban van. A hangszerelési könyvek adatait könyvtári katalógusokban ellenőriztem. **A könyvek tartalmához nem fértem hozzá, ezért egyetlen szabályt sem vettem át és nem állítok róluk.** A v0.4.2-höz szükség lesz rájuk.
