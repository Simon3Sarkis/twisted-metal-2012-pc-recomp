// replay FILE [ROUNDS]     plays a recording (record.cpp) with the SPU programs this is linked with: every value and every block the program sends must be the recorded one. Says how long it took.
// TMX_REPLAY_PLAIN=1: no translated program, everything interpreted
#include "log.h"
#include <csetjmp>
#include <csignal>
#include <dlfcn.h>
#include <sys/time.h>
#include <ucontext.h>
#include <vector>
static std::vector<u8> all; static const u8* at; static u32 quiet, wrong; static u64 dues, polls, polls_off, commands, reads, writes, moved; static jmp_buf out; static Dma dma; static bool blocked, proving; static bool plain = getenv("TMX_REPLAY_PLAIN");
static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
template <class T> static T get() { T x; memcpy(&x, at, sizeof x); at += sizeof x; return x; }
static size_t place() { return at - all.data(); }
[[noreturn]] static void over(int why) { longjmp(out, why); }
static void differs(Spu& c, const char* what, u64 is, u64 was) { printf("  DIFFERENT at %X, byte %zu of the recording: %s %llX, recorded %llX (link %X, pc of the last channel %X)\n", c.at, place(), what, is, was, spu::w0(c.r[0]) & 0x3FFFF, c.at); wrong++; over(2); }
static u8 next_kind(Spu& c, u8 want) {   // steps over looks for interrupts that this build did not make
    while (*at == QUIET || quiet) { if (!quiet) { at++; quiet = get<u32>(); } polls_off += quiet; quiet = 0; } u8 k = *at; if (k == END) over(1); if (k != want) differs(c, "a step of kind", want, k); at++; return k; }
static void table(Spu& c) { u32 n = get<u32>(); c.loaded_count = n; for (u32 i = 0; i < n; i++) { Loaded l = get<Loaded>(); c.loaded[i].program = kSpuList[l.program]; c.loaded[i].bias = l.bias; c.loaded[i].lo = l.lo; c.loaded[i].hi = l.hi; } if (plain) c.loaded_count = 0; }
static void effects(Spu& c) { for (;;) switch (get<u8>()) {
    case LOAD: { u32 p = get<u32>(), a = get<u32>(); if (!plain) spu_load(c, kSpuList[p], a); break; } case GONE: { u32 k = get<u32>(), a = get<u32>(), b = get<u32>(); if (!plain) spu_overwritten(c, k, a, b); break; } case TABLE: table(c); break;
    case DATA: { u32 a = get<u32>(), n = get<u32>(); memcpy(c.ls + a, at, n); at += n; moved += n; break; } case DONE: return; default: printf("the recording is broken at %zu\n", place()); exit(3); } }
