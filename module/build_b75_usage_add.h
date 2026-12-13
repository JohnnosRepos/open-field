// Base 75: the measuring unit's add (module/build_b75_usage.cpp), for the units that time a pack's call on the sound's
// thread (stages, effects, engines, drum voices, LFO waves). Nothing here is a pack's to call. Taken in after one of
// the base's card headers, which names OP1F_NAMED.
//
// Each card slot keeps the running total of its pack's cycles on the sound's thread (`cycles`, which only grows and
// wraps), and its heaviest sound block: `block` is the audio handler's count of blocks at its last add (op1f_audio's
// count, which module/m2_measure.s adds 1 to after each block, so that it stands still within one), `sum` that block's
// cycles of all its parts so far, `most` the heaviest block's sum since the measuring unit last read it. The add, a
// call after the cycle count each unit already takes: the count's load, a compare with the slot's block, and in the
// slot's first call of a block a compare and three stores more (the block before folded into `most`), then the two
// adds. The measuring unit reads and clears `most` and `sum` on the display thread, masked.

#ifndef OP1F_BUILD_B75_USAGE_ADD_H
#define OP1F_BUILD_B75_USAGE_ADD_H

struct Op1fUsageSound { unsigned cycles, block, sum, most; };
enum { OP1F_AUDIO_BUSY = 0, OP1F_AUDIO_COUNT = 1, OP1F_AUDIO_PEAK = 2 };   // module/m2_measure.s's three words

extern "C" Op1fUsageSound op1f_usage_sound[] OP1F_NAMED("op1f_usage_sound");
// op1f_audio by a name of its own: the units that take this in name it with their own types.
extern "C" volatile unsigned op1f_usage_audio[3] OP1F_NAMED("op1f_audio");

// A slot's first call in a block: the block before folded into its heaviest.
static inline Op1fUsageSound* op1f_usage_at(unsigned slot) {
    Op1fUsageSound* u = &op1f_usage_sound[slot];
    unsigned block = op1f_usage_audio[OP1F_AUDIO_COUNT];
    if (u->block != block) {
        if (u->sum > u->most) u->most = u->sum;
        u->block = block;
        u->sum = 0;
    }
    return u;
}

static inline void op1f_usage_add(unsigned slot, unsigned took) {
    Op1fUsageSound* u = op1f_usage_at(slot);
    u->sum += took;
    u->cycles += took;
}

// A call inside one of the slot's own, counted to another pack: taken off within the same block, before the add of the
// call around it (the block's sum may stand below 0 between the two).
static inline void op1f_usage_sub(unsigned slot, unsigned took) {
    Op1fUsageSound* u = op1f_usage_at(slot);
    u->sum -= took;
    u->cycles -= took;
}

#endif
