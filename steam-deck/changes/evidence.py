"""python evidence.py PROJECT [--write]     when an SPU asks for a transfer the console refuses, <log>.spu.bin is written as for a stop of its program (local store, all registers, and with it what an interrupt has saved), and behind that the transfer registers and the last 256 transfers:
u32 lsa, eah, eal, size, tag, op, pc; u32 count; then 256 times u32 pc, link, op, lsa, ea, size, tag, milliseconds (the oldest is entry count % 256)"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/spu_threads.cpp', "    u64 code_map[4];", "    struct Sent { u32 pc, link, op, lsa, ea, size, tag, ms; } sent[256]; u32 sent_count;       // the last transfers, for looking into a stop\n    u64 code_map[4];"),
 ('runtime/src/spu_threads.cpp', "static void transfer(SpuThread& t, bool put, u32 lsa, u32 eah, u32 ea, u32 n) {\n", "}\nnamespace tmx { static void keep_beside_log(const rt::SpuThread& t); }\nnamespace tmx::rt {\nstatic void transfer(SpuThread& t, bool put, u32 lsa, u32 eah, u32 ea, u32 n) {\n"),
 ('runtime/src/spu_threads.cpp', "    if ((!whole && !part) || lsa + n > LS || eah) stop(", "    if ((!whole && !part) || lsa + n > LS || eah) keep_beside_log(t), stop("),
 ('runtime/src/spu_threads.cpp', "u32 tag = t.mfc.tag & 31; t.commands++; u32 ea = k.eal & ~127u; if (op != 0xD0) { t.same = 0; works(t); }", "u32 tag = t.mfc.tag & 31; t.commands++; u32 ea = k.eal & ~127u; if (op != 0xD0) { t.same = 0; works(t); t.sent[t.sent_count++ & 255] = { t.c.at, spu::w0(t.c, 0), op, k.lsa, k.eal, k.size, tag, (u32)(micros() / 1000) }; }"),
 ('runtime/src/spu_threads.cpp', "if (spu_keep(t.ls, t.c.r, p.c_str())) log(", "bool kept = spu_keep(t.ls, t.c.r, p.c_str()); if (FILE* o = kept ? fopen(p.c_str(), \"ab\") : nullptr) { const u32 x[] = { t.mfc.lsa, t.mfc.eah, t.mfc.eal, t.mfc.size, t.mfc.tag, 0, t.c.at, t.sent_count }; fwrite(x, 4, 8, o); fwrite(t.sent, sizeof t.sent[0], 256, o); fclose(o); } if (kept) log("),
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
