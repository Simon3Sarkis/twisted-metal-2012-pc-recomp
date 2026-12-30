<p align="center"><img src="docs/banner.jpg" alt="Twisted Metal (2012) on PC" width="100%"></p>

<p align="center">
<a href="https://github.com/Simon3Sarkis/twisted-metal-2012-pc-recomp/releases/latest"><img src="docs/buttons/download.svg" alt="Download" height="40"></a>
<a href="#install"><img src="docs/buttons/how-to-install.svg" alt="How to install" height="40"></a>
<a href="#what-works"><img src="docs/buttons/what-works.svg" alt="What works" height="40"></a>
<a href="#steam-deck-and-linux"><img src="docs/buttons/steam-deck-and-linux.svg" alt="Steam Deck and Linux" height="40"></a>
<a href="docs/STATUS.md"><img src="docs/buttons/status.svg" alt="Status" height="40"></a>
<a href="../../issues"><img src="docs/buttons/report-a-problem.svg" alt="Report a problem" height="40"></a>
</p>

<p align="center"><a href="https://recomplauncher.com/game/twisted-metal-2012-pc-recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

<p align="center"><a href="docs/STATUS.md"><img src="docs/progress/panel.svg" alt="93% overall: Core game 92%, Platforms and input 90%, Performance 94%, Picture 94%, Player features 100%" width="100%"></a><br><sub>Our own estimates, not measurements. What each number stands for: <a href="docs/STATUS.md">Status</a></sub></p>

**Twisted Metal (2012) on PC** is a native Windows, Steam Deck and Linux port of Twisted Metal (Eat Sleep Play / Sony, 2012, PlayStation 3), made by static recompilation from your own copy of the game. The game's program is translated into C++ and compiled on your own PC. It is not an emulator, and it is not based on ps3recomp, RPCS3 or another port: the translators for the main processor (PPU) and the helper processors (SPU), the system layer and the Vulkan renderer were written for this project.

> [!IMPORTANT]
> **Bring your own game.** No game files are in this repository, no code generated from them, no system software and no keys. You need your own copy of the US disc, BCUS98106.

