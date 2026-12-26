# v0.3.5a: build és FL Studio-teszt lépésről lépésre

Programozói tudás nem kell hozzá. **Mindig másolaton dolgozz**, az eredeti FL-projektet és Patchert ne mentsd felül.

## 1. Windows-plugin elkészítése GitHubon
1. Nyisd meg a BigBandVoicer repót a böngészőben, bejelentkezve.
2. Bal felül kattints az ágválasztóra (általában „main"), írd be: `v0.3.5a`, majd válaszd a **Create branch** lehetőséget.
3. Ellenőrizd, hogy a választóban már **v0.3.5a** látszik. Ezután: **Add file → Upload files**.
4. Nyisd meg az `1_Forras_GitHubra` mappát, jelöld ki a **teljes tartalmát** (a `.github` mappát is), és húzd a böngészőbe.
5. Várd meg a feltöltést, majd kattints a **Commit changes** gombra.
6. Az **Actions** fülön elindul a „Windows VST3". A zöld pipa jelzi, hogy kész.
7. Nyisd meg a futást, és az oldal alján, az **Artifacts** résznél töltsd le ezt: **1-TEST-side-by-side**.

Ha piros X jelenik meg, nyisd meg a hibás lépést, és másold be nekem az utolsó 30 sorát.

> A `2-UPGRADE-replaces-v0.3.4` csomagot **most ne telepítsd**. Az lecseréli a működő plugint.

## 2. Telepítés a működő plugin mellé
1. Zárd be az FL Studiót.
2. Csomagold ki a letöltött ZIP-et.
3. A `Big Band Voicer 035a TEST.vst3` elemet másold ide: `C:\Program Files\Common Files\VST3`. A régi plugint hagyd a helyén.
4. Indítsd el az FL-t, majd: **Options → Manage plugins → Find installed plugins**.

Visszaállás: töröld a TEST.vst3 elemet.

## 3. Patcher-másolat
1. Nyisd meg a 7 szaxofonos projektet, és azonnal mentsd **új néven**.
2. A Patcherben tedd be a „Big Band Voicer 035a TEST" plugint a régi mellé, majd kösd át rá a régi bemenetét és kimenetét.
3. A TEST-pluginban állítsd be a **MIDI output portot 10-re**, ahogy a réginél volt.
4. A TEST-plugin új azonosítójú, ezért nem veszi át a régi beállításaidat. Állítsd be őket kézzel.
5. A régi pluginban kapcsold **ki** az Organic CC-t és a CC TEST-et, vagy vedd ki a másolatból. Egyszerre csak egy plugin küldhet a bigband portra.

### VFX Color Mapper
A meglévő 1–4 bekötés marad. Ugyanilyen módon kell bekötve lennie az 5–7-nek is:

| MIDI-csatorna / szín | Hangszer |
|---|---|
| 1 | Alto 1 |
| 2 | Tenor 1 |
| 3 | Tenor 2 |
| 4 | Bariton |
| **5** | **Alto 2** |
| **6** | **Alto 3** |
| **7** | **Szoprán** |

**Próba:** kapcsold ki az Organic CC-t, válaszd az **AAATTB**, majd a **SATB** szekciót, és tarts ki egy négyhangos akkordot. A plugin tetején lévő sor mutatja, kinek kellene szólnia. Pontosan azoknak kell megszólalniuk.

## 4. Bridge v4
1. A `2_Bridge_v4` mappából másold a teljes `BBV_Bridge_v4` mappát ide: `Dokumentumok\Image-Line\FL Studio\Settings\Hardware\`. A v3 fájlt ne töröld.
2. FL: **Options → MIDI Settings**, az Input listában válaszd a **bigband** eszközt.
3. Írd fel a jelenlegi Controller type beállítást, majd válaszd ezt: **Big Band Bridge v4 (42 CC)**. A port maradjon **50**.
4. A Patcher csatornájának neve legyen pontosan: `BBV MIDI TEST`. Ilyen nevű Patcherből csak egy lehet a projektben.
5. A **View → Script output** ablakban az első CC után ezt kell látnod: `mapped 42 / 42`.

Visszaállás: ugyanitt válaszd vissza a felírt v3 beállítást.

## 5. A 42 vezérlő ellenőrzése
1. Kapcsold be a **CC20 TEST** kapcsolót a pluginban.
2. A **CC TEST target** listában válaszd ki egyenként a vezérlőket, vagy az utolsó elemet: **All 42 in turn** (kb. 2 perc, 3 másodperc vezérlőnként).
3. Figyeld, hogy a megfelelő Surface-csúszka mozog, **és** a megfelelő SWAM-ablakban is mozog a paraméter.
4. Külön figyelj a **CC30**-ra (Tenor 2 dynamic pitch). A Surface-en ennek a neve `tenorsax2  26`.
5. A teszt után a csúszkák az utolsó értéken maradnak, ezért **ne mentsd** erre az eredeti presetet.

## 6. Zenei próba
Állítsd be: Sax section = **ATTB**, Independent voice sustain = **be**, Independent lead = **be**, Lead voice = **1**.

| Mit játssz | Mit kell hallanod |
|---|---|
| Tarts ki G–E–C–G akkordot, a felső G-ről lépj A-ra | Csak az alt mozdul, a többi vibrátója folytatódik |
| Legato dallam a kitartott akkord fölött | A kíséret meg sem rezzen |
| Ugyanaz a dallamhang kétszer | Az alt újraindítja a hangot |
| Csak az E hangot cseréld F-re | Csak egy kísérő mozdul |
| Egyetlen hang akkord nélkül | Csak a lead szól |
| Váltogass szekciót kitartott akkord közben | Nincs beragadt hang |
| Hangerő (Expression) és Pitch Bend mozgatása | Minden aktív hangszer követi |

Utána ismételd meg **SAATTB** szekcióval. Ha élőben az akkordok elején kapkod a lead, állítsd a **Chord settle ms** értékét 10–15-re.

## 7. Régi projekt
Nyisd meg az eredeti 4 szaxofonos projektet a **régi** pluginnal, és ellenőrizd, hogy minden változatlan. Ha a v4 Bridge van kiválasztva, `mapped 24 / 42` a helyes kiírás.

## Mit küldj vissza?
- Zöld vagy piros lett-e a GitHub-build.
- Mit írt a Script output (`mapped … / 42`, `missing`, `AMBIGUOUS`).
- Melyik CC nem a megfelelő vezérlőt mozgatta.
- A 6. pont mely sorai nem úgy szóltak, ahogy a táblázat írja.
- Az állapotsáv szövegét, ha valami furcsa.
