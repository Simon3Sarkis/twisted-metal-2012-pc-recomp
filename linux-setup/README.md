# The setup for Steam Deck and other Linux

One download that makes and installs the game on the device itself, from the player's own copy: no Windows PC, no Wine or Proton, no administrator.
What the player does stands in `game/top/README.txt` and in the guide of the download.

| Place | What |
|---|---|
| `setup.sh`, `engine/` | what starts, and the setup itself (Python): `app.py`, `pages.py` (the pages), `find.py` (looks through the player's folder), `build.py` (the steps: decrypt with the player's RPCS3, translate, compile, copy; goes on where it was), `rpcs3.py`, `ps3.py`, `fetch.py`, `desk.py`, `picker.py` (the system's own window for choosing a file) |
| `window/` | the window: SDL 3 and Dear ImGui, drawn by the processor. `window/build.sh` builds it with the game's look out of `steam-deck/launcher` |
| `game/` | everything that is this game and no other: `game.py`, texts, the start script, what lies beside the setup in the download |
| `code/` | small headers with which the translated game is compiled for Linux without the headers of a system |
| `pack/` | takes clang, lld and Python out of an Ubuntu 24.04; builds SDL, the small shader library and the H.264 decoder |
| `guide/` | the texts of the guide in three languages (made into PDFs by `launcher/packaging/guide/make_guide.py`) |
| `lay.py` | lays the download together |
| `tests/` | with a made-up game, a made-up RPCS3 and the real compiler. In Linux: `python3 tests/find_test.py`, `fetch_test.py`, `chain_test.py LLVM`, `pages_test.py LLVM WINDOW`, `mutants.py LLVM`, `words_test.py engine game` |

LLVM: a folder made by `pack/pack_llvm.sh`. Licences of everything that comes along: `game/top/licenses/READ-ME-FIRST.txt`.
