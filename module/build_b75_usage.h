// Base 75: what each pack costs, measured while the unit runs, never what a pack declares. The measuring unit
// (module/build_b75_usage.cpp) keeps one record a card; the page under PERFS in the settings (module/build_b75_perfs.cpp)
// reads them. Nothing here is a pack's to call. Taken in after one of the base's card headers, which names OP1F_NAMED.
//
// The measuring unit fills the records on the display thread, once a period of the base's counters, from what the
// other units already count: a pack's sound stages, effects, engines, drum voices, LFO waves and the other calls it
// gets on the sound's thread (its SOUND), its frame, late and under functions (its SCREEN), its own loaded size and the
// working memory it holds (its MEMORY). The page only reads; it never writes a record.
//
// Shares are per mille. NOW is the average over the last period (four seconds): 1000 is the whole of the processor's
// time (SOUND) or of the display thread's (SCREEN). PEAK is the heaviest single sound block or frame since the start,
// or since the page asked for new peaks (op1f_usage_new_peaks): SOUND's, the most cycles the pack's parts on the
// sound's thread took together within one block, per mille of a block's time (580,498 cycles: 64 frames at 44.1 kHz);
// SCREEN's, the most microseconds its frame, late and under functions took in one frame, per mille of a frame's time
// (the period's average frame). A peak passes 1000 when a block or a frame took longer than its time, up to 65535.
// The first six periods' frames (24 s), where packs read their files and draw their first screens, give no SCREEN peak. The calls through
// the base on other threads (a sequencer's ticks, keys) count in SOUND's NOW, not in its PEAK. A pack whose ask lost
// its place (base 70's reasons, OP1F_LOST_* in module/build_b70_lost.h) carries that reason in `off`: from base 76 the
// earliest reason still standing (op1f_lost_first), 0 again once its parts are back (op1f_lost_back).
//
// The history keeps the last OP1F_USAGE_HISTORY periods' averages (NOW) of each pack, the newest last, for the page's
// "last minute" strips.

#ifndef OP1F_BUILD_B75_USAGE_H
#define OP1F_BUILD_B75_USAGE_H

enum { OP1F_USAGE_HISTORY = 16 };

struct Op1fUsage {
    unsigned sound_now, sound_peak;          // per mille: the period's average of the processor, the heaviest block's
    unsigned screen_now, screen_peak;        // per mille: the period's average of the display thread, the heaviest frame's
    unsigned itself;                         // bytes: the pack's loaded code and zeroed data
    unsigned working;                        // bytes of working memory it holds now (asks at the start, effect and
                                             // engine blocks it owns)
    unsigned short off;                      // 0 while it runs, else an OP1F_LOST_* reason
    unsigned short parts;                    // how many of its parts run on the sound's thread (stages, effects, ...)
    unsigned short sound_history[OP1F_USAGE_HISTORY];   // per mille, oldest first
    unsigned short screen_history[OP1F_USAGE_HISTORY];
    char name[16];                           // the card's name, zero padded, as base 70 names it
};

struct Op1fUsageAll {
    unsigned sound_now, sound_peak;          // per mille: the whole sound load of the unit, its own work and the packs':
                                             // the period's average, and its heaviest block of all as the packs' peaks
    unsigned packs_now;                      // per mille: the packs' share of sound_now, the sum of their records
    unsigned held;                           // bytes of working memory all packs hold now
    unsigned free;                           // bytes the base can still give packs
    unsigned periods;                        // periods counted since the start (0: nothing measured yet)
    unsigned count;                          // records in use: op1f_usage_of(0 .. count - 1)
};

// The record of the card in slot `slot` of the base's list of cards, or 0 past the last one.
extern "C" const Op1fUsage* op1f_usage_of(unsigned slot) OP1F_NAMED("op1f_usage_of");
// The unit's totals.
extern "C" const Op1fUsageAll* op1f_usage_all() OP1F_NAMED("op1f_usage_all");
// Starts every pack's peaks and the unit's peak anew from the next period.
extern "C" void op1f_usage_new_peaks() OP1F_NAMED("op1f_usage_new_peaks");

#endif
