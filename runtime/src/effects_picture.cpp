// Four of the game's SPU programs that work on the finished 3D picture, written natively. Each gives the same bytes as the program it replaces: the same formulas in the same
// order, rounded towards zero like the SPU, with the SPU's own estimate for 1/x (kEstimates in spu.h). tests/spu/picture.py compares them with the translated programs.
//   14 light   picture = ambient light * shading in corners (SSAO, half size) + sunlight; smoke and fire (half size) are brought to full size with the same weights
//   17 distance  what lies far away or very near gets unsharp: a blur of half-size sums, laid over the picture by the pixel's own amount (made by program 23)
//   24 blur    motion blur: every pixel is the mean of 3 to 17 pixels along its velocity (made by program 23)
//   13 tone    smoke and fire over the picture, exposure, what is brighter than a limit goes into the half-size picture for the glow, mean brightness for the automatic exposure
// Colours are bytes A R G B, the light is RGB * A / 256 (A = 1 + the whole part of the brightest channel). A picture is 1280x704, 5120 bytes a row; a job does one tile of it.
// Everything is read from and written to guest memory directly, without transfers. A job with settings nobody has seen yet is left to the translated program (the answer is false).
#include "effects_simd.h"
#include <algorithm>
#include <cstring>
namespace tmx { namespace {
using F = __m256; using I = __m256i;
TM_INLINE F fi(I x) { return _mm256_castsi256_ps(x); }
TM_INLINE I in(F x) { return _mm256_castps_si256(x); }
TM_INLINE F all(float x) { return _mm256_set1_ps(x); }
TM_INLINE I all(u32 x) { return _mm256_set1_epi32((int)x); }
TM_INLINE F add(F a, F b) { return _mm256_add_ps(a, b); }
TM_INLINE F sub(F a, F b) { return _mm256_sub_ps(a, b); }
TM_INLINE F mul(F a, F b) { return _mm256_mul_ps(a, b); }
TM_INLINE F mad(F a, F b, F c) { return _mm256_fmadd_ps(a, b, c); }
TM_INLINE F most(F a, F b) { return _mm256_max_ps(a, b); }
TM_INLINE F load(const float* p) { return _mm256_loadu_ps(p); }
TM_INLINE I raw(const void* p) { return _mm256_loadu_si256((const I*)p); }
TM_INLINE I words() { return _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12); }
TM_INLINE I big(const void* p) { return _mm256_shuffle_epi8(raw(p), words()); }       // eight words of guest memory
TM_INLINE u32 word(const u8* p) { return (u32)ld32(p); }
TM_INLINE float number(const u8* p) { u32 x = word(p); float f; memcpy(&f, &x, 4); return f; }
// 1/x as frest and fi make it, for ordinary positive numbers: a table for the upper five bits, a straight line for the other 19
struct Table { alignas(32) u32 t[32]; constexpr Table() : t{} { for (u32 i = 0; i < 32; i++) t[i] = spu::kEstimates.re[i]; } }; constexpr Table kTable;
TM_INLINE F inverse(F v) {
    I x = in(v), k = _mm256_srli_epi32(x, 18), a = _mm256_permutevar8x32_epi32(raw(kTable.t), k), b = _mm256_permutevar8x32_epi32(raw(kTable.t + 8), k), c = _mm256_permutevar8x32_epi32(raw(kTable.t + 16), k), d = _mm256_permutevar8x32_epi32(raw(kTable.t + 24), k);
    F eight = fi(_mm256_slli_epi32(x, 10)), sixteen = fi(_mm256_slli_epi32(x, 9)); I e = in(_mm256_blendv_ps(_mm256_blendv_ps(fi(a), fi(b), eight), _mm256_blendv_ps(fi(c), fi(d), eight), sixteen));
    I base = _mm256_and_si256(_mm256_slli_epi32(e, 9), all(0xFFF80000u)), p = _mm256_mullo_epi32(_mm256_and_si256(e, all(0x3FFu)), _mm256_and_si256(x, all(0x7FFFFu))), f = _mm256_sub_epi32(base, p);
    return fi(_mm256_or_si256(_mm256_sub_epi32(all(253u << 23), _mm256_and_si256(x, all(0x7F800000u))), _mm256_srli_epi32(f, 9)));
}
// fi has a second case, for a line that goes below 1. This table has none (bit 18 is in the number of the line and in the way along it): with another table this must not compile
constexpr bool never_below() { for (u32 i = 0; i < 32; i++) { u32 e = kTable.t[i], way = i & 1 ? 0x7FFFF : 0x3FFFF; if ((e >> 10) << 19 < (e & 1023) * way) return false; } return true; } static_assert(never_below());
struct Rgb { F r, g, b; };
TM_INLINE F byte_of(I x, int shift) { return _mm256_cvtepi32_ps(_mm256_and_si256(_mm256_srli_epi32(x, shift), all(0xFFu))); }   // x: words as in memory, so A is the lowest byte
TM_INLINE Rgb light(I x) { F a = mul(byte_of(x, 0), all(1 / 256.0f)); return { mul(byte_of(x, 8), a), mul(byte_of(x, 16), a), mul(fi(in(_mm256_cvtepi32_ps(_mm256_srli_epi32(x, 24)))), a) }; }   // exact: 8 times 8 bits
TM_INLINE F limit(const Rgb& c) { return _mm256_cvtepi32_ps(_mm256_add_epi32(_mm256_cvttps_epi32(most(most(c.r, c.g), c.b)), all(1u))); }
TM_INLINE I part(F x) { return _mm256_min_epi32(_mm256_cvttps_epi32(mul(x, all(256.0f))), all(255u)); }
TM_INLINE I pack(F a, F r, F g, F b) { return _mm256_or_si256(_mm256_or_si256(_mm256_min_epi32(_mm256_cvttps_epi32(a), all(255u)), _mm256_slli_epi32(part(r), 8)), _mm256_or_si256(_mm256_slli_epi32(part(g), 16), _mm256_slli_epi32(part(b), 24))); }
TM_INLINE I pack(const Rgb& c) { F a = limit(c), n = inverse(a); return pack(a, mul(c.r, n), mul(c.g, n), mul(c.b, n)); }
constexpr u32 W = 320, H = 44; constexpr s32 PITCH = 5120;                           // rows above a tile have negative numbers
TM_INLINE bool good(u32 ea, u32 pitch, u32 rows, u32 bytes) { return ea >= 0x100000 && fx::in_memory(ea, pitch, rows, bytes); }   // rows above and pixels to the left are read as well

// ---- 14: user data: edges (1 top, 2 bottom, 4 left, 8 right, 16 right half of the picture), then the pictures' addresses
constexpr u32 LW = W / 2 + 16;                                                            // half-size row: -4 to 164 are filled, index 4 is the tile's first
struct Weights { F c, h, v, d; };                                                         // own cell, beside, above or below, diagonal
TM_INLINE F near_(const float* p) { return _mm256_permutevar8x32_ps(load(p - 1), _mm256_setr_epi32(1, 1, 2, 2, 3, 3, 4, 4)); }
TM_INLINE F beside(const float* p) { return _mm256_permutevar8x32_ps(load(p - 1), _mm256_setr_epi32(0, 2, 1, 3, 2, 4, 3, 5)); }
TM_INLINE F closeness(F a, F b) { return inverse(add(_mm256_andnot_ps(all(-0.0f), sub(a, b)), fi(all(0x3727C5ACu)))); }   // 1 / (|a - b| + 0.00001)
TM_INLINE F mix(const Weights& w, const float* own, const float* other) { return mad(beside(other), w.d, mad(near_(other), w.v, mad(beside(own), w.h, mul(near_(own), w.c)))); }
bool light_job(u8* m, const u8* user, const u8* in_) {
    if (word(in_) != 80 || word(in_ + 4) != H || word(in_ + 8) != 1280) return false; for (u32 k = 4; k < 28; k += 4) if (!good(word(user + k), PITCH, H + 2, PITCH)) return false;
    u32 edges = word(user); u8 *colour = m + word(user + 4), *sun = m + word(user + 8), *smoke_a = m + word(user + 24); const u8 *depth = m + word(user + 12), *shade = m + word(user + 16), *smoke = m + word(user + 20); constexpr u32 R = H / 2;
    static thread_local struct { alignas(32) float z[R + 2][LW], s[R + 2][LW], p[4][R + 2][LW]; bool any[R + 2]; } t;
    auto row = [&](u32 r) { return (r == 0 && edges & 1) ? 0 : (r == R + 1 && edges & 2) ? (s32)R - 1 : (s32)r - 1; };   // half-size pictures repeat their first and last row; the depth is read as it stands in memory
    I odd = _mm256_setzero_si256();                                                       // numbers for which the short cuts below are not the same
    auto check = [&](const float* q, u32 most_) { auto at = [&](u32 i) { odd = _mm256_or_si256(odd, _mm256_cmpgt_epi32(_mm256_xor_si256(raw(q + i), all(0x80000000u)), all(most_ ^ 0x80000000u))); }; for (u32 i = 3; i < 157; i += 8) at(i); at(157); };   // the 162 cells that are used
    for (u32 r = 0; r < R + 2; r++) {
        const u8 *a = depth + ((s32)r * 2 - 2) * PITCH, *b = a + PITCH; const u8 *s = shade + row(r) * (PITCH / 2), *p = smoke + row(r) * PITCH; I any = _mm256_setzero_si256();
        for (s32 x = -4; x < (s32)W / 2 + 4; x += 8) _mm256_store_ps(t.s[r] + 4 + x, fi(big(s + x * 4)));
        check(t.s[r], 0x45000000); for (s32 x = -2; x < (s32)W / 2 + 2; x += 4) any = _mm256_or_si256(any, raw(p + x * 8));
        t.any[r] = !_mm256_testz_si256(any, any);
        for (s32 x = -4; x < (s32)W + 4; x += 8) { I q = _mm256_max_epu32(_mm256_srli_epi32(big(a + x * 4), 8), _mm256_srli_epi32(big(b + x * 4), 8)); q = _mm256_max_epu32(q, _mm256_srli_epi64(q, 32)); q = _mm256_permutevar8x32_epi32(q, _mm256_setr_epi32(0, 2, 4, 6, 0, 2, 4, 6)); _mm_storeu_ps(t.z[r] + 4 + x / 2, _mm_mul_ps(_mm_cvtepi32_ps(_mm256_castsi256_si128(q)), _mm_set1_ps(0x1p-24f))); }
        if (t.any[r]) for (s32 x = -2; x < (s32)W / 2 + 2; x += 4) {                      // 16-bit floats, colours times 32
            I h = _mm256_shuffle_epi8(raw(p + x * 8), _mm256_setr_epi8(1, 0, 9, 8, 3, 2, 11, 10, 5, 4, 13, 12, 7, 6, 15, 14, 1, 0, 9, 8, 3, 2, 11, 10, 5, 4, 13, 12, 7, 6, 15, 14)); h = _mm256_permute4x64_epi64(h, 0xD8); h = _mm256_shuffle_epi32(h, 0xD8);   // r r g g r r g g | b b a a b b a a, then in fours
            auto wide = [](__m128i q, u32 bias) { I v = _mm256_cvtepu16_epi32(q); return _mm256_add_epi32(_mm256_slli_epi32(v, 13), _mm256_and_si256(_mm256_cmpgt_epi32(v, _mm256_setzero_si256()), bias ? all(bias) : _mm256_setr_epi32(0x3A800000, 0x3A800000, 0x3A800000, 0x3A800000, 0x38000000, 0x38000000, 0x38000000, 0x38000000))); };
            I rg = wide(_mm256_castsi256_si128(h), 0x3A800000), ba = wide(_mm256_extracti128_si256(h, 1), 0); float* q[4] = { t.p[0][r] + 4 + x, t.p[1][r] + 4 + x, t.p[2][r] + 4 + x, t.p[3][r] + 4 + x };
            _mm_storeu_ps(q[0], _mm256_castps256_ps128(fi(rg))); _mm_storeu_ps(q[1], _mm256_extractf128_ps(fi(rg), 1)); _mm_storeu_ps(q[2], _mm256_castps256_ps128(fi(ba))); _mm_storeu_ps(q[3], _mm256_extractf128_ps(fi(ba), 1));
        } else for (auto& q : t.p) memset(q[r], 0, sizeof q[r]);
        for (auto& q : t.p) { if (edges & 4) q[r][3] = 0; if (edges & 8) q[r][4 + W / 2] = 0; }                    // no smoke beside the picture; the shading is read as it stands in memory
        if (t.any[r]) for (u32 k = 0; k < 4; k++) check(t.p[k][r], k < 3 ? 0x4A7FE000 : 0x47FFE000);    // negative numbers
    }
    if (!_mm256_testz_si256(odd, odd)) return false;
    for (u32 y = 0; y < H; y++) {
        u32 own = y / 2 + 1, other = y & 1 ? own + 1 : own - 1; bool smoky = t.any[own] || t.any[other]; u8 *c = colour + y * PITCH, *s = sun + y * PITCH, *a = smoke_a + y / 2 * (PITCH / 2) + (y & 1) * 8; const u8* d = depth + y * PITCH;
        for (u32 x = 0; x < W; x += 8) {
            F z = mul(_mm256_cvtepi32_ps(_mm256_srli_epi32(big(d + x * 4), 8)), all(0x1p-24f)); const float *zo = t.z[own] + 4 + x / 2, *zv = t.z[other] + 4 + x / 2;
            Weights w{ mul(closeness(z, near_(zo)), all(9.0f)), mul(closeness(z, beside(zo)), all(3.0f)), mul(closeness(z, near_(zv)), all(3.0f)), closeness(z, beside(zv)) };
            F n = inverse(add(add(w.c, w.h), add(w.v, w.d))); w = { mul(w.c, n), mul(w.h, n), mul(w.v, n), mul(w.d, n) };
            F k = mix(w, t.s[own] + 4 + x / 2, t.s[other] + 4 + x / 2), k1 = sub(k, all(1.0f)); k = _mm256_blendv_ps(mul(k, k), mad(k1, k1, all(1.0f)), _mm256_cmp_ps(k, all(1.0f), _CMP_GT_OQ));
            Rgb e = light(raw(c + x * 4)), f = light(raw(s + x * 4)); _mm256_storeu_si256((I*)(c + x * 4), pack(Rgb{ mad(e.r, k, f.r), mad(e.g, k, f.g), mad(e.b, k, f.b) }));
            I colours = all(1u); u64 alpha = 0;
            if (smoky) {
                u32 i = 4 + x / 2; auto& p = t.p; Rgb q{ mix(w, p[0][own] + i, p[0][other] + i), mix(w, p[1][own] + i, p[1][other] + i), mix(w, p[2][own] + i, p[2][other] + i) }; colours = pack(q);
                I v = part(mix(w, p[3][own] + i, p[3][other] + i)); __m128i o = _mm_packus_epi32(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1)); alpha = (u64)_mm_cvtsi128_si64(_mm_packus_epi16(o, o));
            }
            _mm256_storeu_si256((I*)(s + x * 4), colours); memcpy(a + x * 2, &alpha, 8);
        }
    }
    return true;
}

