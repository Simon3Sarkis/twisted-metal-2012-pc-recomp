# How it works: commands, files, two freezes

Working notes, written while the port was made. Numbers are from one PC (Ryzen 9 9950X3D, RTX 4090).

## Commands
| | |
|---|---|
| Build the translator | `bash build_tools.sh` |
| Prepare Sony's libraries (once) | `python tools/ppu/link_prx.py exe/fw492/libsre.prx 0x02000000 exe/fw492/libsre.elf`, the same for `libspurs_jq` at `0x02040000`, `python tools/scan/spu_library.py exe/fw492/spu` |
| Translate them | `build/tools/ppu.exe --module libsre 1000 exe/fw492/libsre.elf generated/libsre`, `build/tools/ppu.exe --module libspurs_jq 1100 exe/fw492/libspurs_jq.elf generated/libspurs_jq` |
| Take the SPU programs out of the game | `python tools/scan/spu_programs.py exe/v106/EBOOT.elf exe/v106/spu` |
| Translate and compile the SPU programs | `python tools/spu/translate.py exe/v106/spu exe/fw492/spu generated/spu`, then `python tools/build_spu.py` |
| Test SPU instructions, and the test itself | `python tests/spu/run.py --seed N`, `python tests/spu/mutate.py`, `python tests/spu/opcodes.py` |
| Compare the game's SPU code both ways | `bash tests/spu/real.sh SEED`, `bash tests/spu/flow.sh`, `python tests/spu/quick.py`, `python tests/spu/fuzz.py --seed N` |
| Run recorded SPU jobs again, translated and native | `python tests/spu/jobs.py [FILES] --abi` (also `--loops`, `--mutate`), `python tests/spu/native.py`, `python tests/spu/picture.py` (also `--mutate`) |
| Translate | `build/tools/ppu.exe exe/v106/EBOOT.elf generated/ppu --patches tools/ppu/patches.txt` |
| Compile the game (a few minutes) | `python tools/build_game.py` |
| Test instructions | `python tests/ppu/run.py --seed N` |
| Check that the test notices mistakes | `python tests/ppu/mutate.py` |
| Test C programs | `bash tests/ppu/programs/run.sh` |
| Test waiting loops, and the test itself | `python tests/ppu/wait.py`, `python tests/ppu/wait.py --mutate` |
| Build the runtime and link the game | `python tools/build_runtime.py` |
| Start the game | `build/runtime/tmx.exe` from the project folder; `TMX_SECONDS=20` ends it with a report, `TMX_TRACE=1` logs every call, `TMX_SOUND=0` is silent, `TMX_SOUND_FILE=file` records the sound, `TMX_USER=folder` for saves, `TMX_DUMP=folder` writes the SPUs' memory when it stops; log in `build/run/log.txt` |
| The player's settings | `user/settings.ini`, made with explanations when it is missing: picture, sound, mouse, keys. The settings below win over it |
| Picture settings | `TMX_WINDOW_SIZE=1280x720`, `TMX_FULLSCREEN=1`, `TMX_VSYNC`, `TMX_SCALE=2`; `TMX_WINDOW=0` runs without a window |
| Settings for tests | `TMX_SHOT=folder` with `TMX_SHOT_AT=300,12.5s,+5s` saves pictures, `TMX_PRESS="29:cross/0.3,150:r2/20"` or `@file` presses buttons, `TMX_STATS=1` logs times and how busy the SPUs are, `TMX_VK_CHECK=1` with `VK_ADD_LAYER_PATH=C:/msys64/ucrt64/bin` validates, `TMX_NULL_GPU=1` draws nothing |
| Test the graphics | `python tests/gpu/run.py`, `python tests/gpu/run.py --mutate decode` (or `rsx`) |
| Read SPU code from such a dump | `python -I tools/scan/dis_spu.py FILE 0 FROM:COUNT` |
| Stress-test the system layer | `python tests/system/run.py`, `python tests/system/run.py --mutate` |
| Names of the imports | `python tools/nid/imports.py [LIBRARY]` |

## Files
| Path | What |
|---|---|
| `game/disc` | copy of the disc folder, BCUS98106 1.00 (13 GB) |
| `game/update` | copy of update 1.06 from RPCS3's dev_hdd0 |
| `exe/v106/EBOOT.elf` | **the target**, decrypted from the update, sha1 cab01190660ca4548e071bfb01e5a658bfd1bd54 |
| `exe/fw492` | copies of `libsre.sprx` and `libspurs_jq.sprx` from the installed firmware 4.92, decrypted with RPCS3, and what was made from them |
| `exe/sdat` | copies of the two `tmxconfig.sdat`, the disc's decrypted with RPCS3 |
| `exe/v100` | decrypted disc EBOOT and `PsnEula.ppu.prx`, for comparison |
| `tools/scan/scan_eboot.py` | the survey; results in `exe/*/scan.json` |
| `tools/scan/psarc_list.py` | lists PSARC archives |
| `tools/ppu`, `runtime/include/tmx/ppu.h` | the PPU translator and the CPU model its output uses |
| `generated/ppu`, `generated/spu` | the translated game |
| `build/capture` | recordings: whole frames for `tests/gpu`, SPU jobs for `tests/spu` (2.3 GB, game data) |
| `launcher`, `tools/make_release.ps1` | the launcher and the release; described in their own files |
| `tools/spu`, `runtime/include/tmx/spu.h`, `runtime/src/spu_run.cpp` | the SPU translator, the SPU model, the runner |

