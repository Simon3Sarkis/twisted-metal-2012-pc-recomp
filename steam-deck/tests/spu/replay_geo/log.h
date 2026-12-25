// Recorded jobs of program 01 (geometry): record.cpp writes them down in a running game, replay.cpp plays them again. Everything the program gets is in the file: registers, local store, what its transfers brought, channels.
// File: u32 magic, then jobs: Head, the 128 registers, local store as DATA against the end of the job before (the first one against zeros), DONE, then events up to END.
#pragma once
#include <tmx/spu.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace tmx;
constexpr u32 kMagic = 0x314F4547, LS = 0x40000, kPiece = 256;
struct Loaded { u32 program, bias, lo, hi; };
struct Head { u32 job, pc, back, bias, fpscr, srr0, int_enabled, opened, loaded_count; Loaded loaded[16]; SpuMfc mfc; };
struct Order { u32 op, lsa, eah, eal, size, tag; bool operator==(const Order&) const = default; };    // what a transfer command says
enum Kind : u8 {
    JOB = 1, READ, COUNT,     // u8 channel, u32 value
    WRITE,                    // u8 channel, u32 value: the program must give the same
    COMMAND,                  // Order, u64 hash of what it sends (0: nothing); then what it did, up to DONE
    STOP,                     // u32 signal, u32 next
    TABLE,                    // u32 n, n times Loaded: what is loaded now
    DATA,                     // u32 at, u32 n, bytes: what stands in local store now
    SAME,                     // u32 at, u32 n, u64 where in the file the same bytes stand
    DONE, END };              // END: u8 whole (0: an interrupt came or it ended elsewhere), u64 hash of local store, u64 hash of the registers, u64 ticks it took, u64 ticks of these in commands
inline u64 hash_of(const u8* p, u32 n) { u64 h = 0x9E3779B97F4A7C15ull ^ n; for (; n >= 8; n -= 8, p += 8) { u64 x; memcpy(&x, p, 8); h = (h ^ x) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; } for (; n; n--, p++) h = (h ^ *p) * 0x100000001B3ull; return h | 1; }
inline u32 number_of(const SpuProgram* p) { for (u32 i = 0; i < kSpuProgramCount; i++) if (kSpuList[i] == p) return i; return ~0u; }
inline bool is_geometry(const SpuProgram& p) { return !strncmp(p.name, "01_", 3); }
inline Order order_of(const Spu& c, u32 op) { return { op & 255, c.mfc.lsa, c.mfc.eah, c.mfc.eal, c.mfc.size, c.mfc.tag & 31 }; }
// every piece of local store a command touches: f(at, bytes, does it send)
template <class F> void pieces_of(const u8* ls, const Order& d, F f) {
    u32 op = d.op; if (op == 0xD0) return f(d.lsa & (LS - 128), 128u, false); if (op == 0xB4 || op == 0xB0 || op == 0xB8) return f(d.lsa & (LS - 128), 128u, true); if (op >= 0x80) { if (op >= 0xA0 && op <= 0xA2) f(d.lsa & (LS - 1), 4u, true); return; }
    bool get = op & 0x40; if (!(op & 4)) { if (d.size) f(d.lsa & (LS - 1), d.size, !get); return; }
    u32 l = d.lsa; for (u32 at = d.eal, left = d.size; left >= 8; at += 8, left -= 8) { const u8* e = ls + (at & (LS - 8)); u32 n = (u32)ld32(e) & 0x7FFF, ea = (u32)ld32(e + 4); if (n) f(((l & ~15u) | (ea & 15)) & (LS - 1), n, !get); l = (l & ~15u) + (n + 15 & ~15u); }
}
