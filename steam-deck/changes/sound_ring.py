"""python sound_ring.py PROJECT [--write]   (after real_waits.py)   the sound's ring with 16 blocks instead of 8: a sound engine that is late once by up to 80 ms instead of 37 leaves no hole, and the sound comes 43 ms later. The game knows both 8 and 32 and takes what it is
given. Linux: on, TMX_SOUND_RING=8 as on the console; Windows: off. Translate the game's code afterwards"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/include/tmx/ppu.h', "ALWAYS, WAIT, PATCH_GROUPS };", "ALWAYS, WAIT, RING, PATCH_GROUPS };"),
 ('runtime/src/rate.cpp', "code_state().on[WAIT] = real_sleeps & 1;", "code_state().on[WAIT] = real_sleeps & 1; { const char* e = getenv(\"TMX_SOUND_RING\"); code_state().on[RING] = e && *e ? atoi(e) == 16 : real_sleeps != 0; }"),
 ('tools/ppu/patches.txt', "; ---- the picture's own clock\n", """; ---- the sound's ring with 16 blocks (group RING): always the way for more than 8, and there 16 instead of 32
9EB7F8 2B800008 2B800000 RING ; more than 8 needed?
9EB9FC 2B800008 2B800000 RING ; the same, for sizes that are not a power of two
9EBA6C 38C00020 38C00010 RING ; how many blocks
9EBA8C 3DE04600 3DE04580 RING ; 4096.0 samples in the ring
; ---- the picture's own clock
"""),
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