`game/`, `exe/`, `generated/` and `build/` hold game or firmware data or code made from it: never put them in source control. Copies were compared with the originals by name and size.

## The first freeze (23 December 2026) and the net under it
- **What it was.** The game stood still for ever at the first physics step after a start (once in roughly 800 to 1,500 starts, processor 98 % busy). A gap in Havok's own job queue, not in our translation:
  an SPU task that has found nothing six times opens the queue's lock and signs off only later, under the lock taken again (`05_elf` 04928-04958, 031C0-03214; the same code in 03, 04, 06). A PPU thread that adds
  a job in between still counts the task, starts none (`A3CD88`, LA3D0F0) and waits for ever. It can happen in any step, not only the first. A job of another kind can be left behind even without the exact moment
  (the started count +64 is wrong by design, so counted tasks take it for looked after); the net covers that too.
- **Proof.** Full dump of the standing game. The numbers of the queue's lock give the order: 28-2C last looks of five tasks, 2D main, 2E-32 five sign-offs.
  Main's semaphore released by hand: the game went on after 0.4 ms.
- **Cure.** `runtime/src/sync.cpp`, `job_left_behind`: a thread that waits for a job at one of the four places (return addresses A3AC50, A3BD44, A3D4C0, A400C8) looks every 2 ms. No task counted and a job for
  tasks in the queue: it takes itself off the waiting list under the queue's lock and releases its own semaphore; the library goes round once more and starts a task. The log says `job queue: ...`.
- **Tests.** `tests/system/jobs.cpp` (every state by hand; a small model of the library with the gap) and `jobs.mutants.py`. In the game: a test build that holds tasks in the gap (`TMX_TEST_GAP`; never in a release).
- **For the next games.** An old library may rely on two steps being "practically at once". With threads that the PC can take away at any time they are not. Look for "counted but gone": who still counts somebody that will not look again?

## The second freeze (23 December 2026): the job queue of the car textures
- **What it was.** While a level or a car loads, the game blends the cars' textures with SPU jobs (its sixth job queue; pointers at 17DFD44: queue, port). Their descriptions lie in memory that belongs to the picture and is written again two
  pictures later. The game never waits for the jobs before it does that. On the console two pictures are 67 ms, which is probably always enough; here they are 33 ms at 60 pictures a second and 14 ms at 144. A late job then reads other data, the queue stops with
  error 80410A1E, and the main thread, which goes on filling the ring, waits for ever.
- **How often.** The standstill itself was seen once, in 357 minutes of matches with 314 level loadings on a PC at 100 %. With every job held back by 50 ms in a test program the queue stopped in 4 of 4 starts; there nobody waited for the standstill.
- **Cure.** Two lines of the group ALWAYS in `tools/ppu/patches.txt` (on at 30, too) and `blend_done` in `runtime/src/rate.cpp`: at 4EE04C, the only place where the two blocks change hands, the game waits until no job of this queue is open
  (done == pushed). 4EE4A4 gives the ring 800 bytes more for threads that wait for room. After one second without an end it goes on and says so. The log has one line a loading: `car textures: waited N times ...`.
- **Why "done == pushed" and not "done >= what was pushed before".** `done` only counts. Up to four SPUs work at once, and a later job that ends first was counted in place of an older one that was still open. That was the first version of the cure.
- **Proof.** Jobs held back by 50 ms (100 at 30), every third one twice as long: first version 266 descriptions changed under a job in 36 loadings, two queues stopped; this version 0 in 115 loadings with over 7,625 jobs held, none stopped.
- **What it costs.** On a busy PC about a quarter of a second in all for each loading (worst 0.44 s, longest single wait 91 ms). Never while driving (two match games of about 6 minutes each).
- **Tests.** `tests/system/blend.cpp`, `blend.mutants.py` (the first version of the cure is one of the planted mistakes).
- **For the next games.** Memory that is used again after a fixed number of pictures is a clock. With more pictures a second it runs faster. Look for work that is started and never waited for, first of all while loading.

## SPU programs
`tools/scan/spu_programs.py` extracts them to `exe/v106/spu`, `tools/spu/census.py` follows their code (`tools/spu/isa.py` decodes).
| Kind | Number | Notes |
|---|---|---|
| ELF | 11 | six at 0x3000: 00 and 02 (no names, purpose not known yet), 03 to 06 (named `spu_net_9-0`, taken to be Havok); five at 0x4000: 36 to 40, BoomRangBuss audio plug-ins |
| Job | 30 | SPURS job queue, `JOBCRT Ver13` at +0x30, size in the header, linked at 0 and relocatable |
| Policy module | 1 | file 0xED6280, one pointer to it at 0xF3598C, no header; taken to be the job queue's module, load address 0xA00 is an assumption |

- No reachable word is undecodable.
- Functions reached only through pointers and jump tables are found from addresses in the data and from what stands behind the end of a block. The remaining
  places with a `bi $0` word outside the programs are single hits in data (0x35000000 is also 2^-21).
- Channels: 0, 1, 2, 8, 11, 13, 16 to 24, 27 to 30.
- Not checked: SPU programs inside the compressed archives of `game/`.
