"""python real_waits.py PROJECT [--write]   (after blend/apply_blend.py)      two places where the game asks again and again with usleep between: the end of its last picture (688398, 40 us) and the end of its SPU jobs (4EE634, 150 us; the threads main and SpuPostFX).
At 30 pictures a second these are 18,000 turns of the kernel a second. The first now waits for the picture itself where sleeping is exact (Linux); the second asks the library to wait, which its own event flag ends (the game did that anyway
once the answer was yes)"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/gcm.cpp', """    std::atomic<u32> is{ 0 }; std::atomic<u64> since{ 0 };
    void operator=(u32 x) { u64 now = micros(); if (x) since = now; else if (is && now - since > 1000000) log("the game waited %.1f s for a picture", (now - since) / 1e6); is = x; }
""", """    std::atomic<u32> is{ 0 }, waits{ 0 }; std::atomic<u64> since{ 0 };
    void operator=(u32 x) { u64 now = micros(); if (x) since = now; else if (is && now - since > 1000000) log("the game waited %.1f s for a picture", (now - since) / 1e6); is = x; if (!x && waits) WakeByAddressAll((void*)&is); }
    u32 soon() { if (is && real_sleeps & 1) { waits++; sleep_while((const volatile u32*)&is, 1, 1000); waits--; } return *this; }      // for who only asks to wait: at most a millisecond, which the game counts as one of its 40 microseconds
"""),
 ('runtime/src/gcm.cpp', "while (gpu::window_hooks.held && gpu::window_hooks.held()) Sleep(2); return flip_status; }", "while (gpu::window_hooks.held && gpu::window_hooks.held()) Sleep(2); return (u32)c.lr == 0x6883B0 ? flip_status.soon() : (u32)flip_status; }"),
 ('runtime/include/tmx/ppu.h', "enum PatchGroup : u32 { FPS, TEST, ALWAYS, PATCH_GROUPS };", "enum PatchGroup : u32 { FPS, TEST, ALWAYS, WAIT, PATCH_GROUPS };"),
 ('runtime/src/rate.cpp', '#include "rate.h"\n#include <bit>\n', '#include "rate.h"\n#include "waits.h"\n#include <bit>\n'),
 ('runtime/src/rate.cpp', "void rate_start() { rate_set(getenv(\"TMX_FPS\")); }", "void rate_start() { code_state().on[WAIT] = real_sleeps & 1; rate_set(getenv(\"TMX_FPS\")); }"),
 ('tools/ppu/patches.txt', "; ---- fixed steps per picture\n", """; ---- waiting
4EE650 2C030000 7C031800 WAIT ; the end of SPU jobs: not asked for again and again with 150 us of sleep between, but waited for (4EE66C, cellSpursJobQueuePortSync), as the game does anyway once the answer is yes
; ---- fixed steps per picture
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
