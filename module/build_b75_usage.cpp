// Base 75: the measuring unit (see module/build_b75_usage.h). What each pack costs, measured while the unit runs.
//
// The counting is done where each pack's code is called, as running totals by the card's slot that only ever grow
// (and wrap, which a difference survives): on the sound's thread, the cycles of each call of a stage
// (module/build_r5_stages.cpp), an effect (build_r6d_effects.cpp), an engine's voice render, an extra sound's render
// on that engine included (build_r6d_engines.cpp), a drum engine's render (build_b63_drum_voices.cpp) and an LFO
// layer's wave (build_r11_lfos.cpp), in op1f_usage_cycles: one add a call, after the cycle count each unit already
// takes; the cycles of every call through op1f_cards_call_in and _out but a `shown` (ticks, keys, runs, octaves,
// inputs, notes heard: build_r6d_cards.cpp), in op1f_usage_calls, added in call_out's masked instant; and the
// microseconds of each card's frame, late and under functions, once a frame on the display thread, in
// op1f_usage_screen. Nothing of the units' own counters or lines changes: they are read and cleared as before.
//
// Once a frame (op1f_usage_frame, from the measuring unit's frame function after the lost-place box) this unit looks
// at the cycle counter; once PERIOD_CYCLES have gone by (four seconds) it takes each total's growth over the period:
// SOUND is the cycles on the sound's thread and of the calls per mille of the period's cycles, SCREEN the microseconds
// per mille of the period's. MEMORY is the pack's loaded size (its slot's end less its first) and the working memory
// it holds: its asks at the start (base 70's count) and the effect, engine and drum voice blocks its parts hold now
// (each unit's own answer). `off` is base 70's first reason. The totals: the unit's whole load from the measuring
// unit's one-second window (build_r2_measure.cpp), the packs' sum, the bytes they hold, the spare memory's rest.
//
// Lines: one when a pack is first seen off, with its reason; one a period through a quiet gate of this unit's own
// with the three costliest packs and the totals, cut at 260 characters. Nothing is said from the sound's thread.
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
extern "C" u32 op1f_measure_load() OP1F_NAMED("op1f_measure_load");
extern "C" void op1f_usage_frame() OP1F_NAMED("op1f_usage_frame");

#ifdef OP1F_HOST
extern u32 mock_cycles;
static inline u32 cycles_now() { return mock_cycles; }
#else
static inline u32 cycles_now() {
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c) : : "memory");
    return c;
}
#endif

// ---- the running totals, by card slot (see above) ----

extern "C" volatile u32 op1f_usage_cycles[SLOTS] OP1F_NAMED("op1f_usage_cycles");
volatile u32 op1f_usage_cycles[SLOTS];
extern "C" volatile u32 op1f_usage_calls[SLOTS] OP1F_NAMED("op1f_usage_calls");
volatile u32 op1f_usage_calls[SLOTS];
extern "C" u32 op1f_usage_screen[SLOTS] OP1F_NAMED("op1f_usage_screen");
u32 op1f_usage_screen[SLOTS];

static Op1fUsage records[SLOTS];
static Op1fUsageAll all;

