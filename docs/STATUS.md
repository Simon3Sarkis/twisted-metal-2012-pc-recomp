# Status

[Back to the README](../README.md)

Offline story, challenges, split screen and trophies run natively on Windows, Steam Deck and Linux, while non-NVIDIA PC graphics cards, Linux HDR and several known quirks remain untested or open. As of version 1.0.4. The numbers are our own estimates, not measurements: they say how finished a part is, with what is still open.

The overall bar in the README is the weighted mean of the areas (their share stands in the heading), and an area is the weighted mean of its parts: x1 an extra, x2 important, x3 essential.

✅ done · 🔧 in progress · 🗺️ planned

### Core game (45%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **Recompiler and runtime** | ![95%](progress/95.svg) | x3 | Custom PPU and SPU translators and system layer run the US disc (BCUS98106) natively, and 1.0.4 fixed a story-film decoder crash and two standstill causes. Only the US edition is supported, and there is no online play. |
| 🔧 | **Vulkan renderer** | ![80%](progress/80.svg) | x3 | Custom Vulkan renderer with GPU effects and precompiled shaders works on NVIDIA. Open: AMD and Intel PC cards are untested, an Intel Arc colour fix from 1.0.1 is unconfirmed, and very rarely an explosion shows a straight edge. |
| 🔧 | **Story, matches and trophies** | ![95%](progress/95.svg) | x3 | Story, bosses, challenge matches, training, films and two to four players on one screen work. Open: above 30 FPS the computer's cars may hurt you more than on the console, which was not measured. |
| 🔧 | **Sound** | ![90%](progress/90.svg) | x2 | The game's own 5.1 surround, output choice and night mode work, and 1.0.4 fixed high-FPS sound cutoffs. Open: stalls of 80 ms or more can leave a short sound gap, and 7.1 is simulated. |
| ✅ | **Game files setup** | ![100%](progress/100.svg) | x2 | One-folder setup finds files, repairs damaged installs, fetches RPCS3 and PS3 system software, and handles cut .iso names since 1.0.4. Linux requires update 1.06 or disc 1.00, not 1.01 to 1.05. |

### Platforms and input (15%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **Windows** | ![95%](progress/95.svg) | x3 | The full version, with its own settings program outside the game. Tested on one PC. |
| 🔧 | **Steam Deck and Linux** | ![85%](progress/85.svg) | x3 | Native Linux x64 build with easier setup, FSR 3 and DLSS in 1.0.4, running at 60 FPS in two Steam Deck arenas and 48 to 56 FPS in the heaviest. Open: Ubuntu 24.04 matches on a real GPU and Linux HDR are untried, and FSR 4 and XeSS are Windows only. |
| 🔧 | **Controllers, keyboard and mouse** | ![90%](progress/90.svg) | x2 | Xbox, PlayStation, Nintendo, 8BitDo, unknown pad mapping, menus and smooth mouse camera (1.0.4) work. Most controller types were tested as simulated pads rather than every real model. |
| 🔧 | **Triggers and haptics** | ![90%](progress/90.svg) | x2 | DualSense adaptive triggers, Xbox One+ trigger vibration and Full haptics across controllers with motors work. DualSense over Bluetooth or on Linux and Joy-Con pairs use motors only, and weapon haptics require update 1.06. |

### Performance (15%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| 🔧 | **High frame rates** | ![95%](progress/95.svg) | x3 | 30 to 144 FPS, the rate of the display, or unlocked. Driving, braking, jumping and shooting were measured the same at 30, 60 and 144. |
| ✅ | **No shader stutter** | ![100%](progress/100.svg) | x2 | Shaders are prepared in advance during setup, and 1.0.4 fixed a black startup window with the overlay on and two standstill causes. |
| 🔧 | **Steam Deck performance** | ![85%](progress/85.svg) | x2 | Two arenas run at 60 FPS on Steam Deck, while the heaviest arena makes 48 to 56 FPS with many cars (75% internal resolution helps speed and power). |

### Picture (12%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| ✅ | **Resolution and widescreen** | ![100%](progress/100.svg) | x3 | Supports up to 4K output, 25% to 200% internal resolution, up to 200% draw distance and 16:9 to 32:9 aspect ratios. |
| 🔧 | **Upscaling** | ![85%](progress/85.svg) | x3 | FSR 3 is built in and DLSS is downloadable on Windows and Linux; XeSS and FSR 4 (Beta) are Windows only. Open: FSR 4 has never run on real hardware, and AMD and Intel PC cards are untested. |
| 🔧 | **HDR and colours** | ![95%](progress/95.svg) | x2 | HDR with a calibration window and colour settings work on Windows. Linux HDR is offered by the system but has not been tried yet. |
| 🔧 | **Photo mode** | ![95%](progress/95.svg) | x2 | Pauses matches with a free camera, depth of field, colour settings and captures up to 8K. Open: one machine room in the rooftops arena misses a wall when your car is outside it. |

### Player features (13%)

| | Part | Progress | Weight | What it means |
|---|---|---|---|---|
| ✅ | **Settings menus** | ![100%](progress/100.svg) | x3 | Nearly all PC settings apply live inside the game's own menus, plus Twisted Metal Configuration outside the game on Windows. |
| ✅ | **Built-in updates** | ![100%](progress/100.svg) | x2 | Checks GitHub, shows changes, downloads, verifies and installs updates in-game and in the Windows configuration tool. |
| ✅ | **Film skipping and trophies** | ![100%](progress/100.svg) | x2 | Skip intro, hold to skip a film, and a page for the trophies. 27 of 40 can be earned; the others need Sony's old servers. |
| ✅ | **Saved games and reports** | ![100%](progress/100.svg) | x2 | RPCS3 saves can be imported, and Save a report works on Windows and Linux (including the last session log since 1.0.4). |
| ✅ | **RecompLauncher support** | ![100%](progress/100.svg) | x1 | The Windows version works with RecompLauncher and has [its own page](https://recomplauncher.com/game/twisted-metal-2012-pc-recomp) there. |
