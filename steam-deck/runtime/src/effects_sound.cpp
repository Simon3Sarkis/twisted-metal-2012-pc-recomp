// The sound engine's program 38 (MP3 decoder and mixer), its busiest functions native (FUNCTIONS in tools/spu/translate.py). Not picture effects, and not whole jobs: each takes the registers at the
// entry of an SPU function, does to local store and to the results what the function does, and returns where that goes on. 0: it met something it was not written for and has done nothing.
// The numbers are the same bit for bit: the same operations in the same order for every value, only another number of values at once. What is stored is never -0, which the SPU does not have as a result (plus_zero). All that comes in is far below what the host takes for infinite.
// Proof: tests/spu/replay runs both on the blocks of a recorded match and on made-up ones, and compares the registers and the whole local store. A recording is game data: it is made with one's own game (record.cpp) and stays there.
#include "effects_simd.h"
#include <tmx/spu_functions.h>
#include <cstdlib>
#include <cstring>
namespace tmx {
namespace rt { void log(const char* format, ...); }
// [sound] loops = 0, before the first SPU starts
namespace rt { void sound_loops_start() { const char* e = getenv("TMX_SOUND_LOOPS"); if (e && *e == '0') { SpuFunctions f{}; const SpuFunctions g = spu_functions(); f.draw = g.draw; f.units = g.units; f.words_to = g.words_to; f.words_four = g.words_four; f.words = g.words; f.instance = g.instance; spu_functions(f); log("the sound engine runs as translated: loops = 0"); } } }
using namespace fx;
namespace {
void tell() { static std::atomic<bool> told; if (!told.load(std::memory_order_relaxed) && !told.exchange(true)) rt::log("the sound engine's busiest functions run natively"); }      // in the log, because the packed game gets them handed over (launcher/code/parts.h)
constexpr u32 kTables = 0x21460;                                            // where program 38 keeps the address of its tables
u32 at(const Spu& c, int r) { return (u32)_mm_extract_epi32(c.r[r], 3); }   // the first word of a register
u32 word(const u8* ls, u32 a) { u32 x; memcpy(&x, ls + (a & 0x3FFFC), 4); return __builtin_bswap32(x); }
u32 back(const Spu& c) { return at(c, 0) & 0x3FFFC; }
bool small(const u8* p, u32 bytes) { I m = _mm256_setzero_si256(); for (u32 k = 0; k < bytes; k += 32) m = _mm256_max_epu32(m, _mm256_and_si256(be(load(p + k)), all(0x7FFFFFFFu))); I x = _mm256_cmpgt_epi32(m, all(0x5D800000u)); return _mm256_testz_si256(x, x); }  // all floats below 2^60
void keep_link(const Spu& c, u8* ls) { _mm_store_si128((V*)(ls + (at(c, 1) + 16 & spu::kLs)), _mm_shuffle_epi8(c.r[0], _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15))); }   // a function that calls others leaves its return address in the caller's frame
bool inside(u32 a, u32 bytes) { return !(a & 15) && a + (u64)bytes <= 0x40000; }
bool apart(u32 a, u32 n, u32 b, u32 m) { return a + n <= b || b + m <= a; }
TM_INLINE void turn(F* x) { // 8 by 8
    F a0 = _mm256_unpacklo_ps(x[0], x[1]), a1 = _mm256_unpackhi_ps(x[0], x[1]), a2 = _mm256_unpacklo_ps(x[2], x[3]), a3 = _mm256_unpackhi_ps(x[2], x[3]), a4 = _mm256_unpacklo_ps(x[4], x[5]), a5 = _mm256_unpackhi_ps(x[4], x[5]), a6 = _mm256_unpacklo_ps(x[6], x[7]), a7 = _mm256_unpackhi_ps(x[6], x[7]);
    F b0 = _mm256_shuffle_ps(a0, a2, 0x44), b1 = _mm256_shuffle_ps(a0, a2, 0xEE), b2 = _mm256_shuffle_ps(a1, a3, 0x44), b3 = _mm256_shuffle_ps(a1, a3, 0xEE), b4 = _mm256_shuffle_ps(a4, a6, 0x44), b5 = _mm256_shuffle_ps(a4, a6, 0xEE), b6 = _mm256_shuffle_ps(a5, a7, 0x44), b7 = _mm256_shuffle_ps(a5, a7, 0xEE);
    x[0] = _mm256_permute2f128_ps(b0, b4, 0x20); x[1] = _mm256_permute2f128_ps(b1, b5, 0x20); x[2] = _mm256_permute2f128_ps(b2, b6, 0x20); x[3] = _mm256_permute2f128_ps(b3, b7, 0x20); x[4] = _mm256_permute2f128_ps(b0, b4, 0x31); x[5] = _mm256_permute2f128_ps(b1, b5, 0x31); x[6] = _mm256_permute2f128_ps(b2, b6, 0x31); x[7] = _mm256_permute2f128_ps(b3, b7, 0x31);
}
TM_INLINE F floats(const u8* p) { return f(be(load(p))); }

// ---- 12D50: 18 times 32 frequency bands to 576 samples. r3: the voice (+8: its state, there +512 the position in the ring), r4: samples, r5: the bands, r6: the ring, two banks of 18 rows of 16
// 12D50 calls E778 (a cosine transform of 32 values, 16 time slots of its results lie in the ring) and 15680 (the window: every sample is a sum over 16 slots) for each slot.
// Here eight slots are transformed at once, and the ring is turned (16 slots of 17 rows), so that 8 samples are computed at once without any shuffling.
// MP3's synthesis filter bank needs V[i] = sum over k of cos((16 + i)(2k + 1) pi / 64) S[k], which is a cosine transform of 32 values, X[m] = sum of x[n] cos(pi (2n + 1) m / 64), read in another order with other signs.
// The transform by halving: with a[n] = x[n] + x[N-1-n] and b[n] = (x[n] - x[N-1-n]) / (2 cos(pi (2n + 1) / 2N)) the even X are the transform of a, and the odd ones are neighbours in that of b added up: X[2m+1] = B[m] + B[m+1].
// The game's table at 880 holds the 1 / (2 cos): 16 for N = 32 and 8 for 16 and 4 for 8, each from the last to the first, then 2 for N = 4 from the first on; the one for N = 2 stands at the end
template <u32 N> TM_INLINE F factor(const F* k, u32 n) { return N == 2 ? k[32] : N == 4 ? k[28 + n] : k[31 - N / 2 - n]; }
template <u32 N> TM_INLINE void cosine(const F* x, const F* k, F* X) {
    if constexpr (N == 1) X[0] = x[0];
    else {
        F a[N / 2], b[N / 2], A[N / 2], B[N / 2]; for (u32 n = 0; n < N / 2; n++) { a[n] = x[n] + x[N - 1 - n]; b[n] = factor<N>(k, n) * (x[n] - x[N - 1 - n]); }
        cosine<N / 2>(a, k, A); cosine<N / 2>(b, k, B); for (u32 m = 0; m < N / 2; m++) { X[2 * m] = A[m]; X[2 * m + 1] = m + 1 < N / 2 ? B[m] + B[m + 1] : B[m]; }
    }
}
void bands(const F* x, const F* k, F* a, F* b) { F X[32]; cosine<32>(x, k, X); for (u32 m = 0; m <= 16; m++) a[16 - m] = X[m]; for (u32 m = 0; m < 16; m++) b[m] = X[16 + m]; }     // the ring's two halves
struct Window { alignas(32) float d[32][16], e[32][16]; float d16[32]; u8 was[2176]; bool ok = false; };   // the window, 17 rows of 32, turned. d: rows 0 to 15, e: rows 1 to 16
struct Ring { alignas(32) float x[16][16], y[16][16]; };                   // a bank: 16 slots of rows 0 to 15, and of rows 1 to 16
u32 subbands(Spu& c, u8* ls) {
    u32 out = at(c, 4), in = at(c, 5), ring = at(c, 6), voice = at(c, 3), tables = word(ls, kTables), state = word(ls, (voice & ~15u) + 8);
    if (!inside(out, 1152) || !inside(in, 2304) || !inside(ring, 2304) || !inside(tables, 0x910) || state > 0x3FD00 || !apart(out, 1152, in, 2304) || !apart(out, 1152, ring, 2304) || !apart(in, 2304, ring, 2304) || !apart(out, 1152, tables, 0x910) || !apart(ring, 2304, tables, 0x910)) return 0;
    if (!small(ls + in, 2304) || !small(ls + ring, 2304)) return 0;
    static thread_local Window w; const u8* t = ls + tables;
    if (!w.ok || memcmp(w.was, t, sizeof w.was)) { if (!small(t, 0x900)) return 0; memcpy(w.was, t, sizeof w.was); for (u32 r = 0; r < 17; r++) for (u32 k = 0; k < 32; k++) { float v = std::bit_cast<float>(word(t, 128 * r + 4 * k)); if (r < 16) w.d[k][r] = v; if (r) w.e[k][r - 1] = v; else w.d16[k] = 0; if (r == 16) w.d16[k] = v; } w.ok = true; }
    F cosines[33]; for (u32 k = 0; k < 33; k++) cosines[k] = all(std::bit_cast<float>(word(t, 0x880 + 4 * k)));
    alignas(32) float a[24][24], b[24][24];
    for (u32 s = 0; s < 18; s += 8) {
        F x[32], p[24], q[24]; u32 n = std::min(8u, 18 - s);
        for (u32 g = 0; g < 32; g += 8) { for (u32 j = 0; j < 8; j++) x[g + j] = j < n ? floats(ls + in + 128 * (s + j) + 4 * g) : _mm256_setzero_ps(); turn(x + g); }
        bands(x, cosines, p, q); for (u32 g = 17; g < 24; g++) p[g] = _mm256_setzero_ps();
        for (u32 g = 0; g < 24; g += 8) { turn(p + g); for (u32 j = 0; j < 8; j++) _mm256_store_ps(a[s + j] + g, plus_zero(p[g + j])); }
        for (u32 g = 0; g < 16; g += 8) { turn(q + g); for (u32 j = 0; j < 8; j++) _mm256_store_ps(b[s + j] + g, plus_zero(q[g + j])); }
    }
    Ring v[2]; alignas(32) float last[2][16];
    for (u32 h = 0; h < 2; h++) { const u8* p = ls + ring + 1152 * h;
        for (u32 s = 0; s < 16; s += 8) { F x[24]; for (u32 g = 0; g < 16; g += 8) { for (u32 r = 0; r < 8; r++) x[g + r] = floats(p + 64 * (g + r) + 4 * s); turn(x + g); } _mm256_store_ps(last[h] + s, floats(p + 1024 + 4 * s));
            for (u32 j = 0; j < 8; j++) { _mm256_store_ps(v[h].x[s + j], x[j]); _mm256_store_ps(v[h].x[s + j] + 8, x[8 + j]); } }
        for (u32 s = 0; s < 16; s++) { memcpy(v[h].y[s], v[h].x[s] + 1, 60); v[h].y[s][15] = last[h][s]; } }
    V position = _mm_shuffle_epi8(_mm_loadu_si128((const V*)(ls + (state + 512 & ~15u))), _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)); u32 now = word(ls, state + 512);
    const F full = all(32768.0f), low = all(-32768.0f), high = all(32767.0f), zero = _mm256_setzero_ps(); const I mirror = _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0);
    for (u32 s = 0; s < 18; s++) {
        u32 p = now - 1 & 15, odd = p & 1, i = p + odd & 15, j = p + 1 - odd; now = p; Ring &one = v[odd], &two = v[odd ^ 1];
        auto put = [](Ring& r, u32 slot, const float* z) { _mm256_store_ps(r.x[slot], _mm256_load_ps(z)); _mm256_store_ps(r.x[slot] + 8, _mm256_load_ps(z + 8)); _mm256_store_ps(r.y[slot], _mm256_loadu_ps(z + 1)); };
        put(one, i, a[s]); _mm256_store_ps(one.y[i] + 8, _mm256_loadu_ps(a[s] + 9)); last[odd][i] = a[s][16];
        put(two, j, b[s]); { F r = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_loadu_ps(b[s] + 9)), _mm_setr_ps(b[s][13], b[s][14], b[s][15], last[odd ^ 1][j]), 1); _mm256_store_ps(two.y[j] + 8, r); }
        F y[4];
        for (u32 h = 0; h < 2; h++) { F m[4], n[4]; // samples 0 to 15, and 32 down to 17
            for (u32 l = 0; l < 4; l++) { m[l] = zero; n[l] = zero; }
            for (u32 k = 0; k < 16; k += 4) for (u32 l = 0; l < 4; l++) {
                F x = _mm256_load_ps(two.x[k + l] + 8 * h), d = _mm256_load_ps(w.d[16 - j + k + l] + 8 * h); m[l] = l & 1 ? _mm256_fnmadd_ps(x, d, m[l]) : _mm256_fmadd_ps(x, d, m[l]);
                n[l] = _mm256_fnmadd_ps(_mm256_load_ps(two.y[k + l] + 8 * h), _mm256_load_ps(w.e[15 + j - k - l] + 8 * h), n[l]); }
            y[h] = (m[0] + m[1]) + (m[2] + m[3]); y[3 - h] = _mm256_permutevar8x32_ps((n[0] + n[1]) + (n[2] + n[3]), mirror); }
        { const float *x = last[odd ^ 1], *d = w.d16 + 16 - j; auto two_of = [&](u32 k) { return _mm_fmadd_ss(_mm_load_ss(x + k + 8), _mm_load_ss(d + k + 8), _mm_mul_ss(_mm_load_ss(x + k), _mm_load_ss(d + k))); }; // sample 16 has only every other slot
            __m128 m = _mm_add_ss(_mm_add_ss(two_of(0), two_of(2)), _mm_add_ss(two_of(4), two_of(6))); y[2] = _mm256_blend_ps(y[2], _mm256_castps128_ps256(m), 1); }
        I o[4]; for (u32 k = 0; k < 4; k++) o[k] = _mm256_cvttps_epi32(_mm256_min_ps(_mm256_max_ps(y[k] * full, low), high));
        for (u32 h = 0; h < 2; h++) { I z = _mm256_permute4x64_epi64(_mm256_packs_epi32(o[2 * h], o[2 * h + 1]), 0xD8); save(ls + out + 64 * s + 32 * h, _mm256_or_si256(_mm256_slli_epi16(z, 8), _mm256_srli_epi16(z, 8))); }
    }
    for (u32 h = 0; h < 2; h++) { u8* p = ls + ring + 1152 * h;
        for (u32 s = 0; s < 16; s += 8) { for (u32 g = 0; g < 16; g += 8) { F x[8]; for (u32 j = 0; j < 8; j++) x[j] = _mm256_load_ps(v[h].x[s + j] + g); turn(x); for (u32 r = 0; r < 8; r++) save(p + 64 * (g + r) + 4 * s, be(fx::i(x[r]))); } save(p + 1024 + 4 * s, be(fx::i(_mm256_load_ps(last[h] + s)))); } }
    u32 turned = state & 15; alignas(16) u8 z[16], r[16]; _mm_store_si128((V*)z, position); for (u32 k = 0; k < 16; k++) r[15 - k] = z[15 - (k + turned & 15)];
    c.r[3] = _mm_and_si128(_mm_sub_epi32(_mm_load_si128((const V*)r), _mm_set1_epi32(18)), _mm_set1_epi32(15)); keep_link(c, ls); return back(c);
}
// ---- 13A00: pairs of small numbers out of the bit stream. r3: address of the next byte, r4: 128 bits already fetched, the next one on top, r5: how many pairs, r6: how many of those bits count, r7: the code's tree,
// r8: how many bits are left in the stream, r9: where the next pair goes. r3, r4, r6, r8, r9 point to these values.
// The tree: 16 bits a node; below 0: take a bit, 0 goes on to the next node, 1 that far on; else a pair, x << 4 | y, and behind it the signs of those that are not 0.
using Bits = unsigned __int128;
TM_INLINE Bits bits(const u8* p) { u64 h, l; memcpy(&h, p, 8); memcpy(&l, p + 8, 8); return (Bits)__builtin_bswap64(h) << 64 | __builtin_bswap64(l); }
TM_INLINE void put(u8* ls, u32 a, u32 x) { x = __builtin_bswap32(x); memcpy(ls + (a & 0x3FFFC), &x, 4); }
u32 huffman(Spu& c, u8* ls) {
    s32 n = (s32)at(c, 5); if (n <= 0) return back(c); u32 a3 = at(c, 3), a4 = at(c, 4), a6 = at(c, 6), root = at(c, 7), a8 = at(c, 8), a9 = at(c, 9);
    if ((a3 | a4 | a6 | a8 | a9) & 15 || (a3 | a4 | a6 | a8 | a9) > 0x3FFF0 || root & 1 || root > 0x3F000) return 0;
    u32 from = word(ls, a3), out = word(ls, a9); s32 have = (s32)word(ls, a6), left = (s32)word(ls, a8); Bits b = bits(ls + a4);
    if (from > 0x3E000 || out & 3 || out + 8ull * n > 0x40000 || have < 0 || have > 128 || left < -4096 || left > 1 << 20) return 0;
    for (u32 a : { a3, a4, a6, a8, a9 }) if (!apart(out, 8 * n + 8, a, 16)) return 0;
    if (!apart(out, 8 * n + 8, from, (u32)std::max(left, 0) / 8 + 48) || !apart(out, 8 * n + 8, root, 1024)) return 0;
    for (u32 a : { a3, a4, a6, a8, a9 }) if (!apart(from, (u32)std::max(left, 0) / 8 + 48, a, 16) || !apart(root, 1024, a, 16)) return 0;
    if (n > 512) return 0; u8 room[8 * 512]; u32 done = 0; auto keep = [&](u32 a, u32 x) { x = __builtin_bswap32(x); memcpy(room + a, &x, 4); };      // nothing goes to local store before the end: a code without an end is seen on the way. MP3 has at most 288 pairs
    bool fetch = have <= 120, moved = false; u32 y = 0; n++;
    for (;;) {
        if (fetch) { u32 whole = (u32)(have + 7) >> 3, odd = (u32)(8 - have) & 7, k = from & 15, more = (u32)(128 - have) >> 3, far = whole + 16 - k; // behind the bits that are there, whole bytes
            Bits near = bits(ls + (from & ~15u)) << 8 * k, next = far < 16 ? bits(ls + (from & ~15u) + 16) >> 8 * far : 0; b = (b >> odd | (whole < 16 ? near >> 8 * whole : 0) | next) << odd;
            from += more; left -= 8 * more; have += 8 * more; moved = true; }
        if (y) { keep(done - 4, (u64)(b >> 64) >> 63 ? 0 - y : y); b <<= 1; have--; }
        n--; if (n <= 0 || have + left <= 0) break;
        fetch = have <= 40; u32 p = root; u64 t = (u64)(b >> 64); s32 node; u32 took = 0;
        for (;;) { if (p - root > 1022) return 0; u16 h; memcpy(&h, ls + p, 2); node = (s16)__builtin_bswap16(h); if (node >= 0) break; if (++took > 32) return 0; p += 2 + ((u32)((s64)t >> 63) & (u32)(-2 * node)); t <<= 1; }      // 256 pairs are 511 nodes; no code is that long
        u32 x = (u32)node >> 4; y = node & 15; if (x) { if (t >> 63) x = 0 - x; took++; } b <<= took; have -= took; keep(done, x); keep(done + 4, y); done += 8;
    }
    memcpy(ls + out, room, done); if (moved) { put(ls, a8, (u32)left); put(ls, a3, from); }
    _mm_store_si128((V*)(ls + a4), _mm_set_epi64x((s64)__builtin_bswap64((u64)b), (s64)__builtin_bswap64((u64)(b >> 64)))); put(ls, a6, (u32)have); put(ls, a9, out + done); return back(c);
}

