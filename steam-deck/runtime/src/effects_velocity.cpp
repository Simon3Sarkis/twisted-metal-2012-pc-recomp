// 23: how far every pixel has moved since the last picture, native. Takes the 1280x704 depth picture (24 bits depth, 8 bits object) and writes velocity over it,
// and copies the same part of the colour picture to where the motion blur reads it.
// cache 0: colour, its copy, depth, velocity (addresses); pitch in bytes, width / 4 and height of the part. user: which part, x and y.
// cache 1 (numbers are byte offsets): 0 viewport x, y, w, h; 10 view ray of its corner, 20 of the lower left, 30 of the upper right corner; 40 camera;
//   50, 54 depth = 1 / (d * [50] + [54]); 58 pixels to blur; 5C what moves less stays sharp; 60 longest blur; 64, 68 where blur by distance is full and begins; 70, 6C the same up close
// cache 2: 128 matrices by object (its lowest bit is not part of the number), from the world to the last picture
// For pixel (x + .5, y + .5): Z = depth;  P = camera + Z * ray;  q = M[object] * P;  v = (q.xy / q.w in pixels - pixel) * [58];  l = |v|
//   dead = object ? min(l, [5C]) : 0;  v -= v * dead / l;  rest = l - dead;  if (rest > [60]) v and rest *= [60] / l
// Four bytes: v.x * 4 and v.y * 4 (signed), rest * 8, 256 * clamp(max((Z - [68]) / ([64] - [68]), (Z - [6C]) / ([70] - [6C])))
#include "effects_simd.h"
namespace tmx {
using namespace fx;
namespace {
struct Moving { F depth_scale, depth_offset, size, dead, longest, cx, cy, cz, half_w, half_h, mid_x, mid_y, far_scale, far_offset, near_scale, near_offset; const float* matrix; };
template <class O> TM_INLINE F over4(F X, F Y, F Z, F mx, F my, F mz, F mw) { return O::fma(Z, mz, O::fma(Y, my, O::fma(X, mx, mw))); }
template <class O> __declspec(noinline) void velocity(const Moving& q, const u8* from, u8* to, u32 w, const float* rx, const float* ry, const float* rz, const float* px, F py) {
    const F zero = _mm256_setzero_ps(), most32 = f(all(0x41FFFFFFu)), most1 = f(all(0x3F7FFFFFu));
    for (u32 x = 0; x < w; x += 8) {
        I v = be(load(from + 4 * x)), id = _mm256_and_si256(v, all(0xFEu)); F d = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srli_epi32(v, 8)), all(0x1p-24f)), z = recip(O::fma(d, q.depth_scale, q.depth_offset));
        F X = O::fma(z, _mm256_load_ps(rx + x), q.cx), Y = O::fma(z, _mm256_load_ps(ry + x), q.cy), Z = O::fma(z, _mm256_load_ps(rz + x), q.cz), a, b, e;
        if (u32 k = (u32)_mm256_cvtsi256_si32(id); _mm256_movemask_epi8(_mm256_cmpeq_epi32(id, all(k))) == -1) { const float* m = q.matrix + k * 8; auto s = [m](int n) { return _mm256_broadcast_ss(m + n); }; a = over4<O>(X, Y, Z, s(0), s(4), s(8), s(12)); b = over4<O>(X, Y, Z, s(1), s(5), s(9), s(13)); e = over4<O>(X, Y, Z, s(3), s(7), s(11), s(15)); }
        else { // pixels of several objects: the matrices' rows side by side, turned into columns
            alignas(32) u32 n[8]; _mm256_store_si256((I*)n, id); F A[4], B[4], W[4];
            for (int r = 0; r < 4; r++) { auto two = [&](int l) { return _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_load_ps(q.matrix + n[l] * 8 + 4 * r)), _mm_load_ps(q.matrix + n[l + 4] * 8 + 4 * r), 1); }; F m0 = two(0), m1 = two(1), m2 = two(2), m3 = two(3), l01 = _mm256_unpacklo_ps(m0, m1), l23 = _mm256_unpacklo_ps(m2, m3); A[r] = _mm256_shuffle_ps(l01, l23, 0x44); B[r] = _mm256_shuffle_ps(l01, l23, 0xEE); W[r] = _mm256_shuffle_ps(_mm256_unpackhi_ps(m0, m1), _mm256_unpackhi_ps(m2, m3), 0xEE); }
            a = over4<O>(X, Y, Z, A[0], A[1], A[2], A[3]); b = over4<O>(X, Y, Z, B[0], B[1], B[2], B[3]); e = over4<O>(X, Y, Z, W[0], W[1], W[2], W[3]);
        }
        F r = recip(e), vx = O::mul(O::sub(O::fma(O::mul(a, r), q.half_w, q.mid_x), _mm256_load_ps(px + x)), q.size), vy = O::mul(O::sub(O::fma(O::mul(b, r), q.half_h, q.mid_y), py), q.size);
        F ll = O::fma(vy, vy, O::mul(vx, vx)), over = and_(rsqrt(ll), O::gt(ll, zero)), l = O::mul(ll, over), dead = O::min(l, f(_mm256_andnot_si256(_mm256_cmpeq_epi32(id, _mm256_setzero_si256()), i(q.dead)))), part = O::mul(dead, over), rest = O::sub(l, dead);
        F keep = sel(all(1.0f), O::mul(over, q.longest), O::gt(rest, q.longest)); vx = O::mul(O::fnms(vx, part, vx), keep); vy = O::mul(O::fnms(vy, part, vy), keep); rest = O::mul(rest, keep);
        F blur = O::max(O::fma(z, q.far_scale, q.far_offset), O::fma(z, q.near_scale, q.near_offset));
        auto top = [&](F y) { return _mm256_cvttps_epi32(_mm256_mul_ps(O::max(O::min(y, most32), all(-32.0f)), all(0x1p26f))); }; auto up = [&](F y, F most, float s) { return _mm256_cvttps_epi32(_mm256_mul_ps(O::max0(O::min(y, most)), all(s))); };    // the highest byte of the SPU's conversion to 32 bits
        I out = _mm256_or_si256(_mm256_or_si256(_mm256_srli_epi32(top(vx), 24), _mm256_and_si256(_mm256_srli_epi32(top(vy), 16), all(0xFF00u))), _mm256_or_si256(_mm256_slli_epi32(up(rest, most32, 8.0f), 16), _mm256_slli_epi32(up(blur, most1, 256.0f), 24))); save(to + 4 * x, out);
    }
}
}
SPU_NATIVE(p23, "23_job_E39E80", 0x55B2C5F2D1B1F985) {
    JobIn j(c, ls); const u8 *q = j.cache[0], *p = j.cache[1]; u32 pitch = u(q + 16), w = u(q + 20) * 4, h = u(q + 24), left = u(j.user) * w, top = u(j.user + 4) * h, at = (u(p + 4) + top) * pitch + (u(p) + left) * 4, colour = u(q) + at, copy = u(q + 4) + at, depth = u(q + 8) + at, target = u(q + 12) + at;
    if (!w || w & 7 || w > 1280 || !h || h > 4096 || pitch > 0x10000 || u(p) >= 1 << 24 || u(p + 4) >= 1 << 24 || u(p + 8) >= 1 << 24 || u(p + 12) >= 1 << 24 || left >= 1 << 24 || top >= 1 << 24) return false; for (u32 ea : { colour, copy, depth, target }) if (!in_memory(ea, pitch, h, w * 4)) return false;
    _mm_setcsr(spu::kSpuMxcsr); float* work = workspace(); float *matrix = work, *px = work + 2048, *ray = px + 1280; F none = _mm256_setzero_ps(); auto n = [p](u32 o) { return all(fl(p + o)); }; auto number = [p](u32 o) { return all((float)(s32)u(p + o)); }; auto minus = [](F x) { return _mm256_xor_ps(x, all(-0.0f)); };
    bool odd[128] = {}, some_odd = false; // matrices with a number the host takes for infinite or none: a row that uses one is done with Exact
    for (u32 k = 0; k < 2048; k += 8) { I v = be(load(j.cache[2] + 4 * k)); _mm256_store_ps(matrix + k, f(v)); if (wild(v)) odd[k / 16] = some_odd = true; }
    using X = Exact; F W = number(8), H = number(12), x0 = number(0), y0 = number(4), far_ = X::sub(n(0x64), n(0x68)), near_ = X::sub(n(0x70), n(0x6C)), one = all(1.0f);
    Moving m{ n(0x50), n(0x54), n(0x58), n(0x5C), n(0x60), n(0x40), n(0x44), n(0x48), X::mul(W, all(0.5f)), X::mul(H, all(-0.5f)), none, none, over_exact(one, far_), over_exact(minus(n(0x68)), far_), over_exact(one, near_), over_exact(minus(n(0x6C)), near_), matrix };
    m.mid_x = X::add(x0, m.half_w); m.mid_y = X::sub(y0, m.half_h); bool exact = false; for (const F* y = &m.depth_scale; y <= &m.near_offset; y++) exact |= wild(i(*y));
    F step = _mm256_setr_ps(0.5f, 1.5f, 2.5f, 3.5f, 0.5f, 1.5f, 2.5f, 3.5f), xs = X::add(all((float)(s32)left), step), y = X::add(all((float)(s32)top), all(0.5f)), dx[3], dy[3], start[3]; // xs: the first four pixels, twice
    for (int k = 0; k < 3; k++) { F corner = n(0x10 + 4 * k); dx[k] = over(X::sub(n(0x30 + 4 * k), corner), W, almost_one()); dy[k] = over(X::sub(n(0x20 + 4 * k), corner), H, almost_one()); start[k] = X::fma(dy[k], y, X::fma(dx[k], xs, corner)); for (F v : { dx[k], dy[k], start[k] }) exact |= wild(i(v)); }
    F X4 = X::add(x0, xs), py = X::add(y0, y); for (u32 x = 0; x < w; x += 4) { _mm_store_ps(px + x, _mm256_castps256_ps128(X4)); X4 = X::add(X4, all(4.0f)); }
    F dxy = _mm256_insertf128_ps(dx[0], _mm256_castps256_ps128(dx[1]), 1);
    for (u32 row_ = 0; row_ < h; row_++) {
        auto run = [&]<class O>(O) { // the rays are added up along the row and down the part, so rounding adds up as in the program
            F xy = _mm256_insertf128_ps(start[0], _mm256_castps256_ps128(start[1]), 1), z = start[2]; for (u32 x = 0; x < w; x += 4) { _mm_store_ps(ray + x, _mm256_castps256_ps128(xy)); _mm_store_ps(ray + 1280 + x, _mm256_extractf128_ps(xy, 1)); _mm_store_ps(ray + 2560 + x, _mm256_castps256_ps128(z)); xy = O::fma(dxy, all(4.0f), xy); z = O::fma(dx[2], all(4.0f), z); }
            velocity<O>(m, rt::g + depth + pitch * row_, rt::g + target + pitch * row_, w, ray, ray + 1280, ray + 2560, px, py); };
        alignas(64) u8 kept[1280 * 4]; memcpy(kept, rt::g + depth + pitch * row_, w * 4); // depth and velocity are the same picture
        bool slow = exact; if (some_odd) for (u32 x = 0; x < w; x++) slow |= odd[kept[4 * x + 3] >> 1];
        if (row(slow, [&] { run(Fast{}); }, [&] { memcpy(rt::g + depth + pitch * row_, kept, w * 4); run(Exact{}); })) for (int k = 0; k < 3; k++) exact |= wild(i(start[k]));
        memcpy(rt::g + copy + pitch * row_, rt::g + colour + pitch * row_, w * 4); for (int k = 0; k < 3; k++) { start[k] = X::add(dy[k], start[k]); exact |= wild(i(start[k])); } py = X::add(py, all(1.0f));
    }
    return true;
}
}
