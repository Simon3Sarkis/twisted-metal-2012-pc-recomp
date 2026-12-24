"""python spu_runs.py PROJECT [--write]     how a run of SPU code finds out that it is over: programs that never return pile up to 64 runs inside each other, and every return looked through all of them. On every platform"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/spu_run.cpp', "u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {\n    u32 bias = c.bias, depth = c.depth; c.depth = 0; SpuUntil here{ until, c.until }; c.until = &here;\n",
"""struct Here : SpuUntil { u64 ends; };                                       // ends: a bit for the end of this run and of every run around it, by its address. Without the bit the chain need not be looked through. An end that is gone (kNowhere) leaves its bit, that costs time only
static u64 end_bit(u32 pc) { return 1ull << ((pc >> 2 ^ pc >> 8 ^ pc >> 14) & 63); }
u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {
    u32 bias = c.bias, depth = c.depth; c.depth = 0; Here here{ { until, c.until }, end_bit(until) | (c.until ? ((Here*)c.until)->ends : 0) }; c.until = &here;
"""),
 ('runtime/src/spu_run.cpp', "    auto ends = [&] { for (SpuUntil* u = c.until; u; u = u->outer) if (pc == u->pc) return true; return pc == kSpuExit; };\n",
  "    auto ends = [&] { if (pc == kSpuExit) return true; if (here.ends & end_bit(pc)) for (SpuUntil* u = c.until; u; u = u->outer) if (pc == u->pc) return true; return false; };\n"),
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
