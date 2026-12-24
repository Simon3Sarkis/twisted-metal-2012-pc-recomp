"""python3 build_linux.py [game] [runtime] [-j N]     inside WSL: the game's translated code and the runtime for Linux (Steam Deck). Objects in ../out. At low priority, 8 at once"""
import os, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parent; os.chdir(R); X = {k: v for k, v in (x.split('=', 1) for x in sys.argv[1:] if '=' in x)}; O = Path(X.get('out', '../out')); (O / 'obj').mkdir(parents=True, exist_ok=True); a = [x for x in sys.argv[1:] if '=' not in x]; jobs = a[a.index('-j') + 1] if '-j' in a else '8'; want = [x for x in a if x in ('game', 'runtime', 'sdl', 'tests', 'record', 'nolink', 'gpu')] or ['game']
CC = '/usr/lib/llvm-20/bin/clang++'; q = lambda p: str(p).replace(' ', '$ ').replace(':', '$:')
base = '-std=c++20 -O2 -g1 -fms-extensions -fno-strict-aliasing -Xclang -fms-volatile -stdlib=libc++ -ffp-contract=off -march=haswell -mtune=znver2 -mno-fma4 -fno-math-errno -fno-omit-frame-pointer -Iruntime/linux/include -Iruntime/include -w'
pgo = {'make': ' -fprofile-generate -mllvm -disable-vp=true -mllvm -sampled-instrumentation=true', 'use': ' -fsplit-machine-functions -fprofile-use=../pgo/tmx.profdata -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date'}.get(X.get('pgo'), ''); base += pgo + (' -DTMX_SPU_EVERY_CHANNEL' if X.get('channels') == 'all' else '')   # pgo=make: a program that counts what is used; pgo=use: built after those counts
n = f'builddir = {O}\nrule cc\n  command = nice -n 15 {CC} {base} $f -MMD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n  description = $in\nrule ar\n  command = rm -f $out && /usr/lib/llvm-20/bin/llvm-ar rcs $out @$out.rsp\n  rspfile = $out.rsp\n  rspfile_content = $in\n  description = $out\n'
goals = []
def objs(files, tag, f):
    global n; r = []
    for s in files: o = f'{O}/obj/{tag}_{s.stem}.o'; n += f'build {o}: cc {q(s)}\n  f = {f}\n'; r.append(o)
    return r
def lib(name, o): global n; n += f'build {O}/{name}: ar {" ".join(o)}\n'; goals.append(f'{O}/{name}')
if 'game' in want:
    lib('libgame_ppu.a', objs(sorted(Path('generated/ppu').glob('ppu_*.cpp')), 'ppu', ''))
    lib('libgame_spu.a', objs(sorted(Path('generated/spu').glob('*.cpp')) + [Path('runtime/src/spu_run.cpp')], 'spu', '-DTMX_SPU_ONLY_NARROW -frounding-math -Wno-unused-label'))
    lib('libgame_sony.a', [o for l in ('libsre', 'libspurs_jq') for o in objs(sorted(Path('generated', l).glob('*.cpp')), l, '-frounding-math')])
