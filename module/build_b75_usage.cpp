// Base 75: the measuring unit (see module/build_b75_usage.h). What each pack costs, measured while the unit runs.
//
// The counting is done where each pack's code is called, as running totals by the card's slot that only ever grow
// (and wrap, which a difference survives), each cycle to the one pack whose code ran: on the sound's thread, the
// cycles of each call of a stage (module/build_r5_stages.cpp), an effect (build_r6d_effects.cpp; a run inside a pack,
// op1f_rack_run, comes off the pack that ran it), an engine's voice render, an extra sound's render on that engine
// included (build_r6d_engines.cpp), a drum engine's render (build_b63_drum_voices.cpp) and an LFO layer's wave
// (build_r11_lfos.cpp), in op1f_usage_sound (module/build_b75_usage_add.h: the total and the heaviest block), one add
// a call after the cycle count each unit already takes; the
// cycles of every call through op1f_cards_call_in and _out but a `shown` (ticks, keys, runs, octaves, inputs, notes
// heard: build_r6d_cards.cpp), less the audio handler's cycles meanwhile (op1f_usage_audio[OP1F_AUDIO_BUSY]'s growth), in
// op1f_usage_calls, added in call_out's masked instant and taken off the nearest call around it on the same stack; and
// the microseconds of each card's frame, late and under functions less the audio's meanwhile, once a frame on the
// display thread, in op1f_usage_screen. The units' own counters and lines are as they were.
//
// Once a frame (op1f_usage_frame, from the measuring unit's frame function after the lost-place box) this unit takes
// base 70's reason for a pack that is off, and looks at the cycle counter; once PERIOD_CYCLES have gone by (four
// seconds) it takes each total's growth over the period: SOUND is the cycles on the sound's thread and of the calls
// per mille of the period's cycles, SCREEN the microseconds per mille of the period's. MEMORY is the pack's loaded
// size (its slot's end less its first) and the working memory it holds: its asks at the start (base 70's count) and
// the effect (runs inside packs too), engine and drum voice blocks its parts hold now (each unit's own answer). `off`
// is base 70's first reason; base 76: its earliest reason still standing, taken again at every frame, so that a pack
// whose parts are all back in runs again (off 0). The totals: the unit's whole load, the audio handler's cycles over the
// same period (op1f_usage_audio[OP1F_AUDIO_BUSY], module/build_r2_measure.cpp), the packs' sum, the bytes they hold, the
// spare memory's rest.
//
// Lines: one when a pack is seen off, with its reason; base 76: one when it is on again, after which a later off says
// its line again; one a period through a quiet gate of this unit's own with the three costliest packs and the totals,
// cut at 260 characters. Nothing is said from the sound's thread.
// Nothing is divided by a number that is not a power of two (the module links no runtime): shifts and subtractions.
// Compiled for the PC as it is, with OP1F_HOST defined, by tools/tests/host/usage_test.cpp, which stands in for the
// other units' answers and the cycle counter.

#include "build_r6e_card.h"
#ifndef OP1F_BUILD_R3_CARD_H
#define OP1F_BUILD_R3_CARD_H                            // so that build_r3_base.h brings what the base's units share and not level 5's words again
#endif
#include "build_r3_base.h"                              // OP1F_SLOTS_MOST, op1f_cards_2
#include "build_b70_lost.h"
#include "build_b75_usage.h"
#include "build_b76_guard.h"                            // op1f_guard_frame
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"     // the gate's half for the power popup: this unit says its lines at its period alone
#endif
#include "build_q_quiet.h"
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

typedef unsigned int u32;
typedef unsigned short u16;

enum { SLOTS = OP1F_SLOTS_MOST, NAME = 16, HISTORY = OP1F_USAGE_HISTORY, SHOWN = 3, LINE = 260, CYCLES_PER_US = 400,
       WHOLE_MOST = 0x3fffff };
