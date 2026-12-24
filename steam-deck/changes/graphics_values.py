"""python graphics_values.py PROJECT [--write]     the queue of the graphics chip brings most values in long runs (a match picture: 228,000 words, half of them vertex programs and their constants). Until now every word was a call through the
whole of chip_method; chip_values takes a run at once and does with every word what chip_method does. On every platform"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('runtime/src/gpu.h', "void chip_waited(State&);  ",
"""u32 chip_values(State&, u32 method, u32 step, const u8* words, u32 n);   // the same for the values behind one header (step 4 or 0, words as the console stores them), as far as they are only to be kept. Returns how many it took: chip_method has to do the next one
void chip_waited(State&);  """),
 ('runtime/src/rsx.cpp', "enum : u16 { KNOWN = 1, TARGETS = 2, VERTEX = 4, FRAGMENT = 16, UNIT = 32, VERTEX_UNIT = 64, ACTS = 128, DIRTY = TARGETS | VERTEX | FRAGMENT };   // surfaces, vertex program, fragment program (what its text depends on), a texture unit; ACTS: not only a value\n",
"""enum : u16 { KNOWN = 1, TARGETS = 2, VERTEX = 4, FRAGMENT = 16, UNIT = 32, VERTEX_UNIT = 64, ACTS = 128, WIDE = 256, TOLD = 512, DIRTY = TARGETS | VERTEX | FRAGMENT };   // surfaces, vertex program, fragment program (what its text depends on), a texture unit; ACTS: not only a value
// WIDE: State::set does more with it than to keep it in its register. TOLD: gcm.cpp does something with it too
"""),
 ('runtime/src/rsx.cpp', "    mark(0xC180, 0xC19C, 0); mark(0xC2FC, 0xC31C, 0); mark(0xC400, 0xC408, 0); mark(0xC40C, 0xC40C, ACTS);   // NV3089: scaled copies\n",
"""    mark(0xC180, 0xC19C, 0); mark(0xC2FC, 0xC31C, 0); mark(0xC400, 0xC408, 0); mark(0xC40C, 0xC40C, ACTS);   // NV3089: scaled copies
    static const u32 wide[][2] = { { 0xA80, 0xAFC }, { 0xB80, 0xBFC }, { 0x1500, 0x15FC }, { 0x1880, 0x19FC }, { 0x1E40, 0x1E7C }, { 0x1F00, 0x1F7C } }; for (auto& w : wide) for (u32 m = w[0]; m <= w[1]; m += 4) kind_of[m >> 2] |= WIDE;      // state.cpp
    for (u32 m : { 0x50u, 0x68u, 0x6Cu, 0x104u, 0x1800u, 0x1D70u, 0x1D74u, 0xE920u, 0xE924u, 0xEB00u }) kind_of[m >> 2] |= TOLD;        // method() in gcm.cpp
