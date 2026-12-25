// Program 01 (geometry), native: one draw of triangles, from the fetching of its indices and vertices to the list of the triangles that can be seen. (The tests of a triangle are those of effects_cull.cpp, which stays for what is left to the translated code.)
//
// What a draw is. Everything stands in the program's globals (offsets below), as 32-bit words:
//   kVertices, kVertexAt: how many vertices are still to be fetched and where in the game's memory they stand; kStride: bytes from one to the next; kPacked: positions are three 16-bit whole numbers instead of floats.
//   kIndices, kIndexAt: the same for the 16-bit vertex numbers, three a triangle. kMatrix: four rows, position (x, y, z, 1) times matrix.
//   Vertices come in pieces of 128 into two rooms in turn (kRooms), are transformed, divided by |w| and written as (x, y, 0, w / |w|) into a ring of 2048, whose halves (kRing) are filled in turn, 1024 at a time.
//   Vertex numbers come in pieces of 768 into two rooms in turn (kLists). A round takes eight triangles; when one of its numbers lies behind what the ring holds, the next 1024 vertices are brought in first.
// Division: the SPU's estimate of 1 / |w| and one step of Newton's method, e = 1.0000001 - |w| * r, r + e * r.
//
// How it is done here. Beside the ring in local store a second one is kept (Seen, 16 bytes a vertex) with what the tests need: x and y as the host's floats, the sample cell of x and y as 16-bit whole numbers, and for each side of the screen
// whether the vertex is on the inner side. Then a triangle needs no arithmetic but its area. Eight vertices and eight triangles at a time.
//   Cells: cells of a triangle count only as equal or not. They are held at +-32767; three equal ones there lie outside on the same side, and such a triangle is dropped anyway (checked: the screen's own cells are far below).
// All of it gives the same bits as the program: the same commands in the same order, the same local store. Whatever it was not written for goes back to the translated code, either at the entry (nothing done yet) or at the
// head of a round (B54C), with all registers that are read from there on; the draw is then finished there. That is so for numbers beyond 2^60 and for vertex numbers the draw does not have, and when
// something is not as usual where a list of triangles goes out. The end of a draw is in finish().
#include "effects_simd.h"
#include <tmx/spu_functions.h>
#include <cmath>
#include <cstring>
namespace tmx {
using namespace fx;
namespace {
enum : u32 { kScale = 0xFB20, kShift = 0xFB30, kBlend = 0xFC30, kMatrix = 0xFF90, kVertexAt = 0xFFD0, kVertices = 0xFFE0, kStride = 0xFFF0, kPacked = 0x10000, kIndexAt = 0x10010, kIndices = 0x10020, kBoth = 0x10030, kSide = 0x10040,
    kFirst = 0x10050, kHalf = 0x10060, kList = 0x10070, kRoom = 0x10080, kToDo = 0x10090, kOut = 0x100A0, kLists = 0x100B0, kRing = 0x100C0, kRooms = 0x100D0, kGlobals = 0xF000, kGlobalsEnd = 0x10200 };
enum : u32 { kRoundAt = 0xB54C, kRound = 0x80000001, kFinish = 0x80000002, kDone = 0, kFull = 0x2400, kPiece = 128, kBatch = 1024, kSlots = 2048, kNumbers = 768 };
struct Vertex { float x, y; s16 cell[2]; u32 inside; };                        // inside: a bit each for x > -1, y > -1, x <= 1, y <= 1 (kInside), the highest for w > 0
constexpr u32 kInside = 0x7F7F7F7F, kFront = 0x80000000;
struct Screen { float sx, sy, ox, oy, side; bool both; };
struct Common { alignas(32) u32 any[8], each[8]; };                              // of all vertices of a draw so far (with the rubbish behind the last one): on which sides of the screen at least one is, on which all are
struct Seen { alignas(32) Vertex v[kSlots + 8]; alignas(32) u8 out[kFull + 64]; u32 ring, total; Common common; Screen screen; V checked[4]; u32 checked_stride, checked_sp, checked_bias; };
Seen& seen() { static thread_local Seen* s = nullptr; if (!s) { s = (Seen*)_aligned_malloc(sizeof(Seen), 64); memset(s, 0, sizeof *s); } return *s; }

TM_INLINE u32 word(V x) { return spu::w0(x); }
// the same value, but the compiler may not look through it: it would make other shuffles out of mine, slower ones on the Deck's processor (crossing the halves of a register, numbers taken out of vectors one by one)
TM_INLINE F kept(F x) { __asm__("" : "+x"(x)); return x; }
TM_INLINE V same(u32 x) { return _mm_set1_epi32((int)x); }
TM_INLINE u32 pick(V table, u32 k) { alignas(16) u32 w[4]; _mm_store_si128((V*)w, table); return w[3 - (k & 3)]; }       // word k of a register

// ---- fetching eight positions from local store: x, y, z
struct Three { F x, y, z; };
TM_INLINE I two(const u8* a, const u8* b) { return _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const V*)a)), _mm_loadu_si128((const V*)b), 1); }
TM_INLINE Three packed_floats(const u8* p) {                                    // 12 bytes each
    F a = f(be(two(p, p + 48))), b = f(be(two(p + 16, p + 64))), c = f(be(two(p + 32, p + 80)));      // x0 y0 z0 x1 | y1 z1 x2 y2 | z2 x3 y3 z3
    F q = _mm256_shuffle_ps(b, c, _MM_SHUFFLE(2, 1, 3, 2)), r = _mm256_shuffle_ps(a, b, _MM_SHUFFLE(1, 0, 2, 1));       // x2 y2 x3 y3 | y0 z0 y1 z1
    return { _mm256_shuffle_ps(a, q, _MM_SHUFFLE(2, 0, 3, 0)), _mm256_shuffle_ps(r, q, _MM_SHUFFLE(3, 1, 2, 0)), _mm256_shuffle_ps(r, c, _MM_SHUFFLE(3, 0, 3, 1)) };
}
TM_INLINE Three wide_floats(const u8* p, u32 stride) {
    F a = f(two(p, p + 4 * stride)), b = f(two(p + stride, p + 5 * stride)), c = f(two(p + 2 * stride, p + 6 * stride)), d = f(two(p + 3 * stride, p + 7 * stride));
    F l = _mm256_unpacklo_ps(a, b), h = _mm256_unpackhi_ps(a, b), m = _mm256_unpacklo_ps(c, d), n = _mm256_unpackhi_ps(c, d);
    return { f(be(i(_mm256_shuffle_ps(l, m, 0x44)))), f(be(i(_mm256_shuffle_ps(l, m, 0xEE)))), f(be(i(_mm256_shuffle_ps(h, n, 0x44)))) };
}
TM_INLINE F whole(I a, I b, I ma, I mb) { return _mm256_cvtepi32_ps(_mm256_srai_epi32(_mm256_or_si256(_mm256_shuffle_epi8(a, ma), _mm256_shuffle_epi8(b, mb)), 16)); }
TM_INLINE I low_pair(int o, int stride) { char a = (char)o, b = (char)(o + stride); return _mm256_broadcastsi128_si256(_mm_setr_epi8(-1, -1, (char)(a + 1), a, -1, -1, (char)(b + 1), b, -1, -1, -1, -1, -1, -1, -1, -1)); }
TM_INLINE I high_pair(int o, int stride) { char a = (char)o, b = (char)(o + stride); return _mm256_broadcastsi128_si256(_mm_setr_epi8(-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, (char)(a + 1), a, -1, -1, (char)(b + 1), b)); }
TM_INLINE Three packed_shorts(const u8* p) {                                    // 6 bytes each
    I a = two(p, p + 24), b = two(p + 8, p + 32);                               // vertices 0 1 (4 5) from byte 0, 2 3 (6 7) from byte 4 on
    return { whole(a, b, low_pair(0, 6), high_pair(4, 6)), whole(a, b, low_pair(2, 6), high_pair(6, 6)), whole(a, b, low_pair(4, 6), high_pair(8, 6)) };
}
template <int From> TM_INLINE Three pair_shorts(const u8* p) {                  // 12 bytes each: two positions of 6 bytes. From: 0 or 6
    I a = two(p + From, p + From + 48), b = two(p + From + 12, p + From + 60), c = two(p + From + 24, p + From + 72), d = two(p + 32 + From - 6, p + 80 + From - 6);     // d: vertex 3 ends at byte 48, so it is read from 10 or 4 bytes before its place
    I ab = _mm256_unpacklo_epi16(a, b), cd = _mm256_unpacklo_epi16(c, _mm256_srli_si256(d, 10));                                     // x0 x1 y0 y1 z0 z1 ..
    I xy = _mm256_unpacklo_epi32(ab, cd), z = _mm256_unpackhi_epi32(ab, cd);                                                        // x0 x1 x2 x3 y0 y1 y2 y3 | z0 z1 z2 z3
    auto to = [](I v, bool high) { I m = high ? _mm256_broadcastsi128_si256(_mm_setr_epi8(-1, -1, 9, 8, -1, -1, 11, 10, -1, -1, 13, 12, -1, -1, 15, 14)) : _mm256_broadcastsi128_si256(_mm_setr_epi8(-1, -1, 1, 0, -1, -1, 3, 2, -1, -1, 5, 4, -1, -1, 7, 6)); return _mm256_cvtepi32_ps(_mm256_srai_epi32(_mm256_shuffle_epi8(v, m), 16)); };
    return { to(xy, false), to(xy, true), to(z, false) };
}

