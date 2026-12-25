// replay FILE [ROUNDS]     plays recorded jobs of program 01 (record.cpp). First every job runs twice from the same start: translated (what record.cpp's program did: hash_of local store and registers must be the recorded ones)
// and with the native functions of effects_geometry.cpp; both have to give the same commands, the same bytes sent, the same registers and the same local store. Then ROUNDS rounds of each in turns, timed.
//   GEO_STACK=1: made-up draws translated against translated, with other rubbish below the stack pointer: shows what the program itself sends out of memory it never wrote.  GEO_ONLY=N: one made-up draw, with the first block that is different
//   GEO_HITS=1: how often each native function did its work and how often it left it to the translated code. GEO_PROFILE=file: samples of the timed native rounds, GEO_PROFILE_OLD=1: of the translated ones
#include "log.h"
#include <algorithm>
#include <chrono>
#include <csetjmp>
#include <csignal>
#include <cstdarg>
#include <string>
#ifndef _WIN32
#include <dlfcn.h>
#include <sys/time.h>
#include <ucontext.h>
#else
#include <malloc.h>
#define aligned_alloc(a, n) _aligned_malloc(n, a)
#endif
#include <vector>
#include "geometry_hooks.h"
static std::vector<u8> all; static const u8* at; static u32 wrong; static jmp_buf out; static bool proving; static u64 commands, moved, command_ticks, sends; static u8* ls; alignas(64) static Spu c;
static bool made_up_now(); struct Noted { Order o; std::vector<u8> sent; }; static std::vector<Noted> noted[2]; static int noting = -1;  template <class T> static T get() { T x; memcpy(&x, at, sizeof x); at += sizeof x; return x; }
static size_t place() { return at - all.data(); }
[[noreturn]] static void differs(const char* what, u64 is, u64 was) { if (made_up_now()) longjmp(out, 10); if (wrong < 20) printf("  DIFFERENT at %X, byte %zu of the recording: %s %llX, recorded %llX (link %X)\n", c.at, place(), what, is, was, spu::w0(c.r[0]) & 0x3FFFF); wrong++; longjmp(out, 2); }
static const char* kinds[] = { "?", "JOB", "READ", "COUNT", "WRITE", "COMMAND", "STOP", "TABLE", "DATA", "SAME", "DONE", "END" };
static void next_kind(u8 want) { u8 k = *at; if (k != want) { if (wrong < 20) printf("  wants %s, recorded %s\n", kinds[want], k < 12 ? kinds[k] : "?"); differs("a step of kind", want, k); } at++; }
static void copy(u8* to, const u8* from, u32 n) {                      // as spu_threads.cpp does it
    switch (n) { case 1: *to = *from; return; case 2: memcpy(to, from, 2); return; case 4: memcpy(to, from, 4); return; case 8: memcpy(to, from, 8); return; } u8* t = to; const u8* f = from; u32 k = n;
    for (; k >= 32; k -= 32, t += 32, f += 32) _mm256_storeu_si256((__m256i*)t, _mm256_loadu_si256((const __m256i*)f)); if (k >= 16) { _mm_storeu_si128((V*)t, _mm_loadu_si128((const V*)f)); k -= 16; t += 16; f += 16; } for (; k; k--) *t++ = *f++;
}
static void put_back(u8 kind) { u32 a = get<u32>(), n = get<u32>(); if (kind == SAME) { copy(ls + a, all.data() + get<u64>(), n); } else { copy(ls + a, at, n); at += n; } moved += n; }
static void loaded(const Loaded* t, u32 n) { c.loaded_count = n; for (u32 i = 0; i < n; i++) { c.loaded[i].program = kSpuList[t[i].program]; c.loaded[i].bias = t[i].bias; c.loaded[i].lo = t[i].lo; c.loaded[i].hi = t[i].hi; } }
static void effects() { for (;;) switch (u8 k = get<u8>()) { case TABLE: { u32 n = get<u32>(); loaded((const Loaded*)at, n); at += n * sizeof(Loaded); break; } case DATA: case SAME: put_back(k); break; case DONE: return; default: printf("the recording is broken at %zu\n", place()); exit(3); } }
// Made-up draws: GEO_RANDOM=N (GEO_SEED: others). At recorded draws the same draw runs again with other numbers: counts, distances, kinds of positions, matrix, screen, both sides or one, vertices and vertex numbers. Transfers then bring made-up bytes, the same
// for both, and what goes out is only summed up. Translated from B240 to the return against native; everything must be equal
static bool made_up; static u64 made_seed, made_sum, made_commands; static u32 made_total, made_late, made_vertex_at, made_stride, made_index_at, made_style, made_numbers;
static u64 mix(u64 x) { x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; return x ^ x >> 31; }
static float a_float(u64 q, u32 style) { float u = (float)(q & 0xFFFFFF) / (1 << 23) - 1; u32 b; switch (style & 7) { case 0: case 1: case 2: return u * 40; case 3: return u * 2000; case 4: return (float)(int)(u * 6); case 5: return (q >> 40) % 97 ? u : 0.0f; case 6: b = (u32)(q >> 24); if ((q >> 5) % 700) return u * 100; { float x; memcpy(&x, &b, 4); return x; } default: b = (u32)(q >> 60 & 1) << 31 | (u32)((q >> 50) % 60 + 97) << 23 | (u32)(q & 0x7FFFFF); float x; memcpy(&x, &b, 4); return x; } }
static void made_bytes(const Order& o, u8* to) {                        // what a transfer brings
    if (o.tag == 6) { for (u32 k = 0; k + 1 < o.size; k += 2) { u32 at = (o.eal - made_index_at) / 2 + k / 2; u64 q = mix(made_seed ^ 77 ^ at); u32 base = (u32)((u64)(at / 3) * made_total / std::max(made_numbers / 3, 1u)), v; u32 st = made_style >> 4 & 3; v = st == 0 ? base + (u32)(q % 40) : st == 1 ? base + at % 3 + (u32)(q >> 9) % 2 : st == 2 ? (u32)(q % std::max(std::min(made_total, 2000u), 1u)) : base + (u32)(q % (made_late ? (made_seed >> 9 & 1 ? 4500 : 2500) : 1500)) - 300;
            if ((s32)v < 0) v = 0; if (v >= made_total) v = made_total ? made_total - 1 : 0; if (made_style >> 6 & 1 && (q >> 44) % 900 == 5) v = (u32)(q >> 20) & 0xFFFF; to[k] = (u8)(v >> 8); to[k + 1] = (u8)v; } return; }
    for (u32 k = 0; k + 3 < o.size; k += 4) { u64 q = mix(made_seed ^ (o.eal + k)); u32 x; if (made_style & 8) { x = (u32)q; if (q >> 50 & 1) x &= 0x03FF03FF; } else { float v = a_float(q, made_style); memcpy(&x, &v, 4); if (made_late && (o.eal + k - made_vertex_at) / made_stride >= 2048 && (q >> 33) % 300 == 0) x = 0x7D000000 | (u32)q % 0x2FFFFFF; } st32(to + k, x); }
}
static struct Sent { u32 pc, link, op, lsa, ea, size, tag, when; } sent[256]; static u32 sent_count; static u8 away[1 << 16];
namespace tmx {
void spu_bad(Spu& c, u32 pc, const char* what) { printf("  %s at %X\n", what, pc); differs("bad", pc, 0); }
u32 spu_read_channel(Spu& c, u8*, u32 k) { if (made_up) longjmp(out, 9); next_kind(READ); u32 was = get<u8>(); if (k != was) differs("reads channel", k, was); return get<u32>(); }
u32 spu_channel_count(Spu& c, u8*, u32 k) { if (made_up) longjmp(out, 9); next_kind(COUNT); u32 was = get<u8>(); if (k != was) differs("asks for channel", k, was); return get<u32>(); }
void spu_command(Spu& c, u8*, u32 op) {
    if (made_up) { Order o = order_of(c, op); made_sum = mix(made_sum ^ hash_of((u8*)&o, sizeof o)); if (++made_commands > 3000) longjmp(out, 7); pieces_of(c.ls, o, [&](u32 a, u32 n, bool send) { if (a + n > LS) longjmp(out, 8); if (send && noting >= 0) noted[noting].push_back({ o, std::vector<u8>(c.ls + a, c.ls + a + n) }); if (send) made_sum = mix(made_sum ^ hash_of(c.ls + a, n)); else if (op == 0xD0) memset(c.ls + a, 0, n); else made_bytes(o, c.ls + a); }); c.mfc.atomic_value = op == 0xD0 ? 4 : 0; c.mfc.atomic_ready = op == 0xD0 || op == 0xB4 || op == 0xB0; return; }
    u64 t0 = proving ? 0 : __rdtsc(); next_kind(COMMAND); commands++; Order o = order_of(c, op), r = get<Order>(); if (!(o == r)) { if (wrong < 20) printf("  command %X %X %X %X tag %X, recorded %X %X %X %X tag %X\n", o.op, o.lsa, o.eal, o.size, o.tag, r.op, r.lsa, r.eal, r.size, r.tag); differs("command", o.op, r.op); } u64 w = get<u64>();
    if (proving) { u64 h = 0; pieces_of(c.ls, o, [&](u32 a, u32 n, bool send) { if (send) { h = h * 31 + hash_of(c.ls + a, n); sends++; } }); if (h != w) { if (wrong < 20) printf("  command %X, local store %X, %X bytes\n", op, o.lsa, o.size); differs("what it sends", h, w); } }
    else { sent[sent_count++ & 255] = { c.at, spu::w0(c, 0), o.op, o.lsa, o.eal, o.size, o.tag, (u32)(__rdtsc() >> 12) }; if (w) pieces_of(c.ls, o, [&](u32 a, u32 n, bool send) { if (send && n <= 0x4000) { copy(away + (a & 0x3FFF), c.ls + a, n); moved += n; } }); }
    if (o.op == 0xD0 || o.op == 0xB4 || o.op == 0xB0) { c.mfc.atomic_value = o.op == 0xD0 ? 4 : o.op == 0xB0 ? 2 : 0; c.mfc.atomic_ready = true; }     // B4: that it succeeded is taken for granted; a job in which it did not is left out below
    effects(); if (!proving) command_ticks += __rdtsc() - t0; }
void spu_write_channel(Spu& c, u8* l, u32 k, u32 x) { if (k == 21) return spu_command(c, l, x); if (made_up) longjmp(out, 9); next_kind(WRITE); u32 wk = get<u8>(), wx = get<u32>(); if (k != wk) differs("writes channel", k, wk); if (x != wx) differs("value", x, wx); if (k == 14) c.srr0 = x & 0x3FFFC; }
u32 spu_stop(Spu& c, u8*, u32 s, u32) { if (made_up) longjmp(out, 9); next_kind(STOP); u32 was = get<u32>(); if (s != was) differs("signal", s, was); return get<u32>(); }
bool spu_event_due(Spu& c, bool window) { if (window) c.opened = false; return false; }
namespace rt { u8* g; void log(const char* t, ...) { va_list v; va_start(v, t); vprintf(t, v); va_end(v); printf("\n"); } [[noreturn]] void stop(const char* t, ...) { va_list v; va_start(v, t); vprintf(t, v); va_end(v); printf("\n"); exit(4); } }
bool native_wanted(const char*) { return true; }
}
#ifdef TMX_SPU_COUNT
namespace tmx { void spu_count(const SpuProgram&, u32) {} }
static void blocks(const char* file) { if (FILE* f = fopen(file, "w")) { for (SpuHit* h = spu_hits; h; h = h->next) fprintf(f, "%s %X %u %u %llu\n", h->program, h->pc, h->count, h->plain, h->n); fclose(f); } }
#else
static void blocks(const char*) {}
#endif
static std::vector<u64> samples; static const u8* own_base; static bool sampling;
#ifdef _WIN32                                                          // samples are taken on Linux only
static void profile_start() { printf("GEO_PROFILE: only on Linux\n"); exit(1); } static void profile_end(const char*) {}
#else
static void sample(int, siginfo_t*, void* x) { if (!sampling || samples.size() + 8 > samples.capacity()) return; auto& r = ((ucontext_t*)x)->uc_mcontext.gregs; samples.push_back((u64)r[REG_RIP] - (u64)own_base); u64 bp = (u64)r[REG_RBP], sp = (u64)r[REG_RSP]; for (int i = 0; i < 6; i++) { if (bp < sp || bp > sp + (1 << 20) || bp & 7) break; samples.push_back(((u64*)bp)[1] - (u64)own_base); bp = ((u64*)bp)[0]; } samples.push_back(0); }
static void profile_start() { Dl_info i; dladdr((void*)&sample, &i); own_base = (const u8*)i.dli_fbase; samples.reserve(16 << 20); struct sigaction s{}; s.sa_sigaction = sample; s.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &s, nullptr); itimerval t{ { 0, 1000 }, { 0, 1000 } }; setitimer(ITIMER_PROF, &t, nullptr); }
static void profile_end(const char* file) { itimerval t{}; setitimer(ITIMER_PROF, &t, nullptr); if (FILE* f = fopen(file, "w")) { for (u64 x : samples) x ? fprintf(f, "%llx ", x) : fprintf(f, "\n"); fclose(f); } }
#endif