// ---- 14000: numbers of the bit stream to floats: sign(x) * |x| ^ (4/3) * 2 ^ e, both from tables. r3: x, r4: e, r5: result, r6: the powers of two, 128 of them, r7: x ^ (4/3) up to 1023; beyond, that of x / 8 times 16. r8: how many
TM_INLINE F look(const u8* t, I k) { alignas(32) u32 a[8]; _mm256_store_si256((I*)a, k); auto q = [&](u32 h) { __m128i x = _mm_loadu_si32(t + 4 * a[h]); x = _mm_insert_epi32(x, *(const int*)(t + 4 * a[h + 1]), 1); x = _mm_insert_epi32(x, *(const int*)(t + 4 * a[h + 2]), 2); return _mm_insert_epi32(x, *(const int*)(t + 4 * a[h + 3]), 3); }; return f(be(_mm256_inserti128_si256(_mm256_castsi128_si256(q(0)), q(4), 1))); }
u32 scale(Spu& c, u8* ls) {
    u32 in = at(c, 3), e = at(c, 4), out = at(c, 5), two = at(c, 6), power = at(c, 7), n = at(c, 8); if (n & 3 || !n || n > 4096 || !inside(in, 4 * n) || !inside(e, 4 * n) || !inside(out, 4 * n) || !inside(two, 512) || !inside(power, 4096)) return 0;
    if ((!apart(in, 4 * n, out, 4 * n) && in != out) || !apart(e, 4 * n, out, 4 * n) || !apart(two, 512, out, 4 * n) || !apart(power, 4096, out, 4 * n) || in == out) return 0;
    const I zero = _mm256_setzero_si256(), last = all(127u), edge = all(1023u), top = all(0x80000000u), infinite = all(0x7F800000u); I bad = zero;
    const bool none = !word(ls, power); alignas(32) u8 room[4096 * 4];       // the results: they go to local store when all of them are right
    for (u32 k = 0; k < n; k += 8) {
        I m = k + 8 <= n ? all(~0u) : _mm256_setr_epi32(-1, -1, -1, -1, 0, 0, 0, 0), x = be(_mm256_maskload_epi32((const int*)(ls + in + 4 * k), m)); if (none && _mm256_testz_si256(x, x)) { _mm256_store_si256((I*)(room + 4 * k), zero); continue; }
        I g = be(_mm256_maskload_epi32((const int*)(ls + e + 4 * k), m)), ax = _mm256_abs_epi32(x), large = _mm256_cmpgt_epi32(ax, edge), i = _mm256_blendv_epi8(ax, _mm256_srli_epi32(ax, 3), large);
        g = _mm256_min_epu32(g, last); bad = _mm256_or_si256(bad, _mm256_cmpgt_epi32(i, edge)); i = _mm256_min_epu32(i, edge);
        F s = look(ls + two, g); s = sel(s, s * all(16.0f), f(large)); F r = s * look(ls + power, i); bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(fx::i(r), infinite), infinite));
        _mm256_store_si256((I*)(room + 4 * k), be(_mm256_or_si256(fx::i(r), _mm256_and_si256(x, top))));
    }
    if (!_mm256_testz_si256(bad, bad)) return 0; memcpy(ls + out, room, 4 * n); return back(c);
}
// ---- the mixer. Volumes change with every sample: g, g + d, g + 2 d, ...; the program keeps 16 of them and adds 16 d to all after every 16 samples, and so do these
struct Volume { F low, high; V step; F by; Volume(const u8* ls, u32 steps, V g, V d) { g = _mm_shuffle_epi32(g, 0xFF); d = _mm_shuffle_epi32(d, 0xFF); auto one = [&](u32 k) { V s = _mm_shuffle_epi8(_mm_load_si128((const V*)(ls + steps + k)), _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3)); return _mm_fmadd_ps(_mm_castsi128_ps(s), _mm_castsi128_ps(d), _mm_castsi128_ps(g)); };
        low = _mm256_set_m128(one(16), one(0)); high = _mm256_set_m128(one(48), one(32)); step = _mm_castps_si128(_mm_mul_ps(_mm_set1_ps(16.0f), _mm_castsi128_ps(d))); by = _mm256_broadcast_ps((const __m128*)&step); }
    void next() { low = low + by; high = high + by; }
    V first() const { return _mm_shuffle_epi32(_mm_castps_si128(_mm256_castps256_ps128(plus_zero(low))), 0x1B); } };                 // as a register
