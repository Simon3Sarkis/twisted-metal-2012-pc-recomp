// Compares the native versions of the SPU programs 13, 14, 17 and 24 (runtime/src/effects_picture.cpp) with the recordings of the game and with the translated programs. See picture.py.
//   picture FILE... [--only 14,24] [--some N] [--random N] [--seed S] [--time N] [--each] [--plain] [--all]
//   --plain: the plain C++ versions of picture_plain.h instead of the fast ones. --all: prints every word that differs
// Recorded: the console's memory is built from what the job read, the native version runs, then all of that memory has to be what the recorded job left, and
// local store and registers untouched. Random: parameters and pictures are changed, and the translated program, with transfers from that memory, tells what is right.
#include "effects_simd.h"
#include "picture_plain.h"
#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>
using namespace tmx;
namespace tmx::rt { u8* g; }
constexpr u32 LS = 0x40000;
struct Head { u32 magic, version; char program[40]; u32 bytes, bias, pc, back, fpscr, interrupts; double at, ms; u32 flip, loaded, spu, tape; struct { char name[40]; u32 bias, lo, hi, pad; } l[16]; };
struct Job { const Head* h; const u8 *regs, *ls, *regs2, *ls2; const u32 *tape, *end; u32 program, number; };
struct Wrong { char text[300]; };
[[noreturn]] static void wrong(const char* f, ...) { Wrong w; va_list a; va_start(a, f); vsnprintf(w.text, sizeof w.text, f, a); va_end(a); throw w; }
// ---- two copies of the console's memory: A what has to come out, B where the native version works
static u8 *A, *B; static std::set<u32> pages, touched;
static void touch(u32 ea, u32 n) { for (u32 p = ea >> 12; p <= (ea + n - 1) >> 12; p++) { touched.insert(p); if (pages.insert(p).second) for (u8* w : { A, B }) { if (!VirtualAlloc(w + ((u64)p << 12), 4096, MEM_COMMIT, PAGE_READWRITE)) wrong("no memory"); memset(w + ((u64)p << 12), 0xCB, 4096); } } }
static bool all_differences; static void same_memory(const std::set<u32>& in, const char* who) {
    if (all_differences) for (u32 p : in) for (u32 k = 0; k < 4096; k += 4) if (u64 at = ((u64)p << 12) + k; memcmp(A + at, B + at, 4)) printf("  %08X %08X should be %08X\n", (u32)at, (u32)ld32(B + at), (u32)ld32(A + at));
    for (u32 p : in) if (u64 at = (u64)p << 12; memcmp(A + at, B + at, 4096)) { u32 k = 0, n = 0; while (A[at + k] == B[at + k]) k++; for (u32 i = 0; i < 4096; i++) n += A[at + i] != B[at + i]; k &= ~3u; u32 x = (u32)ld32(A + at + k), y = (u32)ld32(B + at + k); memcpy(B + at, A + at, 4096); wrong("%s: memory at %08X: %08X, should be %08X (%u bytes of this page)", who, (u32)at + k, y, x, n); }
}
// ---- the translated program with transfers from A
static u8* world; static struct { u32 lsa, eal, size, tag; } ch; static std::vector<std::pair<u32, u32>> written;
static void piece(Spu& c, bool put, u32 lsa, u32 ea, u32 n) { lsa &= LS - 1; if (!n) return; if (lsa + n > LS || ea < 0x10000 || ea >= 0xD0000000) wrong("the translated program transfers %X bytes between %X and %08X", n, lsa, ea); touch(ea, n); if (put) { memcpy(world + ea, c.ls + lsa, n); written.push_back({ ea, n }); } else memcpy(c.ls + lsa, world + ea, n); }
namespace tmx {
u32 spu_read_channel(Spu&, u8*, u32 k) { if (k == 24) return ~0u; wrong("read of channel %u", k); }
u32 spu_channel_count(Spu&, u8*, u32) { return 1; }
void spu_write_channel(Spu& c, u8* ls, u32 k, u32 x) {
    switch (k) { case 16: ch.lsa = x; return; case 17: return; case 18: ch.eal = x; return; case 19: ch.size = x & 0x7FFF; return; case 20: ch.tag = x; return; case 22: case 23: return; case 21: break; default: wrong("write to channel %u", k); }
    bool put = !(x & 0x40); if ((x & 0xFF) == 0xC0 || (x & 0xFF) == 0xC8 || (x & 0xFF) == 0xCC) return; if (!(x & 4)) { piece(c, put, ch.lsa, ch.eal, ch.size); return; }
    for (u32 to = ch.lsa, l = ch.eal, left = ch.size; left >= 8; left -= 8, l += 8) { const u8* e = ls + (l & (LS - 8)); u32 n = (u32)ld32(e) & 0x7FFF, ea = (u32)ld32(e + 4); piece(c, put, (to & ~15u) | (ea & 15), ea, n); to = (to & ~15u) + (n + 15 & ~15u); }
}
bool spu_event_due(Spu&, bool) { return false; }
u32 spu_stop(Spu&, u8*, u32 s, u32) { wrong("the translated program stops with %X", s); }
void spu_bad(Spu&, u32 pc, const char* what) { wrong("%X: %s", pc, what); }
}
static int find_program(const char* name) { for (u32 i = 0; i < kSpuProgramCount; i++) if (!strcmp(kSpuList[i]->name, name)) return (int)i; return -1; }
static double now() { LARGE_INTEGER f, a; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); return a.QuadPart * 1e6 / f.QuadPart; }
static u8 *ls, *ls_before; static Spu c, before;
static void fresh(const Job& j) {
    memset(&c, 0, sizeof c); memcpy(c.r, j.regs, 2048); memcpy(ls, j.ls, LS); c.ls = ls; c.fpscr = j.h->fpscr; c.at = j.h->pc;
    for (u32 i = 0; i < j.h->loaded; i++) { int k = find_program(j.h->l[i].name); c.loaded[i] = { kSpuList[k], j.h->l[i].bias, j.h->l[i].lo, j.h->l[i].hi, ++c.clock }; } c.loaded_count = j.h->loaded;
}
template <class Fn> static void each_piece(const Job& j, Fn f) { for (const u32* p = j.tape; p < j.end;) { u32 kind = *p & 0xFF; if (kind >= 1 && kind <= 4) { p += 2; continue; } if (kind != 5) wrong("a job with reservations cannot be tested here"); f(p[1] != 0, p[2], p[3], p[4], (const u8*)(p + 5)); p += 5 + (p[4] + 3) / 4; } }
static void inputs(const Job& j) { std::set<u32> put; each_piece(j, [&](bool out, u32, u32 ea, u32 n, const u8* d) { touch(ea, n); for (u32 k = 0; k < n; k += 16) if (out) put.insert(ea + k); else if (!put.count(ea + k)) { u32 m = std::min(16u, n - k); memcpy(A + ea + k, d + k, m); memcpy(B + ea + k, d + k, m); } }); }
static void expected(const Job& j) { each_piece(j, [&](bool out, u32, u32 ea, u32 n, const u8* d) { if (out) memcpy(A + ea, d, n); }); }
static u32 seed = 1; static u32 rnd() { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
// Random jobs: other edges, parameters and pictures, the same in A and B. image: the job's local store
static void put(u32 ea, u32 x) { st32(A + ea, x); st32(B + ea, x); }
static u32 bits(float x) { return std::bit_cast<u32>(x); }
static float unit() { return (rnd() >> 8) * 0x1p-24f; }
template <class Fn> static void paint(u32 ea, u32 pitch, s32 rows, s32 above, s32 bytes, s32 left, Fn f) { for (s32 y = -above; y < rows + above; y++) { u32 at = ea + y * (s32)pitch - left; touch(at, bytes + 2 * left); for (s32 x = 0; x < bytes + 2 * left; x += 4) put(at + x, f(y, x / 4)); } }
static void change(const Job& j, u8* image) {
    Spu t; memset(&t, 0, sizeof t); memcpy(t.r, j.regs, 2048); fx::JobIn in(t, image); u8 *user = (u8*)in.user, *io = (u8*)in.cache[0]; auto w = [&](u32 k) { return (u32)ld32(user + k); };
    u32 calm = rnd() % 3, dark = rnd() % 3; auto colour = [&](s32, s32) { u32 x = rnd(); return dark == 0 ? x : dark == 1 ? (x & 0xFFFFFF) | 1 << 24 : (x & 0xFFFFFF) | (x >> 27) << 24; };
    if (j.program == 14) {
        st32(user, rnd() & 31); u32 base = rnd(), odd = rnd() % 8 == 0 ? 0 : 0xFFFFFFFF; paint(w(4), 5120, 44, 2, 1280, 64, colour); paint(w(8), 5120, 44, 2, 1280, 64, colour);
        paint(w(12), 5120, 44, 2, 1280, 64, [&](s32 y, s32 x) { return calm == 0 ? rnd() : calm == 1 ? base + y * 70000 + x * 3000 + (rnd() & 0xFFF) : base + (rnd() % 3 ? 0 : 0x3000000); });
        u32 big = rnd() % 8; float most = !big ? 4096.0f : big & 1 ? 1.0f : 3.0f; paint(w(16), 2560, 22, 1, 640, 64, [&](s32, s32) { return !odd && rnd() % 5000 == 0 ? rnd() : bits(unit() * most); });
        u32 full = rnd() % 4, rows = rnd() % 2; paint(w(20), 5120, 22, 1, 1280, 64, [&](s32 y, s32 x) { if (full == 0 || (full == 1 && ((y + 4) / 4 + (rows ? 0 : x / 32)) % 3)) return 0u; u32 h = rnd() & 0x7FFF7FFF; return full == 2 ? h % 0x4000 | (h >> 16) % 0x3C01 << 16 : !odd && rnd() % 5000 == 0 ? h | 0x8000 : h; });
        paint(w(24), 2560, 22, 0, 640, 0, [&](s32, s32) { return rnd(); });
    } else if (j.program == 13) {
        st32(user, rnd() & 31); io[12] = rnd() % 4 == 0; st32(io + 16, bits(unit() * (rnd() % 3 ? 3.0f : 60.0f))); st32(io + 20, bits(unit() * 4)); st32(io + 24, bits(unit() * 5));
        paint(w(4), 5120, 44, 2, 1280, 64, colour); u32 empty = rnd() % 3; paint(w(8), 5120, 44, 2, 1280, 64, [&](s32 y, s32 x) { return empty ? colour(y, x) : 1u << 24; }); paint(w(12), 2560, 22, 0, 640, 0, [&](s32, s32) { return empty == 1 ? rnd() : 0u; });
    } else if (j.program == 17) {
        st32(user + 8, rnd() & 15); for (u32 k = 0; k < 48 * 0x240; k += 4) st32((u8*)in.io + k, colour(0, 0)); u32 holes = rnd() % 5, most = rnd() % 2 ? 255 : 3; paint(w(4), 5120, 32, 8, 512, 64, [&](s32, s32) { u32 r = rnd(); return holes == 0 ? r : (r & 0xFFFFFF00) | (rnd() % (holes * holes * holes * 8) ? 0 : rnd() % (most + 1)); }); paint(w(0), 5120, 32, 0, 512, 0, colour);
    } else if (j.program == 24) {
        { u32 e = rnd() & 15; if (rnd() % 16) { if ((e & 3) == 3) e &= ~2u; if ((e & 12) == 12) e &= ~8u; } st32(user + 12, e); } u32 most = rnd() % 5 == 0 ? 255 : 8 + rnd() % 72, way = std::min(most / 2, rnd() % 12 == 0 ? 127u : 64u), holes = rnd() % 4, spot = rnd() % 3; u32 sx = rnd() % 96, sy = rnd() % 2 ? rnd() % 120 : rnd() % 2 ? 119 - rnd() % 17 : rnd() % 2 ? 103 - rnd() % 16 : rnd() % 32;
        paint(w(0), 5120, 88, 16, 256, 64, colour);
        paint(w(8), 5120, 88, 16, 256, 64, [&](s32 y, s32 x) { u32 r = rnd(), vx = (u32)((s32)(r % (2 * way + 1)) - (s32)way) & 255, vy = (u32)((s32)((r >> 10) % (2 * way + 1)) - (s32)way) & 255, z = holes == 0 ? 1 + rnd() % most : rnd() % (holes + 1) ? 0 : rnd() % (most + 1);
            if (spot == 0) z = (s32)sx == x && (s32)sy == y + 16 ? 1 + rnd() % most : std::min(z, 7u); return vx << 24 | vy << 16 | z << 8 | (r >> 24); });
    }
}
template <auto F> static bool plain_job(Spu& c, u8* ls) { fx::JobIn j(c, ls); if constexpr (std::is_same_v<decltype(F), bool (*)(u8*, const u8*, const u8*, const u8*)>) return F(rt::g, j.user, j.cache[0], j.io); else return F(rt::g, j.user, j.cache[0]); }
static bool use_plain;
static void native_run(const Job& j, const char* who, double& us) {
    SpuNative* f = !use_plain ? spu_native(*kSpuList[j.program]) : j.program == 14 ? plain_job<plain::light_job> : j.program == 13 ? plain_job<plain::tone_job> : j.program == 17 ? plain_job<plain::distance_job> : plain_job<plain::blur_job>; if (!f) wrong("there is no native version"); memcpy(&before, &c, sizeof c); memcpy(ls_before, ls, LS); rt::g = B;
    spu::enter_spu_float_mode(); double t = now(); bool done = f(c, ls); us = now() - t; if ((_mm_getcsr() & ~0x3Fu) != spu::kSpuMxcsr) wrong("%s: the float mode is another one afterwards", who);
    if (memcmp(ls_before, ls, LS)) wrong("%s: local store was written", who); if (memcmp(&before, &c, sizeof c)) wrong("%s: registers were written", who); if (!done) throw false;
}
int main(int argc, char** argv) {
    spu_natives = nullptr;                                            // spu_run runs the translated programs here
    std::vector<std::string> files; std::vector<u32> only; u32 some = ~0u, random = 0, times = 0; bool each = false;
    for (int i = 1; i < argc; i++) { std::string a = argv[i]; auto n = [&] { return i + 1 < argc ? (u32)atoi(argv[++i]) : 0; }; if (a == "--plain") use_plain = true; else if (a == "--all") all_differences = true; else if (a == "--some") some = n(); else if (a == "--random") random = n(); else if (a == "--seed") seed = n() * 2654435761u | 1; else if (a == "--time") times = n(); else if (a == "--each") each = true; else if (a == "--only") { std::string s = i + 1 < argc ? argv[++i] : ""; for (; !s.empty(); s = s.find(',') == s.npos ? "" : s.substr(s.find(',') + 1)) only.push_back((u32)atoi(s.c_str())); } else if (a[0] == '-') { printf("unknown: %s\n", a.c_str()); return 2; } else files.push_back(a); }
    A = (u8*)VirtualAlloc(nullptr, 1ull << 32, MEM_RESERVE, PAGE_READWRITE); B = (u8*)VirtualAlloc(nullptr, 1ull << 32, MEM_RESERVE, PAGE_READWRITE); ls = (u8*)VirtualAlloc(nullptr, LS, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); ls_before = (u8*)malloc(LS); world = A; rt::g = B;
    for (u32 i = 0; i < kSpuProgramCount; i++) { const SpuProgram& p = *kSpuList[i]; if (p.kind != 1) continue; FILE* f = fopen((std::string("exe/v106/spu/") + p.name + ".bin").c_str(), "rb"); if (!f) continue; std::vector<u8> d(p.bytes); size_t n = fread(d.data(), 1, p.bytes, f); fclose(f); touch(p.guest, p.bytes); memcpy(A + p.guest, d.data(), n); memcpy(B + p.guest, d.data(), n); }
    std::vector<Job> jobs; std::map<u32, u32> count;
    for (auto& f : files) {
        HANDLE h = CreateFileA(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER size; if (h == INVALID_HANDLE_VALUE || !GetFileSizeEx(h, &size)) { printf("cannot read %s\n", f.c_str()); return 2; } const u8* d = (const u8*)MapViewOfFile(CreateFileMappingA(h, nullptr, PAGE_READONLY, 0, 0, nullptr), FILE_MAP_READ, 0, 0, 0); u32 k = 0; if (!d) return 2;
        for (u64 at = 0; at < (u64)size.QuadPart; k++) { const Head* x = (const Head*)(d + at); if (x->magic != 0x4A584D54 || x->version != 1) { printf("%s is damaged\n", f.c_str()); return 2; } const u8* b = (const u8*)(x + 1); at += x->bytes; int p = find_program(x->program); if (p < 0 || (only.empty() ? p != 13 && p != 14 && p != 17 && p != 24 : std::find(only.begin(), only.end(), (u32)p) == only.end()) || count[(u32)p] >= some) continue; count[(u32)p]++; const u32* t = (const u32*)(b + 2 * (2048 + LS)); jobs.push_back({ x, b, b + 2048, b + 2048 + LS, b + 4096 + LS, t, t + x->tape / 4, (u32)p, k }); }
    }
    struct Sum { u32 n = 0, bad = 0, refused = 0, random = 0, random_bad = 0, random_refused = 0, strange = 0; double us = 0, old = 0, most = 0; u64 again = 0, random_again = 0; }; std::map<u32, Sum> sum; u32 shown = 0;
    for (auto& j : jobs) {
        Sum& s = sum[j.program]; s.n++; double us = 0; u64 a0 = fx::again;
        try { touched.clear(); inputs(j); expected(j); fresh(j); native_run(j, "recorded", us); same_memory(touched, "recorded");
            for (u32 k = 0; k < times; k++) { double t; inputs(j); expected(j); fresh(j); native_run(j, "again", t); us = std::min(us, t); same_memory(touched, "again"); } s.us += us; s.most = std::max(s.most, us); if (each) printf("job %4u %-14s %8.1f us\n", j.number, j.h->program, us); }
        catch (Wrong& w) { s.bad++; if (shown++ < 20) printf("DIFFERENT job %u, %s: %s\n", j.number, j.h->program, w.text); for (u32 p : touched) memcpy(B + ((u64)p << 12), A + ((u64)p << 12), 4096); }
        catch (bool) { s.refused++; if (shown++ < 20) printf("REFUSED job %u, %s\n", j.number, j.h->program); for (u32 p : touched) memcpy(B + ((u64)p << 12), A + ((u64)p << 12), 4096); }
        s.again += fx::again - a0; a0 = fx::again;
        for (u32 k = 0; k < random; k++) { // the parameters of the recording a little or very different
            u32 was = seed; s.random++; bool translated = false;
            try { touched.clear(); inputs(j); std::vector<u8> image(j.ls, j.ls + LS); change(j, image.data()); Job x = j; x.ls = image.data(); fresh(x); memset(&ch, 0, sizeof ch); spu::enter_spu_float_mode(); u32 pc = spu_run(c, ls, j.h->pc, j.h->back); if (pc != j.h->back) wrong("the translated program ends at %X", pc); translated = true;
                fresh(x); if (all_differences) printf("random job %u program %u edges %X\n", j.number, j.program, [&] { Spu t; memcpy(t.r, x.regs, 2048); fx::JobIn in(t, (u8*)x.ls); return (u32)ld32(in.user + (j.program == 24 ? 12 : 0)); }()); native_run(x, "random", us); same_memory(touched, "random"); }
            catch (Wrong& w) { if (translated) { s.random_bad++; if (shown++ < 20) printf("DIFFERENT job %u, %s, random (seed state %08X): %s\n", j.number, j.h->program, was, w.text); } else { s.strange++; if (shown++ < 20) printf("translated: job %u, %s: %s\n", j.number, j.h->program, w.text); } for (u32 p : touched) memcpy(B + ((u64)p << 12), A + ((u64)p << 12), 4096); }
            catch (bool) { s.random_refused++; for (u32 p : touched) memcpy(B + ((u64)p << 12), A + ((u64)p << 12), 4096); }
        }
        s.random_again += fx::again - a0;
    }
    bool stray = false; try { same_memory(pages, "at the end"); } catch (Wrong& w) { stray = true; printf("DIFFERENT %s\n", w.text); }
    printf("program           jobs different refused | random different refused no answer | us a job  longest | rows done exactly: recorded, random\n"); u32 bad = stray;
    for (auto& [p, s] : sum) { bad += s.bad + s.refused + s.random_bad; printf("%-16s %5u %9u %7u | %6u %9u %7u %9u | %8.1f %8.1f | %llu, %llu\n", kSpuList[p]->name, s.n, s.bad, s.refused, s.random, s.random_bad, s.random_refused, s.strange, s.us / std::max(1u, s.n - s.bad - s.refused), s.most, s.again, s.random_again); }
    if (sum.empty()) printf("no jobs\n"); return bad != 0 || sum.empty();
}
