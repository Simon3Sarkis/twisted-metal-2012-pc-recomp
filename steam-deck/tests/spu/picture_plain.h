// The SPU programs 14 (light), 13 (tone), 17 (distance blur) and 24 (motion blur) in plain C++, one pixel at a time: what runtime/src/effects_picture.cpp does with vectors, to be read and to check it.
// picture --plain runs these against the recordings and against the translated programs. Needs the SPU's float mode (truncate, no denormals).
#pragma once
#include "effects_simd.h"
#include <cmath>
#include <cstring>
namespace tmx::plain {
inline u32 bits(float x) { return std::bit_cast<u32>(x); }
inline float flt(u32 x) { return std::bit_cast<float>(x); }
inline u32 word(const u8* p) { return (u32)ld32(p); }
inline float ma(float a, float b, float c) { return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(a), _mm_set_ss(b), _mm_set_ss(c))); }     // a * b + c, rounded once
inline float inverse(float v) { // frest and fi for positive numbers: 13 bits of a table minus 10 bits of slope times the low 19 bits of v
    u32 x = bits(v), t = spu::kEstimates.re[x >> 18 & 31], base = (t >> 10) << 19, p = (t & 1023) * (x & 0x7FFFF), e = 253 - (x >> 23); return base >= p ? flt(e << 23 | (base - p) >> 9) : flt((e - 1) << 23 | (base - p) << 1 >> 9);
}
inline u32 byte(float x) { return x >= 1 ? 255 : (u32)(x * 256); }                       // x in 0 to 1
struct Rgb { float c[3]; };
inline Rgb light(const u8* p) { return { { p[1] / 256.0f * p[0], p[2] / 256.0f * p[0], p[3] / 256.0f * p[0] } }; }
inline float limit(const Rgb& x) { float m = x.c[0]; for (float v : x.c) if (v > m) m = v; return (float)((u32)m + 1); }
inline void store(u8* p, const Rgb& x) { float a = limit(x), n = inverse(a); p[0] = (u8)(a > 255 ? 255 : (u32)a); for (int k = 0; k < 3; k++) p[k + 1] = (u8)byte(x.c[k] * n); }

