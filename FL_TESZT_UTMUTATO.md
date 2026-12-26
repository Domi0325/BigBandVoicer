# v0.3.8: build, telepítés és zenei teszt

**Mindig másolaton dolgozz.** A működő FL-projektet, Patchert és plugint ne írd felül.

## 1. Windows-plugin elkészítése GitHubon
1. Nyisd meg a repót a böngészőben. Az ágválasztóba írd be: `v0.3.8`, majd kattints a **Create branch** lehetőségre.
2. Ellenőrizd, hogy a választóban már **v0.3.8** látszik, aztán: **Add file → Upload files**.
3. Húzd a böngészőbe az `1_Forras_v0.3.8` mappa **teljes tartalmát**, a `.github` mappát is. Végül kattints a **Commit changes** gombra.
4. Az **Actions** fülön várd meg a zöld pipát, majd a futás alján töltsd le: **1-TEST-side-by-side**.

Piros X esetén másold be nekem a hibás lépés utolsó 30 sorát.

> A `2-UPGRADE-replaces-working-plugin` csomagot **ne telepítsd**, amíg a TEST-változattal nem vagy elégedett.

## 2. Telepítés
1. Zárd be az FL Studiót.
2. A `Big Band Voicer 038 TEST.vst3` elemet másold ide: `C:\Program Files\Common Files\VST3`. A többi Big Band Voicer maradjon a helyén.
3. Az FL-ben: **Options → Manage plugins → Find installed plugins**.

**Visszaállás:** zárd be az FL-t, és töröld a `Big Band Voicer 038 TEST.vst3` elemet. A régi plugin és a projektjeid változatlanok.

## 3. Bekötés a Patcher másolatában
1. Mentsd el a projektet **új néven**.
2. Készíts képernyőképet a mostani plugin beállításairól. Az új TEST-plugin külön azonosítójú, ezért nem veszi át őket.
3. Tedd be a „038 TEST" plugint a régi mellé, és kösd át rá a régi bemenetét és kimenetét. A **MIDI output port legyen 10**.
4. A régi pluginban kapcsold ki az Organic CC-t. A bigband portra egyszerre csak egy plugin küldhet.
5. A Bridge v4-hez, a Surface-hez és a VFX Color Mapperhez **nem kell hozzányúlni**.

A v0.3.5b-től a **Copy settings** és **Paste settings** gombokkal átviheted a beállításokat a következő TEST-változatokba.

## 4. Ajánlott kiindulás jazzballadához

| Lap | Beállítás | Érték |
|---|---|---|
| Section | Sax section | amit most használsz |
| Lead | Independent lead, Independent voice sustain | be |
| Lead | Lead instrument | pl. Alto 1 |
| Lead | Intelligent chord detection | be |
| Lead | Legato overlap tolerance | 300 ms, lassú játéknál 500–800 |
| Lead | Chord detection window, Minimum notes | 50 ms, 2 |
| felső sor | Load dynamics profile | **Ensemble: Jazz Ballad** |
| Organic | Organic CC automation, Organic engine | be, **Organic 2.0** |
| Organic | Breath noise auto | be |

Ha a Dynamicsot használod, a korábbi utólagos velocity-csökkentést **kapcsold ki**, különben kétszer lágyít.

**Gyors összehasonlítás:** állítsd be az A-t a régi módon, válts B-re, és ott kapcsold be az újakat. Ezután az A és B gombbal kitartott akkord közben is válthatsz.

## 5. Mit próbálj ki?

### Bypass és A/B
- [ ] **Full bypass** kitartott akkordnál: csak a bemeneti csatorna hangszere szól, az automatika leáll. Visszakapcsolva a szekció visszatér, nincs beragadt hang.
- [ ] **Performance bypass**: a szólamok maradnak, a lágyítás és az automatika kikapcsol.
- [ ] A/B váltás akkord közben, majd projektmentés és újranyitás: mindkét beállítás megmarad.

### Ballada-attack
- [ ] A kíséret lágyan indul, a lead hangja változatlan.
- [ ] Ha még mindig kemény: **Ensemble velocity maximum** 52 → 44, vagy **Ensemble attack time multiplier** 1,0 → 1,5.
- [ ] Ha túl puha vagy késik: maximum 52 → 65.
- [ ] Írd fel, melyik érték tetszett. Az állapotsáv kiírja az átalakítást és a becsült felfutási időt.

### Lead és akkordfelismerés
- [ ] Lassú legato dallam fel és le, akkord nélkül: csak a lead szól.
- [ ] Ugyanez kitartott akkord fölött: a kíséret nem mozdul.
- [ ] Négyhangos akkord: azonnal belép a szekció.
- [ ] Másik lead hangszer, például Tenor 1 vagy Baritone 1.
- [ ] Harmony position: Below lead és Above lead.

### Organic 2.0
- [ ] **Az állapotsávban az „expression input" mozog, amikor az Expressiont mozgatod.** Ha „NOT ARRIVING" látszik, az Expression nem jut el a pluginig. Ilyenkor válassz másik „Expression input" forrást, vagy írd meg, mit látsz.
- [ ] A Breath Noise lassan, ugrás nélkül változik a Surface-en és a SWAM-ban is.
- [ ] A vibrato később nyílik ki, és erősebb Expressionnél mélyebb.
- [ ] Egy paraméter „auto" kapcsolóját kikapcsolva kézzel szabadon állíthatod.
- [ ] A Growl halk balladában nem szólal meg.

### Projekt és render
- [ ] Mentés, FL-újraindítás, visszatöltés.
- [ ] Render: hasonlítsd össze az élő hangzással. Az automatikus CC-k a loopMIDI-n át mennek, offline rendernél eltérhetnek. Ha eltérnek, vedd fel valós időben.

## 6. Mit küldj vissza?
1. Zöld vagy piros lett-e a build.
2. Mit ír az állapotsáv az expression inputról.
3. A ballada-profil neked jó értékei.
4. Mely pontok nem úgy működtek, és pontosan mit játszottál közben.
