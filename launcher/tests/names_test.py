"""Images and copies whose file names another program has cut: python tests/names_test.py NAMES_TEST_EXE DISC_FOLDER EMPTY_FOLDER [LINUX_SETUP_ENGINE]
The rule over the whole list of the disc with four ways to cut; and images made of real files of DISC_FOLDER (only read), unpacked, and put right in place. With LINUX_SETUP_ENGINE (the folder with ps3.py) the Linux setup's reader on the same."""
import hashlib, importlib.util, os, shutil, subprocess, sys
from pathlib import Path
exe, D, T = (Path(x).resolve() for x in sys.argv[1:4]); here = Path(__file__).resolve().parent; bad = 0; count = 0; T.mkdir(parents=True, exist_ok=True)
def check(ok, what):
    global bad, count; count += 1
    if not ok: bad += 1
    print('right ' if ok else 'WRONG ', what)
def run(*a): r = subprocess.run([str(exe), *map(str, a)], capture_output=True, text=True, encoding='utf8'); return r.returncode, r.stdout
names = []; at = ''
for l in (here.parent / 'src/disc_names.txt').read_text('utf8').splitlines():
    if l[0] == '/': at = l[1:] + '/' * (len(l) > 1)
    else: names.append((at + l.partition(' ')[2].partition('|')[0], int(l.split(' ')[0]), l.partition('|')[2]))
U = set('ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_')
def mkisofs(n, taken): b, _, e = n.upper().rpartition('.'); c = lambda s: ''.join(x if x in U else '_' for x in s); return numbered(c(b or e), c(e)[:3] if b else '', 30, taken)
def numbered(b, e, most, taken):
    r = b[:most - len(e)] + '.' + e; k = 0
    while r.lower() in taken: r = f'{b[:most - 3 - len(e)]}{k:03}.{e}'; k += 1
    taken.add(r.lower()); return r
short = {}      # names that are not cut: no cut one may be the same
for n, _b, _s in names: d, _, x = n.rpartition('/'); len(x) <= 31 and short.setdefault(d, set()).add(x.lower())
ways = {'capitals, one dot, 31 letters': mkisofs, 'cut at 31, letters as they are': lambda n, t: numbered(n.rpartition('.')[0], n.rpartition('.')[2], 30, t) if '.' in n and len(n) > 31 else n, 'cut at 64 (Joliet)': lambda n, t: n[:59] + n[-5:] if len(n) > 64 else n, 'only capitals': lambda n, t: n.upper()}
for w, f in ways.items():
    taken = {}; L = [f'{n}\t{n.rpartition("/")[0]}{"/" * ("/" in n)}{f(n.rpartition("/")[2], taken.setdefault(n.rpartition("/")[0], set(short.get(n.rpartition("/")[0], ())) if w.startswith('cut at 31') else set()))}' for n, _b, _s in names]; (T / 'rule.txt').write_text('\n'.join(L) + '\n', 'utf8', newline='\n'); c, s = run('rule', T / 'rule.txt'); check(c == 0, f'{w}: {s.strip()}')
engine = Path(sys.argv[4]) if len(sys.argv) > 4 else None
if engine:
    spec = importlib.util.spec_from_file_location('ps3', engine / 'ps3.py'); ps3 = importlib.util.module_from_spec(spec); spec.loader.exec_module(ps3); wanted = ps3.names_of((here.parent / 'src/disc_names.txt').read_text('utf8'))
    if not hasattr(os, 'pread'): os.pread = lambda fd, n, at: (os.lseek(fd, at, 0), os.read(fd, n))[1]
few = [x for x in names if x[0].startswith(('PS3_DISC', 'PS3_GAME/PARAM', 'PS3_GAME/USRDIR/EBOOT', 'PS3_GAME/USRDIR/tmxconfig', 'PS3_GAME/USRDIR/audio/streams/sfx/', 'PS3_GAME/USRDIR/tea/', 'PS3_GAME/USRDIR/audio/globals/weapons.bnk', 'PS3_GAME/USRDIR/audio/globals/global.bnk', 'PS3_GAME/TROPDIR')) and x[1] < 20 << 20]
few += [x for x in names if '/vo/' in x[0]][:900]; true = {}
for n, b, _s in few: t = T / 'part' / n; t.parent.mkdir(parents=True, exist_ok=True); t.exists() or os.link(D / n, t); true[n] = hashlib.sha1(t.read_bytes()).hexdigest()
sums = lambda d: {p.relative_to(d).as_posix(): hashlib.sha1(p.read_bytes()).hexdigest() for p in Path(d).rglob('*') if p.is_file()}
for kind in ('whole', 'pc', 'cut'):
    iso = T / f'{kind}.iso'; iso.exists() or subprocess.run([sys.executable, str(here / 'make_iso.py'), str(T / 'part'), str(iso), '--whole', *([] if kind == 'whole' else ['--' + kind])], check=True, stdout=subprocess.DEVNULL)
    to = T / f'out_{kind}'; shutil.rmtree(to, ignore_errors=True); c, s = run('copy', iso, to); got = sums(to); wrong = [n for n in true if got.get(n) != true[n]]; check(not c and not wrong and len(got) == len(true), f'image "{kind}": {len(got)} files unpacked, {len(wrong)} wrong {wrong[:2]}')
    if engine:
        with ps3.Iso(iso) as d: d.name_rightly(wanted); w = [n for n in true if n not in d.files or hashlib.sha1(d.read(n, 1 << 30)).hexdigest() != true[n]]; check(not w and len(d.files) == len(true), f'the same on Linux: {len(d.files)} files, {len(w)} wrong {w[:2]}')
# an installation by 1.0.3: what the first list says, then put right in place
old = T / 'old'; shutil.rmtree(old, ignore_errors=True); taken = {}; n = 0
for f in true: d, _, x = f.rpartition('/'); c = ways['cut at 31, letters as they are'](x, taken.setdefault(d, set(short.get(d, ())))); n += c != x; t = old / d / c; t.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(T / 'part' / f, t)
if engine: shutil.copytree(old, T / 'old_linux', dirs_exist_ok=True); said, gone = ps3.mend(T / 'old_linux', wanted); g = sums(T / 'old_linux'); check(all(g.get(f) == s for f, s in true.items()) and len(said) == n, f'an installation put right on Linux: {len(said)} of {n} names'); shutil.rmtree(T / 'old_linux')
c, s = run('mend', old); g = sums(old); check(all(g.get(f) == x for f, x in true.items()) and s.count(' -> ') == n and len(g) == len(true), f'an installation by 1.0.3 put right: {s.count(" -> ")} of {n} names'); c, s = run('mend', old); check(' -> ' not in s, 'a second time there is nothing to do')
c, s = run('list', old); check(c == 0 and ' 0 wrong' in s, f'the list for Repair with folders in capitals: {s.strip()}')
print(f'{count} checks of the names, {bad} wrong'); sys.exit(bool(bad))
