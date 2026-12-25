// The first picture of a ball of fire. The game draws it (5AEBA0, Effects/ThermalFireball.cpp) behind the effects, over the finished picture before, so it uses the camera of the picture before: its function keeps the matrix, the place
// and the direction of every player's camera at its end, for the next time. But it is only called while a ball is visible (671540). So every ball began with the camera from the end of the ball before it, in the wrong place for one
// picture; and the first one since the start of the program began with nothing but zeros. The strength of its heat, a division by the distance, is infinite then, every point reads the same corner of the scene, and the whole picture behind
// the displays has one flat colour. Here the same three things are kept in the same place, for every picture in which no ball was visible, on the game's own thread and before the next picture begins. While a ball is visible nothing is
// written. TMX_FIREBALL=console: as the game does it, for comparing
#include "places.h"
#include "rt.h"
#include <atomic>
namespace tmx::rt {
#define kSeen AT(0x190A600)
#define kMatrix AT(0x190A430)
#define kPlace AT(0x190A530)
#define kAhead AT(0x190A570)                                        // the most balls that any player sees (5AEADC, in every picture); then for each of up to four players 64, 16 and 16 bytes
#define kViews AT(0x1A41570)
#define kViewCount AT(0x1A41514)
#define kApp AT(0xF5A498)                                        // the players' cameras (6C0764, 6C0878); the program's object: its byte 25B is 1 during a film, and nothing is drawn or counted then (670DBC)
static const u32 kSize = 0x340, kOfMatrix = 0x80, kOfAhead = 0x2F0, kOfPlace = 0x310;                // of a camera, and where the three things are in it
static bool ours(const u8* m) {                                        // the two calls, and the places where the game's function keeps the three things
    if (const char* s = getenv("TMX_FIREBALL"); s && !strcmp(s, "console")) { log("the first picture of a ball of fire is left as the game draws it"); return false; }
    const u32 is[][2] = { { AT(0x671540), WORD(0x671540) }, { AT(0x67155C), WORD(0x67155C) }, { AT(0x5AEB14), WORD(0x5AEB14) }, { AT(0x5AEF24), WORD(0x5AEF24) }, { AT(0x5AEF28), WORD(0x5AEF28) }, { AT(0x5AEF3C), WORD(0x5AEF3C) }, { AT(0x5AEF74), WORD(0x5AEF74) }, { AT(0x6C0880), WORD(0x6C0880) }, { AT(0x6C0770), WORD(0x6C0770) } };
    for (auto& i : is) if (const u32 is_there = readable(i[0], 4) ? (u32)ld32(m + i[0]) : 0; is_there != i[1]) { log("balls of fire: this is not a version that is known (%X at %X), they stay as they are", is_there, i[0]); return false; } return true;
}
static float one(const u8* m, u32 at) { u32 v = (u32)ld32(m + at); float f; memcpy(&f, &v, 4); return f; }
static bool unit(const u8* m, u32 at) { const float x = one(m, at), y = one(m, at + 4), z = one(m, at + 8), l = x * x + y * y + z * z; return l > 0.98f && l < 1.02f; }       // three numbers of length 1
static bool alive(const u8* m, u32 v) { return !(v & 15) && readable(v, kSize) && unit(m, v + kOfAhead); }      // a camera has no table of its own by which it could be known, but its direction always has the length 1
// The game's main thread asks for a flip: everything of the picture before is written. The game has already moved the cameras on (680C60: place and direction), but their matrix is made in the next scene (680490), so that one still belongs to
// the picture before, while place and direction of the picture before are those that stood here at the flip before
void fireball_flip(u8* m) {
    static const bool on = ours(m); if (!on) return; static const DWORD thread = GetCurrentThreadId();
    if (GetCurrentThreadId() != thread) { static std::atomic<u32> others; if (!others++) log("balls of fire: a flip from another thread, nothing is kept there"); return; }      // the pictures while something is loaded (RTApp::backgroundSwap)
    static struct { u32 camera; u8 place[16], ahead[16]; } last[4]; const u32 n = std::min((u32)ld32(m + kViewCount), 4u), app = (u32)ld32(m + kApp); const bool film = app && readable(app, 0x260) && m[app + 0x25B], none = film || !ld32(m + kSeen);
    for (u32 i = 0; i < 4; i++) {
        auto& l = last[i]; const u32 v = i < n ? (u32)ld32(m + kViews + i * 4) : 0; if (!v || !alive(m, v)) { l.camera = 0; continue; } const bool same = l.camera == v;
        if (none && unit(m, v + kOfMatrix)) {                        // a camera just made has a direction, but no matrix before its first scene, only zeros: then the older ones stay, all three
            memcpy(m + kMatrix + i * 64, m + v + kOfMatrix, 64); memcpy(m + kPlace + i * 16, same ? l.place : m + v + kOfPlace, 16); memcpy(m + kAhead + i * 16, same ? l.ahead : m + v + kOfAhead, 16); }
        l.camera = v; memcpy(l.place, m + v + kOfPlace, 16); memcpy(l.ahead, m + v + kOfAhead, 16);
    }
}
}
