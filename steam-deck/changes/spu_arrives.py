"""python spu_arrives.py PROJECT [--write]     what a transfer of code into local store costs: the map of code is only made anew when the loaded programs changed, and the places of the programs' images stand side by side. On every platform"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/spu_threads.cpp', 'static void map_code(SpuThread& t) { memset(t.code_map, 0, sizeof t.code_map); for (u32 k = 0; k < t.c.loaded_count; k++) { auto& l = t.c.loaded[k]; for (u32 i = 0; i < l.program->run_count; i++) for (u32 a = l.program->runs[i][0] + l.bias, b = l.program->runs[i][1] + l.bias, x = a >> 10; a < b && x <= (b - 1) >> 10 && x < 256; x++) t.code_map[x >> 6] |= 1ull << (x & 63); } }\n',
  """static void map_code(SpuThread& t) {
    memset(t.code_map, 0, sizeof t.code_map);
    for (u32 k = 0; k < t.c.loaded_count; k++) { auto& l = t.c.loaded[k]; for (u32 i = 0; i < l.program->run_count; i++) {
        u32 a = l.program->runs[i][0] + l.bias, b = l.program->runs[i][1] + l.bias; if (a >= b || a >= LS) continue; u32 x = a >> 10, y = std::min((b - 1) >> 10, 255u);
        for (u32 w = x >> 6; w <= y >> 6; w++) t.code_map[w] |= (w == x >> 6 ? ~0ull << (x & 63) : ~0ull) & (w == y >> 6 ? ~0ull >> (63 - (y & 63)) : ~0ull); } }
}
"""),
 ('runtime/src/spu_threads.cpp', "static void code_arrives(SpuThread& t, u32 at, u32 ea, u32 size) {    // before the copy\n    struct Map { SpuThread& t; ~Map() { map_code(t); } } map{ t };",
  """static struct { u32 begin, size; } images[256];                       // where in guest memory the code of every program stands (as in kSpuList), side by side: they are looked through for every piece of code
static u64 loaded_sum(const Spu& c) { u64 h = c.loaded_count; for (u32 k = 0; k < c.loaded_count; k++) h = (h ^ (u64)(uintptr_t)c.loaded[k].program ^ (u64)c.loaded[k].bias << 40) * 0x9E3779B97F4A7C15 ^ h >> 29; return h; }
static void code_arrives(SpuThread& t, u32 at, u32 ea, u32 size) {    // before the copy. Mostly it is the same job once more, and nothing changes
    struct Map { SpuThread& t; u64 was; ~Map() { if (loaded_sum(t.c) != was) map_code(t); } } map{ t, loaded_sum(t.c) };"""),
 ('runtime/src/spu_threads.cpp', "        const SpuProgram& q = *kSpuList[i]; u32 begin = q.guest + q.file; if (ea >= begin + (q.hi - q.lo) || ea + size <= begin) continue;\n",
  "        u32 begin = images[i].begin; if (ea >= begin + images[i].size || ea + size <= begin) continue; const SpuProgram& q = *kSpuList[i];\n"),
 ('runtime/src/spu_threads.cpp', "    if (image_low == ~0u) for (u32 i = 0; i < kSpuProgramCount; i++) { image_low",
  "    if (image_low == ~0u && kSpuProgramCount > 256) stop(\"%u SPU programs, there is room for 256\", kSpuProgramCount);\n    if (image_low == ~0u) for (u32 i = 0; i < kSpuProgramCount; i++) { images[i].begin = kSpuList[i]->guest + kSpuList[i]->file; images[i].size = kSpuList[i]->hi - kSpuList[i]->lo; image_low"),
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