static struct {
    u32 started;                                       // the first frame was seen
    u32 began;                                         // the cycles at the period's start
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

// A period's two shares into a record: now, the peaks (anew when `fresh`), the rings.
static void taken(Op1fUsage* r, u32 sound, u32 screen, u32 fresh) {
    r->sound_now = sound;
    r->screen_now = screen;
    if (fresh || sound > r->sound_peak) r->sound_peak = sound;
    if (fresh || screen > r->screen_peak) r->screen_peak = screen;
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

static const char* const WHY[OP1F_LOST_ITS_MEMORY + 1] = { "", "the sound budget was full", "too many sound packs", "no memory left",
                                                          "its file is not in order", "too slow, until the next start",
                                                          "its memory was refused" };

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
    u32 signature = quiet_mix(quiet_start(), count);                                // what the line states, coarsely
    for (u32 k = 0; k < shown; ++k) {
        signature = quiet_mix(signature, top[k]);
        signature = quiet_mix(signature, (records[top[k]].sound_now >> 5) | ((records[top[k]].screen_now >> 5) << 16));
    }
    signature = quiet_mix(signature, off);
    if (!quiet_period(&unit.gate, signature, 0)) return;
    char line[LINE];
    Writer w = { line, line + LINE - 1 };
    put(&w, "usage: ");
    for (u32 k = 0; k < shown; ++k) {
        const Op1fUsage* r = &records[top[k]];
        put(&w, "'");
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
        put(&w, "; ");
    }
    put(&w, "unit ");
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
    op1f_log(3, LOG_FILE, 2, "%s", line);
}

// A pack seen off for the first time: its line, once.
static void say_off(u32 slot) {
    u32 bit = 1u << (slot & 31u);
    if (unit.off_said[slot >> 5] & bit) return;
    unit.off_said[slot >> 5] |= bit;
    u32 why = records[slot].off <= (u32)OP1F_LOST_ITS_MEMORY ? records[slot].off : 0u;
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

// ---------------------------------------------------------------- the period

static void period(u32 elapsed) {
    op1f_cards_lists();
    u32 count = op1f_cards_2.count > (u32)SLOTS ? (u32)SLOTS : op1f_cards_2.count;
    u32 fresh = unit.fresh;
    unit.fresh = 0;
    u32 packs = 0, held = 0;
    for (u32 i = 0; i < count; ++i) {
        Op1fUsage* r = &records[i];
        const Op1fCardSlot* s = &op1f_cards_2.slots[i];
        if (s->card != 0)
            for (u32 k = 0; k < (u32)NAME; ++k) r->name[k] = s->card->name[k];
        r->name[NAME - 1] = 0;
        u32 sound = op1f_usage_cycles[i], calls = op1f_usage_calls[i], screen = op1f_usage_screen[i];
        u32 cycles = added(sound - unit.sound_at[i], calls - unit.calls_at[i]);
        u32 us = screen - unit.screen_at[i];
        unit.sound_at[i] = sound;
        unit.calls_at[i] = calls;
        unit.screen_at[i] = screen;
        taken(r, per_mille(cycles, elapsed), per_mille(as_cycles(us), elapsed), fresh);
        u32 bytes = 0;
        u32 parts = op1f_stages_usage(i) + op1f_lfos_usage(i);
        parts += op1f_effects_usage(i, &bytes);
        parts += op1f_engines_usage(i, &bytes);
        parts += op1f_drums_usage(i, &bytes);
        r->parts = (unsigned short)(parts > 0xffffu ? 0xffffu : parts);
        r->working = added(op1f_lost_bytes(i), bytes);
        r->itself = s->end > s->first ? s->end - s->first : 0u;
        if (r->off == 0) r->off = (unsigned short)op1f_lost_first(i);
        packs += r->sound_now;
        held = added(held, r->working);
    }
    u32 load = op1f_measure_load();
    all.sound_now = load;
    if (fresh || load > all.sound_peak) all.sound_peak = load;
    all.packs_now = packs;
    all.held = held;
    all.free = op1f_memory_spare_bytes();
    ++all.periods;
    all.count = count;
    for (u32 i = 0; i < count; ++i)
        if (records[i].off != 0) say_off(i);
    say_period(count);
}

// ---------------------------------------------------------------- the names

extern "C" const Op1fUsage* op1f_usage_of(unsigned slot) { return slot < all.count ? &records[slot] : 0; }
extern "C" const Op1fUsageAll* op1f_usage_all() { return &all; }
extern "C" void op1f_usage_new_peaks() { unit.fresh = 1; }

// Once a frame, on the display thread: a period's figures when its time has come. At the first frame the totals so
// far are taken as the start, so that the first period holds its own four seconds alone.
extern "C" void op1f_usage_frame() {
    u32 now = cycles_now();
    if (!unit.started) {
        unit.started = 1;
        unit.began = now;
        for (u32 i = 0; i < (u32)SLOTS; ++i) {
            unit.sound_at[i] = op1f_usage_cycles[i];
            unit.calls_at[i] = op1f_usage_calls[i];
            unit.screen_at[i] = op1f_usage_screen[i];
        }
        return;
    }
    u32 elapsed = now - unit.began;
    if (elapsed < PERIOD_CYCLES) return;
    unit.began = now;
    period(elapsed);
}