Only tested on one PC with an NVIDIA card, with no online play; see [Known problems](#known-problems) for untested cards and open quirks.

A huge thanks to the [K2XPC](https://github.com/dodoflump/K2XPC) project. This couldn't have been possible without the idea of using a native renderer.

> [!NOTE]
> **Looking for the port to play?** Have a look at [Calypso](https://github.com/TheEvilMF/Calypso) first. It is made by a friend, and it is the one I recommend: it has online play, a paint shop, new cars and more. This repository is a second, independent port. I had already done a lot of work on it, so I'm releasing it as another option.

<img src="docs/divider.svg" alt="" width="100%">

## Pictures

<p align="center">
  <img src="docs/pictures/city.jpg" alt="Sweet Tooth above the city" width="49%">
  <img src="docs/pictures/castle.jpg" alt="Merlin's Castle" width="49%">
  <br><sub>Sweet Tooth above the city · Merlin's Castle</sub>
</p>

<p align="center">
  <img src="docs/pictures/explosion.jpg" alt="An explosion in the lobby" width="49%">
  <img src="docs/pictures/suburb.jpg" alt="The suburb" width="49%">
  <br><sub>An explosion in the lobby · The suburb</sub>
</p>

<p align="center">
  <img src="docs/pictures/match1.jpg" alt="In a match" width="49%">
  <img src="docs/pictures/garage.jpg" alt="Choosing a car" width="49%">
  <br><sub>In a match · Choosing a car</sub>
</p>

<img src="docs/divider.svg" alt="" width="100%">

## What works

<p align="center">
  <img src="docs/pictures/menu.jpg" alt="The game's own main menu, with keyboard and mouse" width="49%">
  <img src="docs/pictures/settings.jpg" alt="PC settings inside the game, in the game's own look" width="49%">
  <br><sub>The game's own main menu, with keyboard and mouse · PC settings inside the game, in the game's own look</sub>
</p>

- **Setup:** one folder, one button. It finds everything by itself, usually takes 5 to 15 minutes, updates older versions, repairs damaged files
- **The game:** story, bosses, challenge matches, training, two to four players on one screen, saving, films, trophies. Saved games from RPCS3 can
  be taken over
- **Frame rate:** 30 to 144, the display's own rate, or unlocked. The car drives, brakes, jumps and shoots the same at every rate that was
  measured (30, 60, 144)
- **Picture:** 16:9 to 32:9, up to 4K, internal resolution from 25 to 200 %, draw distance up to 200 %, effects on the graphics card
- **Upscaling:** AMD FSR 3 is built in. NVIDIA DLSS, Intel XeSS and AMD FSR 4 (Beta) are optional downloads from their makers, inside the game
- **HDR** with a small calibration window, and a page of colour settings that also works without HDR
- **Photo mode:** F3 or the pause menu. The match stands still, the camera flies anywhere, with depth of field, colours and pictures up to 8K
- **Skipping:** hold the button for a second in any film; "Skip intro" goes straight to the main menu
- **Trophies** with messages in the game and a page of their own; the names and pictures come from your copy. 27 of 40 can be earned: the others, and
  with them the platinum, need Sony's old servers
- **Updates:** PC SETTINGS, SYSTEM, "Check for updates" shows what is new, downloads it, checks it and installs it; on Windows also in *Twisted Metal Configuration*
- **Settings** in the game's own menus, nearly all of them at once, with APPLY; on Windows also outside the game in *Twisted Metal Configuration*
- **Controllers:** Xbox, PlayStation, Nintendo, 8BitDo and many others; an unknown one can be taught. Keyboard and mouse, also in the menus.
  Adaptive triggers on the DualSense, trigger vibration on Xbox One controllers and newer. Haptics, finest on a DualSense by its cable (Windows) and a Switch Pro
- **Sound:** the game's own 5.1 in matches and films, choice of the output, night mode
- No shader stutter: the shaders are prepared in advance

Played and tested on one PC (Ryzen 9 9950X3D, RTX 4090), much of it by an automatic player and by scripts.

<img src="docs/divider.svg" alt="" width="100%">

## Install

**No game files are in this repository.** You bring your own copy: the US disc, BCUS98106.

1. Take the newest version from [Releases](https://github.com/Simon3Sarkis/twisted-metal-2012-pc-recomp/releases/latest) and unpack it.
2. Put your copy, RPCS3 and the PlayStation 3 system software into the same folder. The setup can fetch the last two from their makers.
3. Start `Twisted Metal.exe` and press INSTALL.

A guide with pictures lies in the download, in English, French and Spanish:

<p align="center"><a href="https://github.com/Simon3Sarkis/twisted-metal-2012-pc-recomp/releases/latest"><img src="docs/pictures/guide.png" alt="The first pages of the guide" width="900"></a></p>

<details>
<summary><b>What exactly is needed, and what goes to the internet</b></summary>

**No game files are in this repository**, no code generated from them, no system software and no keys. (The exceptions: 16 bytes in
`runtime/src/files.cpp` that mend a known fault in some copies of the disc, and single instruction words in the patch lists, to check the right place.) You need:

- your own copy of the disc, US edition BCUS98106, as a folder or a decrypted `.iso`
- your own [RPCS3](https://rpcs3.net), as it is downloaded or installed, and the PlayStation 3 system software from playstation.com. RPCS3
  decrypts your copy once; the game does not run in it. The setup can get both from their makers when you press a button
- optional: update 1.06 of the game

Put everything into one folder, start `Twisted Metal.exe`, press INSTALL. The guide with pictures (PDF, in English, French and Spanish) lies
in the download. From the second start on the game asks this page on GitHub once at each start whether there is a newer version ("Notify me of updates" turns that off).
Everything else goes to the internet only when you press a button that says so.

</details>

<details>
<summary><b>Settings outside the game: Twisted Metal Configuration (Windows)</b></summary>

All PC settings can also be changed without starting the game.<br><br><img src="docs/pictures/configuration.jpg" width="720" alt="Twisted Metal Configuration">

</details>

<details>
<summary><b>RecompLauncher</b></summary>

The Windows release is made for [RecompLauncher](https://recomplauncher.com): `recomplauncher.json` lies in it beside the program. Easy Setup asks for three things:

1. **The game**: your own disc, USA edition BCUS98106, as a decrypted `.iso` or a folder with `PS3_GAME`.
2. **Update 1.06** (may be left out): the folder with its five packages, or RPCS3's folder if it is installed there.
3. **Your RPCS3** (`rpcs3.exe`) with the PS3 system software in it, to decrypt the game once. Or a folder with the decrypted files.

It then translates and compiles the game from your copy, which takes from a minute to a quarter of an hour. After that, Play starts the game directly. The settings are on the game's page and in the game. Everything the port writes stays in the game's folder (`recompdata`); it makes no shortcuts and does not update itself. **Set Up Again** adds the update later and repairs damaged files; saved games stay.

The port has [its own page](https://recomplauncher.com/game/twisted-metal-2012-pc-recomp) there.

</details>

<img src="docs/divider.svg" alt="" width="100%">

## Steam Deck and Linux

There is a native version, with a setup of its own: `TwistedMetal2012-v1.0.4-Linux-x64.tar.gz` on the releases page makes and installs the game on the Deck itself,
from your own copy. No Windows PC and no Proton. On the Deck's desktop put it and your copy into one folder, double click
*Install Twisted Metal* and press INSTALL. The setup gets RPCS3 for Linux, the PlayStation 3 system software and the update from their makers, if they are not there. It takes 15 to 20 minutes, once. The guide with pictures is inside. An installation made with the earlier add-on is found and goes on; saves and settings stay.
Its source is in `steam-deck/` (the game) and `linux-setup/` (the setup). Other Linux: glibc 2.38 or newer and Vulkan 1.3. On Ubuntu 24.04 the installation, menus and films were tried, matches with a real
graphics card were not: reports are welcome.

Two arenas were measured at 60 FPS; the heaviest one makes 48 to 56 with many cars. With the internal resolution at 75 % it is faster and uses less power.
It has what the Windows version has, also the photo mode, skipping and the trophy page. FSR 3 is built in; DLSS is an optional download for GeForce RTX cards. FSR 4 and XeSS exist for Windows only. HDR is offered where the system offers it, but it could not be tried yet. It needs your copy with update 1.06 or as it is on the disc (1.00), not 1.01 to 1.05.

<img src="docs/divider.svg" alt="" width="100%">

## Known problems

- Only tested with an NVIDIA card. In a PC, AMD and Intel cards are untested, and FSR 4 has never run. A player with built-in Intel Arc graphics saw wrong colours in 1.0.0; 1.0.1 has a cure
  that could not be tried on such a chip yet: **reports are very welcome**
  (PC SETTINGS, SYSTEM, SAVE A REPORT writes one file without your name and folders, and sends nothing)
- The controllers were mostly tested as pretended ones, not with every real kind
- Photo mode: in one machine room of the rooftops arena a wall is missing when your car is not in it
- When the game stalls for a longer moment (80 ms and more), the sound can have a short gap
- 5.1 was measured here, not heard; a player with such speakers says that it works. The game has no 7.1 of its own, "7.1 (simulated)" shares its rear sound
- Haptics: a DualSense by Bluetooth or on Linux, and Joy-Cons used as a pair, have only their motors. "Full" has each weapon with the update 1.06; with other versions of the game it has everything but the weapons
- Above 30 FPS the computer's cars may hurt you more than on the console (not measured)
- Very rarely an explosion has a straight edge
- No online play. Only the US disc (BCUS98106)

<img src="docs/divider.svg" alt="" width="100%">

## For the curious

<details>
<summary><b>How some parts were made</b></summary>

This is not clean-room work. The picture effects (`runtime/src/effects_*.cpp`, `runtime/src/shaders/post_*`), the work on vertices and
particles (`effects_geometry.cpp`) and functions of the sound engine (`effects_sound.cpp`) were rewritten for the PC after studying the game's own programs, and the patch lists come from reading
the game. They do the same arithmetic in the same order; none of the program's code is copied, and the sound's tables are read from
your own copy.

</details>

<details>
<summary><b>Where things are</b></summary>

| Folder | What |
|---|---|
| `tools/` | the translators for PPU and SPU code, scanners, build scripts, the list of changes that free the frame rate |
| `runtime/` | system layer, SPU runtime, sound, input, Vulkan renderer, the port's own menus |
| `launcher/` | setup, Twisted Metal Configuration, performance display, guide, packaging |
| `tests/` | tests, most of them with planted mistakes that they have to notice |
| `docs/` | `TECHNICAL.md` (commands, files, two rare freezes and their cures), `frame.md` (how a picture is made) |
| `steam-deck/` | the source of the native Steam Deck version |
| `linux-setup/` | the setup for Steam Deck and other Linux |

</details>

<details>
<summary><b>Building it yourself</b></summary>

There is no comfortable way yet. This is the order; [docs/TECHNICAL.md](docs/TECHNICAL.md) has the details.

1. Windows, Visual Studio 2022 Build Tools with clang-cl, Python 3, Ninja, Git Bash, MSYS2 with `shaderc` (ucrt64), a processor with AVX2.
2. The files of your own copy, decrypted by your own RPCS3: `EBOOT.elf` of update 1.06 to `exe/v106/`, `libsre.prx` and `libspurs_jq.prx` of system
   software 4.92 to `exe/fw492/`, the disc to `game/disc`, the update to `game/update`.
3. `bash build_tools.sh`
4. Translate: the lines that begin with `run` in `launcher/code/prepare.txt`, in their order.
5. `python tools/build_game.py`, `python tools/build_spu.py`, `python tools/build_runtime.py`
6. `python launcher/build.py program --input-layer`

Some scripts still contain fixed paths of the PC they were written on (`F:/Project PS3`).

Two things are left out here because they repeat sentences of the game: the table in `runtime/src/button_texts.h` (without it some hints name the
console's buttons) and the test of the button texts.

**Never set `TMX_MAY_HANG=1`:** the tests behind it have hung a graphics card.

</details>

<img src="docs/divider.svg" alt="" width="100%">

## Legal

"Twisted Metal" and "PlayStation" are trademarks of Sony Interactive Entertainment. This project has nothing to do with Sony and is not
approved by it. The screenshots show the game, which belongs to Sony Interactive Entertainment.

License: GPL-3.0 for the project's own code (see [LICENSE](LICENSE)), with an [additional permission](LICENSE-ADDITIONAL-PERMISSION.txt) for use with NVIDIA DLSS, Intel XeSS and AMD FSR. Parts of other projects keep their own licences, see [NOTICE.md](NOTICE.md).

Written with [Claude Code](https://claude.com/claude-code).
