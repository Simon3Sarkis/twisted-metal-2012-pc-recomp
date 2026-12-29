"""lay.py BUILT OUT     lays the download for Steam Deck and Linux together: this repository and what was built (BUILT), into the folder OUT
BUILT holds: window (window/build.sh), twisted-metal (steam-deck/build_linux.py runtime split public pgo=use), ppu (the translator: clang++-20 -std=c++20 -O2 -static-libstdc++ -static-libgcc tools/ppu/{main,analyze,emit}.cpp),
llvm (pack/pack_llvm.sh), python (pack/pack_python.sh), libshaderc_shared.so.1 (pack/make_sc.sh), films/libavcodec.so.62 and libavutil.so.56 (pack/make_ff.sh, make_ff2.sh; libavcodec.so.58 under the name that the game looks for first),
empty/libOpenGL.so.0 (an empty library of that name), licenses (the texts named in game/top/licenses/READ-ME-FIRST.txt), guide (the PDFs, launcher/packaging/guide/make_guide.py), all of it for Linux"""
import shutil, sys
from pathlib import Path
H = Path(__file__).resolve().parent; R = H.parent; D = R / 'steam-deck'
def wanted(B):
    w = {}
    def tree(a, to):
        for p in sorted(Path(a).rglob('*')):
            if p.is_file() and '__pycache__' not in p.parts: w[(f'{to}/' if to else '') + p.relative_to(a).as_posix()] = p
    tree(H / 'game/top', ''); tree(B / 'licenses', 'licenses'); tree(B / 'guide', ''); tree(H / 'engine', 'setup/engine'); tree(B / 'python', 'setup/python'); tree(B / 'llvm', 'setup/llvm'); tree(D / 'runtime/include', 'setup/include'); tree(H / 'game/files', 'setup/files'); tree(B / 'films', 'setup/files/lib/films'); tree(B / 'empty', 'setup/lib/empty')
    w |= {'setup/setup.sh': H / 'setup.sh', 'setup/play.sh': H / 'game/play.sh', 'setup/window': B / 'window', 'setup/tools/ppu/ppu': B / 'ppu', 'setup/profile.profdata': H / 'game/profile.profdata', 'setup/files/twisted-metal': B / 'twisted-metal', 'setup/files/gamecontrollerdb.txt': R / 'launcher/third_party/sdl3/gamecontrollerdb.txt', 'setup/files/lib/shaders/libshaderc_shared.so.1': B / 'libshaderc_shared.so.1'}
    for n in ('link_prx.py', 'patches.txt', 'patches_100.txt'): w[f'setup/tools/ppu/{n}'] = D / 'tools/ppu' / n
    for n in ('prx.py', 'spu_library.py', 'spu_programs.py'): w[f'setup/tools/scan/{n}'] = D / 'tools/scan' / n
    for n in ('translate.py', 'isa.py', 'facts.py', 'sizes.json'): w[f'setup/tools/spu/{n}'] = D / 'tools/spu' / n
    for n in ('module.cpp', 'parts.h'): w[f'setup/code/{n}'] = D / 'launcher/code' / n
    tree(H / 'code', 'setup/code/linux')
    for n in ('game.py', 'saves.py', 'disc_names.txt', 'words_fr.json', 'words_es.json'): w[f'setup/game/{n}'] = H / 'game' / n
    return w
if __name__ == '__main__':
    B, O = map(Path, sys.argv[1:3])
    for to, p in wanted(B).items(): t = O / to; t.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(p, t); t.chmod(0o755 if to.endswith(('.sh', '.desktop', 'setup/window', 'bin/clang', 'bin/lld', 'bin/python3', 'ppu/ppu', '/twisted-metal')) else 0o644)