static const u32 PERIOD_CYCLES = 1600000000u;          // four seconds of the processor's 400,000,000 cycles a second
static const u32 START_PERIODS = 6u;                   // the start's first 24 seconds give no screen peak: packs read their
                                                       // files and draw their first screens well past the first period (on a
                                                       // unit of 48 packs, frames of 941 and 308 ms about 9 and 12 s in)
static const char LOG_FILE[] = "../src/main/op1f_usage.cpp";

// ---- the other units' answers (each on the display thread) ----

extern "C" unsigned op1f_lost_first(unsigned slot) OP1F_NAMED("op1f_lost_first");
extern "C" unsigned op1f_lost_bytes(unsigned slot) OP1F_NAMED("op1f_lost_bytes");
extern "C" unsigned op1f_memory_spare_bytes() OP1F_NAMED("op1f_memory_spare_bytes");
extern "C" u32 op1f_stages_usage(u32 slot) OP1F_NAMED("op1f_stages_usage");
extern "C" u32 op1f_effects_usage(u32 slot, u32* bytes) OP1F_NAMED("op1f_effects_usage");
extern "C" u32 op1f_engines_usage(u32 slot, u32* bytes) OP1F_NAMED("op1f_engines_usage");
extern "C" u32 op1f_drums_usage(u32 slot, u32* bytes) OP1F_NAMED("op1f_drums_usage");
extern "C" u32 op1f_lfos_usage(u32 slot) OP1F_NAMED("op1f_lfos_usage");
// The audio handler's cycles so far and its count of blocks (op1f_audio, module/m2_measure.s; the measuring unit,
// module/build_r2_measure.cpp, keeps them), and the longest block that unit saw since this one last took it.
#include "build_b75_usage_add.h"
extern "C" u32 op1f_measure_block_most OP1F_NAMED("op1f_measure_block_most");
extern "C" void op1f_usage_frame() OP1F_NAMED("op1f_usage_frame");

// The cycle counter's 64 bits: CYCLES, then CYCLES2, which the read of CYCLES latched.
#ifdef OP1F_HOST
extern u32 mock_cycles, mock_cycles_high;
static inline u32 cycles_now(u32* high) {
    *high = mock_cycles_high;
    return mock_cycles;
}
#else
static inline u32 cycles_now(u32* high) {
    u32 c, h;
    asm volatile("%0 = CYCLES; %1 = CYCLES2;" : "=d"(c), "=d"(h) : : "memory");
    *high = h;
    return c;
}
#endif

// ---- the running totals, by card slot (see above) ----

Op1fUsageSound op1f_usage_sound[SLOTS];                // module/build_b75_usage_add.h
extern "C" volatile u32 op1f_usage_calls[SLOTS] OP1F_NAMED("op1f_usage_calls");
volatile u32 op1f_usage_calls[SLOTS];
extern "C" u32 op1f_usage_screen[SLOTS] OP1F_NAMED("op1f_usage_screen");
u32 op1f_usage_screen[SLOTS];
extern "C" u32 op1f_usage_screen_most[SLOTS] OP1F_NAMED("op1f_usage_screen_most");
u32 op1f_usage_screen_most[SLOTS];                     // the heaviest frame's microseconds since the last read

#ifdef OP1F_HOST
#define MASK_OFF(mask) ((void)((mask) = 0))
#define MASK_ON(mask) ((void)(mask))
#else
#define MASK_OFF(mask) asm volatile("cli %0;" : "=d"(mask) : : "memory")
#define MASK_ON(mask) asm volatile("sti %0;" : : "d"(mask) : "memory")
#endif

static Op1fUsage records[SLOTS];
static Op1fUsageAll all;

static struct {
    u32 started;                                       // the first frame was seen
    u32 began, began_high;                             // the cycles at the period's start, both words
    u32 busy_at;                                       // the audio handler's cycles at the period's start
    u32 frames;                                        // frames in the period so far
    u32 sound_at[SLOTS], calls_at[SLOTS], screen_at[SLOTS];   // the totals at the period's start
    u32 off_said[SLOTS / 32];                          // a bit a slot: its pack's line `off` said
    u32 fresh;                                         // op1f_usage_new_peaks was called: the next period's figures are the peaks
    QuietGate gate;
} unit;