// ---- 13: user data: edges, picture, smoke's colours, smoke's alpha, half-size picture for the glow, where the tile's brightness goes
TM_INLINE F logarithm(F l) { // log2 for l >= 1: exponent + polynomial of the mantissa
    I e = _mm256_sub_epi32(_mm256_and_si256(_mm256_srli_epi32(in(l), 23), all(255u)), all(127u)); F x = sub(fi(_mm256_sub_epi32(in(l), _mm256_slli_epi32(e, 23))), all(1.0f)), x2 = mul(x, x), k = fi(all(0xBC188B0Du));
    k = mad(x, k, fi(all(0x3D5541C9u))); k = mad(x, k, fi(all(0xBE0CD4FDu))); k = mad(x, k, fi(all(0x3E77ADBDu))); k = mad(x, k, fi(all(0xBEB1D206u)));
    F q = mad(x, fi(all(0x3EF5162Du)), fi(all(0xBF389E54u))); q = mul(x, mad(x, q, fi(all(0x3FB8AA10u)))); return add(mad(mul(x2, x2), k, q), _mm256_cvtepi32_ps(e));
}
bool tone_job(u8* m, const u8* user, const u8* in_) {
    if (word(in_) != 80 || word(in_ + 4) != H || word(in_ + 8) != 1280) return false;
    for (u32 k = 4; k < 20; k += 4) if (!good(word(user + k), PITCH, H + 2, PITCH)) return false; if (word(user + 20) < 0x10000 || word(user + 20) & 3 || word(user + 20) >= 0xD0000000) return false;
    u32 edges = word(user); float exposure = in_[12] && edges & 16 ? 1.0f : number(in_ + 16), from = number(in_ + 20) * 16, room = number(in_ + 24) * 16; if (!(exposure >= 0 && exposure < 4096 && from >= 0 && from < 65536 && room >= 0 && room < 65536)) return false;
    u8 *colour = m + word(user + 4), *glow = m + word(user + 16); const u8 *smoke = m + word(user + 8), *smoke_a = m + word(user + 12); __m128 sum = _mm_setzero_ps(); F zero = _mm256_setzero_ps();
    for (u32 y = 0; y < H; y += 2) for (u32 x = 0; x < W; x += 8) {
        F logs[2]; Rgb over[2]; F much[2]; u32 bright = 0;
        for (u32 k = 0; k < 2; k++) {
            u8* p = colour + (y + k) * PITCH + x * 4; Rgb c = light(raw(p)), s = light(raw(smoke + (y + k) * PITCH + x * 4)); F v = sub(all(1.0f), mul(_mm256_cvtepi32_ps(_mm256_cvtepu8_epi32(_mm_loadl_epi64((const V*)(smoke_a + y / 2 * (PITCH / 2) + x * 2 + k * 8)))), fi(all(0x3B808081u))));
            c = { mad(c.r, v, s.r), mad(c.g, v, s.g), mad(c.b, v, s.b) }; logs[k] = logarithm(mad(fi(all(0x3D93DD98u)), c.b, mad(fi(all(0x3F371759u)), c.g, mad(fi(all(0x3E59B3D0u)), c.r, all(1.0f)))));
            c = { mul(c.r, all(exposure)), mul(c.g, all(exposure)), mul(c.b, all(exposure)) }; F a = limit(c), n = inverse(a), b = sub(a, all(from)); b = _mm256_min_ps(most(b, zero), all(room)); c = { mul(c.r, n), mul(c.g, n), mul(c.b, n) };
            _mm256_storeu_si256((I*)p, pack(sub(a, b), c.r, c.g, c.b)); over[k] = c; much[k] = b; bright |= (u32)_mm256_movemask_ps(_mm256_cmp_ps(b, zero, _CMP_GT_OQ));
        }
        sum = _mm_add_ps(sum, _mm256_castps256_ps128(logs[0])); sum = _mm_add_ps(sum, _mm256_castps256_ps128(logs[1])); sum = _mm_add_ps(sum, _mm256_extractf128_ps(logs[0], 1)); sum = _mm_add_ps(sum, _mm256_extractf128_ps(logs[1], 1));
        __m128i out = _mm_set1_epi32(1);
        if (bright) {                                                                      // mean of four, a quarter of it
            auto four = [&](F upper, F lower) { F t = add(mul(upper, much[0]), mul(lower, much[1])); t = add(t, _mm256_movehdup_ps(t)); return mul(_mm256_permutevar8x32_ps(t, _mm256_setr_epi32(0, 2, 4, 6, 0, 2, 4, 6)), all(1 / 16.0f)); };
            out = _mm256_castsi256_si128(pack(Rgb{ four(over[0].r, over[1].r), four(over[0].g, over[1].g), four(over[0].b, over[1].b) }));
        }
        _mm_storeu_si128((V*)(glow + y / 2 * (PITCH / 2) + x * 2), out);
    }
    F count = all((float)(W * H)), n = inverse(count); __m128 r = _mm256_castps256_ps128(n), q = _mm_mul_ps(sum, r); q = _mm_fmadd_ps(_mm_fnmadd_ps(q, _mm256_castps256_ps128(count), sum), r, q);
    q = _mm_add_ps(q, _mm_castsi128_ps(_mm_srli_si128(_mm_castps_si128(q), 4))); q = _mm_add_ps(q, _mm_castsi128_ps(_mm_srli_si128(_mm_castps_si128(q), 8))); st32(m + word(user + 20), (u32)_mm_cvtsi128_si32(_mm_castps_si128(q))); return true;
}

