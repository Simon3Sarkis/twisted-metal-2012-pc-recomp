"""rate_test.py ROOT [EBOOT.elf]: tests of the frame rate that need no game: ROOT holds runtime/, tools/ppu/patches.txt (or patches.txt). About 40 s.
1 limiter, option, clocks, rules (rate_test.cpp), then with planted mistakes, each of which must be noticed; 2 the list of patches against the game's program: old words, no address twice, a rule's register is the target of its instruction.
With --code OLD NEW: the translated game without and with patches: outside of `if (...on[tmx::FPS])` nothing may differ (= 30 pictures a second are unchanged)."""
import re, struct, subprocess, sys, tempfile
from pathlib import Path
A = [a for a in sys.argv[1:]]; code = None
if '--code' in A: i = A.index('--code'); code = A[i+1:i+3]; del A[i:i+3]
R = Path(A[0]).resolve(); H = Path(__file__).resolve().parent; bad = 0
CL = sorted(Path('C:/').glob('Program Files*/Microsoft Visual Studio/2022/*/VC/Tools/Llvm/x64/bin/clang-cl.exe'))[0]
def say(ok, what): global bad; bad += not ok; print('ok  ' if ok else 'BAD ', what)
M = [('rate.cpp', '(now > due + step / 2 ? now : due) + step', 'now + step', 'the time over is lost'), ('rate.cpp', '(now > due + step / 2 ? now : due) + step', 'due + step', 'late pictures are caught up'), ('rate.cpp', 'if (n == 30) { due = 0; return; }', '', '30 waits too'),
     ('rate.cpp', '1000000 / RATE_MOST', '1000', 'unlimited without a limit'), ('rate.cpp', 'return RATE_MOST; }', 'return n; }', 'a number above the most is taken'), ('rate.cpp', 'fps != 30', 'fps > 30', 'unlimited without the changes'), ('rate.cpp', 'r = x - n;', 'r = 0;', 'the rest of a millisecond is lost'), ('rate.cpp', 'rest[at == 0x4EF2AC]', 'rest[0]', 'both clocks share one rest'),
     ('rate.cpp', 'part > 1 ? 1 : part', 'part', 'slow pictures count more than one'), ('ppu.h', 'return n <= 1 ||', 'return n < 1 ||', '`next picture` becomes later'), ('ppu.h', '(double)(1 - ::exp2f((float)code_state().part * ::log2f((float)(1 - x))))', '(double)(float)(x * code_state().part)', 'a share is treated like a step'), ('ppu.h', 'code_state().number; }', '++code_state().number; }', 'counter runs by readers'),
     ('ppu.h', 'c.f[4] = rate_part(c.f[4]);', '', 'the least step stays per picture'), ('ppu.h', 'c.f[3] = rate_mix(c.f[3]);', '', 'the share stays per picture'),
     ('rate.cpp', 'code_state().tick = (u32)number != code_state().number;', 'code_state().tick = true;', 'every picture counts'), ('rate.cpp', 'std::min(part, 8.0)', 'std::min(part, 0.5)', 'slow pictures count only half'), ('rate.cpp', 'if ((s32)wait > 2)', 'if (false)', 'tasks count pictures'), ('rate.cpp', 'if ((s32)wait > 2)', '', 'the next picture is 1/30 s away'), ('rate.cpp', 'passed + code_state().part / 2 >= t.at', 'passed >= t.at + 3', 'tasks come late'),
     ('rate.cpp', '(1 - pow(0.5, code_state().part))', '0.5', 'the low pass goes by pictures'), ('rate.cpp', 'if (!code_state().tick) c.r[3] = 1;', '', 'the cars\' sound runs with every picture'), ('rate.cpp', '{ since = sum; sum = 0; }', 'since = dt;', 'its time is that of one picture'),
     ('rate.cpp', 'part_before); c.f[4] = rate_part(c.f[4]); return;', 'part_before); return;', 'the least step of an angle per picture'), ('rate.cpp', 'c.f[1] * code_state().part / part_before', 'c.f[1]', 'the angle of a longer picture is kept'),
     ('rate.cpp', '(c.f[2] / code_state().part); return;', '(c.f[2]); return;', 'a car on its side rolls back by pictures'),
     ('rate.cpp', 'if (c.f[1] > rt::RATE_LONGEST) c.f[1] = rt::RATE_LONGEST;', '', 'a long picture moves everything at once'),
     ('rate.cpp', 'if (!(up > 20))', 'if (true)', 'a jump is held by every picture near the ground'), ('rate.cpp', 'l.left -= w;', '', 'the same, the rest does not get less'), ('rate.cpp', 'return rate_mix(.1); }', 'return .1; }', 'the ground holds by pictures'), ('rate.cpp', 'n[1] < 0 ? -c.f[2] : c.f[2]', 'c.f[2]', 'the side of the normal'), ('rate.cpp', '(float)(1 - c.f[1])', '.1f', 'the two halves do not fit'),
     ('rate.cpp', 'now + whole_pictures(time - .0005, std::bit_cast<float>(left) - now)', 'f', 'the ordinary gun shoots faster'), ('rate.cpp', 'std::bit_cast<float>(left) - now)', '1)', 'what its shot came too late is lost'),
     ('rate.cpp', 'ceil(seconds * 29.97 - .001) / 30', 'seconds', 'the machine gun shoots faster'), ('rate.cpp', '? n + left : n; }', '? n : n; }', 'what a shot came too late is lost'), ('rate.cpp', 'left > -code_state().part / 30 - 1e-6', 'true', 'an old timer is taken off'),
     ('rate.cpp', 'files_after = rt::flips_asked + 1;', 'files_after = rt::flips_asked - 1;', 'textures are read too early'), ('rate.cpp', '(s32)(rt::flips_shown - files_after) < 0 && files_waited++ < 60', '(s32)(rt::flips_shown - files_after) < 0', 'textures wait for good'),
     ('rate.cpp', 'case 0x30ADF8: if (!code_state().tick) c.r[4] = 1; return;', 'case 0x30ADF8: return;', 'the special shoots by pictures'), ('rate.cpp', 'case 0x2FD514: if (!code_state().tick) c.r[3] = 2; return;', 'case 0x2FD514: return;', 'its other way'), ('rate.cpp', 'ld32(m + (u32)(c.r[31] + 0x2B0)) + 1; return;', 'ld32(m + (u32)(c.r[31] + 0x2B0)); return;', 'its count runs with every picture'), ('rate.cpp', 'c.f[3] = (double)(float)(c.f[3] * code_state().part); return; }\n    case 0x549524', 'return; }\n    case 0x549524', 'the dash pushes by pictures'), ('rate.cpp', '|| !who || !(ld32(m + who + 0x8E94) & 2)', '|| true', 'the one push of a computer driver is cut'), ('rate.cpp', 'case 0x549524: if (!code_state().tick)', 'case 0x549524: if (false)', 'turns by pictures'), ('rate.cpp', 'k.number != code_state().number)', 'true)', 'dice by pictures'), ('rate.cpp', ', (double)left)', ', 9.)', 'a thrown weapon flies into the wall'), ('rate.cpp', ': pow(f, part)', ': f', 'slow bodies are braked by pictures'), ('rate.cpp', 'st32(at(i), slow.own[i]);', ';', 'the numbers of the world are not put back'), ('rate.cpp', '1 / (1 + part * loss / (1 - loss))', '1 - part * loss', 'the helicopter turns faster'), ('rate.cpp', 'st32(m + b + 0x198, slow.brake[slow.bodies]);', '', 'the helicopter keeps the other brake'), ('rate.cpp', 'm[b + 0x19E] = 2;', '', 'the helicopter keeps the other class'), ('rate.cpp', 'std::min(passed - floor(passed) + (code', 'std::min(0. + (code', 'a thrown weapon stands still between its points'), ('rate.cpp', '(left <= 0 && left * 30 > -code_state().part - 3e-5 ? n + left : n)', 'n', 'the fast gun waits for a third picture'), ('rate.cpp', 'thrown(1, (u32)c.r[31]', 'thrown(1, 0', 'all drivers share one die'), ('rate.cpp', 'floor(passed) + (code_state().tick ? 1 : 0)', 'floor(passed) + (0)', 'a thrown weapon jumps back at each point'), ('rate.cpp', 'case 0x2D92C8: if (!code_state().tick)', 'case 0x2D92C8: if (false)', 'a bullet trembles by pictures'), ('rate.cpp', 'c.f[1] = (double)(float)(c.f[1] / code_state().part); return;', 'return;', 'pressing frees less from ice'), ('rate.cpp', '1 - k.less * (1 - code_state().part * code_state().part)', '1', 'the brakes go by pictures'), ('rate.cpp', 'if (car && ld32(m + car + 0xAA40) << 1)', 'if (car)', 'the force without a pressed brake'), ('rate.cpp', 'c.r[26] -= 1; return;', 'return;', 'a texture used just now leaves an empty line in the list of those that may go'), ('rate.cpp', 'case 0x3CB81C: case 0x3CB858: if (!code_state().tick) c.r[8] += 16; return;', 'case 0x3CB81C: case 0x3CB858: return;', 'textures fade in by pictures'), ('rate.cpp', 'c.r[6] = m[(u32)c.r[31] + 0x21C]', 'c.r[6] = 0', 'the menu does not keep its opacity'),
     ('rate.cpp', 'if (!code_state().tick) c.f[2] = 0; return;', 'return;', 'messages get faster by pictures'), ('rate.cpp', 'if (!code_state().tick) c.f[1] = c.f[3]; return;', 'return;', 'messages move by pictures'), ('rate.cpp', 'if (!code_state().tick) c.r[3] += 4; return;', 'return;', 'the other messages move by pictures'), ('rate.cpp', 'c.f[3] += c.f[1] * (code_state().part - 1); return;', 'return;', 'things fall by pictures'), ('rate.cpp', ' rt::gpu::post_time = (float)code_state().part;', '', 'the effects on the card do not get the share'), ('rate.cpp', ' gpu::post_time = 1;', '', 'the effects on the card keep the share at 30')]
