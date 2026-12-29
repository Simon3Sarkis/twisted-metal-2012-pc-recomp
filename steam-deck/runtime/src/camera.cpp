// The cameras behind a car stay above the ground and out of rocks and slopes. settings.ini: [picture] camera = free (default), ground (only above the ground) or console.
//   The console's game has no such rule. Its cameras collide with nothing: the byte at FC9BDC that would switch a collision on (74F60) is read in two places and written in none. So on a slope, or with the
//   car on its side, the camera sinks below the ground, most of all the far one (select), or stands behind a wall or in a rock. The game sends the ground all the same, but it lies above the camera then, and below it nothing was ever built: a large part of
//   the picture is black, with the plants still in it. Tested with a recorded picture: with both sides of everything drawn the road shows its lower side at the top of the picture and the rest stays black.
//   Here only the picture's camera is raised or, inside a rock, brought nearer to the car, as far as needed; what the game keeps in mind stays as it was. Only the level itself counts, not cars or things that can break.
#include "places.h"
#include "rt.h"
#include "camera.h"
#include "camera_turn.h"
#include "input.h"
namespace tmx::input { uint32_t game_vehicle(uint32_t port); int game_place(uint32_t port); bool game_middle(uint32_t port, float at[3]); }      // input_game.cpp
namespace tmx::rt {
using camera::P; static Fn* before; static camera::Keep keep[8]; static std::atomic<bool> walls, off;
static float lf(const u8* p) { u32 v = (u32)ld32(p); float f; memcpy(&f, &v, 4); return f; }
static u64 two(float a, float b) { u32 x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); return (u64)x << 32 | y; }
static P lane(const V& v) { alignas(16) float f[4]; _mm_store_si128((V*)f, v); return { f[3], f[2], f[1] }; }
// 642738 = the game's cast against its collision world (about 10 us): from r3,r4 to r5,r6 (four floats each) with radius f1; r8: room for r9 hits of 80 bytes; r10: what counts, bits 32-47 are the level itself.
// A hit: +0 found, +8 what it belongs to (1 = the level), +16 how far (0 to 1), +32 where, +48 the surface's direction
static bool ray(const Ppu& c, u8* m, P a, P b, camera::Hit& to) {
    static thread_local Ppu k; k = c; k.r[1] = (c.r[1] - 0x1000) & ~15ull; u32 at = (u32)k.r[1] + 0x100, room = 8; memset(m + at, 0, room * 80); st64(m + (u32)k.r[1], c.r[1]);
    k.r[3] = two(a.x, a.y); k.r[4] = two(a.z, 1); k.r[5] = two(b.x, b.y); k.r[6] = two(b.z, 1); k.r[8] = at; k.r[9] = room; k.r[10] = 0xFFFFull << 32; k.f[1] = 0; k.pad0 = 0; g_code[(AT(0x642738) - g_code_begin) / 4](k, m); bool any = false;
    for (u32 i = 0, n = std::min((u32)k.r[3] & 0xFF, room); i < n; i++) { const u8* h = m + at + i * 80; float t = lf(h + 16); if (!h[0] || (u32)ld16(h + 8) != 1 || !(t >= 0 && t <= 1) || (any && t >= to.t)) continue; any = true; to = { t, { lf(h + 32), lf(h + 36), lf(h + 40) }, { lf(h + 48), lf(h + 52), lf(h + 56) } }; }
    return any;
}
bool camera_ray(const Ppu& c, u8* m, P a, P b, camera::Hit& to) { return ray(c, m, a, b, to); }      // for the photo mode
// The mouse turns the camera round its car (camera_turn.h). As with the ground only the picture's camera is turned; the game's own keeps following the car, and a controller's right stick moves that one as ever
#define kViews AT(0x1A41570)
#define kViewCount AT(0x1A41514)
static bool turned(u8* m, u32 who, P& eye, P& look, double now) {
    static camera::Turn turn; static u32 of; static P last; static double last_at; const int port = input::mouse_port(); if (port < 0) { turn = {}; return false; } const int place = input::game_place((u32)port); if (place < 0) return false;
    if (const u32 n = (u32)ld32(m + kViewCount); n > 1 && n <= 4 && (u32)ld32(m + kViews + 4 * place) != who) return false;      // split screen: the others' cameras
    float at[3]; if (!input::game_middle((u32)port, at)) { turn = {}; of = 0; return false; } const P middle{ at[0], at[1], at[2] }; const u32 car = input::game_vehicle((u32)port); if (car != of) turn = {}, of = car, last = middle, last_at = now;
    float right, down; if (input::take_mouse((u32)port, right, down)) turn.add(right, down, now); static float speed; if (const double dt = now - last_at; dt > .02) { const P d = middle - last; const float v = sqrtf(camera::dot(d, d)) / (float)dt; if (dt < .5) speed = v; last = middle; last_at = now; if (v > 2000) turn = {}; }      // set somewhere else
    turn.settle(speed, now); static const bool tell = getenv("TMX_CAMERA_TELL") != nullptr; if (static double told; tell && now - told > .25) { told = now; const P d = eye - middle, l = look - middle; log("camera: eye %.2f %.2f %.2f look %.2f %.2f %.2f from the car, speed %.1f, turned %.3f %.3f", d.x, d.y, d.z, l.x, l.y, l.z, speed, turn.yaw, turn.pitch); }
    if (!turn.on()) return false; const P d = eye - middle; turn.apply(eye, look, middle, d.x * d.x + d.y * d.y < 36); return true;
}
static P put_lane(P p, V& v) { alignas(16) float f[4]; _mm_store_si128((V*)f, v); f[3] = p.x; f[2] = p.y; f[1] = p.z; v = _mm_load_si128((V*)f); return p; }
static TM_FUNC(place_camera) {                                         // 680C60: r3 = the camera, v2 = where, v3 = what it looks at, v4 = up. In a camera: +800 height / width, +812 tangent of half the vertical angle, +816 where the view begins
    u32 from = (u32)c.lr, who = (u32)c.r[3]; const bool behind_car = from >= AT(0x754F8) && from < AT(0x7E5B8); if (behind_car) { P eye = lane(c.v[2]), look = lane(c.v[3]); if (turned(m, who, eye, look, seconds())) put_lane(eye, c.v[2]), put_lane(look, c.v[3]); }
    if (!off && behind_car) {                                           // from CarCamera.cpp, not from films or the vehicle selection
        const u8* k = m + who; P eye = lane(c.v[2]), look = lane(c.v[3]), to = eye; camera::View v{ lf(k + 816), lf(k + 812), lf(k + 800) }; camera::Hit first; int found = -1;
        auto cast = [&](P a, P b, camera::Hit& h) { if (b.x != eye.x || b.y != eye.y || b.z != eye.z) return ray(c, m, a, b, h); if (found < 0) found = ray(c, m, a, b, first); h = first; return found > 0; };   // both ask for the way from the look to the game's place
        double now = seconds();
        camera::Keep* q = keep; while (q->who && q->who != who && q < keep + 7) q++; if (q->who != who) { *q = {}; q->who = who; }   // one for each part of a split screen
        P d = eye - look; float all = sqrtf(camera::dot(d, d)); if (float in = q->nearer(eye, walls ? camera::closer(eye, look, v, cast) : 0, now); in > 0 && all > camera::kNear) to = look + d * (std::max(all - in, camera::kNear) / all);
        to.z += q->next(eye, camera::lift(to, look, v, cast), now); alignas(16) float f[4]; _mm_store_si128((V*)f, c.v[2]); f[3] = to.x; f[2] = to.y; f[1] = to.z; c.v[2] = _mm_load_si128((V*)f);
    }
    c.pad0 = 1; before(c, m);                                          // pad0: the function is not to ask the table again (tools/ppu/hooks.h)
}
bool camera_set(const std::string& v) {                                // free, ground or console, also while the game runs
    if (v != "free" && v != "ground" && v != "console") return false; walls = v != "ground"; off = v == "console"; if (!before) { Fn*& e = g_code[(AT(0x680C60) - g_code_begin) / 4]; before = e; std::atomic_ref(e).store(place_camera); } return true;       // the function goes from one to the other in one step
}
void camera_start() {                                                  // after settings_load and when the code table is there
    const char* s = getenv("TMX_CAMERA"); camera_set(s && (!strcmp(s, "console") || !strcmp(s, "ground")) ? s : "free"); if (off) log("the camera may sink into the ground and stand in rocks, as on the console");
}
}
