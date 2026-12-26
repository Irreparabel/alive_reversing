<div align="center">

# Oddworld: Abe's Oddysee – Online-Koop

**Zwei Abes. Zwei PCs. Ein Abenteuer.**

Ein Fan-Mod, der *Abe's Oddysee* um Online-Koop für zwei Spieler erweitert – auf Basis von [R.E.L.I.V.E.](https://github.com/AliveTeam/alive_reversing)

### [⬇ Testversion herunterladen](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/releases) · [🐞 Fehler melden](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/issues)

![Zwei Spieler in zwei verschiedenen Bildschirmen](docs/media/abecoop.gif)

*Links und rechts die Fenster der beiden Spieler: Jeder Abe ist in einem anderen Bildschirm desselben Abschnitts.*

</div>

> [!WARNING]
> **Frühe Testversion.** Vieles ist noch wenig im Spiel erprobt, und es gibt bekannte Fehler. Du brauchst deine **eigene Kopie** von Abe's Oddysee – Spieldaten sind nicht enthalten.

---

## 🎮 Was alles geht

### Gemeinsam spielen
- **Online zu zweit**: Einer hostet, der andere tritt mit einem Sitzungscode bei.
- **Frei im selben Abschnitt**: Jeder kann in seinem eigenen Bildschirm unterwegs sein.
- **Gemeinsamer Bildschirm** als Option, wenn ihr lieber zusammenbleibt.
- **Zusammen weiterreisen**: Vor Türen, Brunnen, Vogelportalen und Bildschirmrändern wird der andere gefragt. Beim Wechsel kommen immer beide mit.
- **Spielstand laden**: Der Host wählt „Load“, der Mitspieler muss dem Empfang zustimmen.

### Mudokons und Gegner
- **Zwei Gruppen**: Ein „Hallo“ holt alle freien Mudokons im Bild, jeder Abe führt und kommandiert seine eigenen. Zum Übergeben „Warte“, dann sagt der andere „Hallo“.
- **Zwei Sligs gleichzeitig**: Beide Abes können je einen übernehmen.

### Tod und Neustart
| Was passiert | Ergebnis |
| --- | --- |
| Ein Abe stirbt | Er kommt zurück, der andere spielt weiter. Die Welt bleibt, wie sie ist. |
| Beide sind gleichzeitig tot | Der ganze Speicherpunkt wird neu geladen (nicht bei gemeinsamem Bildschirm). |
| Ein Mudokon stirbt | Beide werden gefragt, ob es zurück zum Speicherpunkt gehen soll. |

---

## 🚀 Loslegen in 4 Schritten

1. **Herunterladen:** die neueste `OddworldCoop-testN.zip` unter [Releases](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/releases).
2. **Entpacken:** alle Dateien in deinen installierten *Abe's Oddysee*-Ordner.
3. **Starten:** `CoopLauncher.cmd` öffnen.
4. **Verbinden:**
   - **Host:** Port eingeben (z. B. `7777`), „Hosten“ klicken und IP, Port und Code an den Mitspieler schicken.
   - **Mitspieler:** diese drei Angaben unter „Beitreten“ eintragen.

**Wichtig**
- Beide brauchen **exakt dieselbe Version** und dieselbe Bildschirm-Option.
- Der Host braucht eine **UDP-Portweiterleitung**, ein VPN (z. B. Tailscale, ZeroTier) oder einen eigenen Server als Weiterleitung.
- Nur Windows. Zum Ausprobieren allein gibt es im Launcher den **Selbsttest**.

## ⌨️ Abfragen beantworten

| Antwort | Tastatur | Gamepad |
| --- | :---: | :---: |
| Ja | **J** | **L3** |
| Nein | **N** | **R3** |

---

## 🐞 Bekannte Probleme
- Der Sound kann sich aufhängen, z. B. nach dem Betreten eines geheimen Raums. Wird untersucht.
- Die Level sind für einen Abe gebaut. Rätsel können sich anders verhalten als gewohnt.
- Mudokon-Gruppen und die neuesten Neustart- und Reiseregeln sind noch kaum im Spiel getestet.

