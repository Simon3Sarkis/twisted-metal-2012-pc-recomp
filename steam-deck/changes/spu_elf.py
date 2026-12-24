"""python spu_elf.py PROJECT [--write]     the sound engine's programs (36 to 40) save and load only registers that still matter around calls, as the job programs do. On every platform. Afterwards translate again"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('tools/spu/translate.py', "        if s.kind != 1: return\n", "        if s.kind != 1 and s.name not in LIBRARY: return\n        ARGS = globals()['ARGS'] if s.kind == 1 else (1 << 80) - 1      # a function behind a pointer may be handed anything\n"),
 ('tools/spu/translate.py', "KEPT = (1 << 128) - (1 << 80) | 0xF; ARGS = 0xFFF\n", "KEPT = (1 << 128) - (1 << 80) | 0xF; ARGS = 0xFFF\nLIBRARY = {'p36', 'p37', 'p38', 'p39', 'p40'}                         # the sound engine: whole programs made by a C++ compiler and by hand, started only at their entry. Proven with recordings (tests/spu/replay)\n"),
]
text, bad = {}, 0
for f, a, b in E:
    raw = (P / f).read_bytes().decode('utf8') if f not in text else text[f]; nl = '\r\n' if '\r\n' in raw else '\n'; a, b = a.replace('\n', nl), b.replace('\n', nl)
    if raw.count(b) == 1: text[f] = raw; continue
    if raw.count(a) != 1: print('NOT FOUND ONCE', raw.count(a), f, a[:70]); bad += 1; continue
    text[f] = raw.replace(a, b)
if bad: sys.exit('nothing written')
todo = [f for f, t in text.items() if (P / f).read_bytes() != t.encode('utf8')]
if '--write' in sys.argv:
    for f in todo: (P / f).write_bytes(text[f].encode('utf8'))
print(len(todo), 'files', 'written' if '--write' in sys.argv else 'to write', *todo)