// ---- transforming `n` vertices (whole groups of eight or four) from `from` to `to`; v: their places in the second ring. False: some number was beyond what this can hold as the host's floats (local store is right all the same)
struct Matrix { float m[4][4]; };
TM_INLINE void four_and_four(u8* to, const F* r, bool half) { // r[k]: vertices k and k + 4
    auto put = [&](int at, F x) { _mm256_storeu_ps((float*)(to + at), x); }; put(0, _mm256_permute2f128_ps(r[0], r[1], 0x20)); put(32, _mm256_permute2f128_ps(r[2], r[3], 0x20)); if (!half) { put(64, _mm256_permute2f128_ps(r[0], r[1], 0x31)); put(96, _mm256_permute2f128_ps(r[2], r[3], 0x31)); }
}
TM_INLINE void lay(u8* to, F x, F y, F z, F w, bool half) {                     // eight (x, y, z, w) in the order of memory
    x = kept(f(be(i(x)))); y = kept(f(be(i(y)))); z = f(be(i(z))); w = kept(f(be(i(w)))); F a = _mm256_unpacklo_ps(x, y), b = _mm256_unpackhi_ps(x, y), c = _mm256_unpacklo_ps(z, w), d = _mm256_unpackhi_ps(z, w);
    F r[4] = { kept(_mm256_shuffle_ps(a, c, 0x44)), kept(_mm256_shuffle_ps(a, c, 0xEE)), kept(_mm256_shuffle_ps(b, d, 0x44)), kept(_mm256_shuffle_ps(b, d, 0xEE)) };
    four_and_four(to, r, half);
}
TM_INLINE I notice(Vertex* v, F x, F y, F w, const Screen& s, bool half) {   // what the tests of triangles want to know
    I xy = _mm256_packs_epi32(i(_mm256_cmp_ps(x, all(-1.0f), _CMP_GT_OQ)), i(_mm256_cmp_ps(y, all(-1.0f), _CMP_GT_OQ))), zw = _mm256_packs_epi32(i(_mm256_cmp_ps(x, all(1.0f), _CMP_NGT_UQ)), i(_mm256_cmp_ps(y, all(1.0f), _CMP_NGT_UQ)));
    I in = _mm256_shuffle_epi8(_mm256_packs_epi16(xy, zw), _mm256_setr_epi8(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15, 0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15));
    in = _mm256_or_si256(_mm256_and_si256(in, all(kInside)), _mm256_and_si256(i(_mm256_cmp_ps(w, _mm256_setzero_ps(), _CMP_GT_OQ)), all(kFront)));
    auto cut = [](F a, float k, float o) { return _mm256_cvttps_epi32(_mm256_min_ps(_mm256_fmadd_ps(a, all(k), all(o)), all(32767.0f))); };
    I c = _mm256_shuffle_epi8(_mm256_packs_epi32(cut(x, s.sx, s.ox), cut(y, s.sy, s.oy)), _mm256_setr_epi8(0, 1, 8, 9, 2, 3, 10, 11, 4, 5, 12, 13, 6, 7, 14, 15, 0, 1, 8, 9, 2, 3, 10, 11, 4, 5, 12, 13, 6, 7, 14, 15));
    F a = _mm256_unpacklo_ps(x, y), b = _mm256_unpackhi_ps(x, y), g = _mm256_unpacklo_ps(f(c), f(in)), d = _mm256_unpackhi_ps(f(c), f(in));
    F r[4] = { kept(_mm256_shuffle_ps(a, g, 0x44)), kept(_mm256_shuffle_ps(a, g, 0xEE)), kept(_mm256_shuffle_ps(b, d, 0x44)), kept(_mm256_shuffle_ps(b, d, 0xEE)) };
    four_and_four((u8*)v, r, half);
    return in;
}
// recip() for numbers between 2^-126 and 2^126, which is nearly all there is: the line of the estimate never falls below its power of two (looked at for all 2^23 mantissas), so nothing has to be shifted
TM_INLINE F recip_usual(I x) {
    I t = fx::pick<32>(spu::kEstimates.re, _mm256_srli_epi32(x, 18)), line = _mm256_sub_epi32(_mm256_and_si256(_mm256_slli_epi32(t, 9), all(0xFFF80000u)), _mm256_mullo_epi32(_mm256_and_si256(t, all(0x3FFu)), _mm256_and_si256(x, all(0x7FFFFu))));
    return f(_mm256_add_epi32(_mm256_sub_epi32(all(253u << 23), _mm256_and_si256(x, all(0x7F800000u))), _mm256_srli_epi32(line, 9)));
}
TM_INLINE F no_minus(F x) { return _mm256_add_ps(x, _mm256_setzero_ps()); }       // -0 + 0 is +0 when the host truncates; all other numbers stay
enum class From { floats12, floats, shorts6, first, blend, any };               // any: every distance, one vertex after the other in the program, with another order of the division
template <class A, From Kind> TM_INLINE Three position(const u8* from, u32 left, u32 stride, bool half, bool shorts, F first, F second) { // eight positions; half: only four are there. first, second: the shares of a blend
    alignas(32) u8 few[128];
    if constexpr (Kind == From::floats12) { if (half) { memcpy(few, from, 48); memcpy(few + 48, from, 48); from = few; } return packed_floats(from); }
    else if constexpr (Kind == From::floats) { if (!half) return wide_floats(from, stride); for (u32 j = 0; j < 8; j++) memcpy(few + 16 * j, from + (j & 3) * stride, 16); return wide_floats(few, 16); }
    else if constexpr (Kind == From::shorts6) return packed_shorts(from);
    else if constexpr (Kind == From::any) { for (u32 j = 0; j < 8; j++) { const u8* q = from + std::min(j, left - 1) * stride; if (shorts) { for (u32 h = 0; h < 3; h++) st32(few + 16 * j + 4 * h, std::bit_cast<u32>((float)(s16)(q[2 * h] << 8 | q[2 * h + 1]))); } else memcpy(few + 16 * j, q, 12); } return wide_floats(few, 16); }
    else { if (half) { memcpy(few, from, 48); memcpy(few + 48, from, 48); from = few; } Three p = pair_shorts<0>(from); if constexpr (Kind == From::blend) { Three b = pair_shorts<6>(from); auto mix = [&](F x, F y) { return A::fma(x, first, A::mul(y, second)); }; p = { mix(p.x, b.x), mix(p.y, b.y), mix(p.z, b.z) }; } return p; }
}
template <class A, From Kind> bool transform(u8* to, const u8* from, u32 n, u32 stride, const Matrix& m, float t, Vertex* v, const Screen& s, u32 valid, u32 group, bool shorts, Common& common) {
    constexpr bool usual = std::is_same_v<A, Fast>, one_by_one = Kind == From::any; constexpr u32 kGroups = kPiece / 8; struct Raw { F x, y, w, r; } raw[kGroups]; struct { F z, e; } more[one_by_one ? kGroups : 1];
    const F one = almost_one(), positive = f(all(0x7FFFFFFFu)), second = all(t), first = A::sub(one, second); F row[4][4]; for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) row[r][k] = all(m.m[r][k]); I far = _mm256_setzero_si256(), most = far; const u32 step = Kind == From::shorts6 ? 48 : Kind == From::floats || one_by_one ? 8 * stride : 96;
    // in two passes: the way from a position to its quotient is long, and so the processor has several of them under way at once
    for (u32 k = 0; k < n; k += 8, from += step) {
        const Three p = position<A, Kind>(from, n - k, stride, k + group > n, shorts, first, second); Raw& q = raw[k / 8]; auto by = [&](int c) { return A::fma(p.z, row[2][c], A::fma(p.y, row[1][c], A::fma(p.x, row[0][c], row[3][c]))); }; q.x = by(0); q.y = by(1); const F w = by(3), d = and_(w, positive); q.w = w; F r;
        if constexpr (usual) { r = recip_usual(i(d)); far = _mm256_max_epu32(far, _mm256_sub_epi32(i(d), all(1u << 23))); } else r = recip(d);
        const F e = A::fnms(d, r, one); if constexpr (one_by_one) { more[k / 8] = { by(2), e }; q.r = r; } else q.r = A::fma(e, r, r);
    }
    I any = _mm256_load_si256((const I*)common.any), each = _mm256_load_si256((const I*)common.each);
    for (u32 k = 0; k < n; k += 8, to += 128, v += 8) {
        const Raw& q = raw[k / 8]; const bool half = k + group > n; auto over = [&](F c) { F o = A::mul(c, q.r); if constexpr (one_by_one) o = A::fma(more[k / 8].e, o, o); return usual ? no_minus(o) : plus_zero(o); }; const F x = over(q.x), y = over(q.y), w = over(q.w); F z = _mm256_setzero_ps(); if constexpr (one_by_one) z = over(more[k / 8].z);
        if (one_by_one && n - k < 8) { alignas(32) u8 few[128]; lay(few, x, y, z, w, false); memcpy(to, few, 16 * (n - k)); } else lay(to, x, y, z, w, half);
        I size = _mm256_max_epu32(i(and_(x, positive)), i(and_(y, positive))); if constexpr (!usual) size = _mm256_max_epu32(size, i(and_(w, positive))); if constexpr (one_by_one) size = _mm256_max_epu32(size, i(and_(z, positive)));     // w / |w| is about 1
        if constexpr (!usual) { if (k + 8 > valid) size = _mm256_and_si256(size, _mm256_cmpgt_epi32(all(valid > k ? valid - k : 0u), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7))); }     // what comes after the last vertex is rubbish, and no triangle uses it
        most = _mm256_max_epu32(most, size); I in = notice(v, x, y, w, s, half); any = _mm256_or_si256(any, in); each = _mm256_and_si256(each, in);
    }
    _mm256_store_si256((I*)common.any, any); _mm256_store_si256((I*)common.each, each); auto top = [](I x) { V y = _mm_max_epu32(_mm256_castsi256_si128(x), _mm256_extracti128_si256(x, 1)); y = _mm_max_epu32(y, _mm_shuffle_epi32(y, 0x4E)); return (u32)_mm_extract_epi32(_mm_max_epu32(y, _mm_shuffle_epi32(y, 0xB1)), 0); }; return top(most) < (127u + 60) << 23 && top(far) < 252u << 23;
}
// the host's arithmetic, and again with the SPU's if a number was too large for the host. The host's flags are clear at the beginning of a draw (draw())
template <From Kind> TM_INLINE bool carefully(u8* to, const u8* from, u32 n, u32 stride, const Matrix& m, float t, Vertex* v, const Screen& s, u32 valid, u32 group, bool shorts, Common& common) {
    const Common before = common; bool good = transform<Fast, Kind>(to, from, n, stride, m, t, v, s, valid, group, shorts, common); u32 flags = _mm_getcsr() & (_MM_EXCEPT_INVALID | _MM_EXCEPT_OVERFLOW | _MM_EXCEPT_DIV_ZERO); if (good && !flags) [[likely]] return true;
    common = before; good = transform<Exact, Kind>(to, from, n, stride, m, t, v, s, valid, group, shorts, common); _mm_setcsr(spu::kSpuMxcsr); return good;
}

