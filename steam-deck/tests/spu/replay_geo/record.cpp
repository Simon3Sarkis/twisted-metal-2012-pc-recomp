// TMX_GEO_RECORD=file;thread;megabytes;from-to;from-to...     linked into a program of its own (tmx_geo_rec) with --wrap: writes down every job of program 01 that this SPU thread does in these seconds of the run.
// The translated code keeps the channels of transfers itself (spu.h: spu_out), so what a command is about is read from Spu::mfc.
#include "log.h"
#include <chrono>
#include <string>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <vector>
namespace tmx::rt { const char* spu_name(); }
#define PAIR(ret, name, sym, ...) ret real_##name(__VA_ARGS__) asm("__real_" sym); ret wrap_##name(__VA_ARGS__) asm("__wrap_" sym);
PAIR(u32, read, "_ZN3tmx16spu_read_channelERNS_3SpuEPhj", Spu&, u8*, u32) PAIR(u32, count, "_ZN3tmx17spu_channel_countERNS_3SpuEPhj", Spu&, u8*, u32) PAIR(void, write, "_ZN3tmx17spu_write_channelERNS_3SpuEPhjj", Spu&, u8*, u32, u32) PAIR(void, command, "_ZN3tmx11spu_commandERNS_3SpuEPhj", Spu&, u8*, u32)
PAIR(bool, due, "_ZN3tmx13spu_event_dueERNS_3SpuEb", Spu&, bool) PAIR(u32, stop, "_ZN3tmx8spu_stopERNS_3SpuEPhjj", Spu&, u8*, u32, u32) PAIR(u32, step, "_ZN3tmx8spu_stepERNS_3SpuEPhj", Spu&, u8*, u32)
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static const double begin = now(); static std::string file, name; static size_t room; static std::vector<std::pair<double, double>> windows;
static bool wanted = [] { const char* e = getenv("TMX_GEO_RECORD"); if (!e) return false; std::vector<std::string> p(1); for (; *e; e++) if (*e == ';') p.emplace_back(); else p.back() += *e; if (p.size() < 4) return false; file = p[0]; name = p[1]; room = (size_t)atof(p[2].c_str()) << 20;
    for (size_t i = 3; i < p.size(); i++) { size_t d = p[i].find('-'); windows.push_back({ atof(p[i].c_str()), atof(p[i].c_str() + d + 1) }); } return true; }();