TM_INLINE bool huge(F x) { I m = all(0x7F800000u); I e = _mm256_cmpeq_epi32(_mm256_and_si256(fx::i(x), m), m); return !_mm256_testz_si256(e, e); }
bool all_small(const u8* p, u32 bytes) { return !(bytes & 31) && small(p, bytes); }

// 15000: r4[k] += r3[k] * (r6 + k * r7), r5 values, a multiple of 16. Returns the volume that comes next in r3. Nothing to do without r3 or r4 or at volume 0
u32 mix(Spu& c, u8* ls) {
    tell(); u32 in = at(c, 3), to = at(c, 4), n = at(c, 5); const V none = _mm_setzero_si128(), sign = _mm_set1_epi32(0x7FFFFFFF); auto is0 = [&](V x) { V m = _mm_and_si128(x, sign); return _mm_cmpeq_epi32(_mm_srli_epi32(m, 23), none); };
    if (!in || !to || (is0(c.r[6])[1] >> 32 && is0(c.r[7])[1] >> 32)) { c.r[3] = Volume(ls, 0x20850, c.r[6], c.r[7]).first(); return back(c); }
    if (!n || n & 15 || n > 4096 || !inside(in, 4 * n) || !inside(to, 4 * n) || (!apart(in, 4 * n, to, 4 * n) && in != to)) return 0;
    Volume v(ls, 0x20850, c.r[6], c.r[7]); const u8* p = ls + in; u8* q = ls + to; if (!all_small(p, 4 * n) || !all_small(q, 4 * n) || huge(v.low) || huge(v.high) || huge(v.by * all(4096.0f))) return 0;
    for (u32 k = 0; k < 4 * n; k += 64) { save(q + k, be(fx::i(plus_zero(_mm256_fmadd_ps(floats(p + k), v.low, floats(q + k)))))); save(q + k + 32, be(fx::i(plus_zero(_mm256_fmadd_ps(floats(p + k + 32), v.high, floats(q + k + 32)))))); v.next(); }
    c.r[3] = v.first(); return back(c);
}
// 14980: r4[k] = r3[k] * (r6 + k * r7), otherwise the same; r3 needs no alignment
u32 louder(Spu& c, u8* ls) {
    u32 in = at(c, 3), to = at(c, 4), n = at(c, 5); if (!n || n & 15 || n > 4096 || in & 3 || in + 4ull * n > 0x40000 || !inside(to, 4 * n) || (!apart(in, 4 * n, to, 4 * n) && in != to)) return 0;
    Volume v(ls, 0x20560, c.r[6], c.r[7]); const u8* p = ls + in; u8* q = ls + to; if (!all_small(p, 4 * n) || huge(v.low) || huge(v.high) || huge(v.by * all(4096.0f))) return 0;
    for (u32 k = 0; k < 4 * n; k += 64) { F a = floats(p + k), b = floats(p + k + 32); save(q + k, be(fx::i(plus_zero(a * v.low)))); save(q + k + 32, be(fx::i(plus_zero(b * v.high)))); v.next(); }
    c.r[3] = v.first(); return back(c);
}
// 14380: another speed. r6[k] is the sum of four samples around r5[p] with p = r4 + k * r3, by a table of 256 steps between two samples. r7 values, a multiple of 8. Returns the rest of the position in r3
u32 resample(Spu& c, u8* ls) {
    u32 in = at(c, 5), to = at(c, 6), n = at(c, 7); if (!n || n & 7 || n > 4096 || in & 3 || in < 12 || in > 0x3FFF0 || !inside(to, 4 * n)) return 0;
    V step = _mm_shuffle_epi32(c.r[3], 0xFF), from = _mm_shuffle_epi32(c.r[4], 0xFF); float s = _mm_cvtss_f32(_mm_castsi128_ps(step)), f0 = _mm_cvtss_f32(_mm_castsi128_ps(from)); if (!(s >= 0 && s < 64 && f0 >= 0 && f0 < 4096)) return 0;
    u32 most = (u32)(s * (float)n + f0) + 8; if (in - 12 + 4ull * most > 0x40000 || !apart(in - 12, 4 * most, to, 4 * n)) return 0;
    const u8 *w = ls + in - 12, *table = ls + 0x1F3E0; __m128 p = _mm_fmadd_ps(_mm_setr_ps(0, 1, 2, 3), _mm_castsi128_ps(step), _mm_castsi128_ps(from)), by = _mm_mul_ps(_mm_set1_ps(4.0f), _mm_castsi128_ps(step)); I bad = _mm256_setzero_si256(); alignas(32) u8 room[4096 * 4];
    for (u32 k = 0; k < 4 * n; k += 32) {
        __m128 p1 = _mm_add_ps(by, p); F q = _mm256_set_m128(p1, p); p = _mm_add_ps(by, p1); alignas(32) u32 a[8], b[8]; I steps = _mm256_cvttps_epi32(q * all(4096.0f));     // of 1/4096
        _mm256_store_si256((I*)a, _mm256_slli_epi32(_mm256_srli_epi32(steps, 12), 2)); _mm256_store_si256((I*)b, _mm256_and_si256(steps, all(0xFF0u)));
        auto two = [&](u32 h) { return f(be(_mm256_loadu2_m128i((const V*)(w + a[h + 4]), (const V*)(w + a[h])))) * f(be(_mm256_loadu2_m128i((const V*)(table + b[h + 4]), (const V*)(table + b[h])))); };
        F x0 = two(0), x1 = two(1), x2 = two(2), x3 = two(3), l = _mm256_unpacklo_ps(x0, x1), h = _mm256_unpackhi_ps(x0, x1), m = _mm256_unpacklo_ps(x2, x3), o = _mm256_unpackhi_ps(x2, x3);
        F even = l + h, odd = m + o;                                        // 0 + 2 of both, 1 + 3 of both
        F r = _mm256_shuffle_ps(even, odd, 0x44) + _mm256_shuffle_ps(even, odd, 0xEE); bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(fx::i(r), all(0x7F800000u)), all(0x7F800000u))); save(room + k, be(fx::i(plus_zero(r))));
    }
    if (!_mm256_testz_si256(bad, bad)) return 0; memcpy(ls + to, room, 4 * n); V end = spu::fma(step, spu::cuflt(c.r[7], 155), from); c.r[3] = spu::fs(end, spu::cuflt(spu::cfltu(end, 173), 155)); return back(c);
}
// 16000: four channels, r3 to r6 (0: a silent one), to groups of four at r7, 16 << r9 bytes from one to the next. r8 values each, in fours
u32 together(Spu& c, u8* ls) {
    u32 in[4] = { at(c, 3), at(c, 4), at(c, 5), at(c, 6) }, to = at(c, 7), n = at(c, 8) & ~3u, wide = 16u << (at(c, 9) & 7); if (!n || n > 4096 || (u64)to + (u64)n * wide > 0x40000 || to & 15) return 0; alignas(16) static const u8 silent[16] = {};
    for (u32 a : in) if (a && (!inside(a, 4 * n) || !apart(a, 4 * n, to, n * wide))) return 0;
    for (u32 k = 0; k < n; k += 4) { __m128 x[4]; for (u32 j = 0; j < 4; j++) x[j] = _mm_load_ps((const float*)(in[j] ? ls + in[j] + 4 * k : silent)); _MM_TRANSPOSE4_PS(x[0], x[1], x[2], x[3]); for (u32 j = 0; j < 4; j++) _mm_store_ps((float*)(ls + to + (k + j) * wide), x[j]); }
    return back(c);
}
// 16100: and back: groups of four at r3 to r4 to r7. What has no place (0) goes to 20B70, where nobody reads it
u32 apart_again(Spu& c, u8* ls) {
    u32 in = at(c, 3), to[4] = { at(c, 4), at(c, 5), at(c, 6), at(c, 7) }, n = at(c, 8) & ~3u, wide = 16u << (at(c, 9) & 7); if (!n || n > 4096 || (u64)in + (u64)n * wide > 0x40000 || in & 15) return 0;
    for (u32 j = 0; j < 4; j++) { if (to[j] && (!inside(to[j], 4 * n) || !apart(to[j], 4 * n, in, n * wide))) return 0; for (u32 i = 0; i < j; i++) if (to[i] && to[j] && !apart(to[i], 4 * n, to[j], 4 * n)) return 0; }
    for (u32 k = 0; k < n; k += 4) { __m128 x[4]; for (u32 j = 0; j < 4; j++) x[j] = _mm_load_ps((const float*)(ls + in + (k + j) * wide)); _MM_TRANSPOSE4_PS(x[0], x[1], x[2], x[3]); for (u32 j = 0; j < 4; j++) _mm_store_ps((float*)(ls + (to[j] ? to[j] + 4 * k : 0x20B70)), x[j]); }
    return back(c);
}
// The loop at 4174 fills a module's variables with 0 (r5) from r126 + r3 up to r126 + r4, 16 bytes a round. The last round is the translated code's
void clear(u8* ls, u32, V& from, V to, V what, V base) {
    u32 a = (u32)_mm_extract_epi32(from, 3), b = (u32)_mm_extract_epi32(to, 3), p = a + (u32)_mm_extract_epi32(base, 3); if (b <= a || b - a <= 16 || p & 15 || b - a > 0x40000 || p > 0x40000 || p + (b - a) > 0x40000) return; u32 n = (b - a + 15) / 16 - 1;
    if (_mm_testz_si128(what, what)) memset(ls + p, 0, 16 * n); else { V x = _mm_shuffle_epi8(what, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)); for (u32 k = 0; k < n; k++) _mm_store_si128((V*)(ls + p + 16 * k), x); } from = _mm_add_epi32(from, _mm_set1_epi32((int)(16 * n)));
}
// ---- ED20: 18 frequencies of each of the 32 bands to 18 time slots (long blocks). r3: 18 floats a band, r4: 18 rows of 32 halfwords, what the block before left over, and there goes what this one leaves over, r5: 18 rows of 32 floats,
// r6, r7: factors, r8: the window, r9: how many bands are not empty. Eight bands at once; odd bands have odd slots with the other sign.
// The method: x[i] = sum over k of X[k] cos(pi (2i + 19)(2k + 1) / 72), 36 values out of 18, times the window; the first half is added to what the block before left over, the second half is left over for the next one.
// 18 of the 36 values are enough, the others are mirrored. With E[n] = X[2n-1] + X[2n] and O[n] = Y[n-1] + Y[n], Y[n] = X[2n] + X[2n+1] (what lies before the first counts as 0), two transforms of nine values are left, e and o, and
// e[i] -+ o[i] / (2 cos(pi (2i + 1) / 36)) are the 18. The window in the tables has the other signs and factors of the method in it; 1.5 and 2 / 3 are the game's scale for what is kept in 16 bits.
struct Factors { F c[9], s[9], w[36]; };                                    // cos(pi h / 18); 1 / (2 cos(pi (2i + 1) / 36)); the window
TM_INLINE void nine(const F* x, const F* c, F* y) {                         // y[i] = sum over n of x[n] cos(pi (2i + 1) n / 18). Even and odd n apart: their sum is y[i], their difference y[8-i]
    auto add = [](F k, F v, F to) { return _mm256_fmadd_ps(k, v, to); }; auto take = [](F k, F v, F from) { return _mm256_fnmadd_ps(k, v, from); }; auto less = [](F k, F v, F by) { return _mm256_fmsub_ps(k, v, by); };
    const F half = add(c[6], x[6], x[0]), third = c[3] * x[3], x2 = _mm256_xor_ps(x[2], f(all(0x80000000u))); F even[4], odd[4];      // n = 6 is 60 degrees or 300 (but in the second row 180), n = 3 is 30, 150 or 210 (90 in the second)
    even[0] = add(c[8], x[8], add(c[2], x[2], add(c[4], x[4], half)));            odd[0] = add(c[7], x[7], add(c[5], x[5], add(c[1], x[1], third)));
    even[1] = less(c[6], x[2] - x[4] - x[8], x[6]) + x[0];                        odd[1] = c[3] * (x[1] - x[5] - x[7]);
    even[2] = add(c[4], x[8], half + less(c[8], x2, c[2] * x[4]));                odd[2] = add(c[1], x[7], take(c[7], x[5], less(c[5], x[1], third)));
    even[3] = take(c[2], x[8], add(c[4], x2, add(c[8], x[4], half)));             odd[3] = take(c[5], x[7], add(c[1], x[5], less(c[7], x[1], third)));
    for (u32 i = 0; i < 4; i++) { y[i] = even[i] + odd[i]; y[8 - i] = even[i] - odd[i]; } y[4] = x[0] - x[2] + x[4] - x[6] + x[8];
}
void slots(const F* X, const F* before, const Factors& t, F* now, F* after) {
    const F scale = all(1.5f), back = all(std::bit_cast<float>(0x3F2AAAAAu)); const F sign = f(_mm256_slli_epi64(all(0x80000000u), 32));     // of the odd bands
    F Y[9], E[9], O[9], e[9], o[9]; for (u32 n = 0; n < 9; n++) { Y[n] = X[2 * n] + X[2 * n + 1]; E[n] = n ? X[2 * n - 1] + X[2 * n] : X[0]; O[n] = n ? Y[n - 1] + Y[n] : Y[0]; }
    nine(E, t.c, e); nine(O, t.c, o);
    for (u32 r = 0; r < 18; r++) {
        const u32 i = r < 9 ? 8 - r : r - 9; const F v = t.s[i] * o[i]; F w = t.w[r], u = t.w[18 + r] * back; if (r & 1) { w = _mm256_xor_ps(w, sign); u = _mm256_xor_ps(u, sign); }
        now[r] = _mm256_fmadd_ps(e[i] - v, w, scale * before[r]); after[r] = (e[i] + v) * u;
    }
}
u32 to_slots(Spu& c, u8* ls) {
    u32 in = at(c, 3), left = at(c, 4), out = at(c, 5), tables = word(ls, kTables), full = at(c, 9) + 3 & ~3u;
    if (full > 32 || full & 7 || !inside(in, 2336) || !inside(left, 1152) || !inside(out, 2304) || !inside(tables, 0x1E60) || at(c, 6) != tables + 0x1E30 || at(c, 7) != tables + 0x1DF0) return 0;
    u32 kind = at(c, 8) - tables - 0x1990; if (kind > 0x360 || kind % 144) return 0;
    if (!apart(in, 2304, left, 1152) || !apart(in, 2304, out, 2304) || !apart(left, 1152, out, 2304) || !apart(tables, 0x1E60, left, 1152) || !apart(tables, 0x1E60, out, 2304) || !small(ls + in, 2304)) return 0;
    Factors t; { auto get = [&](F* to, u32 from, u32 n) { for (u32 k = 0; k < n; k++) to[k] = all(std::bit_cast<float>(word(ls, tables + from + 4 * k))); }; get(t.c, 0x1E30, 9); get(t.s, 0x1DF0, 9); get(t.w, 0x1990 + kind, 36); }
    const F scale = all(1 / 32768.0f), more = all(32768.0f), half = all(1.5f), over = all(65536.0f); const I ends = _mm256_setr_epi8(1, 0, 5, 4, 9, 8, 13, 12, -1, -1, -1, -1, -1, -1, -1, -1, 1, 0, 5, 4, 9, 8, 13, 12, -1, -1, -1, -1, -1, -1, -1, -1);
    const V swap = _mm_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14);
    for (u32 b = 0; b < 32; b += 8) {
        F p[18]; for (u32 i = 0; i < 18; i++) p[i] = _mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(_mm_shuffle_epi8(_mm_loadu_si128((const V*)(ls + left + 64 * i + 2 * b)), swap))) * scale;
        if (b >= full) { for (u32 i = 0; i < 18; i++) { save(ls + out + 128 * i + 4 * b, be(fx::i(plus_zero(p[i] * half)))); _mm_storeu_si128((V*)(ls + left + 64 * i + 2 * b), _mm_setzero_si128()); } continue; }
        F x[24], o[18], q[18]; for (u32 g = 0; g < 24; g += 8) { for (u32 j = 0; j < 8; j++) x[g + j] = floats(ls + in + 72 * (b + j) + 4 * g); turn(x + g); }
        slots(x, p, t, o, q);
        for (u32 i = 0; i < 18; i++) { save(ls + out + 128 * i + 4 * b, be(fx::i(plus_zero(o[i]))));
            I n = _mm256_or_si256(_mm256_cvttps_epi32(q[i] * more), fx::i(_mm256_cmp_ps(q[i], over, _CMP_GE_OQ))); n = _mm256_permute4x64_epi64(_mm256_shuffle_epi8(n, ends), 0x08); _mm_storeu_si128((V*)(ls + left + 64 * i + 2 * b), _mm256_castsi256_si128(n)); }
    }
    return back(c);
}
// ---- 14200: what neighbouring bands have of each other. r3: 18 floats a band, r4: how many neighbours, r5, r6: 16 factors each
u32 neighbours(Spu& c, u8* ls) {
    u32 x = at(c, 3), n = at(c, 4), own = at(c, 5), other = at(c, 6); if (n - 1 > 30 || !inside(x, 72 * n + 80) || !inside(own, 64) || !inside(other, 64) || !apart(x, 72 * n + 80, own, 64) || !apart(x, 72 * n + 80, other, 64) || !small(ls + x, 72 * n + 80 & ~31u)) return 0;
    const I turned = _mm256_setr_epi32(7, 6, 5, 4, 3, 2, 1, 0); auto mirror = [&](F v) { return _mm256_permutevar8x32_ps(v, turned); };
    F a = floats(ls + own), b = floats(ls + own + 32), d = floats(ls + other), e = floats(ls + other + 32);
    for (u32 k = 0; k < n; k++) { u8 *lower = ls + x + 72 * k + 40, *upper = lower + 32; F u = floats(lower), v = floats(upper); save(lower, be(fx::i(plus_zero(_mm256_fnmadd_ps(mirror(v), e, u * b))))); save(upper, be(fx::i(plus_zero(_mm256_fmadd_ps(mirror(u), d, v * a))))); }
    return back(c);
}
const bool on = [] { if (native_wanted("38")) { spu_subbands = subbands; spu_huffman = huffman; spu_scale = scale; spu_mix = mix; spu_louder = louder; spu_resample = resample; spu_together = together; spu_apart = apart_again; spu_slots = to_slots; spu_neighbours = neighbours; spu_clear = clear; } return true; }();
}
}