namespace tmx {
void spu_bad(Spu& c, u32 pc, const char* what) { printf("  %s at %X, byte %zu of the recording (link %X)\n", what, pc, place(), spu::w0(c.r[0])); wrong++; over(2); }
u32 spu_read_channel(Spu& c, u8*, u32 k) { next_kind(c, READ); reads++; u32 was = get<u8>(); if (k != was) differs(c, "reads channel", k, was); return get<u32>(); }
u32 spu_channel_count(Spu& c, u8*, u32 k) { next_kind(c, COUNT); reads++; u32 was = get<u8>(); if (k != was) differs(c, "asks for channel", k, was); return get<u32>(); }
void spu_command(Spu& c, u8*, u32 op) { next_kind(c, COMMAND); commands++; u32 was = get<u8>(); if ((op & 255) != was) differs(c, "command", op & 255, was); u64 h = 0, w = get<u64>(); pieces_of(c.ls, dma, op, [&](u32 a, u32 n, bool send) { if (send) { h = h * 31 + hash_of(c.ls + a, n); moved += n; } }); if (h != w) { printf("  command %X, local store %X, %X bytes\n", op, dma.lsa, dma.size); differs(c, "what it sends", h, w); } effects(c); }
void spu_write_channel(Spu& c, u8* ls, u32 k, u32 x) { if (k == 21) return spu_command(c, ls, x); next_kind(c, WRITE); writes++; u32 wk = get<u8>(), wx = get<u32>(); if (k != wk) differs(c, "writes channel", k, wk); if (x != wx) { printf("  channel %u\n", k); differs(c, "value", x, wx); } dma.write(k, x); if (k == 14) c.srr0 = x & 0x3FFFC; if (k == 26) effects(c); }
u32 spu_stop(Spu& c, u8*, u32 s, u32) { next_kind(c, STOP); u32 was = get<u32>(); if (s != was) differs(c, "signal", s, was); return get<u32>(); }
bool spu_event_due(Spu& c, bool window) {
    polls++; if (!quiet) { if (*at == QUIET) { at++; quiet = get<u32>(); } else if (*at == DUE) { at++; dues++; blocked = false; return true; } else if (*at == END) over(1); else { polls_off++; if (window) c.opened = false; return false; } } quiet--; if (window) c.opened = false; return false; }
}
// TMX_REPLAY_PROFILE=file: where the time goes, one sample a millisecond of processor time (addresses in this program, the innermost first; replay_prof.py names them)
static std::vector<u64> samples; static const u8* own_base;
static void sample(int, siginfo_t*, void* x) { auto& r = ((ucontext_t*)x)->uc_mcontext.gregs; if (samples.size() + 8 > samples.capacity()) return; samples.push_back((u64)r[REG_RIP] - (u64)own_base); u64 bp = (u64)r[REG_RBP], sp = (u64)r[REG_RSP]; for (int i = 0; i < 6; i++) { if (bp < sp || bp > sp + (1 << 20) || bp & 7) break; samples.push_back(((u64*)bp)[1] - (u64)own_base); bp = ((u64*)bp)[0]; } samples.push_back(0); }
static void profile_start() { Dl_info i; dladdr((void*)&sample, &i); own_base = (const u8*)i.dli_fbase; samples.reserve(8 << 20); struct sigaction s{}; s.sa_sigaction = sample; s.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &s, nullptr); itimerval t{ { 0, 1000 }, { 0, 1000 } }; setitimer(ITIMER_PROF, &t, nullptr); }
static void profile_end(const char* file) { itimerval t{}; setitimer(ITIMER_PROF, &t, nullptr); if (FILE* f = fopen(file, "w")) { for (u64 x : samples) x ? fprintf(f, "%llx ", x) : fprintf(f, "\n"); fclose(f); } }
static bool native(Spu& c, u8*) { while (*at == QUIET || quiet) { if (!quiet) { at++; quiet = get<u32>(); } polls_off += quiet; quiet = 0; } if (*at != NATIVE) return false; at++; if (!get<u8>()) return false; memcpy(c.r, at, sizeof c.r); at += sizeof c.r; effects(c); return true; }
// Native versions of whole functions (runtime/src/effects_sound.cpp). The first round proves them: each call runs natively on a copy and translated for real, then the results, the kept registers and the local store
// above the stack pointer are compared. A call in which an interrupt comes stays translated. The other rounds run natively and leave out the looks for interrupts that the translated function made.
namespace tmx { bool native_wanted(const char*) { const char* s = getenv("TMX_NATIVE"); return !s || *s != '0'; } }
#include "p38.h"
struct Native { const char* name; SpuFunction** hook; SpuFn* translated; u32 pc; bool tail; SpuFunction* real; u64 calls, same, bad, broken, refused; };
static Native natives[] = { { "subbands", &spu_subbands, SPU_ISA::p38_12D50, 0x12D50, false }, { "huffman", &spu_huffman, SPU_ISA::p38_13A00, 0x13A00, false }, { "scale", &spu_scale, SPU_ISA::p38_14000, 0x14000, true }, { "mix", &spu_mix, SPU_ISA::p38_15000, 0x15000, true }, { "louder", &spu_louder, SPU_ISA::p38_14980, 0x14980, false },
    { "resample", &spu_resample, SPU_ISA::p38_14380, 0x14380, true }, { "together", &spu_together, SPU_ISA::p38_16000, 0x16000, true }, { "apart", &spu_apart, SPU_ISA::p38_16100, 0x16100, true },
    { "slots", &spu_slots, SPU_ISA::p38_0ED20, 0xED20, false }, { "neighbours", &spu_neighbours, SPU_ISA::p38_14200, 0x14200, true } };
