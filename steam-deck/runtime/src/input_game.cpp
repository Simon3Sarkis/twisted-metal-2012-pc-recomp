// What the input layer has to know about the game: who sits in what, and which of its three control layouts is chosen. Read from the game's memory, never written. Only for the runtime, not for the launcher. The addresses are those of version 1.06.
#include "places.h"
#include "input.h"
#include "rt.h"
#include <algorithm>
#include <cmath>
namespace tmx::input {
using namespace tmx::rt;
// Players: 17 blocks at PLAYER. +8E94 what it is (0 nobody; bit 0 a person, bit 1 the computer), +951C the number of its controller, +9524 its place on this screen (-1: not on this screen). VEHICLES: a pointer for each of the 17, 0 = none.
// A vehicle holds the object that listens to the controller: a car at +A9D8, the helicopter at +7B34; the word 8 behind that is the history of the controller, 0 = nobody drives it from here.
static const uint32_t COUNT = 17, HISTORY_SIZE = 0x5C4;
#define PLAYER AT(0xFE2F30)
#define PLAYER_SIZE PLAYER_(0x9550)
#define VEHICLES AT(0x12BB0F0)
#define LAYOUTS AT(0xFCAC40)
#define PAUSED AT(0x17DFD98)
#define HISTORY AT(0x1913578)
static uint32_t word(uint32_t a) { return _byteswap_ulong(*(const volatile uint32_t*)(g + a)); }
static uint32_t far_word(uint32_t a) { uint32_t v; SIZE_T n; return ReadProcessMemory(GetCurrentProcess(), g + a, &v, 4, &n) && n == 4 ? _byteswap_ulong(v) : 0; }   // for vehicles: their memory may be taken away at any moment
static bool loaded() { static bool is; if (!is) { MEMORY_BASIC_INFORMATION i; is = g && VirtualQuery(g + PLAYER, &i, sizeof i) && i.State == MEM_COMMIT && VirtualQuery(g + PAUSED, &i, sizeof i) && i.State == MEM_COMMIT; } return is; }   // the program is in memory
static int player_at(uint32_t port) { if (loaded()) for (uint32_t i = 0, p = PLAYER; i < COUNT; i++, p += PLAYER_SIZE) if (word(p + PLAYER_(0x8E94)) & 1 && word(p + PLAYER_(0x951C)) == port && word(p + PLAYER_(0x9524)) < 4) return (int)i; return -1; }
uint32_t game_vehicle(uint32_t port) { int i = player_at(port); uint32_t v = i < 0 ? 0 : word(VEHICLES + 4 * i); return v > 0x10000 && !(v & 3) ? v : 0; }
int game_place(uint32_t port) { const int i = player_at(port); return i < 0 ? -1 : (int)word(PLAYER + i * PLAYER_SIZE + PLAYER_(0x9524)); }      // its part of the screen
bool game_middle(uint32_t port, float at[3]) {                         // of its car: 32 behind where it looks (+3950)
    const uint32_t v = game_vehicle(port); if (!v) return false; for (int i = 0; i < 3; i++) { const uint32_t b = far_word(v + 0x3970 + (first_version ? 0x40 : 0) + 4 * i); memcpy(&at[i], &b, 4); if (!std::isfinite(at[i]) || std::fabs(at[i]) > 1e6f) return false; } return at[0] || at[1] || at[2];
}
Scheme game_scheme(uint32_t port) { if (!loaded()) return CLASSIC; int p = player_at(port); uint32_t i = p < 0 ? 0 : word(PLAYER + p * PLAYER_SIZE + PLAYER_(0x9524)), s = word(LAYOUTS + 4 * i); return s <= 2 ? (Scheme)s : CLASSIC; }
Where game_where(uint32_t port) {
    if (!loaded()) return IN_MENU; int p = player_at(port); if (p < 0 || g[PAUSED]) return IN_MENU;
    // the two turrets of a Juggernaut are the only guns that are aimed by hand. A friend sits there, in somebody else's vehicle: the function that seats him (0x169178) gives the gun the history of his controller
    static const struct { uint32_t at, kind; } kGuns[2] = { { CAR(0xDDBC), AT(0xCFE868) }, { CAR(0xEA98), AT(0xCFDC08) } }; const uint32_t h = HISTORY + HISTORY_SIZE * word(PLAYER + p * PLAYER_SIZE + PLAYER_(0x9524));
    for (uint32_t i = 0; i < COUNT; i++) if (uint32_t v = word(VEHICLES + 4 * i); v > 0x10000 && !(v & 3)) for (auto& x : kGuns) if (far_word(v + x.at) == x.kind && far_word(v + x.at + 8) == h) return AT_GUN;
    uint32_t v = game_vehicle(port); if (!v) return IN_CAR;
    if (far_word(v + CAR(0x7B34) + 8)) return IN_HELICOPTER; if (far_word(v + CAR(0x3C08)) >> 24) return IN_SHOT;
    return IN_CAR;
}
uint32_t game_players() { uint32_t m = 0; if (loaded()) for (uint32_t i = 0, p = PLAYER; i < COUNT; i++, p += PLAYER_SIZE) if (word(p + PLAYER_(0x8E94)) & 1 && word(p + PLAYER_(0x9524)) < 4 && word(p + PLAYER_(0x951C)) < PORTS) m |= 1u << word(p + PLAYER_(0x951C)); return m; }
// The triggers. In the controls Classic and Dual Stick R2 fires what was picked up and L2 the sidearm; in Race R2 is the gas and L2 the brake, and the weapons lie on other buttons. The car: +170 the chosen place of the list of weapons, +11C in each weapon how many there are, +4D70 the turbo that is left, 0 to 1
void game_triggers(uint32_t port, Feels& f) {
    f = {}; const Where w = game_where(port); const uint32_t v = game_vehicle(port); if (!v || w == IN_MENU || w == IN_SHOT || port >= PORTS) return; const Feel sidearm{ Feel::BUZZ, 3, 0, 4, 13 };      // shakes only while it is pulled, and that is when it fires
    if (w == AT_GUN) { f.left = sidearm; f.right = { Feel::BUZZ, 3, 0, 6, 9 }; return; }
    if (w == IN_CAR && game_scheme(port) == RACE) {                    // the turbo is felt while it is used up
        static float was[PORTS]; static uint64_t used[PORTS]; const uint32_t bits = far_word(v + CAR(0x4D70)); float left; memcpy(&left, &bits, 4); if (left < was[port] - 0.0005f) used[port] = GetTickCount64() + 150; was[port] = left;
        f.right = GetTickCount64() < used[port] ? Feel{ Feel::BUZZ, 1, 0, 2, 45 } : Feel{ Feel::PEDAL, 1, 0, 3 }; f.left = { Feel::PEDAL, 0, 0, 6 }; return; }
    static const struct { uint32_t at; uint8_t force; } kWeapons[13] = { { 0x2D40, 8 }, { 0x510, 5 }, { 0x6C0, 4 }, { 0x870, 7 }, { 0x1BA0, 6 }, { 0xBB0, 5 }, { 0x1830, 4 }, { 0x14F0, 5 }, { 0xEC0, 6 }, { 0x12E0, 5 }, { 0xA20, 6 }, { 0x1D40, 5 }, { 0x16A0, 5 } };      // the special weapon is the heaviest
    const uint32_t pick = version < 0 ? far_word(v + 0x170) : 13; const auto& x = kWeapons[pick < 13 ? pick : 1]; const bool empty = pick < 13 && !far_word(v + x.at + 0x11C);      // the places in the list are only known for 1.06: in another version nothing is ever empty
    f.left = sidearm; if (!empty) f.right = { Feel::SHOT, 2, 5, x.force };      // empty: the trigger goes through without anything
}
// Real haptics. The car: +8520 its speed in three directions, +3950 where it looks, +28 its health, +5CF3 and every 160 behind it whether a wheel stands on the ground. Without the update they lie further on: +8550, +3990 (found by comparing the code of both versions; the wheels are not known there)
void game_happens(uint32_t port, Happens& h) {
    struct Was { uint32_t v = 0; float x[3]{}, own[2]{}, health = 0, turbo = 0; uint32_t left[13]{}, heavy = 0, blows = 0; float blow = 0, side = 0, load = 0, weight = .75f; ULONGLONG boost = 0, blown = 0, at = 0; }; static Was all[PORTS]; if (port >= PORTS) return; Was& w = all[port];
    h = {}; h.weight = w.weight; const Where where = game_where(port); const uint32_t v = game_vehicle(port); if (!v || where == IN_MENU || where == IN_SHOT || where == AT_GUN) { if (where == AT_GUN) h.left_fires = 13; h.heavy = w.heavy; h.blows = w.blows; w.v = 0; return; }
    const uint32_t on = first_version ? 0x30 : 0; auto real = [](uint32_t a) { const uint32_t b = far_word(a); float f; memcpy(&f, &b, 4); return std::isfinite(f) ? f : 0.f; }; const ULONGLONG t = GetTickCount64();
    float x[3], f[2]; for (int i = 0; i < 3; i++) x[i] = real(v + 0x8520 + on + 4 * i); for (int i = 0; i < 2; i++) f[i] = real(v + 0x3950 + (first_version ? 0x40 : 0) + 4 * i); const float speed = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]), fast = std::clamp(speed / 210, 0.f, 1.f); if (speed > 1e4f) return; const float own[2] = { x[0] * f[0] + x[1] * f[1], x[1] * f[0] - x[0] * f[1] };
    const float health = real(v + 0x28), turbo = real(v + CAR(0x4D70)); const bool same = w.v == v; bool ground = first_version; for (uint32_t j = 0; j < 4 && !ground; j++) ground = far_word(v + 0x5CF0 + 0x160 * j) & 1;
    if (same) {
        float d[3], hard = 0; for (int i = 0; i < 3; i++) d[i] = x[i] - w.x[i], hard += d[i] * d[i]; const float a = own[0] - w.own[0], b = own[1] - w.own[1]; hard = std::sqrt(std::min(hard, a * a + b * b + d[2] * d[2]));      // a blow is one for the world and for the car: a bend turns the speed but not in the car, a slide turns the car but not the speed
        const float hurt = w.health - health; float blow = hard > 9 ? std::min((hard - 9) / 50 + .15f, 1.f) : 0; if (hurt > .5f) blow = std::max(blow, std::min(.2f + hurt / 60, 1.f));
        if (blow > 0 && (t - w.blown > 220 || blow > w.blow + .2f)) { w.blows++; w.blow = blow; w.side = hard > 9 ? std::clamp(-(d[0] * f[1] - d[1] * f[0]) / hard, -1.f, 1.f) : 0; w.blown = t; }      // pushed to the left: it came from the right
        const float push = own[0] - w.own[0]; if (hard > 0.0001f) w.load += (std::clamp(push * 1.5f, 0.f, 1.f) - w.load) * .25f; if (turbo < w.turbo - 0.0005f) w.boost = t + 150;
    }
    static const uint32_t kWeapons[13] = { 0x2D40, 0x510, 0x6C0, 0x870, 0x1BA0, 0xBB0, 0x1830, 0x14F0, 0xEC0, 0x12E0, 0xA20, 0x1D40, 0x16A0 }; static const uint8_t kWeight[13] = { 8, 5, 4, 7, 6, 5, 4, 5, 6, 5, 6, 5, 5 };      /* as in the triggers: each weapon its own */ if (version < 0) for (int i = 0; i < 13; i++) { const uint32_t n = far_word(v + kWeapons[i] + 0x11C); if (same && n < w.left[i]) w.heavy++, w.weight = (kWeight[i] - 3) / 5.f; w.left[i] = n; }
    w.v = v; memcpy(w.x, x, sizeof x); memcpy(w.own, own, sizeof own); w.health = health; w.turbo = turbo; const float g = fast * 4, gear = std::min(std::floor(g), 3.f);
    if (where == IN_HELICOPTER) { h.engine = .45f + .2f * fast; h.load = .5f; } else { h.engine = .16f + (speed > .5f ? .22f + .5f * std::min(g - gear, 1.f) + .04f * gear : 0); h.load = w.load; h.road = ground ? fast : 0; }
    h.boost = t < w.boost ? 1.f : 0.f; h.weight = w.weight; h.heavy = w.heavy; h.blows = w.blows; h.blow = w.blow; h.side = w.side; if (game_scheme(port) != RACE) h.left_fires = 13;
}
int game_first_port() { if (loaded()) for (uint32_t i = 0, p = PLAYER; i < COUNT; i++, p += PLAYER_SIZE) if (word(p + PLAYER_(0x8E94)) & 1 && word(p + PLAYER_(0x9524)) == 0) return (int)(word(p + PLAYER_(0x951C)) & 7); return -1; }
}
