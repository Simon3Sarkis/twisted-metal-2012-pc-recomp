// What the input layer has to know about the game: who sits in what, and which of its three control layouts is chosen. Read from the game's memory, never written. Only for the runtime, not for the launcher. The addresses are those of version 1.06.
#include "places.h"
#include "input.h"
#include "rt.h"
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
int game_first_port() { if (loaded()) for (uint32_t i = 0, p = PLAYER; i < COUNT; i++, p += PLAYER_SIZE) if (word(p + PLAYER_(0x8E94)) & 1 && word(p + PLAYER_(0x9524)) == 0) return (int)(word(p + PLAYER_(0x951C)) & 7); return -1; }
}