// 14. A pixel lies in a half-size cell; four cells take part: its own (9), the one beside (3), above or below (3), across (1), each divided by how far its depth is away.
inline bool light_job(u8* g, const u8* user, const u8*) {
    const int W = 320, H = 44, P = 5120; u32 edges = word(user); u8 *colour = g + word(user + 4), *sun = g + word(user + 8), *alpha = g + word(user + 24); const u8 *depth = g + word(user + 12), *shade = g + word(user + 16), *smoke = g + word(user + 20);
    auto z = [&](int x, int y) { return (float)(word(depth + y * P + x * 4) >> 8) * 0x1p-24f; };
    auto cell_z = [&](int x, int y) { return std::max(std::max(z(2 * x, 2 * y), z(2 * x, 2 * y + 1)), std::max(z(2 * x + 1, 2 * y), z(2 * x + 1, 2 * y + 1))); };     // the farthest of four
    auto row = [&](int y) { return y < 0 && edges & 1 ? 0 : y >= H / 2 && edges & 2 ? H / 2 - 1 : y; };
    auto cell_shade = [&](int x, int y) { return flt(word(shade + row(y) * P / 2 + x * 4)); };
    auto cell_smoke = [&](int x, int y, int k) { if ((x < 0 && edges & 4) || (x >= W / 2 && edges & 8)) return 0.0f; const u8* p = smoke + row(y) * P + x * 8 + k * 2; u32 h = p[0] << 8 | p[1]; return h ? flt((h << 13) + (k < 3 ? 0x3A800000 : 0x38000000)) : 0.0f; };   // colours times 32
    for (int y = -1; y <= H / 2; y++) for (int x = -1; x <= W / 2; x++) { if (bits(cell_shade(x, y)) > 0x45000000) return false; for (int k = 0; k < 4; k++) if (bits(cell_smoke(x, y, k)) > (k < 3 ? 0x4A7FE000u : 0x47FFE000u)) return false; }   // negative or absurd: not looked into
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int cx[2] = { x / 2, x & 1 ? x / 2 + 1 : x / 2 - 1 }, cy[2] = { y / 2, y & 1 ? y / 2 + 1 : y / 2 - 1 }; float w[4]; const float base[4] = { 9, 3, 3, 1 };
        for (int k = 0; k < 4; k++) w[k] = inverse(std::fabs(z(x, y) - cell_z(cx[k & 1], cy[k >> 1])) + flt(0x3727C5AC)) * base[k];                                   // 0.00001
        float n = inverse((w[0] + w[1]) + (w[2] + w[3])); for (float& v : w) v *= n;
        auto mix = [&](auto f) { float v = f(cx[0], cy[0]) * w[0]; for (int k = 1; k < 4; k++) v = ma(f(cx[k & 1], cy[k >> 1]), w[k], v); return v; };
        float s = mix(cell_shade); s = s > 1 ? ma(s - 1, s - 1, 1) : s * s;
        u8 *c = colour + y * P + x * 4, *q = sun + y * P + x * 4; Rgb e = light(c), f = light(q); for (int k = 0; k < 3; k++) e.c[k] = ma(e.c[k], s, f.c[k]); store(c, e);
        for (int k = 0; k < 3; k++) f.c[k] = mix([&](int a, int b) { return cell_smoke(a, b, k); }); store(q, f);
        alpha[y / 2 * (P / 2) + x / 8 * 16 + (y & 1) * 8 + x % 8] = (u8)byte(mix([&](int a, int b) { return cell_smoke(a, b, 3); }));                                       // eight pixels of the upper row, eight of the lower
    }
    return true;
}
// 13
inline float logarithm(float l) { u32 e = (bits(l) >> 23) - 127; float x = flt(bits(l) - (e << 23)) - 1, x2 = x * x, hi = flt(0xBC188B0D); for (u32 c : { 0x3D5541C9u, 0xBE0CD4FDu, 0x3E77ADBDu, 0xBEB1D206u }) hi = ma(x, hi, flt(c)); float lo = x * ma(x, ma(x, flt(0x3EF5162D), flt(0xBF389E54)), flt(0x3FB8AA10)); return ma(x2 * x2, hi, lo) + (float)(s32)e; }
inline bool tone_job(u8* g, const u8* user, const u8* q) {
    const int W = 320, H = 44, P = 5120; u32 edges = word(user); u8 *colour = g + word(user + 4), *glow = g + word(user + 16); const u8 *smoke = g + word(user + 8), *alpha = g + word(user + 12);
    float exposure = q[12] && edges & 16 ? 1.0f : flt(word(q + 16)), from = flt(word(q + 20)) * 16, room = flt(word(q + 24)) * 16, sum[4] = {};
    static thread_local float over[2][320][3];
    for (int y = 0; y < H; y += 2) {
        float logs[2][320];
        for (int k = 0; k < 2; k++) for (int x = 0; x < W; x++) {
            u8* p = colour + (y + k) * P + x * 4; Rgb c = light(p), s = light(smoke + (y + k) * P + x * 4); float v = 1 - (float)alpha[y / 2 * (P / 2) + x / 8 * 16 + k * 8 + x % 8] * flt(0x3B808081);   // 1 / 255
            for (int i = 0; i < 3; i++) c.c[i] = ma(c.c[i], v, s.c[i]); logs[k][x] = logarithm(ma(flt(0x3D93DD98), c.c[2], ma(flt(0x3F371759), c.c[1], ma(flt(0x3E59B3D0), c.c[0], 1))));    // 0.0722, 0.7152, 0.2126
            for (float& i : c.c) i *= exposure; float a = limit(c), n = inverse(a), b = std::min(std::max(a - from, 0.0f), room);
            p[0] = (u8)std::min((u32)(a - b), 255u); for (int i = 0; i < 3; i++) { p[i + 1] = (u8)byte(c.c[i] * n); over[k][x][i] = c.c[i] * n * b; }
        }
        for (int x = 0; x < W; x += 4) if (!(x & 4)) for (int part = 0; part < 2; part++) for (int k = 0; k < 2; k++) for (int l = 0; l < 4; l++) sum[l] += logs[k][x + part * 4 + l];
        for (int x = 0; x < W / 2; x++) { Rgb c; for (int i = 0; i < 3; i++) c.c[i] = ((over[0][2 * x][i] + over[1][2 * x][i]) + (over[0][2 * x + 1][i] + over[1][2 * x + 1][i])) * 0.0625f; store(glow + y / 2 * (P / 2) + x * 4, c); }
    }
    float N = (float)(W * H), r = inverse(N), t[4]; for (int l = 0; l < 4; l++) { t[l] = sum[l] * r; t[l] = ma(ma(-t[l], N, sum[l]), r, t[l]); } st32(g + word(user + 20), bits((t[0] + t[1]) + (t[2] + t[3]))); return true;
}
// 17
inline bool distance_job(u8* g, const u8* user, const u8*, const u8* rows) {
    const int W = 128, H = 32, P = 5120; u8* to = g + word(user); const u8* speed = g + word(user + 4); u32 edges = word(user + 8); struct Sum { float v[4]; }; static thread_local Sum full[48][144], half[24][72], across[24][72], blur[24][72];
    bool any = false; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) any |= speed[y * P + x * 4 + 3] != 0; if (!any) return true;
    for (int y = 0; y < 48; y++) for (int x = 0; x < 144; x++) {
        Rgb c = light(rows + (y * 144 + x) * 4); if (edges & 1 ? y < 8 : edges & 2 && y >= 40) c = {}; if (edges & 4 ? x < 8 : edges & 8 && x >= 136) c = {}; full[y][x] = { { c.c[0], c.c[1], c.c[2], speed[(y - 8) * P + (x - 8) * 4 + 3] / 256.0f } }; }
    for (int y = 0; y < 24; y++) for (int x = 0; x < 72; x++) { Sum s = {}; for (int k = 0; k < 4; k++) { const Sum& p = full[2 * y + (k >> 1)][2 * x + (k & 1)]; for (int i = 0; i < 4; i++) s.v[i] = ma(i < 3 ? p.v[3] : 1, p.v[i], s.v[i]); } half[y][x] = s; }
    auto seven = [](auto at) { Sum r; for (int i = 0; i < 4; i++) { float a = ma(at(2).v[i], 6, ma(at(0).v[i], 20, at(-2).v[i] * 6)), b = ma(at(3).v[i], 1, ma(at(1).v[i], 15, ma(at(-1).v[i], 15, at(-3).v[i]))); r.v[i] = b + a; } return r; };
    for (int y = 0; y < 24; y++) for (int x = 3; x < 69; x++) across[y][x] = seven([&](int k) -> Sum& { return half[y][x + k]; });
    for (int y = 3; y < 21; y++) for (int x = 3; x < 69; x++) { Sum s = seven([&](int k) -> Sum& { return across[y + k][x]; }); float n = s.v[3] > 0 ? inverse(s.v[3]) : 0; for (float& v : s.v) v *= n; blur[y][x] = s; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int X = (x + 7) / 2, Y = (y + 7) / 2; float fx = x & 1 ? 0.25f : 0.75f, fy = y & 1 ? 0.25f : 0.75f; const Sum& p = full[y + 8][x + 8]; Rgb c;
        for (int i = 0; i < 3; i++) { auto row = [&](int k) { float a = blur[k][X].v[i]; return ma(blur[k][X + 1].v[i] - a, fx, a); }; float a = row(Y), v = ma(row(Y + 1) - a, fy, a); c.c[i] = ma(v - p.v[i], p.v[3], p.v[i]); } store(to + y * P + x * 4, c);
    }
    return true;
}
// 24
inline bool blur_job(u8* g, const u8* user, const u8*) {
    const int W = 64, H = 88, P = 5120; const u8 *from = g + word(user), *speed = g + word(user + 8); u8* to = g + word(user + 4); u32 edges = word(user + 12); int first = edges & 1 ? 0 : -16, last = edges & 2 ? H - 1 : H + 15, x0 = edges & 4 ? 16 : 0, most = 0;
    for (int y = first + 16; y <= last; y++) if (y <= last - 16 || y == last) for (int x = x0; x < x0 + W; x++) most = std::max<int>(most, speed[y * P + x * 4 + 2]);
    if ((edges & 3) == 3 || (edges & 12) == 12) return false; if (most >> 3) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (const u8* v = speed + y * P + x * 4; v[2] && (std::abs((s8)v[0]) > 64 || std::abs((s8)v[1]) > 64)) return false;   // would leave the 16 pixels around the tile
    int n = std::min(most >> 3, 8); n = n > 2 ? (n + 1) & ~1 : n; int step = n == 6 ? 40 : n ? 256 / n : 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const u8 *v = speed + y * P + x * 4, *c = from + y * P + x * 4; u8* o = to + y * P + x * 4; if (!n || !v[2]) { memcpy(o, c, 4); continue; } float s[4] = {};
        auto more = [&](int px, int py) { if (px < -16) { px += 96; py--; } if ((px < 0 && edges & 4) || (px >= W && edges & 8) || (py < 0 && edges & 1) || (py >= H && edges & 2)) return;   // the program's rows are 96 pixels and follow each other
            const u8* q = from + py * P + px * 4; float w = speed[py * P + px * 4 + 2], a = q[0] * w; for (int k = 0; k < 3; k++) s[k] += q[k + 1] / 256.0f * a; s[3] += w; };
        more(x, y); for (int i = 1; i <= n; i++) { int dx = (511 + i * (s8)v[0] * step) >> 10, dy = (511 + i * (s8)v[1] * step) >> 10; more(x + dx, y + dy); more(x - dx - (dy < 0), y - dy); }
        float r = inverse(s[3]); store(o, { { s[0] * r, s[1] * r, s[2] * r } });
    }
    return true;
}
}