// ---- transfers, as the program orders them
void order(Spu& c, u8* ls, u32 op, u32 at, u32 to, u32 ea, u32 bytes, u32 tag) { c.at = c.bias + at; c.mfc.lsa = to; c.mfc.eah = 0; c.mfc.eal = ea; c.mfc.size = bytes; c.mfc.tag = tag; spu_command(c, ls, op); }
void fetch(Spu& c, u8* ls, u32 at, u32 to, u32 ea, u32 bytes, u32 tag) { order(c, ls, 0x40, at, to, ea, bytes, tag); }
void wait(Spu& c, u32 mask) { c.mfc.tag_mask = mask; c.mfc.tag_update = 2; c.mfc.tag_ready = false; }        // a transfer is over when its command returns

struct Job {
    Spu& c; u8* ls; u32 b; Seen& s;
    V get(u32 at) const { return spu::load(ls, b + at); } void put(u32 at, V x) const { spu::store(ls, b + at, x); }
    // the next 1024 vertices into the next half of the ring. False: numbers too large for the tests here
    bool vertices() {
        const V todo = get(kToDo), half = get(kHalf); u32 n = std::min(word(todo), (u32)kBatch), to = pick(get(kRing), word(half)); put(kHalf, _mm_xor_si128(half, same(1))); put(kToDo, _mm_sub_epi32(todo, same(n))); if (!n) return true;
        const u32 stride = word(get(kStride)); const bool shorts = ls[b + kPacked & spu::kLs]; const V rooms = get(kRooms); Matrix m; for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) m.m[r][k] = fl(ls + (b + kMatrix + 16 * r & spu::kLs) + 4 * k); float t = 0;
        From kind = shorts ? stride == 6 ? From::shorts6 : stride == 12 ? From::first : From::any : stride == 12 ? From::floats12 : stride == 16 || stride == 20 ? From::floats : From::any; if (kind == From::first) { t = fl(ls + (b + kBlend & spu::kLs)); if (t > 0) kind = From::blend; } bool good = true;
        for (; n;) {
            wait(c, 8); const V room = _mm_xor_si128(get(kRoom), same(1)); put(kRoom, room); const V left = get(kVertices);
            if (u32 all_ = word(left)) { u32 k = std::min(all_, (u32)kPiece); V at = get(kVertexAt), bytes = _mm_and_si128(_mm_add_epi32(_mm_mullo_epi32(same(k), get(kStride)), same(15)), same(~15u)); fetch(c, ls, 0xAF28, pick(rooms, word(room)), word(at), word(bytes), 3); put(kVertices, _mm_sub_epi32(left, same(k))); put(kVertexAt, _mm_add_epi32(at, bytes)); }
            const u32 k = std::min(n, (u32)kPiece); const u8* from = ls + pick(rooms, word(room) ^ 1); u8* d = ls + to; Vertex* v = s.v + (to - s.ring) / 16; const u32 fours = k + 3 & ~3u, eights = k + 7 & ~7u;
            switch (kind) { case From::floats12: good &= carefully<From::floats12>(d, from, fours, stride, m, t, v, s.screen, k, 8, false, s.common); break; case From::floats: good &= carefully<From::floats>(d, from, fours, stride, m, t, v, s.screen, k, 8, false, s.common); break; case From::shorts6: good &= carefully<From::shorts6>(d, from, eights, stride, m, t, v, s.screen, k, 8, true, s.common); break;
            case From::first: good &= carefully<From::first>(d, from, fours, stride, m, t, v, s.screen, k, 8, true, s.common); break; case From::blend: good &= carefully<From::blend>(d, from, fours, stride, m, t, v, s.screen, k, 8, true, s.common); break; case From::any: good &= carefully<From::any>(d, from, k, stride, m, t, v, s.screen, k, 0, shorts, s.common); break; }
            n -= k; to += 16 * k;
        }
        return good;
    }
    // the next 768 vertex numbers into the room that was used up
    void indices() {
        wait(c, 0x40); const V left = get(kIndices), list = get(kList);
        if (u32 all_ = word(left)) { u32 n = std::min(all_, (u32)kNumbers), bytes = 2 * n + 15 & ~15u; V at = get(kIndexAt); fetch(c, ls, 0xAD5C, pick(get(kLists), word(list)), word(at), bytes, 6); put(kIndices, _mm_sub_epi32(left, same(n))); put(kIndexAt, _mm_add_epi32(at, same(bytes))); }
        put(kList, _mm_xor_si128(list, same(1)));
    }
};
struct Loop { u32 out, used, list, taken, triangles, known, back, oldest; V outs, lists; u32 turn; V count, all_outs, halves, arg; u32 sp; bool touched; };       // out: where in local store the visible triangles go; list: of vertex numbers, taken: how many of them (with the round to come); known: numbers below it are in the ring,
                                                                                // back: from a number to its slot, oldest: numbers below it are no longer in the ring. The last three are 16 bits
