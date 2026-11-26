# Bauen und starten

Fork von [AliveTeam/alive_reversing](https://github.com/AliveTeam/alive_reversing) für
den Netzwerk-Coop-Mod. Diese Anleitung wird bei jedem Upstream-Rebase gebraucht, nicht
nur beim ersten Mal.

## Voraussetzungen

| Werkzeug | Version | Hinweis |
|---|---|---|
| Git | ≥ 2.40 | Submodule werden benötigt |
| Visual Studio Build Tools 2022 | 17.14+ | Volles Visual Studio geht auch |
| CMake | ≥ 3.10 | **Siehe unten — nicht im PATH** |
| SDL3 | **3.4.14** | Dieselbe Version wie die Upstream-CI |

### CMake ist nicht im PATH

Auf diesem Rechner ist nur *Visual Studio Build Tools 2022* installiert, kein volles
Visual Studio. Das mitgelieferte CMake (3.31.6-msvc6) liegt unter:

```
C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe
```

Alle `cmake`-Aufrufe unten verwenden diesen vollen Pfad. Der Generator
`Visual Studio 17 2022` funktioniert mit Build Tools, ein volles Visual Studio ist
nicht nötig.

## 1. Clone

**Der Clone muss rekursiv sein** — das Projekt hat sieben Submodule in `3rdParty/`
(Detours, googletest, json, jsonxx, lodepng, magic_enum, stb). Ohne sie schlägt die
Konfiguration fehl.

```powershell
git clone --recursive https://github.com/AliveTeam/alive_reversing.git relive-coop
cd relive-coop
git remote rename origin upstream
git checkout -b coop
```

Verifizieren:

```powershell
git submodule status
```

Jede Zeile muss einen Commit-Hash **ohne** führendes `-` zeigen. Ein `-` bedeutet, das
Submodul ist nicht initialisiert — dann den Clone wiederholen.

## 2. SDL3 beschaffen

```powershell
$ProgressPreference = 'SilentlyContinue'
Invoke-WebRequest 'https://www.libsdl.org/release/SDL3-devel-3.4.14-VC.zip' -OutFile SDL3.zip
Expand-Archive SDL3.zip -DestinationPath . -Force
```

Danach muss `SDL3-3.4.14\cmake` existieren. `SDL3-*/` und `SDL3.zip` sind in
`.gitignore` eingetragen und gehören nicht ins Repo.

## 3. Konfigurieren

```powershell
$cmake = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$root  = "C:\Users\alexz\Downloads\Oddworld Coop mod\relive-coop"

New-Item -ItemType Directory -Force "$root\build"
cd "$root\build"
& $cmake .. -G"Visual Studio 17 2022" -A Win32 -DSDL3_DIR="$root\SDL3-3.4.14\cmake"
```

Muss mit `Generating done` und `Build files have been written to` enden.

### Coop-Schalter

`NETPLAY_COOP` steuert den Coop-Modus und ist **standardmäßig `OFF`**. Bei `OFF`
verhält sich das Projekt exakt wie Upstream — das ist Absicht und wird in der CI
mitgebaut, damit der Einzelspielermodus nicht unbemerkt zerbricht.

```powershell
& $cmake .. "-DNETPLAY_COOP=ON"    # Coop-Entwicklungsbuild
& $cmake .. "-DNETPLAY_COOP=OFF"   # Upstream-Verhalten
```

> **Die Anführungszeichen sind nötig.** PowerShell 5.1 expandiert `$var` in
> einem Argument wie `-DNETPLAY_COOP=$v` nicht zuverlässig und reicht den
> literalen Text weiter. CMake schreibt dann `NETPLAY_COOP:BOOL=$v` in den
> Cache und wertet das als *wahr* — der Schalter steht also heimlich auf `ON`.
> Entweder das Argument quoten oder vorher zusammenbauen
> (`$arg = "-DNETPLAY_COOP=" + $v`).

### Den Schalter prüfen: erst nach dem Bauen

`Source/AliveLibCommon/relive_config.h` wird **nicht** beim Konfigurieren
geschrieben, sondern zur Buildzeit vom Target `UpdateConfigHeader`
(`CMakeLists.txt:34`). Direkt nach `cmake ..` steht dort deshalb noch der Wert
des *vorherigen* Builds:

```powershell
& $cmake .. "-DNETPLAY_COOP=ON"
Select-String ..\Source\AliveLibCommon\relive_config.h -Pattern "define NETPLAY_COOP"
#   -> #define NETPLAY_COOP 0        ... der alte Wert, nicht der eingestellte
```

Das sieht aus, als hätte der Schalter nicht gegriffen, und ist eine Falle: wer
hier prüft, zieht den falschen Schluss. Der Wert ist **nach** dem Build
korrekt. Die Reihenfolge ist trotzdem verlässlich — `AliveLibCommon` hängt von
`UpdateConfigHeader` ab (`CMakeLists.txt:141`) und alle übrigen Ziele über
`target_link_libraries` von `AliveLibCommon`, der Header ist also vor jeder
Übersetzungseinheit aktuell, die ihn einbindet.

### Nach dem Umschalten: Clean-Build

```powershell
& $cmake --build . --config Debug --clean-first
```

`NETPLAY_COOP` landet in `relive_config.h`, die von `AliveLibCommon` und damit
von fast allem eingebunden wird. Ein *inkrementeller* Build nach dem Umschalten
scheitert reproduzierbar mit

```
AliveLibAE.lib(Grid.obj) : fatal error LNK1103: Debuginformationen beschädigt
                                                [Source\AliveDllAE\...]
```

Ursache sind die `copy_idb_pdb_*.cmake`-Schritte des Projekts, die PDB-Dateien
zwischen Zielen kopieren; nach einer Teilneukompilierung passen Objekt und PDB
nicht mehr zusammen. Es ist **kein** Codefehler — ein Clean-Build ist grün.
Betroffen sind die Targets `AliveDllAE` und `AliveDllAO`, die auf Windows über
`if (WIN32 AND NOT MINGW)` immer mitgebaut werden.

> Die Meldung lautet `: fatal error`, nicht `: error`. Wer das Build-Log nach
> `": error"` durchsucht, findet sie nicht und hält den Build für grün,
> obwohl er mit Code 1 endete.

## 4. Bauen

```powershell
& $cmake --build . --config Debug
```

Es werden rund 800 Quelldateien übersetzt; der erste Build dauert entsprechend. Die
`relive.exe` landet unter `build\Source\relive\Debug\relive.exe`.

## 5. Spieldaten: Arbeitskopie

> **Die Steam-Installation wird niemals verändert.** Es wird ausschließlich mit einer
> Arbeitskopie gearbeitet. Das Original bleibt der unberührte Referenzstand.

```powershell
$src = "C:\Program Files (x86)\Steam\steamapps\common\Oddworld Abes Oddysee"
$dst = "C:\Users\alexz\Downloads\Oddworld Coop mod\gamedata"

New-Item -ItemType Directory -Force $dst
Copy-Item "$src\*" $dst -Recurse -Force
```

Das sind rund 641 MB. Die Arbeitskopie liegt außerhalb des Repos und wird nicht
versioniert.

### Datenablage muss flach bleiben

`BEHAVIOUR_CHANGE_SUB_DATA_FOLDERS` ist standardmäßig `ON`. Das Spiel sucht `.lvl` und
`.ddv` dann *zusätzlich* in `levels\` und `movies\`. Eine halb umsortierte Arbeitskopie
lädt teils und scheitert teils, und der Fehler sieht wie ein Datenfehler aus statt wie
ein Ablagefehler. Darum prüfen:

```powershell
cd $dst
$flat   = (Get-ChildItem -File -Filter *.lvl).Count
$nested = (Get-ChildItem -Recurse -Filter *.lvl | Where-Object { $_.DirectoryName -ne $dst }).Count
"flach=$flat verschachtelt=$nested"
```

`flach` muss größer als 0 sein, `verschachtelt` genau 0. Sonst die Arbeitskopie löschen
und neu anlegen — nicht von Hand aufräumen.

## 6. Starten

```powershell
$dst  = "C:\Users\alexz\Downloads\Oddworld Coop mod\gamedata"
$root = "C:\Users\alexz\Downloads\Oddworld Coop mod\relive-coop"

Copy-Item "$root\build\Source\relive\Debug\relive.exe" $dst -Force
Copy-Item "$root\SDL3-3.4.14\lib\x86\SDL3.dll" $dst -Force
cd $dst
.\relive.exe
```

Das Spiel muss das Hauptmenü von Abe's Oddysee erreichen und auf Eingaben reagieren.

> `SDL3.dll` aus `lib\x86`, nicht `lib\x64` — der Build ist `-A Win32`.

## 7. Determinismus prüfen

Nach jedem Upstream-Rebase:

```powershell
cd "C:\Users\alexz\Downloads\Oddworld Coop mod\relive-coop"
powershell -File Scripts\determinism_test.ps1 -ReplayFile "..\gamedata\stufe2.rec" -GameDir "..\gamedata"
```

Details und der aktuelle Befund stehen in [DETERMINISM.md](DETERMINISM.md).

## Tests

```powershell
cd build
& $cmake --build . --config Debug
ctest -C Debug --output-on-failure
```
