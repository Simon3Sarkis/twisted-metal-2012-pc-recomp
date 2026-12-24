// 34: the last step before anti-aliasing, native: adds the half-size glow to the 1280x704 picture, then film curve, saturation, tint, darker corners and the display's curve.
// Both pictures hold light as M, r, g, b with light = rgb * M; the result is 0, r, g, b.
// cache 0: 4096 bytes, the display's curve. cache 1: width / 4 and height of the part, pitch, strength of the glow, white W, A, B, C, D, E, F, tint r, g, b, saturation. cache 2: colour of the corners.
// user: the picture, edges of it this part touches (1 top, 2 bottom, 4 left, 8 right), the glow (one row up and four pixels to the left), x and y of the part's first and last corner (-1..1)
//   glow = the four nearest pixels, 9 3 3 1 / 16;  c = (light + glow * strength) / 16, light and glow as rgb / 256 * M
//   curve(c) = (c (A c + C B) + D E) / (c (A c + B) + D F) - E / F;  c = curve(c) / curve(W);  grey = .2126 r + .7152 g + .0722 b;  c = grey + (c - grey) * saturation
//   c *= tint;  v = min(x^2 + y^2, 1);  c += (corner - c) * v;  out = table[c * 4096]
#include "effects_simd.h"
namespace tmx {
using namespace fx;
namespace {
struct Tone { F glow, A, B, CB, DE, DF, EF, over_white, saturation, tint[3], corner[3]; const u8* table; };
template <class O> __declspec(noinline) void tone(const Tone& q, const u8* from, u8* to, u32 w, const s32* near_, const s32* far_, u32 stride, const float* x2, F yy) {
    const F most = f(all(0x3F7FFFFFu));
    for (u32 x = 0; x < w; x += 8) {
        I v = load(from + 4 * x), M = _mm256_and_si256(v, all(255u)); F c[3]; F xs = _mm256_load_ps(x2 + x), corner = O::min1(O::fma(xs, xs, yy)); alignas(32) u32 at[3][8];
        for (int k = 0; k < 3; k++) {
            I n = load(near_ + k * stride + x), s = _mm256_add_epi32(_mm256_add_epi32(n, _mm256_slli_epi32(n, 1)), load(far_ + k * stride + x)); F full = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_madd_epi16(M, _mm256_and_si256(_mm256_srli_epi32(v, 8 + 8 * k), all(255u)))), all(0x1p-12f));
            F y = O::fma(_mm256_mul_ps(_mm256_cvtepi32_ps(s), all(0x1p-16f)), q.glow, full); c[k] = O::mul(O::sub(O::mul(O::fma(O::fma(q.A, y, q.CB), y, q.DE), recip(O::fma(O::fma(q.A, y, q.B), y, q.DF))), q.EF), q.over_white);
        }
        F grey = O::fma(c[2], f(all(0x3D93DD98u)), O::fma(c[1], f(all(0x3F371759u)), O::mul(c[0], f(all(0x3E59B3D0u)))));
        for (int k = 0; k < 3; k++) { F y = O::mul(O::fma(O::sub(c[k], grey), q.saturation, grey), q.tint[k]); y = O::fma(O::sub(q.corner[k], y), corner, y); _mm256_store_si256((I*)at[k], _mm256_cvttps_epi32(_mm256_mul_ps(O::max0(O::min(y, most)), all(4096.0f)))); }
        for (int l = 0; l < 8; l++) { u32 out = (u32)q.table[at[0][l]] << 8 | (u32)q.table[at[1][l]] << 16 | (u32)q.table[at[2][l]] << 24; memcpy(to + 4 * (x + l), &out, 4); }
    }
}
}
SPU_NATIVE(p34, "34_job_E5A680", 0x8623383D0E424F39) {
    JobIn j(c, ls); const u8 *q = j.cache[1], *t = j.user; u32 w = u(q) * 4, h = u(q + 4), pitch = u(q + 8), picture = u(t), edges = u(t + 4), glow = u(t + 8);
    if (!w || w & 15 || w > 1280 || !h || h & 1 || h > 4096 || pitch & 31 || pitch > 0x10000 || !in_memory(picture, pitch, h, w * 4) || !in_memory(glow, pitch / 2, h / 2 + 2, w * 2 + 32)) return false;
    _mm_setcsr(spu::kSpuMxcsr); using X = Exact; auto n = [](const u8* p) { return all(fl(p)); }; F W = n(q + 16), A = n(q + 20), B = n(q + 24), C = n(q + 28), D = n(q + 32), E = n(q + 36), F_ = n(q + 40), one = almost_one();
    Tone o{ n(q + 12), A, B, X::mul(C, B), X::mul(D, E), X::mul(F_, D), over(E, F_, one), A, n(q + 56), { n(q + 44), n(q + 48), n(q + 52) }, { n(j.cache[2]), n(j.cache[2] + 4), n(j.cache[2] + 8) }, j.cache[0] };
    F white = X::fms(X::fma(W, X::fma(A, W, o.CB), o.DE), recip(X::fma(W, X::fma(A, W, B), o.DF)), o.EF), r = recip(white); o.over_white = X::fma(X::fnms(white, r, one), r, r);
    F x0 = n(t + 12), y0 = n(t + 16), dx = over_exact(X::sub(n(t + 20), x0), all((float)(w / 4))), dy = over_exact(X::sub(n(t + 24), y0), all((float)h)), two = X::mul(dy, all(2.0f)), y1 = X::fma(two, all(0.5f), y0); bool exact = false; for (const F* y = &o.glow; y <= &o.corner[2]; y++) exact |= wild(i(*y));
    float* xs = workspace(); s32* lines = (s32*)xs + 1280; constexpr u32 stride = 1296; F x4 = X::fma(dx, _mm256_setr_ps(0, .25f, .5f, .75f, 0, .25f, .5f, .75f), x0); for (u32 x = 0; x < w; x += 4) { _mm_store_ps(xs + x, _mm256_castps256_ps128(x4)); exact |= wild(i(x4)); x4 = X::add(x4, dx); }
    s32* line[3] = { lines, lines + 3 * stride, lines + 6 * stride }; auto fetch = [&](s32 k, s32* to) { widen(rt::g + glow + pitch / 2 * (u32)(k + 1), w, edges & 4, edges & 8, to, stride); }; fetch(edges & 1 ? 0 : -1, line[0]); fetch(0, line[1]);
    for (u32 k = 0; k < h; k += 2) {
        bool end = k + 2 == h && edges & 2; if (!end) fetch((s32)k / 2 + 1, line[2]);
        for (u32 l = 0; l < 2; l++) {
            F y = l ? y1 : y0, yy = X::mul(y, y); bool slow = exact || wild(i(yy)); u8* at = rt::g + picture + pitch * (k + l); const s32* other = l ? end ? line[1] : line[2] : line[0]; alignas(64) u8 out[1280 * 4]; // the picture is changed in place
            row(slow, [&] { tone<Fast>(o, at, out, w, line[1], other, stride, xs, yy); }, [&] { tone<Exact>(o, at, out, w, line[1], other, stride, xs, yy); }); memcpy(at, out, w * 4);
        }
        std::swap(line[0], line[1]); std::swap(line[1], line[2]); y0 = X::add(y0, two); y1 = X::add(y1, two);
    }
    return true;
}
}