// ---- 17: input list: 48 rows of 144 pixels, the tile with 8 pixels around it. user data: result, velocity picture (its fourth byte is how unsharp a pixel is), edges as above
// Half-size sums over 2x2 pixels of light * amount and of amount, 1 6 15 20 15 6 1 across and down, light / amount, drawn out to full size (1/4 and 3/4), result = pixel + (blur - pixel) * amount
constexpr s32 DW = 128, DH = 32, DE_ = 8, DP = DW + 2 * DE_, HW = DP / 2, HH = (DH + 2 * DE_) / 2;
TM_INLINE F seven(const float* p, s64 d) { auto at = [&](s32 k) { return load(p + k * d); }; F a = mad(at(2), all(6.0f), mad(at(0), all(20.0f), mul(at(-2), all(6.0f)))), b = add(mad(at(1), all(15.0f), mad(at(-1), all(15.0f), at(-3))), at(3)); return add(b, a); }   // in the program's order, the sums are rounded
bool distance_job(u8* m, const u8* user, const u8* in_, const u8* rows) {
    if (word(in_) != (u32)DW || word(in_ + 4) != (u32)DH || word(in_ + 8) != (u32)PITCH || !good(word(user), PITCH, DH, PITCH) || !good(word(user + 4), PITCH, DH + DE_, PITCH)) return false;
    u8* to = m + word(user); const u8* speed = m + word(user + 4); u32 edges = word(user + 8); I any = _mm256_setzero_si256(); if (edges > 15) return false;
    for (s32 y = 0; y < DH; y++) for (s32 x = 0; x < DW; x += 8) any = _mm256_or_si256(any, raw(speed + y * PITCH + x * 4)); if (_mm256_testz_si256(any, all(0xFF000000u))) return true;     // all sharp: the picture stays, it was copied before
    static thread_local struct { alignas(32) float d[4][HH][HW + 8], h[4][HH][HW + 8], v[3][HH][HW + 8], wide[3][HH][DW]; } t; const I evens = _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7);
    s32 y0 = edges & 1 ? DE_ : 0, y1 = !(edges & 1) && edges & 2 ? DH + DE_ : DH + 2 * DE_, x0 = edges & 4 ? DE_ : 0, x1 = !(edges & 4) && edges & 8 ? DW + DE_ : DP;               // no light from outside the picture, but the amount found there counts
    for (s32 y = 0; y < HH; y++) for (s32 x = 0; x < DP; x += 16) {
        F sum[4];
        for (s32 k = 0; k < 2; k++) {
            s32 row = 2 * y + k; Rgb c[2]; F w[2];
            for (s32 i = 0; i < 2; i++) { s32 px = x + 8 * i; w[i] = mul(_mm256_cvtepi32_ps(_mm256_srli_epi32(raw(speed + (row - DE_) * PITCH + (px - DE_) * 4), 24)), all(1 / 256.0f)); c[i] = row < y0 || row >= y1 || px < x0 || px >= x1 ? Rgb{ _mm256_setzero_ps(), _mm256_setzero_ps(), _mm256_setzero_ps() } : light(raw(rows + (row * DP + px) * 4)); }
            auto pairs = [&](F a, F b, F& even, F& odd) { F p = _mm256_permutevar8x32_ps(a, evens), q = _mm256_permutevar8x32_ps(b, evens); even = _mm256_permute2f128_ps(p, q, 0x20); odd = _mm256_permute2f128_ps(p, q, 0x31); };
            F we, wo, e, o; pairs(w[0], w[1], we, wo); sum[3] = k ? add(add(sum[3], we), wo) : add(we, wo); const F* p[3] = { &c[0].r, &c[0].g, &c[0].b }; const F* q[3] = { &c[1].r, &c[1].g, &c[1].b };
            for (s32 i = 0; i < 3; i++) { pairs(*p[i], *q[i], e, o); sum[i] = mad(wo, o, k ? mad(we, e, sum[i]) : mul(we, e)); }
        }
        for (s32 i = 0; i < 4; i++) _mm256_storeu_ps(t.d[i][y] + x / 2, sum[i]);
    }
    for (s32 i = 0; i < 4; i++) for (s32 y = 0; y < HH; y++) for (s32 x = 3; x < HW - 3; x += 8) _mm256_storeu_ps(t.h[i][y] + x, seven(t.d[i][y] + x, 1));
    for (s32 y = 3; y < HH - 3; y++) for (s32 x = 3; x < HW - 3; x += 8) {
        F w = seven(t.h[3][y] + x, HW + 8), n = inverse(w);     // of 0 it is a large number, and the light is 0 then as well
        for (s32 i = 0; i < 3; i++) _mm256_storeu_ps(t.v[i][y] + x, mul(seven(t.h[i][y] + x, HW + 8), n));
    }
    for (s32 i = 0; i < 3; i++) for (s32 y = 3; y < HH - 3; y++) for (s32 x = 0; x < DW; x += 8) {
        F p = load(t.v[i][y] + 3 + x / 2), a = _mm256_permutevar8x32_ps(p, _mm256_setr_epi32(0, 1, 1, 2, 2, 3, 3, 4)), b = _mm256_permutevar8x32_ps(p, _mm256_setr_epi32(1, 2, 2, 3, 3, 4, 4, 5)); _mm256_store_ps(t.wide[i][y] + x, mad(sub(b, a), _mm256_setr_ps(0.75f, 0.25f, 0.75f, 0.25f, 0.75f, 0.25f, 0.75f, 0.25f), a));
    }
    for (s32 y = 0; y < DH; y++) for (s32 x = 0; x < DW; x += 8) {
        s32 Y = (y + DE_ - 1) / 2; F part_ = all(y & 1 ? 0.25f : 0.75f), w = mul(_mm256_cvtepi32_ps(_mm256_srli_epi32(raw(speed + y * PITCH + x * 4), 24)), all(1 / 256.0f)); Rgb c = light(raw(rows + ((y + DE_) * DP + x + DE_) * 4));
        auto one = [&](F v, s32 i) { F a = load(t.wide[i][Y] + x), b = load(t.wide[i][Y + 1] + x); a = mad(sub(b, a), part_, a); return mad(sub(a, v), w, v); }; _mm256_storeu_si256((I*)(to + y * PITCH + x * 4), pack(Rgb{ one(c.r, 0), one(c.g, 1), one(c.b, 2) }));
    }
    return true;
}

