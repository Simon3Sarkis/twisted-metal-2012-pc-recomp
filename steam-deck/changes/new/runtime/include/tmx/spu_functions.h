// Whole SPU functions that have a native version (runtime/src/effects_sound.cpp), called by program 38 at their entry: FUNCTIONS in tools/spu/translate.py. Null where they are not linked or are turned off (TMX_NATIVE)
#pragma once
#include <tmx/spu.h>
namespace tmx {
using SpuFunction = u32(Spu& c, u8* ls);                                    // where the program goes on, or 0: it did nothing, the translated function has to run
inline SpuFunction *spu_subbands = nullptr, *spu_huffman = nullptr, *spu_scale = nullptr, *spu_mix = nullptr, *spu_louder = nullptr, *spu_resample = nullptr, *spu_together = nullptr, *spu_apart = nullptr, *spu_slots = nullptr, *spu_neighbours = nullptr;
using SpuClear = void(u8* ls, u32 bias, V& r3, V r4, V r5, V r126);         // a loop, HOOKS there: any number of rounds but the last
inline SpuClear* spu_clear = nullptr;
// All of them together, for the two halves of the split program (launcher/code/parts.h): an inline variable exists once on each side
struct SpuFunctions { SpuFunction *subbands, *huffman, *scale, *mix, *louder, *resample, *together, *apart, *slots, *neighbours; SpuClear* clear; };
inline SpuFunctions spu_functions() { return { spu_subbands, spu_huffman, spu_scale, spu_mix, spu_louder, spu_resample, spu_together, spu_apart, spu_slots, spu_neighbours, spu_clear }; }
inline void spu_functions(const SpuFunctions& f) {
    spu_subbands = f.subbands; spu_huffman = f.huffman; spu_scale = f.scale; spu_mix = f.mix; spu_louder = f.louder; spu_resample = f.resample; spu_together = f.together; spu_apart = f.apart; spu_slots = f.slots; spu_neighbours = f.neighbours; spu_clear = f.clear;
}
}
