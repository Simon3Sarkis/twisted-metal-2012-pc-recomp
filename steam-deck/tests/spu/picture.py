"""Tests the native versions of SPU programs: python tests/spu/picture.py [FILES] [settings of picture.cpp]
    --mutate     plants mistakes in effects_picture.cpp, one at a time; every one has to be noticed
    --src DIR   the sources, default runtime/src     --include DIR   runtime/include   --lib FILE   the translated programs, default build/spu_every/spu.lib (TMX_OUT=build/spu_every TMX_FLAGS=-DTMX_SPU_EVERY_CHANNEL python tools/build_spu.py: every channel goes through the test)     --out DIR   default build/tests/spu/picture
FILES: default build/capture/jobs/some*.jobs"""
import concurrent.futures as cf, os, shutil, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parents[2] if (Path(__file__).resolve().parents[2] / 'runtime').exists() else Path('F:/port'); os.chdir(R)
CL = r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\Llvm\x64\bin\clang-cl.exe'
FLAGS = '-nologo -std:c++20 -O2 -EHsc -arch:AVX2 -W4 -clang:-ffp-contract=off -clang:-frounding-math -D_CRT_SECURE_NO_WARNINGS -DTMX_SPU_EVERY_CHANNEL -DNOMINMAX -Wno-unused-label -Wno-unused-function'.split()
T = Path(__file__).resolve().parent; INC = 'runtime/include'
def take(a, name, default):
    if name not in a: return default
    i = a.index(name); v = a[i + 1]; del a[i:i + 2]; return v
def build(out, src, lib):
    out.mkdir(parents=True, exist_ok=True); exe = out / 'picture.exe'; files = [T / 'picture.cpp', Path(src) / 'effects_native.cpp', Path(src) / 'effects_picture.cpp']
    if exe.exists() and exe.stat().st_mtime > max(p.stat().st_mtime for p in [*files, *Path(src).glob('effects_*.h'), T / 'picture_plain.h', *Path(INC).glob('tmx/*.h'), Path(lib)]): return exe
    r = subprocess.run([CL, *FLAGS, f'-I{src}', f'-I{T}', f'-I{INC}', *map(str, files), str(lib), f'-Fe{exe}', f'-Fo{out}\\', '-link', '-stack:67108864'], capture_output=True, text=True)
    print((r.stdout + r.stderr)[-6000:] if r.returncode or 'warning' in r.stdout + r.stderr else '', end='')
    if r.returncode: sys.exit(1)
    return exe
