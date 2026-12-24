"""python spu_channels.py PROJECT [--write]     the channels of transfers (16 to 24, 27) as plain loads and stores in translated code instead of calls. Made by the part spu-runtime (speed/spu-runtime/for_translator/spu.h; spu_threads.cpp and
launcher/code are ready for it since then); new is TMX_SPU_EVERY_CHANNEL for tests that stand in for the runtime. spu.lib, the code DLL and the runtime have to be built together. On every platform"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/include/tmx/spu.h', "struct Spu {\n    V r[128];\n",
"""#define TMX_SPU_MFC 1
struct SpuMfc { u32 lsa, eah, eal, size, tag, tag_mask, tag_update, stalled, atomic_value; bool tag_ready, atomic_ready; };   // what channels 16 to 27 hold. stalled: a bit for every tag whose list has stopped at a mark
struct Spu {
    V r[128];
"""),
 ('runtime/include/tmx/spu.h', "    u32 at, wait; u64 interpreted; u32 interpreted_at, patience;            // last channel instruction; instructions that were not translated. wait, patience: loops that go\n};                                                                          // round in the plain version of a function before it tries the quick one again\nstatic_assert(sizeof(Spu) == 2656 && offsetof(Spu, interpreted) == 2640);",
"    u32 at, wait; u64 interpreted; u32 interpreted_at, patience;            // last channel instruction; instructions that were not translated. wait, patience: loops that go\n    SpuMfc mfc;                                                             // round in the plain version of a function before it tries the quick one again\n};\nstatic_assert(sizeof(Spu) == 2704 && offsetof(Spu, mfc) == 2656 && offsetof(Spu, interpreted) == 2640);"),
 ('runtime/include/tmx/spu.h', "void spu_write_channel(Spu& c, u8* ls, u32 channel, u32 value);\n",
"""void spu_write_channel(Spu& c, u8* ls, u32 channel, u32 value);
void spu_command(Spu& c, u8* ls, u32 op);                                   // channel 21
// The channels of transfers in translated code, where the channel is a constant: only storing and loading, no call. Anything out of the ordinary goes the long way
#ifdef TMX_SPU_EVERY_CHANNEL                                                // tests that stand in for the runtime and want to see every one
TM_INLINE void spu_out(Spu& c, u8* __restrict ls, u32 k, u32 x) { spu_write_channel(c, ls, k, x); }
TM_INLINE u32 spu_in(Spu& c, u8* __restrict ls, u32 k) { return spu_read_channel(c, ls, k); }
#else
TM_INLINE void spu_out(Spu& c, u8* __restrict ls, u32 k, u32 x) {
    switch (k) { case 16: c.mfc.lsa = x; return; case 17: c.mfc.eah = x; return; case 18: c.mfc.eal = x; return; case 19: c.mfc.size = x & 0x7FFF; return; case 20: c.mfc.tag = x; return; case 22: c.mfc.tag_mask = x; return; case 23: c.mfc.tag_update = x; c.mfc.tag_ready = true; return; case 21: spu_command(c, ls, x); return; }
    spu_write_channel(c, ls, k, x);
}
TM_INLINE u32 spu_in(Spu& c, u8* __restrict ls, u32 k) {
    if (k == 24 && c.mfc.tag_ready && !c.mfc.stalled) [[likely]] { c.mfc.tag_ready = false; return c.mfc.tag_mask; }
    if (k == 27 && c.mfc.atomic_ready) [[likely]] { c.mfc.atomic_ready = false; return c.mfc.atomic_value; }
    return spu_read_channel(c, ls, k);
}
#endif
"""),
 ('runtime/include/tmx/spu.h', "{ c.at = pc; return word0(spu_read_channel(c, ls, n)); }", "{ c.at = pc; return word0(spu_in(c, ls, n)); }"),
 ('runtime/include/tmx/spu.h', "{ c.at = pc; spu_write_channel(c, ls, n, w0(t)); }", "{ c.at = pc; spu_out(c, ls, n, w0(t)); }"),
 ('tests/spu/flow.cpp', "void spu_write_channel(Spu&, u8*, u32, u32) {} ", "void spu_write_channel(Spu&, u8*, u32, u32) {} void spu_command(Spu&, u8*, u32) {} "),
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
