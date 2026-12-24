// Ambient occlusion of the game (three SPU programs), native. All pictures are 640x352 floats, the console's byte order.
// 22: linear depth at half size. 33: occlusion from 16 pairs of samples around every pixel. 32: two rounds of a blur that stops at depth edges.
#include "effects_simd.h"
namespace tmx {
using namespace fx;

// ---- 22: depth. cache 0: source pitch in bytes, width / 4 and height of the source part, scale, offset. user: source (24 bits depth, 8 bits object), target
// out = 1 / (max of 2x2 depths / 2^24 * scale + offset), one Newton step after the estimate; the target's rows are half as far apart as the source's
template <class O> static __declspec(noinline) void half_depth(const u8* a, const u8* b, u8* to, u32 n, F scale, F offset) {
    const F almost = f(all(0x3F800001u));                                   // the program's 1.0000001 in its Newton steps
    for (u32 x = 0; x < n; x += 8, a += 64, b += 64, to += 32) {
        I p = _mm256_max_epu32(be(load(a)), be(load(b))), q = _mm256_max_epu32(be(load(a + 32)), be(load(b + 32)));
        I even = _mm256_permute4x64_epi64(i(_mm256_shuffle_ps(f(p), f(q), 0x88)), 0xD8), odd = _mm256_permute4x64_epi64(i(_mm256_shuffle_ps(f(p), f(q), 0xDD)), 0xD8);
        F z = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srli_epi32(_mm256_max_epu32(even, odd), 8)), all(0x1p-24f)), v = O::fma(z, scale, offset), r = recip(v);
        save(to, be(i(plus_zero(O::fma(O::fnms(v, r, almost), r, r)))));
    }
}
SPU_NATIVE(p22, "22_job_E37E80", 0xA1ABF5D5912D7128) {
    JobIn j(c, ls); const u8* q = j.cache[0]; u32 pitch = u(q), w = u(q + 4) * 4, h = u(q + 8), from = u(j.user), to = u(j.user + 4); float scale = fl(q + 12), offset = fl(q + 16);
    if (!w || w > 4096 || w & 15 || h & 1 || pitch & 31 || !in_memory(from, pitch, h, w * 4) || !in_memory(to, pitch / 2, h / 2, w * 2)) return false; bool exact = wild(scale) || wild(offset); F s = all(scale), o = all(offset);
    for (u32 y = 0; y < h; y += 2) { const u8* a = rt::g + from + pitch * y; u8* t = rt::g + to + pitch / 2 * (y / 2); row(exact, [&] { half_depth<Fast>(a, a + pitch, t, w / 2, s, o); }, [&] { half_depth<Exact>(a, a + pitch, t, w / 2, s, o); }); }
    return true;
}