if 'runtime' in want:
    L = Path('launcher'); names = '-D_stricmp=strcasecmp -D_strnicmp=strncasecmp'; rt = f'-frounding-math -Ithird_party -Iruntime/src -I{L}/third_party/sdl3/include -DTMX_INPUT_LAYER=1 {names}'; ui = f'{names} -DUNICODE -D_UNICODE -DNOMINMAX -DTMX_INPUT_LAYER=1 -DTMX_OVERLAY=1 -I{L} -I{L}/shared -I{L}/src -I{L}/third_party/imgui -I{L}/third_party/sdl3/include -Ithird_party -Iruntime/src'
    U = lambda *x: [L / f'{f}.cpp' for f in x]; o = objs(sorted(Path('runtime/src').glob('*.cpp')) + [Path('linux_names/names.cpp')], 'rt', rt) + objs(U('code/parts', 'overlay/connect'), 'join', '-frounding-math ' + ui)
    o = [x.replace('rt_main.o', 'rt_main.o') for x in o] + objs(U('overlay/overlay', 'src/raster', 'src/options', 'src/pointer', 'src/pc_settings', *(f'shared/ui/{f}' for f in ('overlay/overlay_text', 'overlay/pause_menu_draw', 'overlay/pause_menu_state', 'overlay/fps_overlay', 'fonts_inter', 'menu_cursor')), *(f'third_party/imgui/{f}' for f in ('imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets'))), 'ui', ui)
    o += objs(sorted(Path('runtime/linux').glob('*.cpp')), 'linux', f'-Ithird_party -I{L}/shared -I{L}/third_party/imgui')
    n = n.replace('rt_main.o: cc runtime/src/main.cpp\n  f = ', 'rt_main.o: cc runtime/src/main.cpp\n  f = -Dmain=tmx_main '); lib_ = [f'{O}/libgame_{x}.a' for x in ('ppu', 'spu', 'sony')]
    n += f'rule link\n  command = nice -n 15 {CC}{pgo if 'generate' in pgo else ''} -stdlib=libc++ -static-libstdc++ -static-libgcc -fuse-ld=/usr/lib/llvm-20/bin/ld.lld -Wl,--gc-sections -Wl,--no-dependent-libraries -Wl,--error-limit=0 -Wl,-z,now -Wl,--build-id -o $out @$out.rsp -Wl,--start-group {" ".join(lib_)} -Wl,--end-group ../sdl/libSDL3.a /usr/lib/llvm-20/lib/libc++abi.a -lpthread -ldl -lm\n  rspfile = $out.rsp\n  rspfile_content = $in\n  description = $out\n'
    n += f'build {O}/tmx: link {" ".join(o)} | {" ".join(lib_)} ../sdl/libSDL3.a\n'; n += f'build {O}/objects: phony {" ".join(o)}\n'; goals.append(f'{O}/objects' if 'nolink' in want else f'{O}/tmx')
    if 'record' in want:                                              # tests/spu/replay: a program that writes down what an SPU receives and gives, and one that plays it again
        W = ['16spu_read_channelERNS_3SpuEPhj', '17spu_channel_countERNS_3SpuEPhj', '17spu_write_channelERNS_3SpuEPhjj', '11spu_commandERNS_3SpuEPhj', '13spu_event_dueERNS_3SpuEb', '8spu_stopERNS_3SpuEPhjj', '8spu_loadERNS_3SpuEPKNS_10SpuProgramEj', '15spu_overwrittenERNS_3SpuEjjj', '8spu_stepERNS_3SpuEPhj']
        r = objs([Path('tests/spu/replay/record.cpp'), Path('tests/spu/replay/replay.cpp')], 'replay', '-DTMX_SPU_ONLY_NARROW -frounding-math'); wrap = ' '.join('-Wl,--wrap=_ZN3tmx' + x for x in W); n += n[n.index('rule link\n'):n.index(f'build {O}/tmx: link')].replace('rule link', 'rule linkrec').replace(' -o $out', f' {wrap} -o $out')
        n += f'build {O}/tmx_rec: linkrec {" ".join(o)} {r[0]} | {" ".join(lib_)} ../sdl/libSDL3.a\nbuild {O}/replay: link {r[1]} | {" ".join(lib_)}\n'; goals += [f'{O}/tmx_rec', f'{O}/replay']
    if 'gpu' in want and 'runtime' in want:                                # tests/gpu/replay: plays recorded pictures through the renderer, for its speed and its pictures
        r = objs([Path('tests/gpu/replay.cpp')], 'gpu', rt + ' -Itests/gpu') + [f'{O}/obj/rt_{x}.o' for x in ('passes', 'passes_a', 'passes_b', 'post_game', 'rsx', 'pipes', 'programs', 'surfaces', 'direct', 'shelf', 'shaders', 'decode', 'vk', 'state')] + [f'{O}/obj/linux_{x.stem}.o' for x in sorted(Path('runtime/linux').glob('*.cpp')) if x.stem not in ('start', 'draw', 'window', 'failure')]
        n += f'build {O}/replay_gpu: link {" ".join(r)} | {" ".join(lib_)} ../sdl/libSDL3.a\n'; goals.append(f'{O}/replay_gpu')
    if 'tests' in want:                                               # tests/system: the runtime without the parts that need the game's code
        out_of = {f'{O}/obj/rt_{x}.o' for x in ('main', 'modules', 'game_menus', 'pause_menu', 'menu_book', 'menu_movie', 'names')}; T = sorted(Path('tests/system').glob('*.cpp'), key=lambda p: p.stem != 'system'); T = [x for x in T if x.stem != 'video'] + [Path('tests/linux/extra.cpp')]      # video.cpp makes its films with Windows' own encoder
        x = objs(T, 'sys', rt + ' -Itests/system -Itests/linux -include tests/linux/extra.h') + [y for y in o if '/obj/rt_' in y and y not in out_of] + [y for y in o if '/obj/linux_' in y and '_resources' not in y] + [f'{O}/obj/ui_fonts_inter.o']
        n = n.replace('sys_system.o: cc tests/system/system.cpp\n  f = ', 'sys_system.o: cc tests/system/system.cpp\n  f = -Dmain=tmx_main ').replace('cc tests/linux/extra.cpp\n  f = ', 'cc tests/linux/extra.cpp\n  f = -DTMX_EXTRA '); n += f'build {O}/system: link {" ".join(x)} | {" ".join(lib_)} ../sdl/libSDL3.a\n'; goals.append(f'{O}/system')
f = O / 'build.ninja'; f.write_text(n + 'default ' + ' '.join(goals) + '\n'); sys.exit(subprocess.call(['ninja', '-f', str(f), '-j', jobs, '-k', '30']))
