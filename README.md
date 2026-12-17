# Big Band Voicer v0.1 – kísérleti forráskód
Nem lefordított plugin. A Windows build és FL Studio kompatibilitás nincs ellenőrizve.

## Fordítás GitHubon
1. GitHub.com: New repository, lehet private. Create repository.
2. A ZIP tartalmát bontsd ki. A repository gyökerébe töltsd fel a CMakeLists.txt és Plugin.cpp fájlokat. A workflow-t külön hozd létre az Add file / Create new file menüvel, név: `.github/workflows/build.yml`, tartalma a ZIP azonos fájlja. Commit changes.
3. Actions / Windows VST3 / Run workflow (vagy a commit automatikusan elindítja).
4. Sikeres futás után Artifacts / BigBandVoicer-Windows. Bontsd ki, a teljes .vst3 mappát másold a C:\Program Files\Common Files\VST3 mappába.
5. FL Studio: Options / Manage plugins / Find installed plugins. A plugin önmagában néma. A wrapper MIDI output portját állítsd például 10-re. A fogadó SWAM példányok input portja legyen ugyanaz; külön MIDI-csatorna szerinti szűréshez Patcher VFX Color Mapper vagy más csatornaszűrés szükséges. A konkrét routingot ellenőrizni kell, nem garantált.

## Első teszt
Maximum voices=4, First output channel=1. Játssz A3 C4 E4 G4 hangokat. Close: G4 E4 C4 A3; Drop 2: G4 C4 A3 E3; Drop 3: G4 E4 A3 C3; Drop 2 & 4: G4 C4 E3 A2. A legmagasabb hang az első csatornára kerül. Engedd el az összes hangot; egyik sem maradhat beragadva. Teszteld CC2 és CC11 továbbítását is.

## Korlátok
A Close az eredeti fekvést tartja meg, a drop algoritmus zárt fekvésű bemenetet feltételez. Nincs akkordfelismerés, dallamharmonizálás, voice leading, hangterjedelem-védelem vagy SWAM preset. A lenyomott hangok globálisan kezeltek (egy bemeneti billentyűzethez). Az eltérő időpontban lenyomott hangok átmeneti újraosztást okozhatnak. A VST3 MIDI-kimenet és CC továbbítás hostfüggő. Nincs aláírt telepítő. A JUCE licencfeltételei alkalmazandók.