def build(mistake, T):
    inc = T / 'tmx'; inc.mkdir(parents=True); 
    for n, p in (('rate.cpp', R / 'runtime/src/rate.cpp'), ('rate.h', R / 'runtime/src/rate.h'), ('ppu.h', R / 'runtime/include/tmx/ppu.h')):
        t = p.read_text(encoding='utf-8')
        if mistake and mistake[0] == n: assert t.count(mistake[1]) == 1, mistake; t = t.replace(mistake[1], mistake[2])
        (inc / n if n == 'ppu.h' else T / n).write_text(t, encoding='utf-8')
    r = subprocess.run([str(CL), '-nologo', '-std:c++20', '-O1', '-EHsc', '-arch:AVX2', '-w', '-D_CRT_SECURE_NO_WARNINGS', '-DNOMINMAX', f'-I{T}', f'-I{R/"runtime/src"}', f'-I{R/"runtime/include"}', str(H / 'rate_test.cpp'), f'-Fo{T}/', f'-Fe{T}/t.exe', 'user32.lib'], capture_output=True, text=True, cwd=T)
    if r.returncode: return None, r.stdout + r.stderr
    r = subprocess.run([str(T / 't.exe')], capture_output=True, text=True, timeout=60); return r.returncode, r.stdout
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
    runs = [None] + M; from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(4) as e: res = list(e.map(lambda i: build(runs[i], Path(t) / str(i)), range(len(runs))))
    rc, out = res[0]; print('\n'.join(l for l in out.split('\n') if l.startswith('BAD')) if rc else '\n'.join(out.split('\n')[-2:]).strip()); say(rc == 0, f'limiter, option, clocks, rules: {out.count("ok  ")} checks')
    for m, (rc, out) in zip(M, res[1:]): say(rc == 1, 'noticed: ' + m[3] + ('' if rc is not None else '   DOES NOT COMPILE ' + out[:300]))