// ---------------------------------------------------------------- the arithmetic

// n / d by shifts and subtractions, d not 0.
static u32 divided(u32 n, u32 d) {
    u32 q = 0, r = 0;
    for (int bit = 31; bit >= 0; --bit) {
        r = (r << 1) | ((n >> bit) & 1u);
        if (r >= d) {
            r -= d;
            q |= 1u << bit;
        }
    }
    return q;
}

// `part` per mille of `whole`, rounded, at most 1000; 0 for no whole or no part, and at least 1 for any part, so that
// a pack that ran at all is not shown as free. Both are shifted down together until `part` x 1000 fits.
static u32 per_mille(u32 part, u32 whole) {
    if (whole == 0 || part == 0) return 0;
    if (part >= whole) return 1000;
    while (whole > (u32)WHOLE_MOST) {
        whole >>= 1;
        part >>= 1;
    }
    u32 share = divided(part * 1000u + (whole >> 1), whole);                       // part < whole <= WHOLE_MOST: no overflow
    return share == 0 ? 1u : share;
}

static u32 added(u32 a, u32 b) {
    u32 sum = a + b;
    return sum < a ? 0xffffffffu : sum;                                             // held at the top, never wrapped
}

// Microseconds as cycles, held at the top.
static u32 as_cycles(u32 us) { return us > 0xffffffffu / (u32)CYCLES_PER_US ? 0xffffffffu : us * (u32)CYCLES_PER_US; }

// A ring of the last HISTORY shares, the oldest first: one more at its end.
static void pushed(unsigned short* ring, u32 share) {
    for (u32 k = 0; k + 1u < (u32)HISTORY; ++k) ring[k] = ring[k + 1u];
    ring[HISTORY - 1] = (unsigned short)(share > 1000u ? 1000u : share);
}

// A sound block's period on the unit, in cycles: 64 frames at 44.1 kHz at 400 MHz (OP1F_EXTRA_BLOCK,
// module/build_b59_extra_limits.h, says the same).
static const u32 BLOCK_CYCLES = (u32)(400000000ull * 64u / 44100u);
static_assert(BLOCK_CYCLES == 580498u, "a block is 580,498 cycles");
enum { PEAK_MOST = 65535 };

// `part` per mille of `whole`, rounded, not held at 1000 but at PEAK_MOST: a block or a frame that took longer than
// its time shows above 1000. At least 1 for any part.
static u32 per_mille_over(u32 part, u32 whole) {
    if (whole == 0 || part == 0) return 0;
    if (part >= whole && part - whole >= whole) {                                   // twice its time or more: by whole times first
        u32 times = divided(part, whole);
        if (times >= (u32)PEAK_MOST / 1000u) return PEAK_MOST;
        return times * 1000u + per_mille(part - times * whole, whole);
    }
    if (part >= whole) return 1000u + per_mille(part - whole, whole);
    return per_mille(part, whole);
}

// A period's shares into a record: now, the averages over the period; the peaks, the heaviest block's and frame's
// (anew when `fresh`); the rings, of the averages.
static void taken(Op1fUsage* r, u32 sound, u32 screen, u32 sound_block, u32 screen_frame, u32 fresh) {
    r->sound_now = sound;
    r->screen_now = screen;
    if (fresh || sound_block > r->sound_peak) r->sound_peak = sound_block;
    if (fresh || screen_frame > r->screen_peak) r->screen_peak = screen_frame;
    pushed(r->sound_history, sound);
    pushed(r->screen_history, screen);
}

// What a pack costs, for the order of the lines: its two shares.
static u32 cost(const Op1fUsage* r) { return r->sound_now + r->screen_now; }

// ---------------------------------------------------------------- the lines

struct Writer {
    char* at;
    char* end;                                         // the last byte, kept for the 0
};

static void put(Writer* w, const char* text) {
    while (*text && w->at < w->end) *w->at++ = *text++;
    *w->at = 0;
}