// words that nobody reads: a local variable of the caller has 16 bytes of its own, only the first four count, the rest is what the lanes beside it happened to give
static bool unused(int k, const V* r, u32 a) { auto of = [&](int i) { return (a & ~15u) == (spu::w0(r[i]) & 0x3FFF0) && a & 15; }; return (!strcmp(natives[k].name, "huffman") && (of(6) || of(8) || of(9))) || (!strcmp(natives[k].name, "apart") && a >= 0x20B70 && a < 0x20B80); }
static bool nothing(int k) { return !strcmp(natives[k].name, "together") || k >= 8; }   // returns nothing
// The loop that clears
static SpuClear* real_clear; static u64 cleared, clears;
static void clear(u8* ls, u32 bias, V& r3, V r4, V r5, V r126) {
    if (blocked) return; u32 a = spu::w0(r3), b = spu::w0(r4), n = b > a ? (b - a + 15) / 16 - 1 : 0;   // the translated loop looks for no interrupts
    static int shown; if (n && shown++ < 3) printf("  clear: from %X to %X, base %X, with %08X, %u rounds\n", a, b, spu::w0(r126), spu::w0(r5), n);
    real_clear(ls, bias, r3, r4, r5, r126); u32 did = (spu::w0(r3) - a) / 16; if (did && did != n) { printf("  clear: %u rounds of %u\n", did, n); wrong++; } clears += did != 0; cleared += did;
    if (proving) for (u32 k = 0; k < 16 * did; k++) if (ls[(a + spu::w0(r126) + k) & (LS - 1)] != ((u8*)&r5)[15 - k % 16]) { printf("  clear: wrong at %X\n", k); wrong++; break; } }
static std::vector<u32> made; static size_t next_made; constexpr u32 kBroken = ~0u;
template <int K> static u32 either(Spu& c, u8* ls) {
    Native& n = natives[K]; if (blocked) return 0;
    if (!proving) { u32 m = next_made < made.size() ? made[next_made++] : 0; if (m == kBroken) { blocked = true; return 0; } u32 r = n.real(c, ls); while (r && m) { if (!quiet) { if (*at != QUIET) break; at++; quiet = get<u32>(); } u32 k = m < quiet ? m : quiet; m -= k; quiet -= k; } return r; }
    static u8 was[LS], mine[LS]; static V r0[128], r1[128]; memcpy(was, ls, LS); memcpy(r0, c.r, sizeof r0); static Spu c0; memcpy(&c0, &c, sizeof c); const u8* at0 = at; u32 quiet0 = quiet; u64 p0 = polls, off0 = polls_off; u32 to = n.real(c, ls); n.calls++;
    if (!to) { if (memcmp(was, ls, LS)) { printf("  %s refused, but changed local store\n", n.name); n.bad++; } n.refused++; made.push_back(0); return 0; }
    memcpy(mine, ls, LS); memcpy(r1, c.r, sizeof r1); memcpy(ls, was, LS); memcpy(c.r, r0, sizeof r0); u32 home = spu::w0(r0[0]) & 0x3FFFC, sp = spu::w0(r0[1]) & 0x3FFFF, there; bool ok = true;
    // some functions end with a computed jump, through which the translated code runs on into the caller: there the interpreter is what is compared with. It knows no interrupts here, and afterwards all is done once more for real
    if (n.tail) { c.int_enabled = false; there = n.pc; while (there != home) there = spu_step(c, ls, there); }
    else {
    blocked = true; there = n.translated(c, ls, n.pc); if (!there) { memcpy(&c, &c0, sizeof c); memcpy(ls, was, LS); at = at0; quiet = quiet0; polls = p0; polls_off = off0; blocked = true; n.broken++; made.push_back(kBroken); return 0; }   // back to the start, and once more for real
    blocked = false; made.push_back((u32)(polls - p0)); }
    ok = to == there; if (!ok) printf("  %s: goes on at %X, translated at %X\n", n.name, to, there);
    for (u32 a = 0, shown = 0; a < LS; a += 16) if ((a < sp - 0x2000 || a >= sp) && memcmp(ls + a, mine + a, 16)) { bool all = true; for (u32 k = 0; k < 16; k += 4) if (memcmp(ls + a + k, mine + a + k, 4) && !unused(K, r0, a + k)) all = false; if (all) continue; ok = false; if (n.bad < 3 && shown++ < 6) { printf("  %s, call %llu: local store %05X: native", n.name, n.calls, a); for (u32 k = 0; k < 16; k += 4) printf(" %08X", (u32)ld32(mine + a + k)); printf(", translated"); for (u32 k = 0; k < 16; k += 4) printf(" %08X", (u32)ld32(ls + a + k)); printf("\n"); } }
    for (u32 k = 0; k < 128; k++) if ((k == 1 || (k == 3 && !nothing(K)) || k >= 80) && memcmp(&c.r[k], &r1[k], 16)) { ok = false; if (n.bad < 3) printf("  %s: r%u %08X, translated %08X\n", n.name, k, spu::w0(r1[k]), spu::w0(c.r[k])); }
    n.same += ok; n.bad += !ok; if (!n.tail) return there; memcpy(&c, &c0, sizeof c); memcpy(ls, was, LS); made.push_back(0); return 0; }