// ---- 24: user data: picture, result, velocity (bytes x, y, weight, -), edges (1 top, 2 bottom, 4 left, 8 right)
// n = 1, 2, 4, 6 or 8 steps each way, after the largest weight of the tile / 8. Step i of n goes (511 + i * velocity * 256 / n) >> 10 pixels, so the whole way is a quarter of the byte.
// Result = sum(light * weight) / sum(weight) over the pixel itself, +1, -1, +2, -2 ...; pixels with weight 0 stay as they are and add nothing to others, so what stands still is not smeared.
constexpr s32 BW = 64, BH = 88, EDGE = 16, BP = BW + 2 * EDGE, REACH = 64;                  // REACH: largest velocity byte whose way ends inside the edge
bool blur_job(u8* m, const u8* user, const u8* in_) {
    if (word(in_) != (u32)PITCH || word(in_ + 4) != BW / 4 || word(in_ + 8) != BH || in_[12] || !in_[13]) return false; for (u32 k = 0; k < 12; k += 4) if (!good(word(user + k), PITCH, BH + EDGE, PITCH)) return false;
    const u8 *from = m + word(user), *speed = m + word(user + 8); u8* to = m + word(user + 4); u32 edges = word(user + 12); if (edges > 15 || (edges & 3) == 3 || (edges & 12) == 12) return false; I top = _mm256_setzero_si256();
    // the program looks for the largest weight in these rows: at the upper edge not in the first 16, at the lower not in the last 15 but one, at the left edge 16 pixels further right
    s32 first = edges & 1 ? 0 : -EDGE, last = edges & 2 ? BH - 1 : BH + EDGE - 1, x0 = edges & 4 ? EDGE : 0; auto look = [&](s32 y) { for (s32 x = x0; x < x0 + BW; x += 8) top = _mm256_max_epu8(top, raw(speed + y * PITCH + x * 4)); };
    for (s32 y = first + 16; y <= last - 16; y++) look(y); look(last);
    alignas(32) u8 b[32]; _mm256_store_si256((I*)b, top); u32 n = 0; for (u32 i = 2; i < 32; i += 4) n = std::max<u32>(n, b[i]); n = std::min(n >> 3, 8u); if (n > 2) n = n + 1 & ~1u;
    if (!n) { for (s32 y = 0; y < BH; y++) for (s32 x = 0; x < BW * 4; x += 32) _mm256_storeu_si256((I*)(to + y * PITCH + x), raw(from + y * PITCH + x)); return true; }
    I far_ = _mm256_setzero_si256(), way = _mm256_set1_epi32(0xFFFF);
    for (s32 y = 0; y < BH; y++) for (s32 x = 0; x < BW; x += 8) { I v = raw(speed + y * PITCH + x * 4), none = _mm256_cmpeq_epi32(_mm256_and_si256(v, all(0xFF0000u)), _mm256_setzero_si256()); far_ = _mm256_max_epu8(far_, _mm256_andnot_si256(none, _mm256_and_si256(_mm256_abs_epi8(v), way))); }
    _mm256_store_si256((I*)b, far_); s32 longest = 0; for (u32 i = 0; i < 32; i++) longest = std::max<s32>(longest, b[i]); if (longest > REACH) return false;
    static thread_local struct { alignas(32) float p[BH + 2 * EDGE][BP][4]; } t; s32 reach = std::min(longest / 4 + 1, EDGE);
    for (s32 y = -reach; y < BH + reach; y++) {
        float* o = t.p[y + EDGE][0]; if ((y < 0 && edges & 1) || (y >= BH && edges & 2)) { memset(o, 0, sizeof t.p[0]); continue; }
        for (s32 x = -EDGE; x < BW + EDGE; x += 8, o += 32) {
            if ((x < 0 && edges & 4) || (x >= BW && edges & 8)) { memset(o, 0, 128); continue; }
            I c = raw(from + y * PITCH + x * 4); F w = byte_of(raw(speed + y * PITCH + x * 4), 16), a = mul(mul(byte_of(c, 0), w), all(1 / 256.0f)), R = mul(byte_of(c, 8), a), G = mul(byte_of(c, 16), a), B = mul(byte_of(c, 24), a);
            F rg = _mm256_unpacklo_ps(R, G), RG = _mm256_unpackhi_ps(R, G), bw = _mm256_unpacklo_ps(B, w), Bw = _mm256_unpackhi_ps(B, w), p = _mm256_shuffle_ps(rg, bw, 0x44), q = _mm256_shuffle_ps(rg, bw, 0xEE), r = _mm256_shuffle_ps(RG, Bw, 0x44), s = _mm256_shuffle_ps(RG, Bw, 0xEE);
            _mm256_store_ps(o, _mm256_permute2f128_ps(p, q, 0x20)); _mm256_store_ps(o + 8, _mm256_permute2f128_ps(r, s, 0x20)); _mm256_store_ps(o + 16, _mm256_permute2f128_ps(p, q, 0x31)); _mm256_store_ps(o + 24, _mm256_permute2f128_ps(r, s, 0x31));
        }
    }
    s32 step = n == 6 ? 40 : 256 / (s32)n, side[256][8]; for (s32 v = 0; v < 256; v++) for (s32 i = 0; i < (s32)n; i++) side[v][i] = (511 + (i + 1) * (s8)v * step) >> 10;
    for (s32 y = 0; y < BH; y++) for (s32 x = 0; x < BW; x += 8) {
        const u8* v = speed + y * PITCH + x * 4; I still = _mm256_cmpeq_epi32(_mm256_and_si256(raw(v), all(0xFF0000u)), _mm256_setzero_si256()), old = raw(from + y * PITCH + x * 4), *o = (I*)(to + y * PITCH + x * 4);
        if (_mm256_movemask_epi8(still) == -1) { _mm256_storeu_si256(o, old); continue; }
        __m128 sum[8];
        for (s32 k = 0; k < 8; k++, v += 4) {
            if (!v[2]) { sum[k] = _mm_set1_ps(1.0f); continue; } const float* p = t.p[y + EDGE][x + EDGE + k]; __m128 s = _mm_load_ps(p); const s32 *dx = side[v[0]], *dy = side[v[1]];
            for (u32 i = 0; i < n; i++) { s64 at = dy[i] * BP + dx[i], back = at + (dy[i] < 0); s = _mm_add_ps(_mm_add_ps(s, _mm_load_ps(p + 4 * at)), _mm_load_ps(p - 4 * back)); }   // going back from below lands one pixel further left, a slip of the program (its address keeps the sign's bits)
            sum[k] = s;
        }
        auto two = [&](u32 k) { return _mm256_insertf128_ps(_mm256_castps128_ps256(sum[k]), sum[k + 4], 1); }; F a = two(0), bb = two(1), c = two(2), d = two(3), p = _mm256_unpacklo_ps(a, bb), q = _mm256_unpackhi_ps(a, bb), r = _mm256_unpacklo_ps(c, d), s = _mm256_unpackhi_ps(c, d);
        F part_ = inverse(_mm256_shuffle_ps(q, s, 0xEE)); I now = pack(Rgb{ mul(_mm256_shuffle_ps(p, r, 0x44), part_), mul(_mm256_shuffle_ps(p, r, 0xEE), part_), mul(_mm256_shuffle_ps(q, s, 0x44), part_) }); _mm256_storeu_si256(o, _mm256_blendv_epi8(now, old, still));
    }
    return true;
}
}
SPU_NATIVE(p14, "14_job_E21A80", 0xD3B2D9B1C22E508A) { fx::JobIn j(c, ls); return light_job(rt::g, j.user, j.cache[0]); }
SPU_NATIVE(p13, "13_job_E1EB00", 0xC129B4E798A4A80A) { fx::JobIn j(c, ls); return tone_job(rt::g, j.user, j.cache[0]); }
SPU_NATIVE(p17, "17_job_E2B800", 0xFABF468D2F02F186) { fx::JobIn j(c, ls); return distance_job(rt::g, j.user, j.cache[0], j.io); }
SPU_NATIVE(p24, "24_job_E3C900", 0xC3F6283E66461244) { fx::JobIn j(c, ls); return blur_job(rt::g, j.user, j.cache[0]); }
}