// the same tests with the SPU's own arithmetic and the numbers in local store: only for a round that needs numbers too large for the host and cannot be left to the translated code
u32 exactly(const u8* ring, const u16* at, const Screen& s) {
    using A = Exact; struct P { F x, y, w; }; auto corner = [&](u32 c) { alignas(32) u32 v[3][8]; for (u32 t = 0; t < 8; t++) for (u32 h = 0; h < 3; h++) v[h][t] = u(ring + at[3 * t + c] + (h == 2 ? 12 : 4 * h)); return P{ f(load(v[0])), f(load(v[1])), f(load(v[2])) }; }; P a = corner(0), b = corner(1), d = corner(2);
    auto most = [](F x, F y, F z) { return A::max(A::max(x, y), z); }; auto least = [](F x, F y, F z) { return A::min(A::min(x, y), z); }; const F zero = _mm256_setzero_ps();
    auto cell = [](F x, float k, float o) { I v = i(A::fma(x, all(k), all(o))), n = _mm256_cvttps_epi32(f(v)); return _mm256_blendv_epi8(n, all(0x7FFFFFFFu), _mm256_andnot_si256(_mm256_srai_epi32(v, 31), _mm256_cmpeq_epi32(n, all(0x80000000u)))); }; auto one = [&](F x, F y, F z, float k, float o) { I q = cell(x, k, o); return f(_mm256_and_si256(_mm256_cmpeq_epi32(q, cell(y, k, o)), _mm256_cmpeq_epi32(q, cell(z, k, o)))); };
    F area = A::mul(A::sub(A::mul(A::sub(b.x, a.x), A::sub(d.y, a.y)), A::mul(A::sub(b.y, a.y), A::sub(d.x, a.x))), all(s.side)), good = _mm256_andnot_ps(A::gt(A::max(least(a.x, b.x, d.x), least(a.y, b.y, d.y)), all(1.0f)), A::gt(A::min(most(a.x, b.x, d.x), most(a.y, b.y, d.y)), all(-1.0f)));
    if (!s.both) good = and_(good, A::gt(area, zero)); good = _mm256_andnot_ps(or_(one(a.x, b.x, d.x, s.sx, s.ox), one(a.y, b.y, d.y, s.sy, s.oy)), good); u32 front = (u32)_mm256_movemask_ps(A::gt(most(a.w, b.w, d.w), zero)), whole_ = (u32)_mm256_movemask_ps(A::gt(least(a.w, b.w, d.w), zero)); _mm_setcsr(spu::kSpuMxcsr);
    return front & ((u32)_mm256_movemask_ps(good) | ~whole_);
}
// The list of visible triangles goes out, at the end of a draw or when it is full: the vertex numbers go to the game's memory, and the graphics card gets the commands to draw it. Two functions of the program are needed before: one that writes what has changed of the state of the
// card (kState; nothing to do in most cases), one that finds room in the game's memory (kPlace; only the usual case is done here). Commands go to where kBuffer says: where the buffer begins and ends, where the next word goes, whom to ask for more room.
enum : u32 { kState = 0x7928, kPlace = 0x24A0, kBuffer = 0xFAB0, kOffset = 0xFA90, kStore = 0xFA30, kStateKnown = 0xFF20, kStateNew = 0xFF30 };
SpuFn* own(const Spu& c, u32 at) { for (u32 k = 0; k < c.loaded_count; k++) if (auto& l = c.loaded[k]; l.bias == c.bias && l.program->kind == 1 && c.bias + at >= l.lo && c.bias + at < l.hi) if (SpuFn* f = spu_find(*l.program, l.bias, c.bias + at)) return f; return nullptr; }
u32 finish(Job& j, u32 used, u32 out, u32 turn, bool last) { // returns kDone or where the translated code goes on; what it reads there is in the registers
    Spu& c = j.c; u8* ls = j.ls; V* r = c.r; const u32 b = j.b, after_state = b + (last ? 0xC108 : 0xC3A8), after_place = b + (last ? 0xC160 : 0xC3D4); auto call = [&](u32 to, u32 back) { SpuFn* f = own(c, to); r[0] = spu::word0(back); if (!f) return b + to; return spu_call(c, ls, f, b + to); };
    if (!word(j.get(kStateKnown)) || word(j.get(kStateNew))) if (u32 n = call(kState, after_state); n != after_state) return n;
    const u32 bytes = used + 15 & ~15u, words = (((bytes >> 1) + 255) >> 8) + 10; V buffer = j.get(kBuffer), store = j.get(kStore + 16); u32 to; if (last) { r[103] = same(bytes); r[109] = same(1); r[124] = same(4 * turn); r[125] = _mm_add_epi32(same(kOut), r[126]); r[120] = _mm_add_epi32(r[124], r[125]); } const u32 full = bytes + 127 & ~127u, free = pick(store, 2) - pick(store, 1);
    if (full + (pick(buffer, 2) - word(buffer)) + 4 * words > free - 16) { r[3] = _mm_add_epi32(same(kStore), r[126]); r[4] = same(words); r[5] = same(bytes); if (u32 n = call(kPlace, after_place); n != after_place) return n; buffer = j.get(kBuffer); to = word(r[3]); }
    else { to = pick(store, 2) - full; j.put(kStore + 16, _mm_insert_epi32(store, (int)to, 1)); const u32 left = to - pick(store, 1) - 16; buffer = _mm_insert_epi32(buffer, (int)(word(buffer) + (left > 0x1FFF ? 0x2000 : left & ~3u)), 2); j.put(kBuffer, buffer); r[3] = spu::turn_bytes(j.get(kStore + 16), 8); }
    const u32 n = used >> 1, at = pick(buffer, 2), offset = to - word(j.get(kOffset)) & 0x1FFFFFFF, parts = (n + 255) >> 8, all_ = 4 * (7 + 1 + parts + 2);
    if (offset & 127 || to & 15 || at & 3 || at + all_ + 4 > pick(buffer, 1) || at + all_ > 0x40000) { r[0] = spu::word0(b + 0xB480); return after_place; }      // not enough room, or numbers that do not begin at a line of the memory: the program knows what to do then
    order(c, ls, 0x20, 0xC1BC, out, to, bytes, 5);
    u8* p = ls + at; auto put = [&](u32 x) { st32(p, x); p += 4; }; put(0x41714); put(0); put(0x8181C); put(offset); put(17); put(0x41808); put(5); put(parts << 18 | 0x40001824); u32 k = 0; for (; n - k > 256; k += 256) put(0xFF000000 | k); put((n - k - 1) << 24 | k); put(0x41808); put(0);
    j.put(kBuffer, _mm_insert_epi32(buffer, (int)(at + all_), 1)); return kDone;
}
V half16(u32 x) { return _mm_set1_epi16((short)x); }
void registers(Job& j, const Loop& l) { // as the program has them at the head of a round (B54C)
    V* r = j.c.r; r[104] = l.arg; r[126] = _mm_sub_epi32(spu::word0(j.b + 0xB2B8), same(0xB2B8)); r[0] = spu::word0(j.b + 0xB480); r[81] = l.outs; r[83] = same(word(l.halves)); r[86] = same(l.used); r[87] = j.get(0xF700); r[93] = j.get(0xF710); r[94] = j.get(0xF720); r[96] = half16(0x7FF); r[97] = half16(l.known); r[98] = half16(l.back); r[99] = half16(l.oldest);
    r[100] = l.lists; r[101] = same(l.taken); r[102] = same(l.turn); r[103] = _mm_sub_epi32(l.count, same(word(l.count) - l.triangles)); r[105] = j.get(0xF6F0); r[106] = j.get(0xF730); r[107] = same(0xFFFF); for (u32 k = 0; k < 7; k++) r[108 + k] = j.get(0xF740 + 16 * k); for (u32 k = 0; k < 8; k++) r[118 + k] = spu::insert_mask(l.sp + 2 * k, 2); r[127] = _mm_add_epi32(same(kLists), r[126]);
}
// The list is full (1536 triangles) and one more is to be seen, number `t` of a round of which `keep` are. It goes out as at the end of a draw, and the other list begins. If the program has to go on by itself in the middle of that, it finds what it has there (C3A0)
u32 full(Job& j, Loop& l, const u8* list, u32 n, u32 keep) {
    registers(j, l); V* r = j.c.r; l.touched = true; alignas(16) u8 corner[3][16]; for (u32 t = 0; t < 8; t++) for (u32 h = 0; h < 3; h++) memcpy(corner[h] + 2 * t, list + 6 * t + 2 * h, 2); u32 mask = 0; for (u32 t = 0; t < 8; t++) mask |= (keep >> t & 1) << (7 - t);
    for (u32 h = 0; h < 3; h++) r[90 - h] = spu::load(corner[h], 0); r[80] = spu::word0(mask); r[84] = _mm_insert_epi32(same(32), (int)std::countl_zero(mask), 3); r[85] = same(0xFFFF); r[91] = same(0x80000000); r[92] = same(0x7FF00); r[95] = same(0x20); r[115] = _mm_setzero_si128(); r[116] = same(0x41808); r[117] = same(n);
    if (u32 to = finish(j, kFull, l.out - kFull, l.turn, false)) return to; l.turn ^= 1; l.outs = spu::turn_bytes(l.all_outs, 4 * l.turn); l.out = word(l.outs); l.used = 0; return kDone;
}
// which of eight triangles can be seen; `at`: where the vertices of their corners stand in the second ring
template <bool Both> TM_INLINE u32 visible(const u8* ring, const u64* at, F side) {
    auto place_of = [&](u32 k) { return ring + (k % 4 == 3 ? at[k / 4] >> 48 : (u64)(u16)(at[k / 4] >> 16 * (k % 4))); };      // four places at a time: fewer reads than one by one
    struct P { F low, high, low2, high2; I cell, in; }; auto corner = [&](u32 c) { auto pair = [&](u32 t) { return _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_load_ps((const float*)place_of(3 * t + c))), _mm_load_ps((const float*)place_of(3 * (t + 4) + c)), 1); };
        F q0 = pair(0), q1 = pair(1), q2 = pair(2), q3 = pair(3), b = _mm256_unpackhi_ps(q0, q1), e = _mm256_unpackhi_ps(q2, q3); return P{ q0, q1, q2, q3, i(_mm256_shuffle_ps(b, e, 0x44)), i(_mm256_shuffle_ps(b, e, 0xEE)) }; };
    P a = corner(0), b = corner(1), d = corner(2); const I inside = all(kInside);
    I any = _mm256_or_si256(_mm256_or_si256(a.in, b.in), d.in), each = _mm256_and_si256(_mm256_and_si256(a.in, b.in), d.in), cells = _mm256_and_si256(_mm256_cmpeq_epi16(a.cell, b.cell), _mm256_cmpeq_epi16(a.cell, d.cell));
    I on_screen = _mm256_cmpeq_epi32(_mm256_and_si256(any, inside), inside), samples = _mm256_cmpeq_epi32(cells, _mm256_setzero_si256());
    // front and (good or not complete), in the highest bit of each lane
    I good = _mm256_and_si256(on_screen, samples); u32 keep = (u32)_mm256_movemask_ps(kept(f(_mm256_and_si256(any, _mm256_or_si256(good, _mm256_xor_si256(each, all(kFront)))))));
    if (Both || !keep) return keep;                                             // in every other round nothing is left here; only then which way the triangles face
    struct Q { F x, y; }; auto place = [](const P& p) { F l = _mm256_unpacklo_ps(p.low, p.high), h = _mm256_unpacklo_ps(p.low2, p.high2); return Q{ _mm256_shuffle_ps(l, h, 0x44), _mm256_shuffle_ps(l, h, 0xEE) }; }; Q p = place(a), q = place(b), r = place(d);
    F area = _mm256_mul_ps(_mm256_sub_ps(_mm256_mul_ps(_mm256_sub_ps(q.x, p.x), _mm256_sub_ps(r.y, p.y)), _mm256_mul_ps(_mm256_sub_ps(q.y, p.y), _mm256_sub_ps(r.x, p.x))), side);
    return keep & (u32)_mm256_movemask_ps(kept(_mm256_or_ps(_mm256_cmp_ps(area, _mm256_setzero_ps(), _CMP_GT_OQ), f(_mm256_xor_si256(each, all(kFront))))));
}
// the vertex numbers of the triangles of `keep` go to `o`, two triangles at a time: always 16 bytes are written, and the next ones go over what was too much. Reads and writes up to 4 bytes behind the round
alignas(16) constexpr s8 kTwo[4][16] = { { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }, { 0, 1, 2, 3, 4, 5, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }, { 6, 7, 8, 9, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, -1, -1, -1, -1 } };
constexpr u8 kLong[4] = { 0, 6, 6, 12 };
TM_INLINE u8* write(u8* o, const u8* list, u32 keep) { for (u32 t = 0; t < 4; t++) { const u32 k = keep >> 2 * t & 3; _mm_storeu_si128((V*)o, _mm_shuffle_epi8(_mm_loadu_si128((const V*)(list + 12 * t)), _mm_load_si128((const V*)kTwo[k]))); o += kLong[k]; } return o; }
const V kSwap = _mm_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14);
TM_INLINE void slots(u64* at, V a, V b, V d, V back) { auto put = [&](u32 h, V x) { _mm_store_si128((V*)(at + 2 * h), _mm_slli_epi16(_mm_and_si128(_mm_add_epi16(x, back), _mm_set1_epi16(0x7FF)), 4)); }; put(0, a); put(1, b); put(2, d); __asm__("" : "+m"(*(u64(*)[6])at)); }
// triangles with a corner that is no longer in the ring (a number below `low`): they are drawn unseen
__attribute__((noinline)) u32 gone(V a, V b, V d, V low) { u32 keep = 0, h = 0; for (V x : { a, b, d }) { for (u32 m = (u32)_mm_movemask_epi8(_mm_packs_epi16(_mm_cmpeq_epi16(_mm_max_epu16(x, low), x), _mm_setzero_si128())) ^ 255; m; m &= m - 1) keep |= 1u << (8 * h + std::countr_zero(m)) / 3; h++; } return keep; }
// Rounds one after the other, as long as all their numbers are up to `limit`, with room for all their triangles. last: the round at `end` - 48 is the last of the draw, only the triangles of this mask are there. Returns the round it did not do
struct Run { const u8* list; u8* o; };
template <bool Both> __attribute__((noinline)) Run run(const u8* list, const u8* end, u32 last, u8* o, const u8* ring, V low, V limit, V back, float side_) {
    const V swap = kSwap; const F side = all(side_);
    for (; list != end; list += 48) {
        V a = _mm_shuffle_epi8(_mm_load_si128((const V*)list), swap), b = _mm_shuffle_epi8(_mm_load_si128((const V*)(list + 16)), swap), d = _mm_shuffle_epi8(_mm_load_si128((const V*)(list + 32)), swap);
        V top = _mm_max_epu16(_mm_max_epu16(a, b), d), least = _mm_min_epu16(_mm_min_epu16(a, b), d); if (V off = _mm_xor_si128(_mm_min_epu16(top, limit), top); !_mm_testz_si128(off, off)) break;
        alignas(16) u64 at[6]; slots(at, a, b, d, back); u32 keep = visible<Both>(ring, at, side); if (V off = _mm_xor_si128(_mm_max_epu16(least, low), least); !_mm_testz_si128(off, off)) [[unlikely]] keep |= gone(a, b, d, low);
        if (last != 255 && list + 48 == end) keep &= last; if (keep) o = write(o, list, keep);
    }
    return { list, o };
}
u32 rounds(Job& j, Loop& l) { // all rounds. Returns where the program goes on
    Seen& s = j.s; u8* ls = j.ls; const u8* ring = (const u8*)s.v; const V swap = kSwap; const bool both = s.screen.both;
    u32 end = kFinish; u8* o = s.out; const u8* list = ls + l.list; u32 triangles = l.triangles, taken = l.taken, used = l.used; const u32 total = std::min(s.total, 0x10000u); V limit, back; bool none, old;
    auto bounds = [&] { u32 k = std::min(l.known, total); none = !k; limit = _mm_set1_epi16((short)(k - 1)); back = _mm_set1_epi16((short)l.back); old = l.oldest != 0; }; bounds();
    auto below = [](V x, V most) { return _mm_cmpeq_epi16(_mm_min_epu16(x, most), x); };
    auto next = [&] { list += 48; if (taken == kNumbers) { j.indices(); taken = 24; const V lists = j.get(kLists); u32 k = word(j.get(kList)); l.lists = spu::turn_bytes(lists, 4 * k); list = ls + word(l.lists); l.list = word(l.lists); } else taken += 24; };
    auto ends = [](const Common& c) { u32 any = 0, each = ~0u; for (int k = 0; k < 8; k++) any |= c.any[k], each &= c.each[k]; return !(any & kFront) || (each & kFront && (any & kInside) != kInside); };
    // A draw that lies wholly beyond one side of the screen (or behind the eye) shows nothing: its numbers are only looked at, to be sure that they are its own, and brought in as always
    const bool nothing = total <= kSlots && ends(s.common);
    auto settle = [&] { // local store and `l` as they are now
    const u32 wrote = (u32)(o - s.out), read = (u32)(list - ls) - l.list; memcpy(ls + l.out, s.out, wrote); l.outs = _mm_add_epi32(l.outs, same(wrote)); l.lists = _mm_add_epi32(l.lists, same(read)); l.out += wrote; l.list += read; l.used = used; l.taken = taken; l.triangles = triangles;
    };
    for (;;) {
        if (!none) { // the rounds of this room, but for a draw that shows nothing not the last one
            u32 n = std::min((kNumbers - taken) / 24 + 1, nothing ? (triangles - 1) / 8 : (triangles + 7) / 8); if (!nothing) n = std::min(n, (kFull - used) / 48); const u8* from = list;
            if (nothing) { V top = _mm_setzero_si128(); for (u32 k = 0; k < 3 * n; k++) top = _mm_max_epu16(top, _mm_shuffle_epi8(_mm_load_si128((const V*)(list + 16 * k)), swap)); if (_mm_movemask_epi8(below(top, limit)) == 0xFFFF) list += 48 * n; }
            else { const V least = _mm_set1_epi16((short)l.oldest); const u32 last = 8 * n > triangles ? 255u >> (8 * n - triangles) : 255u; Run r = both ? run<true>(list, list + 48 * n, last, o, ring, least, limit, back, 0) : run<false>(list, list + 48 * n, last, o, ring, least, limit, back, s.screen.side); list = r.list; used += (u32)(r.o - o); o = r.o; }
            if (n = (u32)(list - from) / 48; n) { taken += 24 * (n - 1); list -= 48; if (8 * n >= triangles) { triangles = 0; break; } triangles -= 8 * n; next(); continue; }
        }
        bool exact = false;
        V x[3]; for (u32 h = 0; h < 3; h++) x[h] = _mm_shuffle_epi8(_mm_load_si128((const V*)(list + 16 * h)), swap); const u32 n = std::min(triangles, 8u);
        if (V in = _mm_and_si128(_mm_and_si128(below(x[0], limit), below(x[1], limit)), below(x[2], limit)); none || _mm_movemask_epi8(in) != 0xFFFF) [[unlikely]] { // a number that is not in the ring yet, or one that this draw does not have at all
            alignas(16) u16 a[24]; for (u32 h = 0; h < 3; h++) _mm_store_si128((V*)(a + 8 * h), x[h]); u32 top = 0, mine = 0; for (u32 k = 0; k < 24; k++) { top = std::max<u32>(top, a[k]); if (k < 3 * n) mine = std::max<u32>(mine, a[k]); }
            if (mine >= total) { end = kRound; break; }
            if (l.known <= top) { bool good = j.vertices(); V first = _mm_add_epi32(j.get(kFirst), same(kBatch)); u32 half = word(j.get(kHalf)); j.put(kFirst, first); u32 k = word(first); l.known = k + 0x800 & 0xFFFF; l.back = (half << 10) - k & 0xFFFF; l.oldest = k & 0xFFFF; bounds();
                if (!good) { if (l.known > top) { end = kRound; break; } exact = true; } }      // (left like that the translated code would fetch once more: this round is finished here)
        }
        alignas(16) u64 at[6]; slots(at, x[0], x[1], x[2], back); const F side = all(s.screen.side); u32 keep = both ? visible<true>(ring, at, side) : visible<false>(ring, at, side);
        if (exact) [[unlikely]] keep = exactly(ls + pick(j.get(kRing), 0), (const u16*)at, s.screen);
        if (old) [[unlikely]] keep |= gone(x[0], x[1], x[2], _mm_set1_epi16((short)l.oldest));
        keep &= (1u << n) - 1;
        if (used + 48 > kFull && keep) [[unlikely]] {
            for (; keep; keep &= keep - 1) { if (used == kFull) { settle(); if (u32 to = full(j, l, list, n, keep)) return to; o = s.out; used = 0; } memcpy(o, list + 6 * std::countr_zero(keep), 6); o += 6; used += 6; }
        } else if (keep) { u8* p = write(o, list, keep); used += (u32)(p - o); o = p; }
        triangles -= n; if (!triangles) break; next();
        if (exact) { end = kRound; break; }
    }
    settle(); return end;
}
}

