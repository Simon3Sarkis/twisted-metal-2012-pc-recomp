"""python spu_irq.py PROJECT [--write]     the sound engine's interrupt routine is translated instead of interpreted, on every platform. Afterwards: python tools/spu/translate.py exe/v106/spu exe/fw492/spu generated/spu"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('tools/spu/translate.py', """                    t = target(pc, i)
                    if t not in s.ins: return False
                    todo.append(t)
""", """                    t = target(pc, i)
                    if t in s.ins: todo.append(t)
                    elif i.op != 'brasl': return False                # a call to a fixed place outside: 41 writes code there and calls it
"""),
 ('runtime/src/spu_run.cpp', "u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {\n", """// The sound engine's interrupt routine (program 41) writes 76 stores of registers 0 to 75 to fixed places and a jump back, calls them, and does the same with loads at its end, some 3,000 times a second.
// One by one that was a twelfth of the sound's time. Done here at once if every one of the 77 instructions is as expected
static bool registers_at_once(Spu& c, u8* ls, u32& pc) {
    constexpr u32 N = 76; if (c.int_enabled || pc & 15 || pc > 0x40000 - N * 4 - 4) return false; u32 w = (u32)ld32(ls + pc), op = w >> 23, back = (u32)ld32(ls + pc + N * 4), at = (w >> 7 & 0xFFFF) * 4 & 0x3FFFF;
    if ((op != 0x41 && op != 0x61) || w & 127 || at & 15 || at + N * 16 > 0x40000 || (w >> 7 & 0xFFFF) + N * 4 > 0x10000 || (at < pc + N * 4 + 4 && pc < at + N * 16) || (back & ~(127u << 7)) != 0x35000000) return false;       // stqa, lqa; bi
    __m128i want = _mm_add_epi32(_mm_set1_epi32((int)w), _mm_setr_epi32(0x603, 0x402, 0x201, 0)), off = _mm_setzero_si128(); for (u32 k = 0; k < N; k += 4) { off = _mm_or_si128(off, _mm_xor_si128(spu::load(ls, pc + k * 4), want)); want = _mm_add_epi32(want, _mm_set1_epi32(0x804)); }
    if (!_mm_testz_si128(off, off)) return false;
    if (op == 0x41) for (u32 k = 0; k < N; k++) spu::store(ls, at + k * 16, c.r[k]); else for (u32 k = 0; k < N; k++) c.r[k] = spu::load(ls, at + k * 16);
    pc = spu::go(c.r[back >> 7 & 127]); return true;
}
u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {
"""),
 ('runtime/src/spu_run.cpp', "        if (!f) { c.interpreted++; c.interpreted_at = pc; }\n", "        if (!f && registers_at_once(c, ls, pc)) continue;\n        if (!f) { c.interpreted++; c.interpreted_at = pc; }\n"),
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
