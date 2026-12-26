# Parts of other projects

The project's own code is under the GPL-3.0 (`LICENSE`), with an additional permission for use with NVIDIA DLSS, Intel XeSS and AMD FSR (`LICENSE-ADDITIONAL-PERMISSION.txt`). These parts come from others and keep their licences:

| Part | Where | Licence and its text |
|---|---|---|
| rexglue SDK (setup window, pause menu, overlay; changed), with portions of the Xenia project | `launcher/shared`, `launcher/src/launcher_dialog.*`, `launcher/tests/pause` | BSD 3-Clause, `launcher/shared/LICENSE` |
| Dear ImGui | `launcher/third_party/imgui` | MIT, `launcher/third_party/imgui/LICENSE.txt` |
| SDL 3 (headers and a built library) and SDL_GameControllerDB | `launcher/third_party/sdl3` | zlib, `launcher/third_party/sdl3/LICENSE.txt`, `launcher/packaging/licenses` |
| Vulkan headers | `third_party/vulkan`, `third_party/vk_video` | Apache 2.0 or MIT, in the heads of the files |
| Anton (font) | `launcher/fonts` | SIL Open Font License 1.1, `launcher/fonts/Anton-OFL.txt` |
| Inter (font) | `launcher/shared/ui/fonts_inter.cpp` | SIL Open Font License 1.1, in the head of the file |
| Table of SPU opcodes for a test, from the Linux kernel (`arch/powerpc/xmon/spu-insns.h`, Copyright 2006 Free Software Foundation) | `tests/spu/opcodes.py` | GPL-2.0-or-later |

`launcher/packaging/LICENCES.txt` lists what a built package would contain in addition (LLVM, Python, shaderc).
On the Steam Deck the films are decoded by the system's FFmpeg (LGPL), which is loaded at run time. For other Linux the download brings FFmpeg 4.4 with nothing but its H.264 decoder (LGPL 2.1 or later) and its source; `linux-setup/game/top/licenses/READ-ME-FIRST.txt` lists everything in that download.