// ---- 33: occlusion. cache 0: width, height of the part, radius, depth range, -, pitch in pixels, strength. cache 1: for each of 4x4 pixels 16 samples: dx, dy, dz, 1/thickness
// (four tables of 4 rows x 16 samples x 4 pixels; row y of the part takes table row (y + 2) & 3). user: depth picture, target, edges of the picture this part touches (1 top, 2 bottom, 4 left, 8 right;
// left and right at once does not happen and is left to the translated program)
// For a pixel of depth d < 1: s = radius * d, r = 1 / (range * s); each sample k looks at the two pixels at +(dx, dy) and -(dx, dy):
//   front = dz * s + d, back = -dz * s + d;  one(p, plane) = p > plane ? 2 : clamp((d - p) * r * t - 1, 0, 1);  sum += one(p+, front), sum += one(p-, back)
// out = sum * strength / 32 + 1 - strength;  1 where d >= 1 (sky)
constexpr u32 kApron = 64, kReach = 62;
struct Occlusion { const u8* table; F radius, range, scale, base; };
template <class O> static __declspec(noinline) void occlusion(const float* const* rows, const Occlusion& q, const u8* table, u8* to, u32 w) { // rows[-62..62], pixel 0 at [kApron]
    alignas(32) float d[512], s[512], r[512], sum[512]; const float* centre = rows[0] + kApron; const F almost = f(all(0x3F800001u)), one = all(1.0f), two = all(2.0f); bool any = false;
    for (u32 x = 0; x < w; x += 8) {
        F z = _mm256_loadu_ps(centre + x), a = O::mul(q.radius, z), b = O::mul(q.range, a), e = recip(b); any |= _mm256_movemask_ps(O::gt(one, z)) != 0;
        _mm256_store_ps(d + x, z); _mm256_store_ps(s + x, a); _mm256_store_ps(r + x, O::fma(O::fnms(b, e, almost), e, e)); _mm256_store_ps(sum + x, _mm256_setzero_ps());
    }
    if (!any) { for (u32 x = 0; x < w; x += 8) save(to + 4 * x, be(i(one))); return; }
    for (u32 k = 0; k < 256; k += 16) {
        const float *p[4], *m[4]; for (u32 l = 0; l < 4; l++) { s32 dx = (s32)u(table + k + 4 * l), dy = (s32)u(table + 0x400 + k + 4 * l); p[l] = rows[dy] + kApron + dx; m[l] = rows[-dy] + kApron - dx; }
        auto four = [&](u32 at) { return f(be(_mm256_broadcastsi128_si256(_mm_loadu_si128((const V*)(table + at + k))))); }; F dz = four(0x800), t = four(0xC00), minus = _mm256_xor_ps(dz, all(-0.0f));
        for (u32 x = 0; x < w; x += 8) {                                    // pixel x + l takes the samples of column l, so whole vectors can be loaded and mixed
            auto mix = [x](const float* const* a) { return _mm256_blend_ps(_mm256_blend_ps(_mm256_loadu_ps(a[0] + x), _mm256_loadu_ps(a[1] + x), 0x22), _mm256_blend_ps(_mm256_loadu_ps(a[2] + x), _mm256_loadu_ps(a[3] + x), 0x88), 0xCC); };
            F z = _mm256_load_ps(d + x), sz = _mm256_load_ps(s + x), sharp = O::mul(_mm256_load_ps(r + x), t), u = _mm256_load_ps(sum + x), a = mix(p), b = mix(m);
            auto part = [&](F depth, F plane) { F v = O::min1(O::max0(O::fms(O::sub(z, depth), sharp, one))); return sel(v, two, O::gt(_mm256_setzero_ps(), O::sub(plane, depth))); };
            _mm256_store_ps(sum + x, O::add(O::add(u, part(a, O::fma(dz, sz, z))), part(b, O::fma(minus, sz, z))));
        }
    }
    for (u32 x = 0; x < w; x += 8) save(to + 4 * x, be(i(plus_zero(sel(one, O::fma(_mm256_load_ps(sum + x), q.scale, q.base), O::gt(one, _mm256_load_ps(d + x)))))));
}
SPU_NATIVE(p33, "33_job_E57A80", 0xA1FFA591968F0542) {
    JobIn j(c, ls); const u8 *q = j.cache[0], *table = j.cache[1]; u32 w = u(q), h = u(q + 4), pitch = u(q + 20) * 4, from = u(j.user), to = u(j.user + 4), edges = u(j.user + 8), wide = kApron + w + kApron + 16;
    if (!w || w & 15 || w > 512 || !h || h > 512 || (h + 2 * kReach) * wide > kWork - 16 || pitch & 15 || from < 0x100000 || (edges & 12) == 12 || !in_memory(from, pitch, h + kReach, w * 4 + 0x100) || !in_memory(to, pitch, h, w * 4)) return false;
    bool exact = wild(fl(q + 8)) || wild(fl(q + 12)) || wild(fl(q + 24)); for (u32 k = 0; k < 0x400; k += 4) { s32 dx = (s32)u(table + k), dy = (s32)u(table + 0x400 + k); if (dx < -64 || dx > 64 || dy < -(s32)kReach || dy > (s32)kReach || u(table + 0x400 + k) == 0x80000000) return false; exact |= wild(fl(table + 0x800 + k)) || wild(fl(table + 0xC00 + k)); }
    const float* rows[512 + 2 * kReach]; float* at = workspace() + 16; F bad = _mm256_setzero_ps();
    for (u32 y = 0; y < h + 2 * kReach; y++) {                              // the part with 64 pixels around it; beyond the edge of the picture its last pixel or row again
        if (y < kReach && edges & 1) continue; if (y >= h + kReach && edges & 2) { rows[y] = rows[h + kReach - 1]; continue; }
        const u8* a = rt::g + from + (s32)pitch * ((s32)y - (s32)kReach) - 4 * kApron; for (u32 x = 0; x < w + 2 * kApron; x += 8) _mm256_storeu_ps(at + x, f(be(load(a + 4 * x))));
        if (edges & 4) for (u32 x = 0; x < kApron; x += 8) _mm256_storeu_ps(at + x, all(at[kApron])); if (edges & 8) for (u32 x = 0; x < kApron; x += 8) _mm256_storeu_ps(at + kApron + w + x, all(at[kApron + w - 1]));
        for (u32 x = 0; x < w + 2 * kApron; x += 8) { I v = _mm256_and_si256(i(_mm256_loadu_ps(at + x)), all(0x7F800000u)); bad = or_(bad, f(_mm256_cmpeq_epi32(v, all(0x7F800000u)))); } rows[y] = at; at += wide;
    }
    if (edges & 1) for (u32 y = 0; y < kReach; y++) rows[y] = rows[kReach]; exact |= _mm256_movemask_ps(bad) != 0;
    _mm_setcsr(spu::kSpuMxcsr); F strength = all(fl(q + 24)); Occlusion o{ table, all(fl(q + 8)), all(fl(q + 12)), Exact::mul(strength, all(1 / 32.0f)), Exact::sub(all(1.0f), strength) };
    for (u32 y = 0; y < h; y++) { const float* const* r = rows + kReach + y; const u8* t = table + ((kReach + y & 3) << 8); u8* out = rt::g + to + pitch * y; row(exact, [&] { occlusion<Fast>(r, o, t, out, w); }, [&] { occlusion<Exact>(r, o, t, out, w); }); }
    return true;
}

