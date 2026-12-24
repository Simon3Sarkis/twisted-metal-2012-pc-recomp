"""python spu_sleep.py PROJECT [--write]     how an SPU falls asleep on a line of memory: until now every time all processors that ran a thread of ours were interrupted (FlushProcessWriteBuffers, on Linux membarrier). Now who stores pays for the order instead, with one fence. On every platform"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/spu_threads.cpp', "TM_INLINE void changed(u32 ea, u32 size) { if (line_sleepers.load(std::memory_order_relaxed)) line_changed(ea, size); }\n",
"""TM_INLINE void changed(u32 ea, u32 size) { if (line_sleepers.load(std::memory_order_relaxed)) line_changed(ea, size); }
// Who falls asleep on a line says so (a locked instruction) and then looks at the line once more; who stores must have stored before it looks whether someone sleeps, or both miss each other. The stores of whole lines end with a
// locked instruction. Plain ones need the fence, for a processor may read before its own store is seen
TM_INLINE void full_fence() { __asm__ volatile("lock; orl $0,(%%rsp)" ::: "memory", "cc"); }      // as mfence for ordinary memory, in a third of its time
TM_INLINE void stored(u32 ea, u32 size) { full_fence(); changed(ea, size); }
"""),
 ('runtime/src/spu_threads.cpp', "    if (put) { copy(there, t.ls + lsa, n); _ReadWriteBarrier(); changed(ea, n); }", "    if (put) { copy(there, t.ls + lsa, n); stored(ea, n); }"),
 ('runtime/src/spu_threads.cpp', "    if (on_line) { t.sleeps_on = t.line; line_sleepers++; FlushProcessWriteBuffers(); }   // after this every processor's stores so far can be seen, and later ones see that we sleep\n",
  "    if (on_line) { t.sleeps_on = t.line; line_sleepers++; }             // who stores from here on sees that we sleep; what was stored before, line_lost sees (stored)\n"),
 ('tests/system/spu.cpp', "static void spu_events(Ppu& c) {\n",
"""// two SPUs wake each other with plain transfers: a wake that gets lost costs the millisecond after which a sleeper looks by itself
static void spu_puts(Ppu& c) {
    u32 line[2] = { mem(128), mem(128) }; const u32 N = 6000; static u32 slow; slow = 0;
    run_group(c, 2, [&](Spu& c, u8* ls, u32 me) { out(c, 1, 0x400); for (u32 k = 1; k <= N; k++) { u64 t = micros(); if (!me) { if (k % 20 == 0) Sleep(1); t = micros(); st32(ls + 0x4080, k); mfc(c, 0x20, 0x4080, line[1], 4); }
        for (;;) { mfc(c, 0xD0, 0x4000, line[me], 128); in(c, 27); if (ld32(ls + 0x4000) == k) break; CHECK(in(c, 0) == 0x400); out(c, 2, 0x400); } if (count(c, 0)) out(c, 2, 0x400); if (me) { st32(ls + 0x4080, k); mfc(c, 0x20, 0x4080, line[0], 4); } else slow += micros() - t > 900; } });
    printf("  %u of %u wakes between SPUs took longer than 0.9 ms\\n", slow, N); CHECK(slow < N / 50);
}
static void spu_events(Ppu& c) {
"""),
 ('tests/system/spu.cpp', '{ "spuplain", spu_wake<true> }, ', '{ "spuplain", spu_wake<true> }, { "spuputs", spu_puts }, '),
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
