// The inner loop of program 01 (geometry: which triangles of the scene the graphics card has to draw), native. Not a picture effect. 78 % of the program's instructions are this loop at B54C:
// it takes eight triangles a round, three 16-bit vertex numbers each, and writes the numbers of the visible ones one behind the other.
// A vertex is x, y, z, w in local store, x and y already divided by w (-1..1 is the screen), in a ring of 2048. A triangle is dropped when
//   all three w are <= 0 (behind the camera), or, if all three w are > 0:
//     it shows its back: ((B - A).x * (C - A).y - (B - A).y * (C - A).x) * [10040] <= 0, unless [10030] says that both sides count,
//     or it is outside the screen: a coordinate < -1 or > 1 for all three. The program compares min(max x, max y) > -1 and max(min x, min y) <= 1,
//     or it covers no sample: x * [FB20] + [FB30], cut to whole numbers, is the same for all three, or the same with y.
//   A triangle with a vertex whose number is below r99 (no longer in the ring) is kept.
// The native loop does only rounds without events, and always leaves the last one before an event (end of the list, list part used up, output full, vertices missing) to the translated code,
// which then sets all registers itself. So nothing but the five registers that go around the loop has to be right.
#include "effects_simd.h"
#include <cstring>
namespace tmx {
using namespace fx;
static void cull(u8* ls, u32 bias, V& out_, V& used_, V& list_, V& part_, V& left_, V ring_, V known_, V base_, V oldest_) {
    auto word = [](V x) { return (u32)_mm_extract_epi32(x, 3); };           // the first word of a register
    u32 out = word(out_), used = word(used_), list = word(list_), part = word(part_), left = word(left_), ring = word(ring_), known = word(known_) & 0xFFFF, oldest = word(oldest_) & 0xFFFF, base = word(base_) & 0xFFFF;
    if (part % 24 || part >= 0x300 || used >= 0x2400 || left <= 8 || !known || (ring | list) & 15 || out & 1 || (u64)ring + 0x8000 > 0x40000 || (u64)list + 0x600 > 0x40000 || (u64)out + 0x600 > 0x40000) return;
    u32 n = std::min({ (0x300 - part) / 24, (left - 1) / 8, (0x2400 - used) / 48 }); auto apart = [&](u32 a, u32 bytes) { return out + 48 * n <= a || a + bytes <= out; }; if (!n || !apart(ring, 0x8000) || !apart(list, 48 * n)) return;
    auto constant = [&](u32 at, u32 k) { return _mm256_set1_ps(fl(ls + (bias + at & spu::kLs) + 4 * k)); };
    const F sx = constant(0xFB20, 0), sy = constant(0xFB20, 1), ox = constant(0xFB30, 0), oy = constant(0xFB30, 1), side = constant(0x10040, 0), zero = _mm256_setzero_ps(), one = all(1.0f), minus = all(-1.0f), top = all(0x1p31f); bool both = u(ls + (bias + 0x10030 & spu::kLs)) & 1;
    const V swap = _mm_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14), most = _mm_set1_epi16((short)(known - 1)), low = _mm_set1_epi16((short)(oldest - 1)); u8 seen[32]; u32 done = 0, step = n;
    auto there = [&](u32 k) { V m = _mm_set1_epi32(-1); for (u32 h = 0; h < 3; h++) { V x = _mm_shuffle_epi8(_mm_load_si128((const V*)(ls + list + 48 * k + 16 * h)), swap); m = _mm_and_si128(m, _mm_cmpeq_epi16(_mm_min_epu16(x, most), x)); } return _mm_movemask_epi8(m) == 0xFFFF; };    // are all vertices of round k in the ring?
    for (;;) { // all rounds, then the look at the flags; if something was too large for the host, again round by round up to there
        _mm_setcsr(spu::kSpuMxcsr); u32 to = std::min(n, done + step), k = done; bool missing = false;
        for (; k < to; k++) {
            if (!there(k)) { missing = true; break; } alignas(16) u16 at[24]; u32 old = 0;
            for (u32 h = 0; h < 3; h++) { V x = _mm_shuffle_epi8(_mm_load_si128((const V*)(ls + list + 48 * k + 16 * h)), swap); if (oldest) old |= (u32)_mm_movemask_epi8(_mm_packs_epi16(_mm_cmpeq_epi16(_mm_min_epu16(x, low), x), _mm_setzero_si128())) << 8 * h;
                _mm_store_si128((V*)(at + 8 * h), _mm_slli_epi16(_mm_and_si128(_mm_add_epi16(x, _mm_set1_epi16((short)base)), _mm_set1_epi16(0x7FF)), 4)); }
            const u8* p = ls + ring; struct P { F x, y, w; }; auto fetch = [&](u32 c) { // vertex c of the eight triangles
                auto two = [&](u32 t) { return _mm256_castsi256_ps(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_load_si128((const V*)(p + at[3 * t + c]))), _mm_load_si128((const V*)(p + at[3 * (t + 4) + c])), 1)); };
                F a = two(0), b = two(1), d = two(2), e = two(3), xy = _mm256_unpacklo_ps(a, b), zw = _mm256_unpackhi_ps(a, b), xy2 = _mm256_unpacklo_ps(d, e), zw2 = _mm256_unpackhi_ps(d, e);
                return P{ f(be(i(_mm256_shuffle_ps(xy, xy2, 0x44)))), f(be(i(_mm256_shuffle_ps(xy, xy2, 0xEE)))), f(be(i(_mm256_shuffle_ps(zw, zw2, 0xEE)))) }; };
            P a = fetch(0), b = fetch(1), c = fetch(2); auto gt = [](F x, F y) { return _mm256_cmp_ps(x, y, _CMP_GT_OS); }; auto hi = [&](F x, F y, F z) { return _mm256_max_ps(_mm256_max_ps(x, y), z); }; auto lo = [&](F x, F y, F z) { return _mm256_min_ps(_mm256_min_ps(x, y), z); };
            F area = _mm256_mul_ps(_mm256_sub_ps(_mm256_mul_ps(_mm256_sub_ps(b.x, a.x), _mm256_sub_ps(c.y, a.y)), _mm256_mul_ps(_mm256_sub_ps(b.y, a.y), _mm256_sub_ps(c.x, a.x))), side);
            auto same = [&](F x, F y, F z, F s, F o) { auto cut = [&](F v) { return _mm256_max_ps(_mm256_min_ps(_mm256_round_ps(_mm256_fmadd_ps(v, s, o), _MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC), top), _mm256_xor_ps(top, all(-0.0f))); }; F q = cut(x); return and_(_mm256_cmp_ps(q, cut(y), _CMP_EQ_OQ), _mm256_cmp_ps(q, cut(z), _CMP_EQ_OQ)); };
            F inside = _mm256_andnot_ps(gt(_mm256_max_ps(lo(a.x, b.x, c.x), lo(a.y, b.y, c.y)), one), gt(_mm256_min_ps(hi(a.x, b.x, c.x), hi(a.y, b.y, c.y)), minus)); if (!both) inside = and_(inside, gt(area, zero));
            inside = _mm256_andnot_ps(or_(same(a.x, b.x, c.x, sx, ox), same(a.y, b.y, c.y, sy, oy)), inside);
            u32 front = (u32)_mm256_movemask_ps(gt(hi(a.w, b.w, c.w), zero)), whole = (u32)_mm256_movemask_ps(gt(lo(a.w, b.w, c.w), zero)), good = (u32)_mm256_movemask_ps(inside), keep = front & (good | ~whole);
            for (; old; old &= old - 1) keep |= 1u << std::countr_zero(old) / 3; seen[k] = (u8)keep;
        }
        if (_mm_getcsr() & (_MM_EXCEPT_INVALID | _MM_EXCEPT_OVERFLOW)) { if (step == 1) break; step = 1; continue; }
        if (missing) { done = k ? k - 1 : 0; break; } done = k; if (done == n) { if (!there(n)) done--; break; }    // vertices missing: the program leaves the loop early in that round, so a whole one before it has to be its own
    }
    _mm_setcsr(spu::kSpuMxcsr); u32 written = 0; const u8* s = ls + list; u8* o = ls + out;
    for (u32 k = 0; k < done; k++) for (u32 m = seen[k]; m; m &= m - 1, written += 6) memcpy(o + written, s + 48 * k + 6 * std::countr_zero(m), 6);
    auto add = [](V& r, s32 x) { r = _mm_add_epi32(r, _mm_set1_epi32(x)); }; add(out_, (s32)written); add(used_, (s32)written); add(list_, (s32)(48 * done)); add(part_, (s32)(24 * done)); add(left_, -(s32)(8 * done));
}
static const bool on = [] { if (native_wanted("01")) spu_cull = cull; return true; }();
}