#ifdef TMX_SPU_COUNT                                                      // how often each block of the programs ran: TMX_REPLAY_HITS=file
namespace tmx { void spu_count(const SpuProgram&, u32) {} }
static void hits(const char* file) { if (FILE* f = fopen(file, "w")) { for (SpuHit* h = spu_hits; h; h = h->next) fprintf(f, "%s %X %u %u %llu\n", h->program, h->pc, h->count, h->plain, h->n); fclose(f); } }
#else
static void hits(const char*) {}
#endif
int main(int n, char** a) {
    FILE* f = fopen(a[1], "rb"); if (!f) return printf("no file\n"), 2; fseek(f, 0, SEEK_END); all.resize(ftell(f)); rewind(f); if (fread(all.data(), 1, all.size(), f) != all.size()) return 2; fclose(f); static u8* ls = (u8*)aligned_alloc(4096, LS); alignas(64) static Spu c; double best = 1e9; spu::enter_spu_float_mode(); spu_natives = [](const SpuProgram&) -> SpuNative* { return native; }; [&]<int... K>(std::integer_sequence<int, K...>) { ((natives[K].real = *natives[K].hook, natives[K].real ? *natives[K].hook = either<K> : nullptr), ...); }(std::make_integer_sequence<int, sizeof natives / sizeof *natives>()); const char* prof = getenv("TMX_REPLAY_PROFILE"); if (prof) profile_start();
    real_clear = spu_clear; if (real_clear) spu_clear = clear;
    for (int round = 0; round < (n > 2 ? atoi(a[2]) : 1); round++) {
        proving = !round && !getenv("TMX_REPLAY_UNPROVEN"); blocked = false; next_made = 0; if (proving) made.clear(); at = all.data(); quiet = 0; dues = polls = polls_off = commands = reads = writes = moved = 0; Head h = get<Head>(); if (h.magic != kMagic) return printf("no recording\n"), 2; memset(&c, 0, sizeof c); memcpy(c.r, at, sizeof c.r); at += sizeof c.r; memcpy(ls, at, LS); at += LS; c.ls = ls; c.bias = h.bias; c.fpscr = h.fpscr; c.srr0 = h.srr0; c.int_enabled = h.int_enabled; c.opened = h.opened;
        c.loaded_count = plain ? 0 : h.loaded_count; for (u32 i = 0; i < c.loaded_count; i++) { c.loaded[i].program = kSpuList[h.loaded[i].program]; c.loaded[i].bias = h.loaded[i].bias; c.loaded[i].lo = h.loaded[i].lo; c.loaded[i].hi = h.loaded[i].hi; }
        double t = now(); int why = setjmp(out); if (!why) { spu_run(c, ls, h.pc, kSpuExit); printf("  it ended by itself\n"); } t = now() - t; if ((!proving || (n > 2 ? atoi(a[2]) : 1) == 1) && t < best) best = t; if (wrong) break;
    }
if (clears) printf("clear: %llu calls, %llu rounds\n", clears, cleared); for (Native& x : natives) if (x.calls) printf("%s: %llu calls, %llu the same, %llu DIFFERENT, %llu with an interrupt in the middle, %llu refused\n", x.name, x.calls, x.same, x.bad, x.broken, x.refused);
    if (prof) profile_end(prof); if (const char* e = getenv("TMX_REPLAY_HITS")) hits(e);
    printf("%s: %zu of %zu MB, %.1f ms; %llu commands, %llu reads, %llu writes, %llu MB moved, %llu looks for interrupts (%llu at other places), %llu there, %llu instructions interpreted\n", wrong ? "DIFFERENT" : "the same", place() >> 20, all.size() >> 20, best * 1000, commands, reads, writes, moved >> 20, polls, polls_off, dues, c.interpreted); return wrong != 0;
}