static thread_local bool on; static u8 *buffer, *at, *last; static u8 shadow[LS]; static Loaded table_was[16]; static u32 table_n, jobs; static bool broken; static u64 in_commands;
struct Old { u64 hash, where; }; static std::unordered_map<u64, Old> seen;     // what a transfer brought from this address before
template <class T> static void put(T x) { memcpy(at, &x, sizeof x); at += sizeof x; }
static void data(const u8* ls, u32 a, u32 n, u64 key) {
    if (key && n >= 64) { u64 h = hash_of(ls + a, n); auto& o = seen[key]; if (o.hash == h) { put<u8>(SAME); put(a); put(n); put(o.where); return; } put<u8>(DATA); put(a); put(n); o = { h, (u64)(at - buffer) }; } else { put<u8>(DATA); put(a); put(n); }
    memcpy(at, ls + a, n); at += n;
}
static u32 table(Spu& c, Loaded* t) { for (u32 i = 0; i < c.loaded_count; i++) t[i] = { number_of(c.loaded[i].program), c.loaded[i].bias, c.loaded[i].lo, c.loaded[i].hi }; return c.loaded_count; }
static void finish() { wanted = false; size_t n = at - buffer; std::thread([n] { FILE* f = fopen(file.c_str(), "wb"); if (f) { fwrite(buffer, 1, n, f); fclose(f); } fprintf(stderr, "recorded %u jobs, %zu MB\n", jobs, n >> 20); }).detach(); }
static SpuNative* (*others)(const SpuProgram& p); static thread_local SpuNative* other; static thread_local bool geometry, mine, asked;
static bool job(Spu& c, u8* ls) {
    if (other && other(c, ls)) return true; if (!geometry) return false;
    if (!asked) { asked = true; const char* n = rt::spu_name(); mine = n && !strncmp(n, name.c_str(), name.size()); }
    if (!mine || !wanted || on) return false; double t = now() - begin; bool in = false, later = false; for (auto& w : windows) { in |= t >= w.first && t < w.second; later |= t < w.second; } if (!later || at > last) { finish(); return false; } if (!in) return false;
    if (!buffer) return false;
    u32 pc = c.loaded[0].program ? 0 : 0; for (u32 k = 0; k < c.loaded_count; k++) if (is_geometry(*c.loaded[k].program) && c.loaded[k].bias == c.bias) pc = c.loaded[k].program->entry + c.bias;
    Head h{}; h.job = jobs; h.pc = pc; h.back = spu::go(c.r[0]); h.bias = c.bias; h.fpscr = c.fpscr; h.srr0 = c.srr0; h.int_enabled = c.int_enabled; h.opened = c.opened; h.loaded_count = table_n = table(c, h.loaded); memcpy(table_was, h.loaded, sizeof table_was); h.mfc = c.mfc;
    put<u8>(JOB); put(h); memcpy(at, c.r, sizeof c.r); at += sizeof c.r; for (u32 a = 0; a < LS; a += kPiece) if (memcmp(shadow + a, ls + a, kPiece)) data(ls, a, kPiece, 0); put<u8>(DONE);
    on = true; broken = false; in_commands = 0; u64 t0 = __rdtsc(); u32 nested = c.nested, depth = c.depth; c.nested = 0; u32 end = spu_run(c, ls, pc, h.back); while (end == kUnwind) { c.nested = 0; end = spu_run(c, ls, c.resume, h.back); } c.nested = nested; c.depth = depth; u64 t1 = __rdtsc(); on = false;
    put<u8>(END); put<u8>(!broken && end == h.back); put(hash_of(ls, LS)); put(hash_of((u8*)c.r, sizeof c.r)); put(t1 - t0); put(in_commands); memcpy(shadow, ls, LS); jobs++;
    if (end != h.back) { fprintf(stderr, "geometry job ended at %X instead of %X: the recording program cannot go on\n", end, h.back); _exit(9); }
    return true;
}
static SpuNative* natives(const SpuProgram& p) { other = others ? others(p) : nullptr; geometry = is_geometry(p); return other || geometry ? job : nullptr; }
static const bool hung = [] { if (!wanted) return false; buffer = (u8*)malloc(room + (8 << 20)); at = buffer; last = buffer + room; put(kMagic); std::thread([] { while (now() - begin < 20) std::this_thread::sleep_for(std::chrono::seconds(1)); others = spu_natives; spu_natives = natives; }).detach(); return true; }();
static u32 wrap_step(Spu& c, u8* ls, u32 pc) { return real_step(c, ls, pc); }
static u32 wrap_read(Spu& c, u8* ls, u32 k) { u32 x = real_read(c, ls, k); if (on) { put<u8>(READ); put((u8)k); put(x); } return x; }
static u32 wrap_count(Spu& c, u8* ls, u32 k) { u32 x = real_count(c, ls, k); if (on) { put<u8>(COUNT); put((u8)k); put(x); } return x; }
static bool wrap_due(Spu& c, bool window) { bool x = real_due(c, window); if (on && x) broken = true; return x; }
static u32 wrap_stop(Spu& c, u8* ls, u32 s, u32 next) { u32 x = real_stop(c, ls, s, next); if (on) { put<u8>(STOP); put(s); put(x); } return x; }
static void wrap_write(Spu& c, u8* ls, u32 k, u32 x) { if (on && k != 21) { put<u8>(WRITE); put((u8)k); put(x); if (k == 26) broken = true; } real_write(c, ls, k, x); }
static void wrap_command(Spu& c, u8* ls_, u32 op) {
    if (!on) return real_command(c, ls_, op); u8* ls = c.ls; Order o = order_of(c, op); u64 h = 0; pieces_of(ls, o, [&](u32 a, u32 n, bool send) { if (send) h = h * 31 + hash_of(ls + a, n); }); put<u8>(COMMAND); put(o); put(h);
    struct Piece { u32 a, n; }; static Piece p[2100]; u32 count = 0; pieces_of(ls, o, [&](u32 a, u32 n, bool send) { if (!send) p[count++] = { a, n }; });
    u64 t0 = __rdtsc(); real_command(c, ls_, op); in_commands += __rdtsc() - t0; Loaded t[16]; u32 n = table(c, t); if (n != table_n || memcmp(t, table_was, n * sizeof(Loaded))) { memcpy(table_was, t, n * sizeof(Loaded)); table_n = n; put<u8>(TABLE); put(n); memcpy(at, t, n * sizeof(Loaded)); at += n * sizeof(Loaded); }
    for (u32 i = 0; i < count; i++) data(ls, p[i].a, p[i].n, o.op & 4 ? 0 : (u64)o.eal << 20 ^ o.size | 1ull << 63); put<u8>(DONE);
}
