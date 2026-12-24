# Twisted Metal (2012): PC port

A huge thanks to [K2XPC](https://github.com/dodoflump/K2XPC) project, couldn't been possible without the idea of using a native renderer. 

A native Windows port of Twisted Metal (Eat Sleep Play / Sony, 2012, PlayStation 3), made by static recompilation.
The game's program is translated into C++ and compiled on your own PC, from your own copy of the game.
It is not an emulator, and it is not based on ps3recomp, RPCS3 or another port: the translators for the main processor
(PPU) and the helper processors (SPU), the system layer and the Vulkan renderer were written for this project.

**Work in progress.** There are no releases or downloads yet.

## Bring your own game

**No game files are in this repository**, no code generated from them, no system software and no keys. (The one exception: 16 bytes in
`runtime/src/files.cpp` that mend a known fault in some copies of the disc.) You need:

- your own copy of the disc, US edition BCUS98106, as a folder or a decrypted `.iso`
- update 1.06 of the game
- your own [RPCS3](https://rpcs3.net) with the PlayStation 3 system software 4.92. It decrypts your copy once; the game does not run in it

## What works

Tested mostly by scripts, on one PC (Ryzen 9 9950X3D, RTX 4090):

- One program. At the first start a small setup window takes your copy, translates and compiles it; after that the game opens at once
- Story, bosses, challenge matches, training, two to four players on one screen, saving, films, trophies
- Frame rate limits from 30 to 144, the display's own rate, or unlocked
- 16:9 to 32:9, up to 4K, supersampling, the picture effects on the graphics card
- Settings in the game's own menus; keyboard, mouse, and Xbox, PlayStation and Switch
  controllers (written for all of them, not yet tried with every kind)
- No shader stutter: the shaders are prepared in advance

## Known problems

- Short gaps in the sound in big fights
- Uneven motion when the frame rate goes up and down above about 120
- Turbo by double tap was reported not to work; being looked into
- Above 30 FPS the computer's cars probably hurt you more than on the console
- Update 1.06 and system software 4.92 are still required exactly; that will be relaxed
- Only NVIDIA cards were tested on a PC. No online play

A native version for the Steam Deck runs at 30 FPS; `steam-deck/` holds its changes, without some parts that are not ready
to be shown. It can't be built from this repository alone yet.

## Where things are

| Folder | What |
|---|---|
| `tools/` | the translators for PPU and SPU code, scanners, build scripts, the list of changes that free the frame rate |
| `runtime/` | system layer, SPU runtime, sound, input, Vulkan renderer, the port's own menus |
| `launcher/` | setup window, overlay, packaging |
| `tests/` | tests, most of them with planted mistakes that they have to notice |
| `docs/` | `TECHNICAL.md` (commands, files, two rare freezes and their cures), `frame.md` (how a picture is made) |
| `steam-deck/` | changes for Linux, unfinished |

## Building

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

## Legal

"Twisted Metal" and "PlayStation" are trademarks of Sony Interactive Entertainment. This project has nothing to do with Sony and is not
approved by it.

License: GPL-3.0 for the project's own code (see [LICENSE](LICENSE)). Parts of other projects keep their own licences, see [NOTICE.md](NOTICE.md).

Written with [Claude Code](https://claude.com/claude-code).