struct Job { const u8 *head, *start, *events, *end; Head h; bool whole; u64 ls_sum, r_sum, ticks, in_commands; }; static std::vector<Job> jobs;
static u32 word() { return get<u32>(); }
static void skip_effects() { for (;;) switch (get<u8>()) { case TABLE: { u32 n = word(); at += n * sizeof(Loaded); break; } case DATA: { word(); u32 n = word(); at += n; break; } case SAME: at += 16; break; case DONE: return; default: printf("the recording is broken at %zu\n", place()); exit(3); } }
static void index() {
    at = all.data(); if (get<u32>() != kMagic) { printf("no recording\n"); exit(2); }
    while (at < all.data() + all.size()) { Job j{}; j.head = at; if (get<u8>() != JOB) { printf("no job at %zu\n", place()); exit(3); } j.h = get<Head>(); at += sizeof c.r; j.start = at; skip_effects(); j.events = at;
        for (bool more = true; more;) { j.end = at; switch (get<u8>()) { case READ: case COUNT: case WRITE: at += 5; break; case COMMAND: at += sizeof(Order) + 8; skip_effects(); break; case STOP: at += 8; break; case END: more = false; break; default: printf("the recording is broken at %zu\n", place()); exit(3); } }
        j.whole = get<u8>(); j.ls_sum = get<u64>(); j.r_sum = get<u64>(); j.ticks = get<u64>(); j.in_commands = get<u64>(); jobs.push_back(j); }
}
static bool made_up_now() { return made_up; }
static u64 want_random = [] { const char* e = getenv("GEO_RANDOM"); return e ? strtoull(e, nullptr, 10) : 0ull; }(), made_seed0 = [] { const char* e = getenv("GEO_SEED"); return e ? strtoull(e, nullptr, 10) : 1ull; }(), made_cases, made_same, made_other, made_stopped, made_hot, made_rubbish, made_by_kind[8];
static void put32(u32 at, u32 x) { st32(ls + (c.bias + at & 0x3FFFC), x); } static void putf(u32 at, float x) { u32 u; memcpy(&u, &x, 4); put32(at, u); }
static void make_draw(u64 seed) {                                       // other numbers for the draw that begins now
    u64 q = seed; auto rnd = [&](u32 n) { q = mix(q + 0x9E3779B97F4A7C15ull); return (u32)((q >> 20) % n); }; made_seed = mix(seed ^ 0x1234567); made_style = rnd(128); if (rnd(3)) made_style &= ~0x40u; const bool shorts = made_style & 8;
    made_total = rnd(12) == 0 ? rnd(8) : rnd(3) ? 1 + rnd(700) : rnd(4) ? 1 + rnd(5000) : 1 + rnd(66000); made_numbers = 3 * (rnd(20) == 0 ? rnd(9) : rnd(3) ? rnd(900) : rnd(5000)); made_late = !shorts && rnd(8) == 0; if (made_late) { made_total = 3000 + rnd(6000); made_numbers = 3 * (1000 + rnd(3000)); made_style |= 0x30; if (made_style & 4) made_style &= ~7u; } u32 stride = shorts ? rnd(3) == 0 ? 12 : rnd(6) ? 6 : 2 * (3 + rnd(12)) : rnd(6) ? 12 + 4 * rnd(3) : 12 + 4 * rnd(9);
    for (u32 k = 0; k < 4; k++) { put32(0xFFF0 + 4 * k, stride); if (k == 0 || rnd(2)) { put32(0xFFE0 + 4 * k, made_total); put32(0x10020 + 4 * k, made_numbers); } } ls[(c.bias + 0x10000) & (LS - 1)] = shorts; putf(0xFC30, rnd(2) ? 0.0f : rnd(4) ? rnd(1000) / 1000.0f : a_float(mix(q), 7)); if (rnd(60) == 0) put32(0xFC30, 0x7F800000 | rnd(1 << 23));
    const bool tiny = rnd(16) == 0; const u32 huge = !made_late && rnd(12) == 0 ? 1 + rnd(3) : 0; u32 how = made_late ? 1 : rnd(8); if (tiny && how > 4) how = 1; if (how) for (u32 r = 0; r < 4; r++) for (u32 k = 0; k < 4; k++) { float v = how < 5 ? (r == 3 && k == 3 ? 60.0f + rnd(100) : r == k ? 1 + rnd(100) / 50.0f : ((int)rnd(200) - 100) / (k == 3 ? 100.0f : 300.0f)) : a_float(mix(q ^ r * 4 + k), how - 1); if (made_late && k == 3 && r != 3) v = 0; if (how < 5 && shorts) v /= r == 3 ? 1 : 300; if (tiny && k < 2) { u32 u; memcpy(&u, &v, 4); if (r == 3) v = rnd(2) ? 0.0f : -0.0f; else { u = (u & 0x80000000) | (1 + rnd(4)) << 23 | (u & 0x7FFFFF); memcpy(&v, &u, 4); } } if (huge && !tiny) { u32 u, e = (k < 2 ? 238 + rnd(17) : huge == 1 ? 130 + rnd(110) : huge == 2 ? 236 + rnd(16) : 100 + rnd(20)); memcpy(&u, &v, 4); u = (u & 0x807FFFFF) | e << 23; memcpy(&v, &u, 4); } putf(0xFF90 + 16 * r + 4 * k, v); }     // huge: beyond what the host can hold. tiny: quotients below the smallest number, which are 0 and never -0
    if (rnd(4) == 0) for (u32 k = 0; k < 2; k++) { putf(0xFB20 + 4 * k, (rnd(2) ? 1.0f : -1.0f) * (float)(rnd(3) ? 320 + rnd(2000) : rnd(8))); putf(0xFB30 + 4 * k, (float)rnd(2000) + rnd(2) * 0.5f); } put32(0x10030, rnd(3) ? 0 : ~0u); putf(0x10040, rnd(2) ? 1.0f : -1.0f); made_index_at = 0x30000000 + 16 * rnd(1 << 20); put32(0x10010, made_index_at); made_stride = stride; put32(0xFFD0, made_vertex_at = 0x20000000 + 16 * rnd(1 << 20));
    if (rnd(6) == 0) put32(0xFA90, (u32)ld32(ls + (c.bias + 0xFA90)) + 16 * rnd(8)); if (rnd(6) == 0) put32(0xFAB4, (u32)ld32(ls + (c.bias + 0xFAB8)) + 4 * rnd(rnd(2) ? 60 : 400)); put32(0xFF30, 0); if (rnd(6) == 0) put32(0xFF20, rnd(65536));      // lists that begin beside a line of the memory, little room in the command buffer. FF30: never a new material, its description would be made up too, and then the program copies from anywhere to anywhere (its own stack, too). The recorded draws have real ones
}
static jmp_buf out_kept; static bool in_made;
static void made_draws(u32 (*real)(Spu&, u8*)) { (void)real;
    static u8 was[LS], base[LS], one[LS]; static Spu c0, c1; static u64 calls; if (in_made || made_cases >= want_random) return; if (calls++ % 7) return; in_made = true; memcpy(was, ls, LS); memcpy(&c0, &c, sizeof c); memcpy(out_kept, out, sizeof out); const u8* at0 = at; u32 wrong0 = wrong; const u32 back = spu::go(c.r[0]);
    for (u32 k = 0; k < 40 && made_cases < want_random; k++) {
        u64 seed = mix(made_seed0 * 1000003 + made_cases); u64 sum[2], n[2]; int why[2]; u32 end[2] = {}; memcpy(ls, was, LS); memcpy(&c, &c0, sizeof c); make_draw(seed); memcpy(base, ls, LS); u64 did = geometry[0].did;
        for (volatile int v = 0; v < 2; v = v + 1) { memcpy(ls, base, LS); memcpy(&c, &c0, sizeof c); static const bool stack_test = getenv("GEO_STACK"); if (stack_test) { const u32 sp = spu::w0(c0.r[1]) & 0x3FFFF; memset(ls + sp - 0x2000, v ? 0x5A : 0, 0x2000); for (u32 k = 4; k < 80; k++) c.r[k] = _mm_set1_epi32(v ? 0x00012340 : 0); } geometry_hooks(v && !stack_test, true); static const char* only = getenv("GEO_ONLY"); noting = only && strtoull(only, nullptr, 10) == made_cases ? v : -1; if (only && noting < 0) break; made_sum = 0; made_commands = 0; made_up = true; c.until = nullptr; c.nested = 0; volatile int w = setjmp(out); if (!w) { end[v] = spu_run(c, ls, c.bias + 0xB240, back); } why[v] = w; made_up = false; sum[v] = made_sum; n[v] = made_commands; if (!v) { memcpy(one, ls, LS); memcpy(&c1, &c, sizeof c); } }
        if (noting >= 0) { noting = -1; printf("  draw %llu: %zu and %zu blocks sent\n", made_cases, noted[0].size(), noted[1].size()); for (size_t i = 0; i < noted[0].size() && i < noted[1].size(); i++) { auto &x = noted[0][i], &y = noted[1][i]; if (!(x.o == y.o)) printf("  block %zu: %X %X against %X %X\n", i, x.o.lsa, x.o.size, y.o.lsa, y.o.size); size_t k = 0; while (k < x.sent.size() && k < y.sent.size() && x.sent[k] == y.sent[k]) k++; if (k < x.sent.size() || x.sent.size() != y.sent.size()) { printf("  block %zu (%zu and %zu bytes to %X) from byte %zu on: ", i, x.sent.size(), y.sent.size(), x.o.eal, k); k = k / 6 * 6; for (size_t h = k; h < k + 36 && h + 1 < x.sent.size(); h += 2) printf("%d ", x.sent[h] << 8 | x.sent[h + 1]); printf("| native "); for (size_t h = k; h < k + 36 && h + 1 < y.sent.size(); h += 2) printf("%d ", y.sent[h] << 8 | y.sent[h + 1]); printf("\n"); break; } } exit(0); } if (getenv("GEO_ONLY")) { made_cases++; continue; }
        made_cases++; made_hot += geometry[0].did != did; made_by_kind[made_style & 7]++; bool ok = why[0] == why[1] && sum[0] == sum[1] && n[0] == n[1] && end[0] == end[1]; if (why[0]) { made_stopped++; }
        else { const u32 sp = spu::w0(c0.r[1]) & 0x3FFFF; for (u32 a = 0, shown = 0; a < LS; a += 16) if ((a < sp - 0x2000 || a >= sp) && memcmp(ls + a, one + a, 16)) { ok = false; if (made_other < 4 && shown++ < 5) printf("  made-up draw %llu: local store %05X (program + %X): native %08X %08X %08X %08X, translated %08X %08X %08X %08X\n", made_cases - 1, a, a - c0.bias, (u32)ld32(ls + a), (u32)ld32(ls + a + 4), (u32)ld32(ls + a + 8), (u32)ld32(ls + a + 12), (u32)ld32(one + a), (u32)ld32(one + a + 4), (u32)ld32(one + a + 8), (u32)ld32(one + a + 12)); }
            for (u32 r = 0; r < 128; r++) if ((r == 1 || r >= 80) && memcmp(&c.r[r], &c1.r[r], 16)) { ok = false; if (made_other < 4) printf("  made-up draw %llu: r%u\n", made_cases - 1, r); } }
        if (!ok && sum[0] != sum[1] && why[0] == why[1] && n[0] == n[1] && end[0] == end[1]) { // does the program itself send out what never was written? Twice translated, with other rubbish below the stack pointer
            u64 two[2]; for (volatile int v = 0; v < 2; v = v + 1) { memcpy(ls, base, LS); memcpy(&c, &c0, sizeof c); const u32 sp = spu::w0(c0.r[1]) & 0x3FFFF; memset(ls + sp - 0x2000, v ? 0x5A : 0, 0x2000); for (u32 k = 4; k < 80; k++) c.r[k] = _mm_set1_epi32(v ? 0x00012340 : 0); geometry_hooks(false, true); made_sum = made_commands = 0; made_up = true; c.until = nullptr; c.nested = 0; if (!setjmp(out)) spu_run(c, ls, c.bias + 0xB240, back); made_up = false; two[v] = made_sum; }
            if (two[0] != two[1]) { made_rubbish++; continue; } }
        made_same += ok; made_other += !ok; if (!ok) { if (made_other < 5) printf("  made-up draw %llu: DIFFERENT. style %X, %u vertices, %u numbers, stride %u, blend %g; ended by %d and %d, %llu and %llu commands\n", made_cases - 1, made_style, made_total, made_numbers, (u32)ld32(base + c0.bias + 0xFFF0), std::bit_cast<float>((u32)ld32(base + c0.bias + 0xFC30)), why[0], why[1], n[0], n[1]); if (getenv("GEO_FIRST")) { printf("1 DIFFERENT\n"); exit(1); } }
    }
    memcpy(ls, was, LS); memcpy(&c, &c0, sizeof c); memcpy(out, out_kept, sizeof out); at = at0; wrong = wrong0; in_made = false; geometry_hooks(true, true);
}
static void set_up(const Job& j) { at = j.start; effects(); memcpy(c.r, j.start - sizeof c.r, sizeof c.r); c.ls = ls; c.fpscr = j.h.fpscr; c.srr0 = j.h.srr0; c.int_enabled = j.h.int_enabled; c.opened = j.h.opened; c.mfc = j.h.mfc; c.bias = j.h.bias; c.patience = c.wait = 0; c.until = nullptr; c.nested = 0; c.depth = 0; loaded(j.h.loaded, j.h.loaded_count); }
static void hooks(bool on) { geometry_hooks(on, proving); }
static int go(const Job& j) { int why = setjmp(out); if (why) return why; u32 end = spu_run(c, ls, j.h.pc, j.h.back); if (*at != END) { if (wrong < 20) printf("  the job ended too early\n"); wrong++; return 3; } if (end != j.h.back) { printf("  the job ended at %X instead of %X\n", end, j.h.back); wrong++; return 4; } return 0; }
int main(int n, char** a) {
    FILE* f = fopen(a[1], "rb"); if (!f) return printf("no file\n"), 2; fseek(f, 0, SEEK_END); all.resize(ftell(f)); rewind(f); if (fread(all.data(), 1, all.size(), f) != all.size()) return 2; fclose(f); index(); ls = (u8*)aligned_alloc(4096, LS); static u8 before[LS], first[LS]; memset(ls, 0, LS); spu::enter_spu_float_mode();
    u32 whole = 0; for (auto& j : jobs) whole += j.whole; u64 t = 0, tc = 0; for (auto& j : jobs) t += j.ticks, tc += j.in_commands; printf("%zu MB, %zu jobs, %u of them whole; %.1f million ticks when recorded, %.1f of them in commands\n", all.size() >> 20, jobs.size(), whole, t / 1e6, tc / 1e6); u64 faithful = 0, dropped = 0, same = 0, other = 0; const bool first_only = getenv("GEO_FIRST");
    proving = true; if (want_random) geometry_before = made_draws; for (auto& j : jobs) { // both from one start
        set_up(j); memcpy(before, ls, LS); static V r0[128], r1[128]; memcpy(r0, c.r, sizeof r0); if (!j.whole) continue; hooks(false); u32 was = wrong; go(j); bool like = hash_of(ls, LS) == j.ls_sum && hash_of((u8*)c.r, sizeof c.r) == j.r_sum; faithful += like && wrong == was; if (wrong != was) { wrong = was; j.whole = false; dropped++; memcpy(ls, before, LS); if (dropped > 50) { printf("  too many jobs are not as recorded\n"); return 1; } continue; }
        memcpy(first, ls, LS); memcpy(r1, c.r, sizeof r1); u32 sp = spu::w0(r0[1]) & 0x3FFFF; memcpy(ls, before, LS); set_up(j); hooks(true); was = wrong; go(j); bool ok = wrong == was;
        for (u32 a = 0, shown = 0; a < LS; a += 16) if ((a < sp - 0x2000 || a >= sp) && memcmp(ls + a, first + a, 16)) { ok = false; if (other < 5 && shown++ < 6) printf("  job %u: local store %05X: native %08X %08X %08X %08X, translated %08X %08X %08X %08X\n", j.h.job, a, (u32)ld32(ls + a), (u32)ld32(ls + a + 4), (u32)ld32(ls + a + 8), (u32)ld32(ls + a + 12), (u32)ld32(first + a), (u32)ld32(first + a + 4), (u32)ld32(first + a + 8), (u32)ld32(first + a + 12)); }
        for (u32 k = 0; k < 128; k++) if ((k < 4 || k >= 80) && memcmp(&c.r[k], &r1[k], 16)) { ok = false; if (other < 5) printf("  job %u: r%u %08X, translated %08X\n", j.h.job, k, spu::w0(c.r[k]), spu::w0(r1[k])); }
        same += ok; other += !ok; if (!ok && first_only) { printf("1 DIFFERENT\n"); return 1; } memcpy(ls, first, LS); }
    printf("%llu jobs translated exactly as recorded, %llu left out (translated they go another way than recorded); native: %llu the same, %llu DIFFERENT, %llu blocks sent\n", faithful, dropped, same, other, sends); if (getenv("GEO_HITS")) geometry_tell(); if (want_random) printf("%llu made-up draws: %llu the same, %llu DIFFERENT; %llu begun by the native version, %llu stopped by both at something that is not made up; %llu more not to be decided (the program sends out what it never wrote)\n", made_cases, made_same, made_other, made_hot, made_stopped, made_rubbish); proving = false; geometry_before = nullptr; if (other || wrong || made_other) return 1;
    const char* prof = getenv("GEO_PROFILE"); bool prof_old = getenv("GEO_PROFILE_OLD"); if (prof) profile_start(); double hz = 0; { auto t0 = std::chrono::steady_clock::now(); u64 r = __rdtsc(); while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(50)); hz = (__rdtsc() - r) / 0.05; }
    double best[2][2] = { { 1e9, 1e9 }, { 1e9, 1e9 } }; for (int round = 0; round < (n > 2 ? atoi(a[2]) : 3); round++) for (int v = getenv("GEO_NATIVE_ONLY") ? 1 : 0; v < 2; v++) { hooks(v); u64 own = 0, in = 0; commands = moved = 0; memset(ls, 0, LS); for (auto& j : jobs) { set_up(j); if (!j.whole) continue; moved -= moved; command_ticks = 0; sampling = v != prof_old; u64 t0 = __rdtsc(); go(j); u64 t1 = __rdtsc(); sampling = false; own += t1 - t0 - command_ticks; in += command_ticks; if (wrong) return printf("DIFFERENT while timing\n"), 1; }
        printf("%s: %.2f ms own, %.2f ms in %llu commands, together %.2f\n", v ? "native    " : "translated", own / hz * 1e3, in / hz * 1e3, commands, (own + in) / hz * 1e3); fflush(stdout); if (own / hz * 1e3 < best[v][0]) best[v][0] = own / hz * 1e3; if (in / hz * 1e3 < best[v][1]) best[v][1] = in / hz * 1e3; }
    printf("best: translated %.2f own, %.2f commands; native %.2f own, %.2f commands: %.1f %% less own, %.1f %% less in all\n", best[0][0], best[0][1], best[1][0], best[1][1], 100 - 100 * best[1][0] / best[0][0], 100 - 100 * (best[1][0] + best[1][1]) / (best[0][0] + best[0][1]));
    if (const char* e = getenv("GEO_BLOCKS")) blocks(e);
    if (prof) profile_end(prof); return 0;
}
