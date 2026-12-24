// The stores and loads of 76 registers that the sound engine's interrupt routine writes itself (spu_run.cpp, registers_at_once): the same result as one instruction after the other, and only for exactly this form
// (and further blocks of SPU programs that are done natively). Linked with the game's translated SPU programs and the interpreter, without the runtime
#include <tmx/spu.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace tmx; static int bad; static const char* running;
#define CHECK(x) do { if (!(x)) { if (bad++ < 20) printf("  WRONG in %s, line %d: %s\n", running, __LINE__, #x); } } while (0)
namespace tmx {   // the runtime's part: nothing here uses channels
void spu_bad(Spu&, u32 pc, const char* what) { printf("%s at %X\n", what, pc); exit(3); }
u32 spu_read_channel(Spu& c, u8*, u32) { spu_bad(c, c.at, "a channel is read"); } u32 spu_channel_count(Spu& c, u8*, u32) { spu_bad(c, c.at, "a channel is counted"); } void spu_write_channel(Spu& c, u8*, u32, u32) { spu_bad(c, c.at, "a channel is written"); }
u32 spu_stop(Spu& c, u8*, u32, u32) { spu_bad(c, c.at, "stop"); } bool spu_event_due(Spu&, bool) { return false; } void spu_command(Spu& c, u8*, u32) { spu_bad(c, c.at, "a command"); }
}
static void registers() {
    struct Room { alignas(64) u8 ls[0x40000]; Spu c; }; auto a = std::make_unique<Room>(), b = std::make_unique<Room>(); u32 seed = 12345; auto rnd = [&] { seed = seed * 1664525 + 1013904223; return seed >> 8; };
    struct Case { u32 op, code, at; int change; bool once; };      // change: 0 none, 1 a word in the middle, 2 the return, 3 another first register, 4 interrupts are on, 5 one register twice
    static const Case all[] = { { 0x41, 0x3FEC0, 0x3F9C0, 0, true }, { 0x61, 0x3FEC0, 0x3F9C0, 0, true }, { 0x41, 0x100, 0x1000, 0, true }, { 0x61, 0x1000, 0, 0, true }, { 0x41, 0x3FEC0, 0x3FA00, 0, true }, { 0x41, 0x3FEC0, 0x3FA10, 0, false }, { 0x61, 0x2000, 0x1C00, 0, false },
        { 0x61, 0x3FEC0, 0x3FFC0, 0, false }, { 0x41, 0x3FEC0, 0x3F9C0, 1, false }, { 0x61, 0x3FEC0, 0x3F9C0, 1, false }, { 0x41, 0x3FEC0, 0x3F9C0, 2, false }, { 0x41, 0x3FEC0, 0x3F900, 3, false }, { 0x61, 0x3FEC0, 0x3F9C0, 5, false } };
    for (const Case& x : all) for (int round = 0; round < 20; round++) {
        for (u32 i = 0; i < 0x40000; i += 4) st32(a->ls + i, rnd() << 9 ^ rnd()); memset(&a->c, 0, sizeof a->c); for (auto& r : a->c.r) r = _mm_set_epi32((int)rnd() * 77, (int)rnd() * 99, (int)rnd(), (int)rnd()); a->c.r[79] = _mm_set_epi32(0x4320, 1, 2, 3); if (x.change == 2) a->c.r[80] = a->c.r[79];
        for (u32 k = 0; k < 76; k++) st32(a->ls + x.code + k * 4, x.op << 23 | ((x.at + k * 16) >> 2 & 0xFFFF) << 7 | (k + (x.change == 3))); st32(a->ls + x.code + 304, x.change == 2 ? 0x32000000 : 0x35002780); if (x.change == 2) st32(a->ls + x.code + 304, 0x35002780 | 1 << 14), a->c.int_enabled = false;
        if (x.change == 1) st32(a->ls + x.code + 4 * (rnd() % 76), 0x40200000); if (x.change == 5) st32(a->ls + x.code + 160, (u32)ld32(a->ls + x.code + 160) ^ 1);
        a->c.ls = a->ls; memcpy(b->ls, a->ls, sizeof a->ls); b->c = a->c; b->c.ls = b->ls; bool wild = false; u32 pc = x.code, n = 0; for (; pc != 0x4320 && n < 200; n++) { if (pc < x.code || pc > x.code + 304) { wild = true; break; } pc = spu_step(b->c, b->ls, pc); }
        if (wild || n != 77) { CHECK(!x.once); continue; } u32 end = spu_run(a->c, a->ls, x.code, 0x4320); CHECK(end == 0x4320); if (a->c.interpreted != (x.once ? 0 : 77)) { bad++; if (!round) printf("  WRONG: %X at %X, place %X, change %d: %d interpreted\n", x.op, x.code, x.at, x.change, (int)a->c.interpreted); } CHECK(!memcmp(a->c.r, b->c.r, sizeof a->c.r)); CHECK(!memcmp(a->ls, b->ls, sizeof a->ls));
    }
}
int main() { struct { const char* name; void (*f)(); } all[] = { { "registers", registers } }; for (auto& t : all) { running = t.name; int was = bad; t.f(); printf("%-12s %s\n", t.name, bad == was ? "right" : "WRONG"); } return bad != 0; }