"""),
 ('runtime/src/rsx.cpp', "void chip_method(State& s, u32 method, u32 value) {\n",
"""static u32 unit_of(u32 method, u32 k) { return k & UNIT ? 1u << (method >= 0x1A00 && method < 0x1C00 ? (method - 0x1A00) >> 5 : method >= 0x1D00 ? (method - 0x1D00) >> 2 : method >= 0x1840 ? (method - 0x1840) >> 2 : (method - 0xB00) >> 2) : k & VERTEX_UNIT ? 1u << (kTextures + ((method - 0x900) >> 5)) : 0; }
u32 chip_values(State& s, u32 method, u32 step, const u8* words, u32 n) {
    if (!chip || !n) return 0; Chip& c = *chip; auto word = [&](u32 i) { u32 x; memcpy(&x, words + i * 4, 4); return _byteswap_ulong(x); };
    if (step && method >= 0xA400 && method + n * 4 <= 0xC000) { size_t at = c.words.size(); c.words.resize(at + n); for (u32 i = 0; i < n; i++) c.words[at + i] = word(i); return n; }
    if (!c.words.empty()) return 0;                                    // the pixels that came before are written first: chip_method does that
    if (step && method >= 0x1F00 && method + n * 4 <= 0x1F80) {        // vertex constants
        const u32 w = (method - 0x1F00) >> 2, at = s(0x1EFC) * 4 + w; u32 *r = &s.reg[method >> 2], i = 0; const __m128i order = _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3);
        if (!(at & 3)) for (; i + 4 <= n; i += 4) { __m128i x = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(words + i * 4)), order); _mm_storeu_si128((__m128i*)(r + i), x); _mm_store_si128((__m128i*)s.constants[(at + i) >> 2 & 511], x); }
        for (; i < n; i++) s.constants[(at + i) >> 2 & 511][(at + i) & 3] = r[i] = word(i); return n;
    }
    if (step && method >= 0xB80 && method + n * 4 <= 0xC00) {          // a vertex program
        u32 slot = s(0x1E9C); for (u32 i = 0, k = method >> 2; i < n; i++, k++) { s.program[slot & 511][k & 3] = s.reg[k] = word(i); slot += (k & 3) == 3; } s.reg[0x1E9C >> 2] = slot; c.programs += n; c.dirty |= VERTEX; return n;
    }
    if (!step || n == 1) switch (method) {                             // what a draw is made of
    case 0x1814: case 0x1824: c.indexed = method == 0x1824; for (u32 i = 0; i < n; i++) { u32 x = word(i); c.parts.push_back({ x & 0xFFFFFF, (x >> 24) + 1 }); } return n;
    case 0x1818: { size_t at = c.inline_data.size(); c.inline_data.resize(at + n); for (u32 i = 0; i < n; i++) c.inline_data[at + i] = word(i); return n; }
    }
    u32 i = 0; for (; i < n; i++, method += step) {
        const u32 m = method & 0xFFFC, k = kind_of[m >> 2]; if (!k || k & (ACTS | TOLD)) break; const u32 x = word(i); u32& r = s.reg[m >> 2]; const bool as_before = r == x && !(k & VERTEX) && m != 0x8E4;
        if (k & WIDE) { if (m >= 0xB80 && m < 0xC00) c.programs++; s.set(m, x); } else r = x; if (!as_before) { c.dirty |= k & DIRTY; c.unit_dirty |= unit_of(m, k); }
    }
    return i;
}
void chip_method(State& s, u32 method, u32 value) {
"""),
 ('runtime/src/rsx.cpp', "        if (k & UNIT) c.unit_dirty |= 1u << (method >= 0x1A00 && method < 0x1C00 ? (method - 0x1A00) >> 5 : method >= 0x1D00 ? (method - 0x1D00) >> 2 : method >= 0x1840 ? (method - 0x1840) >> 2 : (method - 0xB00) >> 2); else if (k & VERTEX_UNIT) c.unit_dirty |= 1u << (kTextures + ((method - 0x900) >> 5)); return;\n",
  "        c.unit_dirty |= unit_of(method, k); return;\n"),
 ('runtime/src/gcm.cpp', """            u32 at = h & 0xFFFC, n = h >> 18 & 0x7FF, step = h & 0x40000000 ? 0 : 4;
            for (u32 i = 0; i < n; i++, at += step) {""",
"""            u32 at = h & 0xFFFC, n = h >> 18 & 0x7FF, step = h & 0x40000000 ? 0 : 4, i = 0; const u32 p = n && !capture.on ? io_address(get + 4) : 0;
            if (p && (p & 0xFFFFF) + n * 4 <= 0x100000) for (; i < n; i++, at += step) { const u32 k = gpu::chip_values(chip, at, step, g + p + i * 4, n - i); i += k; at += k * step; if (i == n) break; method(t, at & 0xFFFC, rd(p + i * 4)); }
            else for (; i < n; i++, at += step) {"""),
 ('runtime/src/rsx.cpp', "#include <thread>\n#include \"rsx.h\"\n", "#include <thread>\n#include <immintrin.h>\n#include \"rsx.h\"\n"),
 # ---- replay --runs: the recorded words as they came, in runs
 ('tests/gpu/replay.cpp', "            for (auto [m, x] : r->commands) {\n                if (m == 0x1808 && x && chip_stats.draws >= only) break;\n",
"""            auto act = [&](u32 m, u32 x) { chip_method(*state, m, x); if (m == 0x68) chip_waited(*state); if (m == 0x104 || m == 0x6C || m == 0x1D70 || m == 0x1D74) { auto w = std::chrono::steady_clock::now(); chip_before_label(*state); label += since(w); } else if (m == 0x1800) { u64 v; chip_report(*state, x >> 24, v); } else if (m == 0xE920 || m == 0xE924) chip_flip(*state, shown); };
            if (together) for (auto& q : runs) for (u32 i = 0, at = q.method; i < q.n; i++, at += q.step) { const u32 k = chip_values(*state, at, q.step, (const u8*)&raw[q.at + i], q.n - i); i += k; at += k * q.step; if (i == q.n) break; act(at & 0xFFFC, _byteswap_ulong(raw[q.at + i])); }
            else for (auto [m, x] : r->commands) {
                if (m == 0x1808 && x && chip_stats.draws >= only) break;
"""),
 ('tests/gpu/replay.cpp', "        double best = 1e9, best_record = 0, best_label = 0; ",
"""        struct Run { u32 method, step, n; size_t at; }; std::vector<Run> runs; std::vector<u32> raw; if (together) for (auto [m, x] : r->commands) {
            if (!runs.empty()) { Run& q = runs.back(); if (q.n < 2047 && m != 0x1808 && (q.n == 1 ? m == q.method || m == q.method + 4 : m == q.method + q.n * q.step)) { if (q.n == 1) q.step = m - q.method; q.n++; raw.push_back(_byteswap_ulong(x)); continue; } } runs.push_back({ m, 4, 1, raw.size() }); raw.push_back(_byteswap_ulong(x)); }
        double best = 1e9, best_record = 0, best_label = 0; """),
 ('tests/gpu/replay.cpp', 'else if (x == "--quiet") quiet = true; ', 'else if (x == "--quiet") quiet = true; else if (x == "--runs") together = true; '),
 ('tests/gpu/replay.cpp', "static std::string out; static bool passes; ", "static std::string out; static bool passes, together; "),
 ('tests/gpu/replay.cpp', "//   --shaders FOLDER  keeps compiled shaders there    --quiet\n", "//   --shaders FOLDER  keeps compiled shaders there    --quiet    --runs   gives the renderer the words in runs, as the game's queue does (without --only and --program)\n"),
 # ---- the test: random headers, played both ways
 ('tests/gpu/rsx_test.cpp', "static void test_rest() {\n",
"""static void test_values() {                                           // chip_values against chip_method word by word: registers, programs, constants and everything Vulkan was told must come out the same
    struct Head { u32 method, step; std::vector<u32> x; }; std::vector<Head> heads; u32 seed = 7; auto rnd = [&](u32 n) { seed = seed * 1103515245 + 12345; return (seed >> 9) % n; };
    static const struct { u32 from, words; } places[] = { { 0x1F00, 32 }, { 0x1F00, 32 }, { 0xB80, 32 }, { 0xB80, 32 }, { 0x1680, 16 }, { 0x1738, 2 }, { 0x1740, 16 }, { 0x1A00, 128 }, { 0x1C00, 64 }, { 0x1D00, 16 }, { 0x1840, 16 }, { 0xB00, 64 }, { 0x900, 32 }, { 0x1880, 96 }, { 0x1500, 64 }, { 0xA80, 32 }, { 0x1E40, 16 }, { 0x1EFC, 34 }, { 0x1E9C, 2 }, { 0x1FF0, 2 }, { 0x1D60, 4 }, { 0x1D78, 8 }, { 0x300, 40 }, { 0x380, 20 }, { 0x8CC, 7 }, { 0x1828, 6 }, { 0x147C, 32 }, { 0x1EE0, 4 }, { 0xA60, 8 } };
    auto one = [&](u32 method, u32 x) { heads.push_back({ method, 4, { x } }); };
    for (u32 k = 0; k < 6000; k++) {
        const auto& p = places[rnd((u32)std::size(places))]; Head h{ p.from + rnd(p.words) * 4, rnd(9) ? 4u : 0u, {} }; u32 n = 1 + rnd(rnd(3) ? 6 : 40); for (u32 i = 0; i < n; i++) h.x.push_back(rnd(3) ? rnd(65536) * 65537 : rnd(2)); heads.push_back(h);
        if (k % 5 == 4) { one(0x1808, 5); if (rnd(4)) { Head d{ rnd(2) ? 0x1814u : 0x1824u, 0, {} }; for (u32 i = 0, q = 1 + rnd(20); i < q; i++) d.x.push_back(rnd(256) << 24 | rnd(5000)); heads.push_back(d); } else { Head d{ 0x1818, 0, {} }; for (u32 i = 0, q = 1 + rnd(50); i < q; i++) d.x.push_back(rnd(1 << 20)); heads.push_back(d); } one(0x1808, 0); }
        if (k % 23 == 0) { one(0x6188, 0xFEED0000); one(0x6300, 0xB); one(0x6304, 64 << 16 | 64); one(0x630C, 0x100000 + rnd(64) * 4); heads.push_back({ 0xA304, 4, { 0, 0x10004, 0x10004 } }); heads.push_back({ 0xA400, 4, { rnd(9999), rnd(9999), rnd(9999), rnd(9999) } }); }
    }
    static State after[2]; std::vector<std::string> told[2]; std::vector<Draw> drawn_[2]; u32 sent[2], keys[2]; u64 took = 0, all = 0;
    for (u32 way = 0; way < 2; way++) {
        begin("values in one go"); for (auto& h : heads) {
            std::vector<u8> b(h.x.size() * 4 + 1); u8* w = b.data() + 1; for (size_t i = 0; i < h.x.size(); i++) { u32 x = _byteswap_ulong(h.x[i]); memcpy(w + i * 4, &x, 4); } const u32 n = (u32)h.x.size(); u32 at = h.method;       // not aligned: the queue is only by 4
            for (u32 i = 0; i < n; i++, at += h.step) { if (way) { u32 k = chip_values(state, at, h.step, w + i * 4, n - i); CHECK(k <= n - i); took += k; i += k; at += k * h.step; if (i == n) break; } m(at & 0xFFFC, h.x[i]); } all += way ? n : 0;
        }
        after[way] = state; for (auto& x : calls) if (x.rfind("wait", 0)) told[way].push_back(x); drawn_[way] = draws; sent[way] = sets; keys[way] = (u32)(chip_stats.vertex_keys * 65536 + chip_stats.fragment_keys);
    }
    CHECK(!memcmp(after[0].reg, after[1].reg, sizeof after[0].reg)); CHECK(!memcmp(after[0].program, after[1].program, sizeof after[0].program)); CHECK(!memcmp(after[0].constants, after[1].constants, sizeof after[0].constants)); CHECK(told[0] == told[1]); IS(sent[1], sent[0]); IS(keys[1], keys[0]); CHECK(drawn_[0].size() > 900); IS(drawn_[1].size(), drawn_[0].size());
    u32 other = 0; for (size_t i = 0; i < std::min(drawn_[0].size(), drawn_[1].size()); i++) other += memcmp(&drawn_[0][i].v, &drawn_[1][i].v, sizeof(VertexBlock)) || memcmp(&drawn_[0][i].f, &drawn_[1][i].f, sizeof(FragmentBlock)) || drawn_[0][i].count != drawn_[1][i].count; IS(other, 0); CHECK(took * 10 > all * 9); printf("  chip_values took %llu of %llu words\\n", took, all);
}
static void test_rest() {
"""),
 ('tests/gpu/rsx_test.cpp', "test_queries(); test_rest(); ", "test_queries(); test_values(); test_rest(); "),
 # the gate test measures the processor's time; the reader is there sooner now, while pipelines are still being made beside it
 ('tests/system/system.cpp', "static void queue(Ppu& c) {\n", "static void queue(Ppu& c) {\n    _putenv(\"TMX_PIPES_WAIT=1\");\n"),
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
