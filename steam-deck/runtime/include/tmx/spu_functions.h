// Whole SPU functions that have a native version (runtime/src/effects_sound.cpp, effects_geometry.cpp), called by programs 38 and 01 at their entry: FUNCTIONS in tools/spu/translate.py. Null where they are not linked or are turned off (TMX_NATIVE)
#pragma once
#include <tmx/spu.h>
namespace tmx {
using SpuFunction = u32(Spu& c, u8* ls);                                    // where the program goes on, or 0: it did nothing, the translated function has to run
inline SpuFunction *spu_subbands = nullptr, *spu_huffman = nullptr, *spu_scale = nullptr, *spu_mix = nullptr, *spu_louder = nullptr, *spu_resample = nullptr, *spu_together = nullptr, *spu_apart = nullptr, *spu_slots = nullptr, *spu_neighbours = nullptr;
// Program 01 (runtime/src/effects_geometry.cpp). It may also go on at another place of the same program: the translated code jumps there
inline SpuFunction *spu_draw = nullptr, *spu_units = nullptr;
// Loops of program 01 that copy words into the command buffer one by one (HOOKS): any number of rounds but the last
using SpuWordsTo = void(u8* ls, u32 bias, V& from, V& to, V end); using SpuWordsFour = void(u8* ls, u32 bias, V& from, V& done, V& to); using SpuWords = void(u8* ls, u32 bias, V& to, V& done, V& from, V count);
inline SpuWordsTo* spu_words_to = nullptr; inline SpuWordsFour* spu_words_four = nullptr; inline SpuWords* spu_words = nullptr;
using SpuInstance = bool(Spu& c, u8* ls, V r1, V& r86, V& r87); inline SpuInstance* spu_instance = nullptr;      // a piece of program 01 (SKIPS): 4490 to 49EC
using SpuClear = void(u8* ls, u32 bias, V& r3, V r4, V r5, V r126);         // a loop, HOOKS there: any number of rounds but the last
inline SpuClear* spu_clear = nullptr;
// All of them together, for the two halves of the split program (launcher/code/parts.h): an inline variable exists once on each side
struct SpuFunctions { SpuFunction *subbands, *huffman, *scale, *mix, *louder, *resample, *together, *apart, *slots, *neighbours; SpuClear* clear; SpuFunction *draw, *units; SpuWordsTo* words_to; SpuWordsFour* words_four; SpuWords* words; SpuInstance* instance; };
inline SpuFunctions spu_functions() { return { spu_subbands, spu_huffman, spu_scale, spu_mix, spu_louder, spu_resample, spu_together, spu_apart, spu_slots, spu_neighbours, spu_clear, spu_draw, spu_units, spu_words_to, spu_words_four, spu_words, spu_instance }; }
inline void spu_functions(const SpuFunctions& f) {
    spu_subbands = f.subbands; spu_huffman = f.huffman; spu_scale = f.scale; spu_mix = f.mix; spu_louder = f.louder; spu_resample = f.resample; spu_together = f.together; spu_apart = f.apart; spu_slots = f.slots; spu_neighbours = f.neighbours; spu_clear = f.clear; spu_draw = f.draw; spu_units = f.units; spu_words_to = f.words_to; spu_words_four = f.words_four; spu_words = f.words; spu_instance = f.instance;
}
}
