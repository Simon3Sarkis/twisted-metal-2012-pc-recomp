// The glow, native. It starts from a half-size picture of the bright parts (640x352), blurs it, halves it, blurs that ... down to 80x44, and adds the small ones up again:
// 11 blurs, 18 halves, 20 makes the lens reflections out of the 160x88 picture, 35 adds a picture to the one twice its size. All pictures are M, a, b, c (effects_simd.h, encode).
// Whole numbers do most of it exactly: M * byte has 16 bits, the horizontal weights are n / 256. Only the vertical blur rounds, so there the order of the sums is the program's.
#include "effects_simd.h"
namespace tmx {
using namespace fx;
// 11: blur with the weights 1 8 28 56 70 56 28 8 1 / 256 in both directions.
// user: source, target (addresses of the part), width of the picture in pixels, width / 4 and height of the part, edges (1 top, 2 bottom, 4 left, 8 right).
// Beyond the top and bottom edge the last row goes on. Beyond the left and right edge there is one more pixel like the last one and then black.
SPU_NATIVE(p11, "11_job_E15E00", 0xB04A3F8E1A03B8F8) {
    JobIn j(c, ls); const u8* t = j.user; u32 from = u(t), to = u(t + 4), pitch = u(t + 8) * 4, w = u(t + 12) * 4, h = u(t + 16), edges = u(t + 20), wide = w + 16, rows = h + 8;
    if (!w || w & 7 || w > 1280 || !h || 3 * wide * rows > kWork - 4096 || pitch & 15 || pitch > 0x10000 || from < 0x100000 || !in_memory(from - 4 * pitch - 16, pitch, rows, w * 4 + 32) || !in_memory(to, pitch, h, w * 4)) return false;
    _mm_setcsr(spu::kSpuMxcsr); float* plane = workspace(); u32 first = edges & 1 ? 4 : 0, last = edges & 2 ? h + 4 : rows; const F w0 = all(.2734375f), w1 = all(.21875f), w2 = all(.109375f), w3 = all(.03125f), w4 = all(.00390625f);
    alignas(32) float raw[1280 + 32];                                       // 8 pixels, then the part, then 8 pixels
    for (u32 y = first; y < last; y++) {
        const u8* s = rt::g + from + pitch * y - 4 * pitch;
        for (int k = 0; k < 3; k++) {
            _mm256_store_ps(raw, _mm256_setzero_ps()); _mm256_store_ps(raw + w + 8, _mm256_setzero_ps()); auto decode = [&](I v) { return _mm256_mul_ps(_mm256_cvtepi32_ps(light(v, _mm256_and_si256(v, all(255u)), k)), all(0x1p-8f)); };
            for (u32 x = 0; x < w; x += 8) _mm256_store_ps(raw + 8 + x, decode(load(s + 4 * x)));
            auto four = [&](const u8* p) { return _mm256_castps256_ps128(decode(_mm256_castsi128_si256(_mm_loadu_si128((const V*)p)))); };
            if (edges & 4) raw[7] = raw[8]; else _mm_store_ps(raw + 4, four(s - 16)); if (edges & 8) raw[w + 8] = raw[w + 7]; else _mm_store_ps(raw + w + 8, four(s + 4 * w));
            float* o = plane + (3 * y + k) * wide; const float* mid = raw + 8;
            for (u32 x = 0; x < w; x += 8) { auto two = [&](int d) { return _mm256_add_ps(_mm256_loadu_ps(mid + x - d), _mm256_loadu_ps(mid + x + d)); }; _mm256_storeu_ps(o + x, _mm256_fmadd_ps(two(4), w4, _mm256_fmadd_ps(two(3), w3, _mm256_fmadd_ps(two(2), w2, _mm256_fmadd_ps(two(1), w1, _mm256_mul_ps(_mm256_loadu_ps(mid + x), w0)))))); }
        }
    }
    for (u32 y = 0; y < h; y++) {
        const float* r[9]; for (u32 k = 0; k < 9; k++) r[k] = plane + 3 * wide * std::min(std::max(y + k, first), last - 1); u8* o = rt::g + to + pitch * y;
        for (u32 x = 0; x < w; x += 8) {
            F v[3]; for (u32 k = 0; k < 3; k++) { u32 a = k * wide + x; auto at = [&](int n) { return _mm256_loadu_ps(r[n] + a); }; auto two = [&](int d) { return _mm256_add_ps(at(4 - d), at(4 + d)); }; v[k] = _mm256_fmadd_ps(two(4), w4, _mm256_fmadd_ps(two(3), w3, _mm256_fmadd_ps(two(2), w2, _mm256_fmadd_ps(two(1), w1, _mm256_mul_ps(at(4), w0))))); }
            save(o + 4 * x, encode(v[0], v[1], v[2]));
        }
    }
    return true;
}
// 18: the average of 2x2 pixels. user: width / 4 and height of the source part, source, target, pitch of the source in bytes (the target's is half of it)
SPU_NATIVE(p18, "18_job_E2E600", 0xF9943EFAF9E63C49) {
    JobIn j(c, ls); const u8* t = j.user; u32 w = u(t) * 4, h = u(t + 4), from = u(t + 8), to = u(t + 12), pitch = u(t + 16);
    if (!w || w & 15 || w > 4096 || !h || h & 1 || h > 4096 || pitch & 31 || pitch > 0x10000 || !in_memory(from, pitch, h, w * 4) || !in_memory(to, pitch / 2, h / 2, w * 2)) return false; _mm_setcsr(spu::kSpuMxcsr);
    for (u32 y = 0; y < h; y += 2) {
        const u8 *a = rt::g + from + pitch * y, *b = a + pitch; u8* o = rt::g + to + pitch / 2 * (y / 2);
        for (u32 x = 0; x < w; x += 16) {
            I v[4] = { load(a + 4 * x), load(a + 4 * x + 32), load(b + 4 * x), load(b + 4 * x + 32) }, m[4]; for (int k = 0; k < 4; k++) m[k] = _mm256_and_si256(v[k], all(255u)); F s[3];
            for (int k = 0; k < 3; k++) { I l = _mm256_add_epi32(light(v[0], m[0], k), light(v[2], m[2], k)), r = _mm256_add_epi32(light(v[1], m[1], k), light(v[3], m[3], k)); s[k] = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_permute4x64_epi64(_mm256_hadd_epi32(l, r), 0xD8)), all(0x1p-10f)); }
            save(o + 2 * x, encode(s[0], s[1], s[2]));
        }
    }
    return true;
}
// 35: adds a picture to the one twice its size. A pixel gets (9 3 3 1) / 16 of its four nearest; the picture's first and last row only (3 1) / 16 of the
// two in the nearest row, a quarter of what they should (the game's own mistake, kept). user: width / 4 and height of the large part, large, small, pitch of the large one in bytes, edges as in 11
SPU_NATIVE(p35, "35_job_E5DC00", 0x56503F851156C458) {
    JobIn j(c, ls); const u8* t = j.user; u32 w = u(t) * 4, h = u(t + 4), large = u(t + 8), small_ = u(t + 12), pitch = u(t + 16), edges = u(t + 20);
    if (!w || w & 15 || w > 1280 || !h || h & 1 || h > 4096 || pitch & 31 || pitch > 0x10000 || small_ < 0x100000 || !in_memory(large, pitch, h, w * 4) || !in_memory(small_ - pitch / 2 - 16, pitch / 2, h / 2 + 2, w * 2 + 32)) return false; _mm_setcsr(spu::kSpuMxcsr);
    constexpr u32 stride = 1296; s32* lines = (s32*)workspace(); s32* line[3] = { lines, lines + 3 * stride, lines + 6 * stride }; auto fetch = [&](s32 k, s32* to) { widen(rt::g + small_ + (s32)(pitch / 2) * k - 16, w, edges & 4, edges & 8, to, stride); }; if (!(edges & 1)) fetch(-1, line[0]); fetch(0, line[1]);
    for (u32 y = 0; y < h; y += 2) {
        bool end = y + 2 == h && edges & 2; if (!end) fetch((s32)y / 2 + 1, line[2]);
        for (u32 l = 0; l < 2; l++) {
            bool rim = l ? end : !y && edges & 1; u8* o = rt::g + large + pitch * (y + l); const s32 *near_ = line[1], *far_ = l ? line[2] : line[0]; I three = all(rim ? 0u : ~0u);
            for (u32 x = 0; x < w; x += 8) {
                I v = load(o + 4 * x), m = _mm256_and_si256(v, all(255u)); F s[3];
                for (u32 k = 0; k < 3; k++) { I n = load(near_ + k * stride + x), a = _mm256_add_epi32(n, _mm256_and_si256(_mm256_add_epi32(_mm256_slli_epi32(n, 1), load(far_ + k * stride + x)), three)); s[k] = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_add_epi32(a, _mm256_slli_epi32(light(v, m, k), 4))), all(0x1p-12f)); }
                save(o + 4 * x, encode(s[0], s[1], s[2]));
            }
        }
        std::swap(line[0], line[1]); std::swap(line[1], line[2]);
    }
    return true;
}
// 20: lens reflections: the sum of eight copies of the picture, each turned by 180 degrees around the middle, scaled and tinted, without filtering; what lies outside is black.
// cache 0: eight times tint a, b, c and size. user: width, height, source, target, pitch in bytes, strength
//   first the picture gets darker to the outside: p *= max(0, 1 - (x^2 + y^2)^2), x and y from -1 to 1;  then out(x, y) = sum of tint[k] * strength * p(middle + trunc(-x * w / 2 / size[k]), middle + trunc(-y * h / 2 / size[k]))
SPU_NATIVE(p20, "20_job_E33500", 0x20E5861E66C08C2A) {
    JobIn j(c, ls); const u8 *t = j.user, *q = j.cache[0]; u32 w = u(t), h = u(t + 4), from = u(t + 8), to = u(t + 12), pitch = u(t + 16);
    if (!w || w & 7 || w > 1024 || !h || h > 1024 || w * h > 0xB000 || pitch & 15 || pitch > 0x10000 || !in_memory(from, pitch, h, w * 4) || !in_memory(to, pitch, h, w * 4)) return false;
    _mm_setcsr(spu::kSpuMxcsr); using X = Exact; const F one = all(1.0f), minus = all(-1.0f), count = _mm256_setr_ps(0, 1, 2, 3, 0, 1, 2, 3); F tint[8][3], sx[8], sy[8]; auto small_ = [](F x) { return std::abs(first(x)) < 0x1p20f; };
    F W = _mm256_cvtepi32_ps(all(w)), H = _mm256_cvtepi32_ps(all(h)), strength = all(fl(t + 20)); bool fine = !wild(first(strength));
    for (int k = 0; k < 8; k++) { for (int l = 0; l < 3; l++) { tint[k][l] = X::mul(all(fl(q + 16 * k + 4 * l)), strength); fine &= small_(tint[k][l]); } F size = all(fl(q + 16 * k + 12)); sx[k] = over(X::mul(W, all(-0.5f)), size, almost_one()); sy[k] = over(X::mul(H, all(-0.5f)), size, almost_one()); fine &= small_(sx[k]) && small_(sy[k]); }
    if (!fine) return false;                                                // numbers that no effect uses (also a size of 0): left to the translated program
    float* xs = workspace(); u32* p = (u32*)xs + 1024; s32* px = (s32*)p + 0xB000 + 8; u32* inside = (u32*)px + 8 * 1024; auto along = [&](F r) { F x = _mm256_fmadd_ps(r, count, minus), d = _mm256_mul_ps(r, all(4.0f)); for (u32 k = 0; k < w; k += 4) { _mm_store_ps(xs + k, _mm256_castps256_ps128(x)); x = _mm256_add_ps(x, d); } };
    F r = recip(W), y = minus, dy = recip(H); dy = _mm256_add_ps(dy, dy); along(_mm256_add_ps(r, r));
    for (u32 k = 0; k < h; k++, y = _mm256_add_ps(y, dy)) for (u32 x = 0; x < w; x += 8) {
        F X_ = _mm256_load_ps(xs + x), d = _mm256_fmadd_ps(y, y, _mm256_mul_ps(X_, X_)), dark = _mm256_max_ps(_mm256_fnmadd_ps(d, d, one), _mm256_setzero_ps()); I v = load(rt::g + from + pitch * k + 4 * x), m = _mm256_and_si256(v, all(255u)); F s[3];
        for (int l = 0; l < 3; l++) s[l] = _mm256_mul_ps(_mm256_mul_ps(_mm256_cvtepi32_ps(light(v, m, l)), all(0x1p-8f)), dark); save(p + w * k + x, encode(s[0], s[1], s[2]));
    }
    s32 hw = (s32)w / 2, hh = (s32)h / 2; along(recip(_mm256_mul_ps(W, all(0.5f)))); y = minus; dy = recip(_mm256_mul_ps(H, all(0.5f))); // middle: row hh, pixel hw, also where the height is odd
    for (int k = 0; k < 8; k++) for (u32 x = 0; x < w; x += 8) { I a = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_load_ps(xs + x), sx[k])), in = _mm256_and_si256(_mm256_cmpgt_epi32(all((u32)hw), a), _mm256_cmpgt_epi32(a, all((u32)(-hw - 1)))); save(px + 1024 * k + x, _mm256_add_epi32(_mm256_and_si256(a, in), all((u32)hw))); save(inside + 1024 * k + x, in); }
    for (u32 k = 0; k < h; k++, y = _mm256_add_ps(y, dy)) {
        s32 row_[8]; u32 used[8], n = 0; for (u32 l = 0; l < 8; l++) { s32 a = _mm_cvttss_si32(_mm256_castps256_ps128(_mm256_mul_ps(y, sy[l]))); if (a < hh && a >= -hh) { row_[n] = a + hh; used[n++] = l; } }
        for (u32 x = 0; x < w; x += 8) {
            F s[3] = { _mm256_setzero_ps(), _mm256_setzero_ps(), _mm256_setzero_ps() };
            for (u32 l = 0; l < n; l++) { u32 g = used[l]; I in = load(inside + 1024 * g + x); if (_mm256_testz_si256(in, in)) continue; I v = _mm256_mask_i32gather_epi32(_mm256_setzero_si256(), (const int*)(p + w * (u32)row_[l]), load(px + 1024 * g + x), in, 4), m = _mm256_and_si256(v, all(255u)); for (int i = 0; i < 3; i++) s[i] = _mm256_fmadd_ps(tint[g][i], _mm256_mul_ps(_mm256_cvtepi32_ps(light(v, m, i)), all(0x1p-8f)), s[i]); }
            save(rt::g + to + pitch * k + 4 * x, encode(s[0], s[1], s[2]));
        }
    }
    return true;
}
}