static void put_name(Writer* w, const char* name) {
    for (u32 k = 0; k < (u32)NAME && name[k] && w->at < w->end; ++k) *w->at++ = name[k];
    *w->at = 0;
}

static void put_u32(Writer* w, u32 v) {
    static const u32 TENS[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u };
    char digits[11];
    u32 n = 0, begun = 0;
    for (u32 t = 0; t < 10u; ++t) {
        u32 d = 0;
        while (v >= TENS[t]) {
            v -= TENS[t];
            ++d;
        }
        if (d != 0 || begun || t == 9u) {
            digits[n++] = (char)('0' + d);
            begun = 1;
        }
    }
    digits[n] = 0;
    put(w, digits);
}

static const char* const WHY[OP1F_LOST_SLOW_PICK + 1] = { "", "the sound budget was full", "too many sound packs", "no memory left",
                                                         "its file is not in order", "too slow, until the next start",
                                                         "its memory was refused", "too slow" };   // base 76: SLOW_PICK, back at a pick

// The slots of the SHOWN costliest records that cost anything, in `out`, the costliest first; how many.
static u32 costliest(u32 count, u32* out) {
    u32 n = 0;
    for (u32 i = 0; i < count; ++i) {
        u32 c = cost(&records[i]);
        if (c == 0) continue;
        u32 at = n;                                                                 // its place, from the end of those kept
        while (at > 0 && cost(&records[out[at - 1u]]) < c) {
            if (at < (u32)SHOWN) out[at] = out[at - 1u];
            --at;
        }
        if (at < (u32)SHOWN) out[at] = i;
        if (n < (u32)SHOWN) ++n;
    }
    return n;
}

static void say_period(u32 count) {
    u32 top[SHOWN];
    u32 shown = costliest(count, top);
    u32 off = 0;
    for (u32 i = 0; i < count; ++i)
        if (records[i].off != 0) ++off;
    u32 signature = quiet_mix(quiet_start(), count);                                // which packs it names, and which are off and why:
    for (u32 i = 0; i < count; ++i) {                                               // no measure (build_q_quiet.h)
        u32 named = 0;
        for (u32 k = 0; k < shown; ++k)
            if (top[k] == i) named = 1;
        if (named || records[i].off != 0) signature = quiet_mix(signature, i | named << 8 | (u32)records[i].off << 9);
    }
    if (!quiet_period(&unit.gate, signature, 0)) return;
    char line[LINE];
    Writer w = { line, line + LINE - 1 };
    put(&w, "usage: unit ");                                                        // the totals first: a cut takes the last pack's end
    put_u32(&w, all.sound_now);
    put(&w, "/");
    put_u32(&w, all.sound_peak);
    put(&w, " packs ");
    put_u32(&w, all.packs_now);
    put(&w, " held ");
    put_u32(&w, all.held);
    put(&w, " free ");
    put_u32(&w, all.free);
    put(&w, " off ");
    put_u32(&w, off);
    put(&w, " of ");
    put_u32(&w, count);
    for (u32 k = 0; k < shown; ++k) {
        const Op1fUsage* r = &records[top[k]];
        put(&w, "; '");
        put_name(&w, r->name);
        put(&w, "' sound ");
        put_u32(&w, r->sound_now);
        put(&w, "/");
        put_u32(&w, r->sound_peak);
        put(&w, " screen ");
        put_u32(&w, r->screen_now);
        put(&w, "/");
        put_u32(&w, r->screen_peak);
        put(&w, " memory ");
        put_u32(&w, added(r->itself, r->working));
    }
    op1f_log(3, LOG_FILE, 2, "%s", line);
}