// A draw from its beginning (B240)
static u32 draw(Spu& c, u8* ls) {
    Seen& s = seen(); const u32 b = c.bias, sp = word(c.r[1]); Job j{ c, ls, b, s }; if (c.mfc.stalled || b + kGlobalsEnd > 0x40000 || sp & 15 || sp < 0x4000 || sp > 0x40000 - 32) return 0;
    const V vertices = j.get(kVertices), numbers = j.get(kIndices), rooms = j.get(kRooms), lists = j.get(kLists), halves = j.get(kRing), outs = j.get(kOut), strides = j.get(kStride), at = j.get(kVertexAt), number_at = j.get(kIndexAt); const u32 stride = word(strides), total = word(vertices);
    // what the program itself would stop at, and numbers this was not written for
    if (!stride || stride > 124 || stride & (ls[b + kPacked & spu::kLs] ? 1 : 3) || wild(fl(ls + (b + kBlend & spu::kLs))) || total > 0x100000 || word(numbers) > 0x1000000 || word(at) & 15 || word(number_at) & 15) return 0;
    if (auto is = [](V x, V y) { V d = _mm_xor_si128(x, y); return (bool)_mm_testz_si128(d, d); }; s.checked_stride != stride || s.checked_sp != sp || s.checked_bias != b || !is(s.checked[0], rooms) || !is(s.checked[1], lists) || !is(s.checked[2], halves) || !is(s.checked[3], outs)) { // no two rooms may lie over each other
        s.checked_stride = 0; struct Range { u32 at, bytes; } r[] = { { pick(rooms, 0), 128 * stride }, { pick(rooms, 1), 128 * stride }, { pick(lists, 0), 2 * kNumbers }, { pick(lists, 1), 2 * kNumbers }, { pick(halves, 0), 0x8000 }, { pick(outs, 0), kFull }, { pick(outs, 1), kFull }, { b, kGlobalsEnd }, { sp - 0x1000, 0x1000 + 32 } };
        if (pick(halves, 1) != pick(halves, 0) + 0x4000) return 0; for (auto& x : r) if (x.at & 15 || x.at > 0x40000 || x.at + x.bytes > 0x40000 - 16) return 0; for (auto& x : r) for (auto& y : r) if (&x < &y && x.at < y.at + y.bytes && y.at < x.at + x.bytes) return 0;
        s.checked[0] = rooms; s.checked[1] = lists; s.checked[2] = halves; s.checked[3] = outs; s.checked_sp = sp; s.checked_bias = b; s.checked_stride = stride;
    }
    auto number = [&](u32 a, u32 k) { return fl(ls + (b + a & spu::kLs) + 4 * k); }; s.screen = { number(kScale, 0), number(kScale, 1), number(kShift, 0), number(kShift, 1), number(kSide, 0), (bool)(u(ls + (b + kBoth & spu::kLs)) & 1) };
    auto fits = [](float a, float o) { return std::fabs(a) + std::fabs(o) < 32000; }; if (!fits(s.screen.sx, s.screen.ox) || !fits(s.screen.sy, s.screen.oy) || !(std::fabs(s.screen.side) <= 4)) return 0;
    s.ring = pick(halves, 0); s.total = total; for (int k = 0; k < 8; k++) s.common.any[k] = 0, s.common.each[k] = ~0u;

    _mm_setcsr(spu::kSpuMxcsr); const V zero = _mm_setzero_si128(); spu::store(ls, sp + 16, c.r[0]); j.put(kToDo, vertices); for (u32 a : { kRoom, kFirst, kHalf, kList }) j.put(a, zero);
    { u32 n = std::min(total, (u32)kPiece); V bytes = _mm_and_si128(_mm_add_epi32(_mm_mullo_epi32(same(n), strides), same(15)), same(~15u)); fetch(c, ls, 0xB450, pick(rooms, 0), word(at), word(bytes), 3); j.put(kVertices, _mm_sub_epi32(vertices, same(n))); j.put(kVertexAt, _mm_add_epi32(at, bytes)); }
    bool good = true; for (int k = 0; k < 2; k++) { j.indices(); good &= j.vertices(); } wait(c, 0x20);
    const u32 home = spu::go(c.r[0]); alignas(16) u32 w[4]; _mm_store_si128((V*)w, numbers); const V triangles = _mm_set_epi32((int)(w[3] / 3), (int)(w[2] / 3), (int)(w[1] / 3), (int)(w[0] / 3));
    if (!word(triangles)) { c.r[3] = zero; return home; }
    Loop l{ word(outs), 0, word(lists), 24, word(triangles), 0x800, 0, 0, outs, lists, 0, triangles, outs, halves, c.r[3], sp - 816, false };
    alignas(32) V caller[48]; V* r = c.r; memcpy(caller, r + 80, sizeof caller); const V r0 = r[0], r1 = r[1]; r[1] = _mm_sub_epi32(r1, same(816)); u32 end = good ? rounds(j, l) : (u32)kRound;
    if (end == kFinish) {
        u32 to = kDone; if (l.used) { r[104] = l.arg; r[126] = _mm_sub_epi32(spu::word0(b + 0xB2B8), same(0xB2B8)); r[82] = zero; r[86] = same(l.used); r[102] = same(l.turn); to = finish(j, l.used, l.out - l.used, l.turn, true); }
        if (to == kDone) { r[0] = r0; r[1] = r1; r[3] = zero; if (l.touched) memcpy(r + 80, caller, sizeof caller); else for (u32 k : { 82, 86, 102, 103, 104, 109, 120, 124, 125, 126 }) r[k] = caller[k - 80]; return home; } end = to;
    } else if (end == kRound) { registers(j, l); end = b + kRoundAt; }
    // the translated code goes on, there or inside a function that was called: it takes the caller's registers from the stack in the end
    auto keep = [&](u32 off, V x) { spu::store(ls, sp - off, x); }; for (u32 k = 80; k < 128; k++) keep(16 * (k - 79), caller[k - 80]); keep(816, r1); return end;
}
// One more copy of an object (4490 to 49EC in the function that draws all copies): its place in the world, four rows on the stack at 112, times the two matrices of the view (kView: 144 for the shaders, 208 for the triangles
// here), and the commands that tell the card about it: which way round its triangles are, its shade, its reference value for the stencil, the matrix, and four more numbers of the copy, which are fetched here. What belongs to
// the copy stands on the stack from 192 on. A copy that is being faded over (224) is left to the program
enum : u32 { kView = 0xFA70, kTurned = 0xFB00, kForShaders = 0xFB40, kForTriangles = 0xFB80, kShade = 0xFBC0, kShades = 0x26C };
static bool instance(Spu& c, u8* ls, V r1, V& r86, V& r87) {
    Job j{ c, ls, c.bias, seen() }; const u32 b = c.bias, sp = word(r1); if (sp & 15 || sp > 0x40000 - 256 || b + kGlobalsEnd > 0x40000 || c.mfc.stalled) return false; const u32 view = word(j.get(kView)); const V buffer = j.get(kBuffer); const u32 at = pick(buffer, 2); if (view & 15 || view > 0x40000 - 1024 || at & 3 || at + 128 > pick(buffer, 1) || at > 0x40000 - 128 || u(ls + sp + 224)) return false;
    const u32 ea = u(ls + sp + 192), shade = u(ls + sp + 220); if (ea & 15 || (shade & 0x7F800000) == 0x7F800000) return false; const u8* m = ls + sp + 112; const I rows = be(load(m)), more = be(load(m + 32)); auto lanes = [&](u32 a) { return f(_mm256_broadcastsi128_si256(_mm_shuffle_epi8(_mm_load_si128((const V*)(ls + view + a)), _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12)))); };
    F to[4]; auto product = [&] { for (int k = 0; k < 2; k++) { const F r = f(k ? more : rows), x = _mm256_shuffle_ps(r, r, 0x00), y = _mm256_shuffle_ps(r, r, 0x55), z = _mm256_shuffle_ps(r, r, 0xAA), w = _mm256_shuffle_ps(r, r, 0xFF); for (int h = 0; h < 2; h++) { const u32 a = h ? 208 : 144; to[2 * h + k] = no_minus(_mm256_fmadd_ps(lanes(a + 48), w, _mm256_fmadd_ps(lanes(a + 32), z, _mm256_fmadd_ps(lanes(a + 16), y, _mm256_mul_ps(lanes(a), x))))); } } };
    constexpr u32 bad = _MM_EXCEPT_INVALID | _MM_EXCEPT_OVERFLOW; product(); if (_mm_getcsr() & bad) [[unlikely]] { _mm_setcsr(spu::kSpuMxcsr); product(); if (_mm_getcsr() & bad) return false; } if (wild(i(to[0])) || wild(i(to[1])) || wild(i(to[2])) || wild(i(to[3]))) return false;
    order(c, ls, 0x40, 0x44D8, sp + 32, ea, 0x40, 3); wait(c, 8); for (int k = 0; k < 4; k++) save(ls + (b + (k < 2 ? kForShaders : kForTriangles)) + 32 * (k & 1), be(i(to[k])));
    const u32 turned = ls[sp + 215] >> 7, step = (shade >> 23 & 255) >= 127 ? 15 : (u32)(std::fabs(std::bit_cast<float>(shade)) * 16), level = u(ls + (view + 4 * step + kShades)) ^ (std::bit_cast<float>(shade) < 0 ? 0x1111 : 0); j.put(kTurned, same(turned << 24)); st32(ls + b + kBlend, 0);
    u32 w[] = { 0x4183C, turned, 0x41D7C, u(ls + b + kShade) | level << 16, 0xC0330, 0x207, 2u * ls[sp + 204], 0xFF, 0x441EFC, 0 }; u8* p = ls + at; for (u32 x : w) st32(p, x), p += 4; memcpy(p, ls + b + kForShaders, 64); p += 64; st32(p, 0x141EFC); st32(p + 4, 4); memcpy(p + 8, ls + sp + 32, 16);
    j.put(kBuffer, _mm_insert_epi32(buffer, (int)(at + 128), 1)); r86 = spu::load(ls, sp + 192); r87 = _mm_add_epi32(r1, same(32)); return true;
}
// After a draw (67F8): every texture unit of the vertex program that was in use (a bit each, 1 to 15) is told to look at its data anew; then none is in use
static u32 units(Spu& c, u8* ls) {
    Job j{ c, ls, c.bias, seen() }; const u32 b = c.bias, bits = word(j.get(kStateKnown)) & 0xFFFE, sp = word(c.r[1]); const V buffer = j.get(kBuffer); const u32 at = pick(buffer, 2), bytes = 8 * (u32)std::popcount(bits); if (b + kGlobalsEnd > 0x40000 || sp > 0x40000 - 32 || at & 3 || (bits && at + bytes > pick(buffer, 1)) || at + bytes > 0x40000) return 0;
    u8* p = ls + at; for (u32 m = bits; m; m &= m - 1, p += 8) { st32(p, 0x41740 + 4 * (u32)std::countr_zero(m)); st32(p + 4, 2); }
    spu::store(ls, sp + 16, c.r[0]); if (bits) j.put(kBuffer, _mm_insert_epi32(buffer, (int)(at + bytes), 1)); j.put(kStateKnown, _mm_setzero_si128()); return spu::go(c.r[0]);
}
// Words from one place of local store to the end of the command buffer, `n` of them; the loops do one after the other and write the end down each time. `to` is that end (its other words are what the loop leaves there)
static bool words(u8* ls, u32 b, u32 from, V& to, u32 n) {
    const V buffer = spu::load(ls, b + kBuffer); const u32 at = pick(buffer, 2); if (!n || word(to) != at || (at | from) & 3 || from + 4 * n > 0x40000 || at + 4 * n > 0x40000 || (from < at + 4 * n && at < from + 4 * n) || (at < b + kBuffer + 16 && at + 4 * n > b + kBuffer) || b + kBuffer + 16 > 0x40000) return false;
    memcpy(ls + at, ls + from, 4 * n); const V now = _mm_insert_epi32(buffer, (int)(at + 4 * n), 1); spu::store(ls, b + kBuffer, now); to = _mm_add_epi32(_mm_shuffle_epi32(buffer, 0x4E), same(4)); to = _mm_insert_epi32(to, (int)(at + 4 * n), 3); return true;
}
static void words_to(u8* ls, u32 b, V& from, V& to, V end) { const u32 n = (word(end) - word(from)) / 4 - 1; if ((word(end) ^ word(from)) & 3 || n > 64) return; if (words(ls, b, word(from), to, n)) from = _mm_add_epi32(from, same(4 * n)); }
static void words_four(u8* ls, u32 b, V& from, V& done, V& to) { const u32 n = 3 - word(done); if (n > 3) return; if (words(ls, b, word(from), to, n)) { from = _mm_add_epi32(from, same(4 * n)); done = _mm_add_epi32(done, same(n)); } }
static void words_counted(u8* ls, u32 b, V& to, V& done, V& from, V count) { const u32 n = word(count) - word(done) - 1; if (n > 64) return; if (words(ls, b, word(from) - 4, to, n)) { from = _mm_add_epi32(from, same(4 * n)); done = _mm_add_epi32(done, same(n)); } }
static const bool on = [] { if (native_wanted("01")) { spu_draw = draw; spu_units = units; spu_words_to = words_to; spu_words_four = words_four; spu_words = words_counted; spu_instance = instance; } return true; }();
}
