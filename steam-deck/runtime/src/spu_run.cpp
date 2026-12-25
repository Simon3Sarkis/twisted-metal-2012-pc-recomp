// Runs SPU code: translated where the address can be entered, interpreted everywhere else.
#include <tmx/spu.h>
namespace tmx {
void spu_load(Spu& c, const SpuProgram* p, u32 at, u32 from, u32 to) {
    u32 bias = p->relocatable ? at : 0, lo = p->lo + bias, hi = p->hi + bias; lo = lo > from ? lo : from; hi = hi < to ? hi : to; if (lo >= hi) return;
    if (bias & 15) spu_bad(c, lo, "a program loaded at an address that is not a multiple of 16");      // the translated code counts on it
    for (u32 k = c.loaded_count; k--;) if (auto& l = c.loaded[k]; l.program != p || l.bias != bias) spu_overwritten(c, k, lo, hi); else if (l.lo <= hi && l.hi >= lo) { lo = lo < l.lo ? lo : l.lo; hi = hi > l.hi ? hi : l.hi; l = c.loaded[--c.loaded_count]; }      // a part of the same program that joins on
    if (c.loaded_count == 16) { u32 old = 0; for (u32 k = 1; k < 16; k++) if (c.loaded[k].used < c.loaded[old].used) old = k; spu_overwritten(c, old, 0, 0x40000); }   // the one not used for longest; interpreted if anybody wants it
    c.loaded[c.loaded_count++] = { p, bias, lo, hi, ++c.clock };
}
// The console jumps to addresses, translated code returns to callers. When the code of a caller is gone its return address means nothing any more:
// the code that stands there now may pass through the same address, and a run that ended there would go on in the middle of the old program.
void spu_overwritten(Spu& c, u32 k, u32 from, u32 to) {
    auto& l = c.loaded[k]; from = from > l.lo ? from : l.lo; to = to < l.hi ? to : l.hi; if (from >= to) return;
    if (from - l.lo >= l.hi - to) { to = l.hi; } else from = l.lo;           // the larger rest stays
    for (SpuUntil* u = c.until; u; u = u->outer) if (u->pc >= from && u->pc < to) u->pc = kNowhere;
    if (to == l.hi) l.hi = from; else l.lo = to; if (l.lo >= l.hi) { l = c.loaded[--c.loaded_count]; }
}
// The sound engine's interrupt routine (program 41) writes 76 stores of registers 0 to 75 to fixed places and a jump back, calls them, and does the same with loads at its end, some 3,000 times a second.
// One by one that was a twelfth of the sound's time. Done here at once if every one of the 77 instructions is as expected
static bool registers_at_once(Spu& c, u8* ls, u32& pc) {
    constexpr u32 N = 76; if (c.int_enabled || pc & 15 || pc > 0x40000 - N * 4 - 4) return false; u32 w = (u32)ld32(ls + pc), op = w >> 23, back = (u32)ld32(ls + pc + N * 4), at = (w >> 7 & 0xFFFF) * 4 & 0x3FFFF;
    if ((op != 0x41 && op != 0x61) || w & 127 || at & 15 || at + N * 16 > 0x40000 || (w >> 7 & 0xFFFF) + N * 4 > 0x10000 || (at < pc + N * 4 + 4 && pc < at + N * 16) || (back & ~(127u << 7)) != 0x35000000) return false;       // stqa, lqa; bi
    __m128i want = _mm_add_epi32(_mm_set1_epi32((int)w), _mm_setr_epi32(0x603, 0x402, 0x201, 0)), off = _mm_setzero_si128(); for (u32 k = 0; k < N; k += 4) { off = _mm_or_si128(off, _mm_xor_si128(spu::load(ls, pc + k * 4), want)); want = _mm_add_epi32(want, _mm_set1_epi32(0x804)); }
    if (!_mm_testz_si128(off, off)) return false;
    if (op == 0x41) for (u32 k = 0; k < N; k++) spu::store(ls, at + k * 16, c.r[k]); else for (u32 k = 0; k < N; k++) c.r[k] = spu::load(ls, at + k * 16);
    pc = spu::go(c.r[back >> 7 & 127]); return true;
}
struct Here : SpuUntil { u64 ends; };                                       // ends: a bit for the end of this run and of every run around it, by its address. Without the bit the chain need not be looked through. An end that is gone (kNowhere) leaves its bit, that costs time only
static u64 end_bit(u32 pc) { return 1ull << ((pc >> 2 ^ pc >> 8 ^ pc >> 14) & 63); }
u32 spu_run(Spu& c, u8* ls, u32 pc, u32 until) {
    u32 bias = c.bias, depth = c.depth; c.depth = 0; Here here{ { until, c.until }, end_bit(until) | (c.until ? ((Here*)c.until)->ends : 0) }; c.until = &here;
    // A nested run also ends where an outer one does: the callers in between see an address that is not theirs and return too
    auto ends = [&] { if (pc == kSpuExit) return true; if (here.ends & end_bit(pc)) for (SpuUntil* u = c.until; u; u = u->outer) if (pc == u->pc) return true; return false; };
    while (!ends()) {
        SpuFn* f = nullptr; pc &= 0x3FFFC; const SpuProgram* p = nullptr;
        for (u32 k = 0; k < c.loaded_count && !f; k++) if (pc >= c.loaded[k].lo && pc < c.loaded[k].hi && (f = spu_find(*c.loaded[k].program, c.loaded[k].bias, pc))) { c.bias = c.loaded[k].bias; c.loaded[k].used = ++c.clock; if (pc == c.loaded[k].program->entry + c.bias) p = c.loaded[k].program; }
        if (p && p->kind == 1 && spu_natives) if (SpuNative* n = spu_natives(*p); n && n(c, ls)) { pc = spu::go(c.r[0]); continue; }    // a job at its beginning, done by effects_*.cpp
        if (!f && registers_at_once(c, ls, pc)) continue;
        if (!f) { c.interpreted++; c.interpreted_at = pc; }
        pc = f ? f(c, ls, pc) : spu_step(c, ls, pc); if (pc == kUnwind) { if (here.outer) break; pc = c.resume; continue; } if (!f && c.int_enabled) pc = spu_interrupt(c, pc, true);
    }
    c.until = here.outer; c.bias = bias; c.depth = depth; return pc;
}
u32 spu_interrupt(Spu& c, u32 next, bool window) { if (!c.int_enabled || !spu_event_due(c, window)) return next; c.srr0 = next; c.int_enabled = false; return 0; }
#ifdef TMX_SPU_COUNT
u32 spu_count_why; SpuSite* spu_sites; SpuHit* spu_hits; SpuSize* spu_sizes;                                                          // the register that was not as expected, and what about it
#define NO(k) { spu_count_why = n.r << 4 | k; return false; }
#else
#define NO(k) return false;
#endif
bool spu::holds_all(const V* r, const Need* need, u32 count) {
    for (u32 i = 0; i < count; i++) {
        const Need& n = need[i]; V x = r[n.r]; if (!_mm_testz_si128(x, quad(n.kz[1], n.kz[0])) || !_mm_testc_si128(x, quad(n.ko[1], n.ko[0]))) NO(1)
        if (n.lane && !same(x, n.lane == 4 ? _mm_srai_epi32(x, 31) : n.lane == 2 ? _mm_srai_epi16(x, 15) : _mm_cmpgt_epi8(zero(), x))) NO(2)
        if (n.canon && !same(x, vi(_mm_and_ps(vf(x), _mm_cmpneq_ps(vf(x), _mm_setzero_ps()))))) NO(3)   // NaN patterns are unequal to 0 and stay
        if (n.e < 200 && any(_mm_cmpgt_epi32(size(x), i32((u32)((n.e + 127) << 23) - 1)))) NO(4)
    }
    return true;
}
u32 spu_odd(Spu& c, u8* ls, u32 pc) { c.interpreted++; c.interpreted_at = pc; pc = spu_step(c, ls, pc); return c.int_enabled && pc < 0x40000 ? spu_interrupt(c, pc, true) : pc; }
// A call to an address its own program cannot enter: another program, or code nobody translated
u32 spu_call_outside(Spu& c, u8* ls, u32 pc, u32 back) {
    // Programs also call what never returns: SPURS and its modules hand the SPU to each other that way. Those runs would pile up, so at some point the
    // outermost one takes over; whoever does return then enters its caller at the return address.
    if (c.depth >= kSpuDepth || c.nested >= kSpuNested) { c.resume = pc; return kUnwind; }
    u32 depth = c.depth; c.nested++; u32 n = spu_run(c, ls, pc, back); c.nested--; c.depth = depth; return n;
}
}