// A pack seen off for the first time: its line, once.
static void say_off(u32 slot) {
    u32 bit = 1u << (slot & 31u);
    if (unit.off_said[slot >> 5] & bit) return;
    unit.off_said[slot >> 5] |= bit;
    u32 why = records[slot].off <= (u32)OP1F_LOST_SLOW_PICK ? records[slot].off : 0u;
    char line[LINE];
    Writer w = { line, line + LINE - 1 };
    put(&w, "usage: '");
    put_name(&w, records[slot].name);
    put(&w, "' is off: ");
    put(&w, WHY[why]);
    put(&w, " (");
    put_u32(&w, records[slot].off);
    put(&w, ")");
    op1f_log(3, LOG_FILE, 1, "%s", line);
}

// Base 76: a pack seen off whose parts are all back in: its line, once, and a later off says its own again.
static void say_on(u32 slot) {
    u32 bit = 1u << (slot & 31u);
    if (!(unit.off_said[slot >> 5] & bit)) return;
    unit.off_said[slot >> 5] &= ~bit;
    char line[LINE];
    Writer w = { line, line + LINE - 1 };
    put(&w, "usage: '");
    put_name(&w, records[slot].name);
    put(&w, "' is on again");
    op1f_log(3, LOG_FILE, 3, "%s", line);
}

// Base 76: `off` follows base 70's earliest reason still standing (op1f_lost_first): a pack off then back runs again.
// A reason that gives way to another says no line.
static void follow_off(u32 slot) {
    u32 why = op1f_lost_first(slot);
    if (why == records[slot].off) return;
    records[slot].off = (unsigned short)why;
    if (why != 0) say_off(slot);
    else say_on(slot);
}

// ---------------------------------------------------------------- the period

// A total's growth since the period's start, and the start moved on. A total that went down (a pack's subtraction for
// a call inside one of its own, when the period ended between the two) or grew by more than the period's cycles gives
// 0 and keeps its start: the next period has both halves.
static u32 grown(u32 total, u32* at, u32 most) {
    u32 d = total - *at;
    if (d > most) return 0;
    *at = total;
    return d;
}

// The card's name, where the base uses the card of the slot (its pointer is in its pack), else "?".
static void named(Op1fUsage* r, u32 slot) {
    const Op1fCard* card = op1f_cards_2.slots[slot].card;
    if (op1f_cards_verdict(slot) == 0 && card != 0) {
        for (u32 k = 0; k < (u32)NAME; ++k) r->name[k] = card->name[k];
    } else {
        for (u32 k = 0; k < (u32)NAME; ++k) r->name[k] = 0;
        r->name[0] = '?';
    }
    r->name[NAME - 1] = 0;
}

