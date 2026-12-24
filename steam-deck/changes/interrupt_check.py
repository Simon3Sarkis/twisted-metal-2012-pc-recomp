"""python interrupt_check.py PROJECT [--write]     for looking for a fault, not for a release: every interrupt of an SPU has to give back all 128 registers as they were and go on where the program was. TMX_CHECK_INTERRUPTS=0: not"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/spu_run.cpp', "#include <tmx/spu.h>\nnamespace tmx {\n", "#include <tmx/spu.h>\n#include <atomic>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\nnamespace tmx {\n"),
 ('runtime/src/spu_run.cpp', "u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {\n", """namespace rt { [[noreturn]] void stop(const char* format, ...); void log(const char* format, ...); }
static const bool checks = [] { const char* e = getenv("TMX_CHECK_INTERRUPTS"); return !e || *e != '0'; }();
static thread_local struct Held { V r[128]; u32 pc; bool in; u64 taken; } held;
static void held_back(Spu& c, u32 next) {
    if (next != held.pc) { static std::atomic<u32> told; if (told++ < 20) rt::log("CHECK: interrupts are let in at %X, but the program was at %X (interrupt %llu, link %X)", next, held.pc, held.taken, spu::w0(c.r[0])); return; }
    held.in = false; char t[900]; size_t n = 0; u32 wrong = 0; for (u32 k = 0; k < 128; k++) if (memcmp(&c.r[k], &held.r[k], 16)) { wrong++; u32 a[4], b[4]; memcpy(a, &held.r[k], 16); memcpy(b, &c.r[k], 16); if (n < 780) n += (size_t)snprintf(t + n, sizeof t - n, " r%u was %08X %08X %08X %08X, is %08X %08X %08X %08X;", k, a[3], a[2], a[1], a[0], b[3], b[2], b[1], b[0]); }
    if (wrong) rt::stop("CHECK: interrupt %llu at %X gave %u registers back wrong:%s", held.taken, next, wrong, t);
    if (!(held.taken % 100000)) rt::log("CHECK: %llu interrupts gave everything back", held.taken);
}
u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {
"""),
 ('runtime/src/spu_run.cpp', "        SpuFn* f = nullptr; pc &= 0x3FFFC;", "        if (checks && !(pc & 0x3FFFC) && !c.int_enabled) { if (held.in) { static std::atomic<u32> told; if (told++ < 20) rt::log(\"CHECK: an interrupt at %X inside the one at %X\", c.srr0, held.pc); } else { memcpy(held.r, c.r, sizeof held.r); held.pc = c.srr0; held.in = true; held.taken++; } }\n        SpuFn* f = nullptr; pc &= 0x3FFFC;"),
 ('runtime/src/spu_run.cpp', "u32 spu_interrupt(Spu& c, u32 next, bool window) { if (!c.int_enabled", "u32 spu_interrupt(Spu& c, u32 next, bool window) { if (checks && c.int_enabled && held.in) held_back(c, next); if (!c.int_enabled"),
 ('runtime/src/spu_threads.cpp', "    if ((!whole && !part) || lsa + n > LS || eah) stop(", "    if ((!whole && !part) || lsa + n > LS || eah) log(\"CHECK: r3 %08X, r4 %08X, r5 %08X, r7 %08X, r31 %08X, r80 %08X, r81 %08X, r83 %08X; transfer registers %X, 0_%08X, %X\", spu::w0(t.c.r[3]), spu::w0(t.c.r[4]), spu::w0(t.c.r[5]), spu::w0(t.c.r[7]), spu::w0(t.c.r[31]), spu::w0(t.c.r[80]), spu::w0(t.c.r[81]), spu::w0(t.c.r[83]), lsa, ea, n), stop("),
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