P = next(p for p in (R / 'tools/ppu/patches.txt', R / 'patches.txt') if p.exists())
if len(A) > 1:
    d = Path(A[1]).read_bytes(); seg = []; off, = struct.unpack_from('>Q', d, 32); n, = struct.unpack_from('>H', d, 56)
    for i in range(n):
        ty, fl, o, va, _, fs, ms = struct.unpack_from('>IIQQQQQ', d, off + 56 * i)
        if ty == 1: seg.append((va, fs, o))
    def word(a): return next((struct.unpack_from('>I', d, o + a - va)[0] for va, fs, o in seg if va <= a < va + fs), None)
    def check(lines):
        seen = set(); out = []
        for l in lines:
            m = re.match(r'([0-9A-F]+) ([0-9A-F]{8}) (\S+) (\w+)', l)
            if not m: continue
            a, old, new = int(m[1], 16), int(m[2], 16), m[3]
            if a in seen: out.append(f'{a:X} twice')
            seen.add(a)
            if a == 0x8A6B0: out.append(f'{a:X} the spin of a steering car at a wall is made from the angle of this picture, that has the time already')
            if word(a) != old: out.append(f'{a:X} old word'); continue
            if new == 'step' and (old & 0xFC000003 != 0x48000001 or a + ((old & 0x3FFFFFC) - ((old & 0x2000000) << 1)) not in (0x63F8F0, 0x63F940)): out.append(f'{a:X} step on something else than a call of the smoothing helpers')
            if new == 'tick' and not (op_ := old >> 26) in (13, 36, 38, 44, 52) and not (op_ == 12 and (old >> 21 & 31) == (old >> 16 & 31)) and not (op_ == 59 and (old >> 21 & 31) == (old >> 16 & 31)) and old & 0xFFE007FF != 0x4E800421 and old & 0xFC000003 != 0x48000001: out.append(f'{a:X} tick on something else than a count, a store or a call')
            if new == 'tick' and old >> 26 in (12, 13) and (old >> 21 & 31) != (old >> 16 & 31): out.append(f'{a:X} tick: the register would not be set')
            if new[0] in '*^~/#':
                r = int(new[2:]); op, xo = old >> 26, old >> 1 & 0x3FF; f = { 0x1F70D4: 2, 0x5692E0: 4 }.get(a, (old >> 21 & 31) if op in (48, 50, 52, 59, 63) else None); v = (old >> 21 & 31) if op == 4 or op == 31 and xo in (519, 71, 103) else None; g = (old >> 21 & 31) if op in (32, 34, 40, 14, 15) else (old >> 16 & 31) if op in (21, 24, 31) and v is None else None
                if {'f': f, 'v': v, 'r': g}[new[1]] != r: out.append(f'{a:X} register {new}')
        return len(seen), out
    L = P.read_text().split('\n'); n, out = check(L); own = [l.split(' ;')[0] for l in L if ' ALWAYS ;' in l]; say(own == ['4EE04C 80830014 first ALWAYS', '4EE4A4 4BFFF285 first ALWAYS'], f'mistakes of the game itself: {own}'); say(n > 60 and not out, f'{n} patches fit the program {out}')
    for what, l in (('a wrong old word', '66BF1C C3A4B7CD ~f29 FPS'), ('an address twice', L[next(i for i, l in enumerate(L) if l.startswith('66BF1C'))]), ('a step on another call', '10D970 %08X step FPS' % word(0x10D970)), ('a count into another register', '45A400 %08X tick FPS' % word(0x45A400)), ('a wrong register', '349BF8 %08X ~f7 FPS' % word(0x349BF8)), ('the time twice', '8A6B0 %08X *f1 FPS' % word(0x8A6B0))): say(check(L + [l])[1] != [], 'noticed: ' + what)
if code:
    diff = n = 0
    for p in sorted(Path(code[0]).glob('ppu_*.cpp')):
        a = p.read_text(); b = (Path(code[1]) / p.name).read_text()
        if a == b: continue
        o = []
        for l in b.split('\n'):
            if l.startswith(('if (tmx::code_state().on[tmx::FPS]) ', 'if (tmx::code_state().on[tmx::ALWAYS]) ')):
                n += 1
                if '} else { ' in l: o.append(l.split('} else { ', 1)[1][:-2])
            else: o.append(l)
        if '\n'.join(o) != a: diff += 1; print('differs:', p.name)
    say(not diff and n > 60, f'translated game: {n} places behind the option, everything else as before')
print('all right' if not bad else f'{bad} BAD'); sys.exit(bad != 0)