// ---- 32: blur across, then down. Input list: h + 4 rows of occlusion, then h + 4 of depth, each w + 8 pixels. cache 0: width, height, pitch in pixels, K, C.
// user: target, edges as above (only left and right matter here, the list repeats the rows)
// Five pixels -2..2 with depths z and values a; n = (K z0)^2, steps D1 = z-1 - z-2, D2 = z0 - z-1, D3 = z1 - z0, D4 = z2 - z1.
//   near(i): min(zi, z0) > 0.99 max(zi, z0);  line(p, q): (p q + n)^2 > (p^2 + n)(q^2 + n) C^2   (the two steps go the same way: a sloping surface)
//   w-2 = near(-2) | line(D1, D2) ? 1 : 0;  w-1 = near(-1) | line(D1, D2) | line(D2, D3) ? 2 : 0;  w1 = near(1) | line(D3, D4) | line(D2, D3) ? 2 : 0;  w2 = near(2) | line(D3, D4) ? 1 : 0
//   out = (2 a0 + sum wi ai) * estimate of 1 / (2 + sum wi)
template <class O> static __declspec(noinline) void blur(const float* z, const float* a, s64 step, u32 n, F K, F CC, bool swap, u8* to) {
    const F near_ = f(all(0x3F7D70A4u)), one = all(1.0f), two = all(2.0f); // 0.99 as the program has it
    for (u32 x = 0; x < n; x += 8) {
        auto at = [&](const float* p, s64 k) { return _mm256_loadu_ps(p + x + k * step); }; F z0 = at(z, 0), l1 = at(z, -1), l2 = at(z, -2), r1 = at(z, 1), r2 = at(z, 2), kz = O::mul(K, z0), m = O::mul(kz, kz);
        auto near = [&](F v) { F more = O::gt(v, z0); return O::gt(sel(v, z0, more), O::mul(sel(z0, v, more), near_)); };
        F D1 = O::sub(l1, l2), D2 = O::sub(z0, l1), D3 = O::sub(r1, z0), D4 = O::sub(r2, r1), q1 = O::fma(D1, D1, m), q2 = O::fma(D2, D2, m), q3 = O::fma(D3, D3, m), q4 = O::fma(D4, D4, m);
        auto line = [&](F p, F q, F pp, F qq) { F v = O::fma(p, q, m); return O::gt(O::mul(v, v), O::mul(O::mul(pp, qq), CC)); };
        F left = line(D1, D2, q1, q2), middle = line(D2, D3, q2, q3), right = line(D3, D4, q3, q4);
        F w0 = and_(one, or_(near(l2), left)), w1 = and_(two, or_(or_(near(l1), left), middle)), w3 = and_(two, or_(or_(near(r1), right), middle)), w4 = and_(one, or_(near(r2), right));
        F sum = O::fma(w4, at(a, 2), O::fma(w3, at(a, 1), O::fma(w1, at(a, -1), O::fma(w0, at(a, -2), O::mul(at(a, 0), two))))), weight = O::add(O::add(O::add(O::add(two, w0), w1), w3), w4);
        F v = plus_zero(O::mul(sum, recip(weight))); save(to + 4 * x, swap ? be(i(v)) : i(v));
    }
}
SPU_NATIVE(p32, "32_job_E55800", 0x7854648684A93A56) {
    JobIn j(c, ls); const u8* q = j.cache[0]; u32 w = u(q), h = u(q + 4), pitch = u(q + 8) * 4, to = u(j.user), edges = u(j.user + 4), wide = w + 8, n = h + 4;
    if (!w || w & 7 || w > 1024 || !h || (size_t)3 * wide * n > kWork || (j.io - ls) + 8ull * wide * n > 0x40000 || !in_memory(to, pitch, h, w * 4)) return false; float *work = workspace(), *a = work, *z = a + wide * n, *b = z + wide * n; F bad = _mm256_setzero_ps();
    for (u32 k = 0; k < 2 * wide * n; k += 8) { I v = be(load(j.io + 4 * k)); _mm256_store_ps(work + k, f(v)); bad = or_(bad, f(_mm256_cmpeq_epi32(_mm256_and_si256(v, all(0x7F800000u)), all(0x7F800000u)))); }
    float* p = a; for (u32 y = 0; y < 2 * n; y++, p += wide) if (edges & 4) memcpy(p, p + 4, 16); else if (edges & 8) memcpy(p + w + 4, p + w, 16);    // beyond the edge the last four pixels again, in the same order
    _mm_setcsr(spu::kSpuMxcsr); F K = all(fl(q + 12)), C = all(fl(q + 16)), CC = Exact::mul(C, C); bool exact = _mm256_movemask_ps(bad) || wild(fl(q + 12)) || wild(fl(q + 16)) || wild(i(CC));
    bool odd = false; for (u32 y = 0; y < n; y++) { u32 k = y * wide + 4; odd |= row(exact, [&] { blur<Fast>(z + k, a + k, 1, w, K, CC, false, (u8*)(b + k)); }, [&] { blur<Exact>(z + k, a + k, 1, w, K, CC, false, (u8*)(b + k)); }); }
    exact |= odd;                                                           // Exact may have left numbers in b that Fast cannot read
    for (u32 y = 0; y < h; y++) { u32 k = (y + 2) * wide + 4; u8* t = rt::g + to + pitch * y; row(exact, [&] { blur<Fast>(z + k, b + k, wide, w, K, CC, true, t); }, [&] { blur<Exact>(z + k, b + k, wide, w, K, CC, true, t); }); }
    return true;
}
}