**Fehler melden:** Bitte ein [Issue](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/issues) anlegen, mit Uhrzeit und `logs/myeasylog.log` von **beiden** Spielern. Das Log kann persönliche Angaben wie IP-Adressen enthalten – vor dem Hochladen kurz durchsehen.

---

## 🛠 Für Entwickler
Das Netzwerkspiel läuft im Lockstep: Beide PCs rechnen dieselbe Simulation und tauschen nur Eingaben aus.

- [Bauen](docs/BUILD.md) (Koop mit `NETPLAY_COOP=ON`)
- [Test-Checkliste](docs/COOP-LOCAL.md)
- [Notizen zum Determinismus](docs/DETERMINISM.md)

## 🇬🇧 In short
Unofficial two-player online co-op for *Oddworld: Abe's Oddysee*, built on R.E.L.I.V.E. Early test build. You need your own copy of the game. Download from Releases, unzip into the game folder, run `CoopLauncher.cmd`.

---

*Inoffizielles Fanprojekt, ohne Verbindung zu Oddworld Inhabitants. Alle Rechte an Oddworld liegen bei den jeweiligen Inhabern. Die Engine stammt vom R.E.L.I.V.E.-Team.*

<details>
<summary><b>Ursprüngliche R.E.L.I.V.E.-Beschreibung</b></summary>

# R.E.L.I.V.E.
An Open-Source Engine Replacement for Oddworld: Abe's Oddysee and Oddworld: Abe's Exoddus.

R.E.L.I.V.E. is a fan-made, open-source project that intends to become a fully compatible engine replacement for Oddworld Inhabitants' iconic first two games. The project's goals include fixing the original games' bugs and also eventually providing a modding / level creation interface, alongside of course making it possible to study or use the engine for new projects.

For more details, please check the project's website: https://aliveteam.github.io/

## Function Keys
| Key | Name |
| :-: | :--: |
| F5 | Quiksave (Exoddus only) | 
| F6 | Quikload (Exoddus only) |
| F10 | Screen Filter |
| F11 | Keep Aspect Ratio |
| F12 | Fullscreen |

## Building R.E.L.I.V.E.

### Cloning

Since the project uses third-party repositories for some of its functions, you need to clone the project using the `--recursive` flag.

```
git clone --recursive https://github.com/AliveTeam/alive_reversing.git
```

#### **Regardless of your platform, you need to create a folder called `build` in your repository root! `.gitignore` is configured to ignore this folder. This helps to prevent polluting the commits with binaries.**


<details>
<summary>Build on Windows using Visual Studio 2022</summary>

#### Prerequisites
1. [CMake](https://cmake.org/)
2. [SDL3](https://github.com/libsdl-org/SDL/releases)

### Building
1. Cd into the build directory:
```
cd build
```

2. Generate the solution file:
```
cmake -S .. -B . -DSDL3_DIR=YOUR_SDL3_PATH
```

For example, if you installed SDL3 at `C:\SDL3` you would run:
```
cmake -S .. -B . -DSDL3_DIR=C:\SDL3\cmake
```

3. After cmake is done, open the generated `relive.sln` file within your `build` folder with Visual Studio 2022.
4. To start the build, click on `Build` -> `Build Solution` and wait for the build to finish.
5. Once the build has finished successfully, you'll find the relive executable in `build/Source/relive/Debug` and `SDL2.dll` in `build/Source/AliveDllAE/Debug`.

</details>


<details>
<summary>Build on Linux</summary>

#### Prerequisites

1. [CMake](https://cmake.org/)
2. [SDL3](https://github.com/libsdl-org/SDL/releases)

#### Ubuntu
```
sudo apt install cmake libsdl3-dev
```

1. Cd into the build directory:
```
cd build
```

2. Generate the makefile:
```
cmake -S .. -B .
```

3. Build relive:
```
make -j$(nproc)
```

4. Once the build has finished successfully, you'll find the relive executable in `build/Source/relive/Debug`.
5. You can optionally install the package using `make install` or create a Debian-compatible package using `cpack -G DEB`.

</details>

</details>