static void period(u32 elapsed) {
    u32 frame_cycles = unit.frames != 0 ? divided(elapsed, unit.frames) : 0u;       // a frame's time, the period's average
    unit.frames = 0;
    op1f_cards_lists();
    u32 count = op1f_cards_2.count > (u32)SLOTS ? (u32)SLOTS : op1f_cards_2.count;
    u32 fresh = unit.fresh;
    unit.fresh = 0;
    u32 packs = 0, held = 0;
    for (u32 i = 0; i < count; ++i) {
        Op1fUsage* r = &records[i];
        const Op1fCardSlot* s = &op1f_cards_2.slots[i];
        named(r, i);
        u32 cycles = added(grown(op1f_usage_sound[i].cycles, &unit.sound_at[i], elapsed), grown(op1f_usage_calls[i], &unit.calls_at[i], elapsed));
        u32 us = grown(op1f_usage_screen[i], &unit.screen_at[i], 0xffffffffu);
        u32 mask, block;
        MASK_OFF(mask);                                                             // the heaviest block, read and cleared in one
        Op1fUsageSound* u = &op1f_usage_sound[i];                                   // masked instant: the last block's sum too
        block = u->sum > u->most ? u->sum : u->most;                                // (whole: no block runs while this thread does)
        u->most = 0;
        u->sum = 0;
        MASK_ON(mask);
        if (block > 0x7fffffffu) block = 0;                                         // a sum below 0: a taking-off whose add is still to come
        u32 frame_us = op1f_usage_screen_most[i];
        op1f_usage_screen_most[i] = 0;
        u32 frame_peak = all.periods >= START_PERIODS ? per_mille_over(as_cycles(frame_us), frame_cycles) : 0u;   // the start's frames,
        taken(r, per_mille(cycles, elapsed), per_mille(as_cycles(us), elapsed), per_mille_over(block, BLOCK_CYCLES),   // where packs
              frame_peak, fresh);                                                   // read their files once, are no frame peak
        u32 bytes = 0;
        u32 parts = op1f_stages_usage(i) + op1f_lfos_usage(i);
        parts += op1f_effects_usage(i, &bytes);
        parts += op1f_engines_usage(i, &bytes);
        parts += op1f_drums_usage(i, &bytes);
        r->parts = (unsigned short)(parts > 0xffffu ? 0xffffu : parts);
        r->working = added(op1f_lost_bytes(i), bytes);
        r->itself = s->end > s->first ? s->end - s->first : 0u;
        follow_off(i);                                                              // base 76: its line said here, once
        packs += r->sound_now;
        held = added(held, r->working);
    }
    u32 busy = op1f_usage_audio[OP1F_AUDIO_BUSY];                                                     // the unit's whole load over the same period
    u32 load = per_mille(busy - unit.busy_at, elapsed);
    unit.busy_at = busy;
    all.sound_now = load;
    u32 most = op1f_measure_block_most > op1f_usage_audio[OP1F_AUDIO_PEAK] ? op1f_measure_block_most : op1f_usage_audio[OP1F_AUDIO_PEAK];   // the heaviest block
    op1f_measure_block_most = 0;
    u32 block_peak = per_mille_over(most, BLOCK_CYCLES);
    if (fresh || block_peak > all.sound_peak) all.sound_peak = block_peak;
    all.packs_now = packs;
    all.held = held;
    all.free = op1f_memory_spare_bytes();
    ++all.periods;
    all.count = count;
    say_period(count);
}

// A period begins at `now`: every total's start taken anew.
static void begin(u32 now, u32 high) {
    unit.began = now;
    unit.began_high = high;
    unit.busy_at = op1f_usage_audio[OP1F_AUDIO_BUSY];
    unit.frames = 0;
    for (u32 i = 0; i < (u32)SLOTS; ++i) {
        unit.sound_at[i] = op1f_usage_sound[i].cycles;
        unit.calls_at[i] = op1f_usage_calls[i];
        unit.screen_at[i] = op1f_usage_screen[i];
    }
}

// ---------------------------------------------------------------- the names

extern "C" const Op1fUsage* op1f_usage_of(unsigned slot) { return slot < all.count ? &records[slot] : 0; }
extern "C" const Op1fUsageAll* op1f_usage_all() { return &all; }
extern "C" void op1f_usage_new_peaks() { unit.fresh = 1; }

// Once a frame, on the display thread: a pack's reason to be off as soon as base 70 has it (base 76: and its end, as
// soon as base 70 has every part of it back in); a period's figures when
// its time has come. At the first frame the totals so far are taken as the start, so that the first period holds its
// own four seconds alone. When the display thread had no frame for 2^32 cycles (10.7 s) or more, by the counter's high
// word, the period is dropped and a new one begins: its shares would be several times too high. (A high word that does
// not count reads as gone back, and the low word's difference stands.)
extern "C" void op1f_usage_frame() {
    op1f_guard_frame();                                                             // base 76: the guard's lines and the red box's measures
    u32 high;
    u32 now = cycles_now(&high);
    if (!unit.started) {
        unit.started = 1;
        begin(now, high);
        return;
    }
    for (u32 i = 0; i < all.count; ++i) follow_off(i);                             // base 76: on again too
    ++unit.frames;
    u32 elapsed = now - unit.began;
    u32 high_gone = high - unit.began_high - (now < unit.began ? 1u : 0u);
    if (high_gone != 0 && high_gone < 0x80000000u) {
        begin(now, high);
        return;
    }
    if (elapsed < PERIOD_CYCLES) return;
    unit.began = now;
    unit.began_high = high;
    period(elapsed);
}
