// Base 76: the guard of the unit's whole sound (module/build_b76_guard.cpp), for the units that time a pack's call on
// the sound's thread (stages, effects, engines, drum voices, LFO waves). Nothing here is a pack's to call. Taken in
// after one of the base's card headers, which names OP1F_NAMED.
//
// The owner's rule (2026-12-13): nothing is switched off for what a pack declares. Every part runs; a part is switched
// off only when the unit's sound block really runs out of time while it plays, measured, and then the part whose cost
// grew the most (the heaviest when none grew). The guard reads each audio block's whole time from the audio handler's
// counters (module/m2_measure.s: op1f_audio's busy cycles and count of blocks), and holds it against GUARD_LINE, 90 %
// of the block's 580,498 cycles. Eight blocks over the line within one of its windows trip it: the part to go is
// marked `tripped`; its unit turns that into its own state of switched off, at the part's next call, says its line and
// names its pack in the red box (op1f_lost_add, OP1F_LOST_BUDGET).
//
// A unit embeds one Op1fGuardPart in each record it switches off as one (a stage, an effect's place or run, an engine,
// a drum engine, an LFO layer's wave), sets `slot` before the part's first call, and:
//   op1f_guard_add(part, took)     on the sound's thread, after each timed call of the part, beside USAGE_ADD
//   op1f_guard_sub(part, took)     the same, for a call inside one of this part's own that was counted to another part
//                                  (an effect a pack's rack runs): taken off within the same block
//   op1f_guard_rearm(part)         where the unit gives the part another go (an effect picked again, a wave's row
//                                  picked again), inside the unit's own masked section or before the part's next call:
//                                  `tripped` cleared and its measures begun anew
//   part->tripped                  not 0 once the guard switched the part off: the part's mean cycles a block in the
//                                  blocks that ran over; part->from its mean cycles a block before them; both for the
//                                  unit's line
// and the measuring unit calls op1f_guard_frame once a frame on the display thread (lines, and what each pack held of
// the blocks that ran over, handed to the red box by op1f_lost_cycles for its MOST HELD BY line).
//
// On the PC (OP1F_HOST), a unit compiled without the guard's own source gets stand-ins that do nothing but clear
// `tripped`; the guard's own test defines OP1F_GUARD_UNIT to take the real ones.

#ifndef OP1F_BUILD_B76_GUARD_H
#define OP1F_BUILD_B76_GUARD_H

enum { OP1F_GUARD_WORDS = 8 };

struct Op1fGuardPart {
    unsigned slot;                       // the card slot of the part's pack, set by its unit before its first add
    volatile unsigned tripped;           // not 0: switched off by the guard; its mean cycles a block in the blocks over
    unsigned from;                       // with `tripped`: its mean cycles a block in the window before
    unsigned words[OP1F_GUARD_WORDS];    // the guard's own; zero before the part's first add
};

#if defined(OP1F_HOST) && !defined(OP1F_GUARD_UNIT)
static inline void op1f_guard_add(Op1fGuardPart*, unsigned) {}
static inline void op1f_guard_sub(Op1fGuardPart*, unsigned) {}
static inline void op1f_guard_rearm(Op1fGuardPart* part) { part->tripped = 0; part->from = 0; }
#else
extern "C" void op1f_guard_add(Op1fGuardPart* part, unsigned took) OP1F_NAMED("op1f_guard_add");
extern "C" void op1f_guard_sub(Op1fGuardPart* part, unsigned took) OP1F_NAMED("op1f_guard_sub");
extern "C" void op1f_guard_rearm(Op1fGuardPart* part) OP1F_NAMED("op1f_guard_rearm");
#endif
extern "C" void op1f_guard_frame(void) OP1F_NAMED("op1f_guard_frame");

#endif
