# R.E.L.I.V.E. Coop (online co-op fork, work in progress)

This fork adds **online two-player co-op for Oddworld: Abe's Oddysee (AO)** on top of R.E.L.I.V.E. (lockstep netplay, host + guest).
Each player can walk in their own screen of the same path; going to another path or level is a joint decision with a Yes/No prompt
(keyboard **J** / **N**, gamepad **L3** / **R3**). Use `-coop_leash` on both sides for the old shared-screen mode.

**Status: early test build, not released.** Expect bugs. Please report them as issues (include `logs/myeasylog.log` of both players).

- You need your own copy of the original game data; none is included here.
- Build instructions: [docs/BUILD.md](docs/BUILD.md). Coop must be built with `NETPLAY_COOP=ON`.
- Hosting/joining: `relive.exe -host=7777` (prints a session code), the other player runs `relive.exe -join=<host-ip>:7777 -code=<CODE>`.
  `Scripts/CoopLauncher.cmd` is a small Windows window for this (copy it next to `relive.exe`). The host needs UDP port forwarding or a VPN such as Tailscale/ZeroTier.
- Test checklist for the community: [docs/COOP-LOCAL.md](docs/COOP-LOCAL.md). Determinism notes: [docs/DETERMINISM.md](docs/DETERMINISM.md).

The original R.E.L.I.V.E. README follows.

---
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

## Contributing

Anyone who wishes to contribute is encouraged to join the project's [Discord](
https://discord.gg/khs6KKS), where most of the communication happens.

By contributing to this project, the contributor agrees and accepts that their code will be licensed under a GPL-compatible license (most likely the [MIT/Expat](https://opensource.org/licenses/MIT) license) in the future.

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
