<div align="center">

# Oddworld: Abe's Oddysee – Online Co-op

**Two Abes. Two PCs. One adventure.**

A fan mod that adds two-player online co-op to *Abe's Oddysee*, built on [R.E.L.I.V.E.](https://github.com/AliveTeam/alive_reversing)

### [Download the test build](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/releases) · [Report a bug](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/issues)

![Two players in two different screens](docs/media/abecoop.gif)

*Left and right: the two players' own windows. Each Abe is in a different screen of the same section.*

</div>

> [!WARNING]
> **Early test build.** Much of it has had little in-game testing, and there are known bugs. You need your **own copy** of Abe's Oddysee – no game data is included.

---

## What you can do

### Play together
- **Online for two:** one player hosts, the other joins with a session code.
- **Roam freely within a section:** each player can be in their own screen.
- **Shared screen** as an option if you prefer to stick together.
- **Travel together:** at doors, wells, bird portals and screen edges the other player is asked first. When you move on, both Abes always come along.
- **Load a save:** the host picks "Load", and the other player has to agree to receive it.

### Mudokons and enemies
- **Two groups:** one "Hello" gets every free Mudokon on screen, and each Abe leads and commands their own. To hand one over, say "Wait", then the other Abe says "Hello".
- **Two Sligs at once:** each Abe can possess one.

### Death and restart
| What happens | Result |
| --- | --- |
| One Abe dies | That Abe comes back, the other keeps playing. The world stays as it is. |
| Both are dead at the same time | The whole checkpoint is reloaded (not with shared screen). |
| A Mudokon dies | Both players are asked whether to go back to the checkpoint. |

---

## Get started in 4 steps

1. **Download** the newest `OddworldCoop-testN.zip` from [Releases](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/releases).
2. **Unzip** all files into your installed *Abe's Oddysee* folder.
3. **Start** `CoopLauncher.cmd`.
4. **Connect** (the launcher is currently in German):
   - **Host** (tab "Hosten"): enter a port (e.g. `7777`), click "Hosten" and send your IP, port and code to the other player.
   - **Join** (tab "Beitreten"): enter those three values and click "Beitreten".

**Important**
- Both players need **exactly the same build** and the same screen option.
- The host needs **UDP port forwarding**, a VPN (e.g. Tailscale, ZeroTier) or their own server as a relay.
- Windows only. To try it on your own, use the self-test button ("Selbsttest") in the launcher.

## Answering prompts

In-game prompts are currently in German.

| Answer | Keyboard | Gamepad |
| --- | :---: | :---: |
| Yes | **J** | **L3** |
| No | **N** | **R3** |

---

## Known issues
- Sound can get stuck, for example after entering a secret area. Under investigation.
- The levels were designed for one Abe. Puzzles may behave differently than you are used to.
- Mudokon groups and the newest restart and travel rules have hardly been tested in game.

**Reporting a bug:** please open an [issue](https://github.com/Irreparabel/oddworld-abes-oddysee-coop/issues) with the time it happened and `logs/myeasylog.log` from **both** players. The log may contain personal details such as IP addresses, so check it before uploading.

---

## For developers
Netplay uses lockstep: both PCs run the same simulation and only exchange inputs. Some of these documents are in German.

- [Building](docs/BUILD.md) (co-op needs `NETPLAY_COOP=ON`)
- [Test checklist](docs/COOP-LOCAL.md)
- [Determinism notes](docs/DETERMINISM.md)

---

*Unofficial fan project, not affiliated with Oddworld Inhabitants. All rights to Oddworld belong to their respective owners. The engine is the work of the R.E.L.I.V.E. team.*

<details>
<summary><b>Original R.E.L.I.V.E. README</b></summary>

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
