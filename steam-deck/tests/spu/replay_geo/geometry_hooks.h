// The native functions of program 01 (runtime/src/effects_geometry.cpp), as replay.cpp turns them on and off and counts them
#pragma once
#include <tmx/spu_functions.h>
struct GeometryHook { const char* name; SpuFunction** at; SpuFunction* real; u64 did, left; };
inline GeometryHook geometry[] = { { "draw", &spu_draw }, { "units", &spu_units } }; inline u64 geometry_ends[4], geometry_loops[6]; inline void (*geometry_before)(SpuFunction*);
template <int K> u32 geometry_call(Spu& c, u8* ls) { auto& g = geometry[K]; if (!K && geometry_before) geometry_before(g.real); u32 r = g.real(c, ls); (r ? g.did : g.left)++; if (r && K < 1) geometry_ends[r == c.bias + 0xC160 ? 0 : r == c.bias + 0xB54C ? 1 : 2]++; return r; }
inline SpuFunctions geometry_real;
inline void words_to_call(u8* ls, u32 b, V& from, V& to, V end) { V x = from; geometry_real.words_to(ls, b, from, to, end); geometry_loops[spu::same(x, from)]++; }
inline void words_four_call(u8* ls, u32 b, V& from, V& done, V& to) { V x = from; geometry_real.words_four(ls, b, from, done, to); geometry_loops[2 + spu::same(x, from)]++; }
inline void words_call(u8* ls, u32 b, V& to, V& done, V& from, V count) { V x = from; geometry_real.words(ls, b, to, done, from, count); geometry_loops[4 + spu::same(x, from)]++; }
inline u64 geometry_instances[2]; inline bool instance_call(Spu& c, u8* ls, V a, V& b, V& d) { bool did = geometry_real.instance(c, ls, a, b, d); geometry_instances[!did]++; return did; }
inline void geometry_hooks(bool on, bool count = false) {
    static const bool first = [] { for (auto& g : geometry) g.real = *g.at; geometry_real = spu_functions(); return true; }(); (void)first; static SpuFunction* const counted[] = { geometry_call<0>, geometry_call<1> };
    int k = 0; for (auto& g : geometry) { *g.at = !on || !g.real ? nullptr : count ? counted[k] : g.real; k++; } auto& r = geometry_real; const bool w = r.words != nullptr;
    spu_words_to = !on || !w ? nullptr : count ? words_to_call : r.words_to; spu_words_four = !on || !w ? nullptr : count ? words_four_call : r.words_four; spu_words = !on || !w ? nullptr : count ? words_call : r.words; spu_instance = !on ? nullptr : count && r.instance ? instance_call : r.instance;
}
inline void geometry_tell() { for (auto& g : geometry) printf("  %s: did it %llu times, left it %llu times\n", g.name, g.did, g.left); printf("  went on at its end %llu times, at the head of a round %llu, finished %llu\n", geometry_ends[0], geometry_ends[1], geometry_ends[2]); printf("  loops that copy words: %llu, %llu, %llu times; left to the program %llu, %llu, %llu times\n", geometry_loops[0], geometry_loops[2], geometry_loops[4], geometry_loops[1], geometry_loops[3], geometry_loops[5]); printf("  copies of objects: did it %llu times, left it %llu times\n", geometry_instances[0], geometry_instances[1]); }
