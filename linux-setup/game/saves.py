"""The saved game of Twisted Metal, as the add-on for the Steam Deck sees it: on the PC (what is taken along) and on the Deck (what is already there). Only Python's own library.
The game has one save for everything (options, unlocks, story): savedata/BCUS98106-FIXED-. What lies beside it as ~coming, whole, the game puts in place at its next start, before it reads a save;
the own one that was there stays as ~kept1, ~kept2 ... (runtime/src/saves.cpp, saves_take_over). Trophies: TROPHIES.TXT, "number time" a line; COMING.TXT beside it is added by the game (trophies.cpp)."""
import os, re, shutil, struct, time
from pathlib import Path
NAME = 'BCUS98106-FIXED-'; SET = 'NPWR00295_00'; HOME = 'dev_hdd0/home/00000001'; FILES = ('PARAM.SFO', 'SYS-DATA', 'ICON0.PNG')
def sfo(b):                                                            # the texts of a PARAM.SFO
    try:
        if b[:4] != b'\0PSF': return {}
        keys, data, n = struct.unpack_from('<III', b, 8); r = {}
        for i in range(min(n, 200)): k, _, size, _, at = struct.unpack_from('<HHIII', b, 20 + 16 * i); r[b[keys + k:b.index(b'\0', keys + k)].decode()] = b[data + at:data + at + size].split(b'\0')[0].decode('utf8', 'replace')
        return r
    except (struct.error, ValueError): return {}
def whole(s, d): return len(d) == 0x8000 and d[:7] == b'TwkBin\0' and sfo(s).get('SAVEDATA_DIRECTORY') == NAME
def story_of(d):                                                       # percent of the story, -1: not known. As launcher/src/bring_saves.cpp has it: places of 1D2 bytes from 308A on, +6 counts what is won of 18 parts
    best, at = -1, 0x308A
    while at + 8 <= len(d) and d[at:at + 4] == b'\x0b\0\xce\x01': n = d[at + 6]; best = max(best, n * 100 // 18) if n <= 18 else best; at += 0x1D2
    return best
class Save:
    def __init__(self, at, s, d, icon, when): self.at, self.sfo, self.data, self.icon, self.when, self.story = at, s, d, icon, when, story_of(d)
    def same(self, other): return other is not None and self.data == other.data
    def day(self): return time.strftime('%Y-%m-%d %H:%M', time.localtime(self.when))
def look(folder):                                                      # a whole save, or None. Read twice: the game might just be writing it
    folder = Path(folder)
    try:
        for _ in range(3):
            a, b = [[(folder / n).read_bytes() if (folder / n).exists() else b'' for n in FILES] for _ in range(2)]
            if a == b: return Save(folder, a[0], a[1], a[2], (folder / 'SYS-DATA').stat().st_mtime) if whole(a[0], a[1]) else None
            time.sleep(.3)
    except OSError: pass
    return None
def of(user): return look(Path(user) / HOME / 'savedata' / NAME)
def trophies(user):                                                    # {number: time}
    try: t = (Path(user) / HOME / 'trophy' / SET / 'TROPHIES.TXT').read_text('utf8', 'replace')
    except OSError: return {}
    return {int(m[1]): int(m[2]) for m in re.finditer(r'(?m)^(\d+) (\d+)', t) if int(m[1]) < 128 and int(m[2])}
def write(p, b, when=None):                                            # whole or not at all
    p.parent.mkdir(parents=True, exist_ok=True); q = p.with_name(p.name + '~part')
    with open(q, 'wb') as f: f.write(b); f.flush(); os.fsync(f.fileno())
    if when: os.utime(q, (when, when))
    os.replace(q, p)
def pack(save, won, to):                                               # on the PC: TO/dev_hdd0/...: the page SAVED GAMES of the game on the Deck finds it there too, at any time
    for n, b in zip(FILES, (save.sfo, save.data, save.icon)): b and write(Path(to) / HOME / 'savedata' / NAME / n, b, save.when)
    if won: write(Path(to) / HOME / 'trophy' / SET / 'TROPHIES.TXT', trophy_lines(won), save.when)
def trophy_lines(won): return ('Twisted Metal trophies: number, time, name\n' + ''.join(f'{k} {v}\n' for k, v in sorted(won.items()))).encode()
def bring(save, won, user):                                            # on the Deck: laid beside the own save; the game does the rest at its next start and keeps the own one
    d = Path(user) / HOME / 'savedata'; to, part = d / (NAME + '~coming'), d / (NAME + '~coming~part')
    for x in (part, to):
        if x.is_dir() and not x.is_symlink(): shutil.rmtree(x)
    for n, b in zip(FILES, (save.sfo, save.data, save.icon)): b and write(part / n, b, save.when)
    if not look(part): raise OSError('the saved game could not be written')
    if won: write(Path(user) / HOME / 'trophy' / SET / 'COMING.TXT', trophy_lines(won))
    os.rename(part, to)
def waiting(user): return look(Path(user) / HOME / 'savedata' / (NAME + '~coming'))      # brought, and the game has not been started since
def first(user, pack_):                                                # start.sh: a folder that was copied by hand, and no save here yet. With an own one nothing happens without a question
    s = of(pack_)
    if not s or (Path(user) / HOME / 'savedata' / NAME).exists(): return False
    bring(s, trophies(pack_), user); return True
if __name__ == '__main__':
    import sys
    if sys.argv[1:2] == ['--first']: print('saved game of the PC version: ' + ('taken' if first(sys.argv[2], sys.argv[3]) else 'nothing to do'))