MISTAKES = [ # what stands in effects_picture.cpp, what is planted
    ('mad(at(1), all(15.0f), mad(at(-1), all(15.0f), at(-3)))', 'mad(at(-1), all(15.0f), mad(at(1), all(15.0f), at(-3)))'), ('all(20.0f)', 'all(21.0f)'), ('y0 = edges & 1 ? DE_ : 0', 'y0 = 0'), ('!(edges & 4) && edges & 8', 'edges & 8'), ('part_ = all(y & 1 ? 0.25f : 0.75f)', 'part_ = all(y & 1 ? 0.75f : 0.25f)'),
    ('mad(wo, o, k ? mad(we, e, sum[i]) : mul(we, e))', 'mad(we, e, k ? mad(wo, o, sum[i]) : mul(wo, o))', '--random', '1500', '--only', '17'), ('_mm256_testz_si256(any, all(0xFF000000u))', '_mm256_testz_si256(any, all(0xFE000000u))'), ('mad(sub(a, v), w, v)', 'mad(sub(a, v), w, a)'), ('n = inverse(w); ', 'n = inverse(add(w, all(0x1p-8f))); '),
    ('all(0x3727C5ACu)', 'all(0x3727C5ADu)'), ('all(9.0f)', 'all(8.0f)'), ('mul(closeness(z, beside(zo)), all(3.0f))', 'mul(closeness(z, near_(zo)), all(3.0f))'), ('0, 2, 1, 3, 2, 4, 3, 5', '0, 2, 1, 3, 2, 4, 3, 4'),
    ('if (edges & 4) q[r][3] = 0;', ''), ('(r == R + 1 && edges & 2)', '(r == R + 1 && edges & 32)'), ('add(add(w.c, w.h), add(w.v, w.d))', 'add(add(add(w.c, w.h), w.v), w.d)'), ('mad(k1, k1, all(1.0f))', 'mad(k1, k1, all(0.9999999f))'), ('own = y / 2 + 1, other = y & 1 ? own + 1 : own - 1', 'own = y / 2 + 1, other = y & 1 ? own - 1 : own + 1'),
    ('(y & 1) * 8; const u8* d', '(1 - (y & 1)) * 8; const u8* d'), ('0x3A800000), ba', '0x3B000000), ba'), ('smoky = t.any[own] || t.any[other]', 'smoky = t.any[own]'), ('_mm256_blendv_ps(fi(c), fi(d), eight)', '_mm256_blendv_ps(fi(d), fi(c), eight)'), ('all(0x3FFu)', 'all(0x1FFu)'),
    ('all(0x3B808081u)', 'all(0x3B808080u)'), ('in_[12] && edges & 16', 'in_[12]'), ('number(in_ + 24) * 16', 'number(in_ + 24) * 15'), ('pack(sub(a, b), c.r', 'pack(a, c.r'), ('all(1 / 16.0f)', 'all(1 / 15.0f)'), ('0xBE0CD4FDu', '0xBE0CD4FCu'),
    ('sum = _mm_add_ps(sum, _mm256_castps256_ps128(logs[1])); sum = _mm_add_ps(sum, _mm256_extractf128_ps(logs[0], 1));', 'sum = _mm_add_ps(sum, _mm256_extractf128_ps(logs[0], 1)); sum = _mm_add_ps(sum, _mm256_castps256_ps128(logs[1]));'), ('q = _mm_fmadd_ps(_mm_fnmadd_ps(q, _mm256_castps256_ps128(count), sum), r, q);', ''),
    ('(dy[i] < 0)', '0'), ('n == 6 ? 40 : 256', 'n == 6 ? 42 : 256'), ('(511 + (i + 1)', '(512 + (i + 1)'), ('y <= last - 16; y++) look(y);', 'y <= last - 1; y++) look(y);'), ('look(last);', ''), ('x0 = edges & 4 ? EDGE : 0', 'x0 = 0'), ('if (n > 2) n = n + 1 & ~1u;', ''), ('n >> 3, 8u', 'n >> 3, 6u'),
    ('(y >= BH && edges & 2)', '(y >= BH + 1 && edges & 2)'), ('(x < 0 && edges & 4) ||', ''), ('_mm256_blendv_epi8(now, old, still)', 'now'), ('_mm_add_ps(_mm_add_ps(s, _mm_load_ps(p + 4 * at)), _mm_load_ps(p - 4 * back))', '_mm_add_ps(_mm_add_ps(s, _mm_load_ps(p - 4 * back)), _mm_load_ps(p + 4 * at))', '--random', '600', '--only', '24'),
]
def one_mistake(n, files, out, src, lib):
    old, new, *more = MISTAKES[n]; o = (out / f'm{n}').resolve(); (o / 'src').mkdir(parents=True, exist_ok=True); s = (Path(src) / 'effects_picture.cpp').read_text(encoding='utf-8')
    if s.count(old) != 1: return n, f'"{old}" is there {s.count(old)} times', False
    for f in ('effects_simd.h', 'effects_native.cpp'): shutil.copy2(Path(src) / f, o / 'src' / f)
    (o / 'src/effects_picture.cpp').write_text(s.replace(old, new), encoding='utf-8', newline='\n'); r = subprocess.run([str(build(o, o / 'src', lib)), *files, *(more or ['--random', '40'])], capture_output=True, text=True)
    return n, next((l for l in r.stdout.splitlines() if l.startswith(('DIFFERENT', 'REFUSED'))), ''), r.returncode == 1 and 'DIFFERENT' in r.stdout
if __name__ == '__main__':
    a = sys.argv[1:]; src = take(a, '--src', 'runtime/src'); lib = take(a, '--lib', 'build/spu_every/spu.lib'); INC = take(a, '--include', 'runtime/include'); out = Path(take(a, '--out', 'build/tests/spu/picture')); files = [x for x in a if x.endswith('.jobs')]; a = [x for x in a if not x.endswith('.jobs')]
    files = files or [str(p) for p in sorted(Path('build/capture/jobs').glob('some*.jobs'))]
    if '--mutate' in a:
        missed = 0
        with cf.ThreadPoolExecutor(4) as ex:
            for n, line, seen in ex.map(lambda n: one_mistake(n, files, out, src, lib), range(len(MISTAKES))): missed += not seen; print('noticed    ' if seen else 'NOT NOTICED', n, line[:200])
        print(f'{len(MISTAKES) - missed} of {len(MISTAKES)} mistakes noticed'); sys.exit(missed > 0)
    sys.exit(subprocess.call([str(build(out, src, lib).resolve()), *files, *a]))
