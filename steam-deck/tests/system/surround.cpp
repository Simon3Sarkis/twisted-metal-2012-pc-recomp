// 7.1 out of the game's 5.1 (SoundSpread), and what each kind of speakers gets of the game's channels (sound_matrix)
#include "sound.h"
#include "test.h"
#include <cmath>
#include <vector>
using namespace tmx::rt;
static double strength(const std::vector<float>& v, u32 c, u32 from) { double s = 0; u32 n = 0; for (u32 i = from; i < v.size() / SOUND_CHANNELS; i++, n++) s += v[i * SOUND_CHANNELS + c] * v[i * SOUND_CHANNELS + c]; return std::sqrt(s / n); }
static void spread(Ppu&) {
    const u32 N = 24000; auto noise = [n = 1u]() mutable { n = n * 1664525 + 1013904223; return (float)(int)n / 2147483648.f * .5f; };
    std::vector<float> a(N * SOUND_CHANNELS); for (u32 i = 0; i < N; i++) { for (u32 c = 0; c < 4; c++) a[i * 8 + c] = noise(); a[i * 8 + 4] = std::sin(i * 6.2832f * 300 / 48000) * .5f; a[i * 8 + 5] = noise(); a[i * 8 + 7] = 1e-6f; } const auto was = a; SoundSpread s; for (u32 i = 0; i < N; i += 240) s.run(a.data() + i * 8, 240);
    bool front = true; for (u32 i = 0; i < N; i++) for (u32 c = 0; c < 4; c++) front &= a[i * 8 + c] == was[i * 8 + c]; CHECK(front);                      // the front, the middle and the low one: not a bit
    const double side = strength(a, 4, 2000), back = strength(a, 6, 2000), before = strength(was, 4, 2000); printf("  before %.3f: side %.3f, back %.3f, together %.3f\n", before, side, back, std::hypot(side, back)); CHECK(back > .5 * before && std::fabs(std::hypot(side, back) / before - 1) < .06);      // as loud together as it was
    bool late = true; for (u32 i = 0; i < SoundSpread::LATE; i++) late &= std::fabs(a[i * 8 + 6]) < 1e-6f; CHECK(late); double both = 0; for (u32 i = 2000; i < N; i++) both += a[i * 8 + 5] * a[i * 8 + 7]; both /= (N - 2000) * strength(a, 5, 2000) * strength(a, 7, 2000); CHECK(std::fabs(both) < .05);      // the back is no copy of the side
    auto own = was; for (u32 i = 0; i < N; i++) own[i * 8 + 6] = .3f; const auto theirs = own; SoundSpread t; t.run(own.data(), N); CHECK(own == theirs);      // a game with a back of its own is left alone
    std::vector<float> still(N * 8); SoundSpread u; u.run(still.data(), N); for (float x : still) if (x != 0) { CHECK(!"silence stays silence"); break; }
}
static void speakers(Ppu&) {
    float g[8][SOUND_CHANNELS]; auto one = [&](u32 c, u32 from) { for (u32 k = 0; k < SOUND_CHANNELS; k++) if (g[c][k] != (k == from ? 1.f : 0.f)) return false; return true; };
    sound_matrix(8, 0x63F, g); CHECK(one(0, 0) && one(1, 1) && one(2, 2) && one(3, 3) && one(6, 4) && one(7, 5) && one(4, 6) && one(5, 7));      // 7.1 of Windows: front, middle, low, back, sides
    for (u32 mask : { 0x3Fu, 0x60Fu }) { sound_matrix(6, mask, g); for (u32 c = 0; c < 6; c++) for (u32 k = 0; k < 6; k++) CHECK(g[c][k] == (c == k ? 1.f : 0.f)); }      // both kinds of 5.1: the game's six channels as they are
    sound_matrix(2, 3, g); CHECK(g[0][0] == 1 && g[0][1] == 0 && g[1][1] == 1 && g[0][4] > .5f && g[1][4] == 0 && g[1][5] > .5f && g[0][2] == g[1][2]);      // two: nothing of the game is lost
}
static Test t1("surround", spread), t2("speakerplaces", speakers);
