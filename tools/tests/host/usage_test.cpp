// Host test of the base's measuring unit (module/build_b75_usage.cpp, base 75): per mille from cycles and from
// microseconds over a period, the totals' growth across a wrap, the first period's start, peaks and new peaks, the
// history ring, the first `off` reason holding, the memory sums (itself, asks and blocks), the parts, the unit's
// totals, the order and the cut of the period line, the off line once. The other units' answers and the cycle
// counter are stand-ins. Built for a 32-bit target (the card header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/usage_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_b75_usage.py runs it.
#include <cstdio>
#include <cstring>
#include <cstdarg>

typedef unsigned int u32;

enum { MOCK_SLOTS = 128 };
u32 mock_cycles;
static u32 lost_first[MOCK_SLOTS], lost_bytes[MOCK_SLOTS], stage_parts[MOCK_SLOTS], lfo_parts[MOCK_SLOTS];
static u32 effect_parts[MOCK_SLOTS], effect_bytes[MOCK_SLOTS], engine_parts[MOCK_SLOTS], engine_bytes[MOCK_SLOTS];
static u32 drum_parts[MOCK_SLOTS], drum_bytes[MOCK_SLOTS];
static u32 load, spare;
static char lines[16][400];
static int line_count;

#include "../../../module/build_r6e_card.h"
#ifndef OP1F_BUILD_R3_CARD_H
#define OP1F_BUILD_R3_CARD_H
#endif
#include "../../../module/build_r3_base.h"

Op1fCards2 op1f_cards_2;
extern "C" void op1f_cards_lists() {}
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) {
    (void)level; (void)file; (void)line;
    va_list a;
    va_start(a, format);
    if (line_count < 16) vsnprintf(lines[line_count], sizeof lines[0], format, a);
    va_end(a);
    ++line_count;
}
extern "C" unsigned op1f_lost_first(unsigned slot) { return lost_first[slot]; }
extern "C" unsigned op1f_lost_bytes(unsigned slot) { return lost_bytes[slot]; }
extern "C" unsigned op1f_memory_spare_bytes() { return spare; }
extern "C" u32 op1f_stages_usage(u32 slot) { return stage_parts[slot]; }
extern "C" u32 op1f_lfos_usage(u32 slot) { return lfo_parts[slot]; }
extern "C" u32 op1f_effects_usage(u32 slot, u32* bytes) { *bytes += effect_bytes[slot]; return effect_parts[slot]; }
extern "C" u32 op1f_engines_usage(u32 slot, u32* bytes) { *bytes += engine_bytes[slot]; return engine_parts[slot]; }
extern "C" u32 op1f_drums_usage(u32 slot, u32* bytes) { *bytes += drum_bytes[slot]; return drum_parts[slot]; }
extern "C" u32 op1f_measure_load() { return load; }

#include "../../../module/build_b75_usage.cpp"

static int failures, cases;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
#define CASE(name) do { ++cases; printf("case: %s\n", name); } while (0)

static Op1fCard cards[4];
static const char* const NAMES[4] = { "fx train", "maestro", "lfo", "zz lost a" };

static void fresh_start() {
    memset(&unit, 0, sizeof unit);
    memset(records, 0, sizeof records);
    memset(&all, 0, sizeof all);
    memset((void*)op1f_usage_cycles, 0, sizeof op1f_usage_cycles);
    memset((void*)op1f_usage_calls, 0, sizeof op1f_usage_calls);
    memset(op1f_usage_screen, 0, sizeof op1f_usage_screen);
    memset(&op1f_cards_2, 0, sizeof op1f_cards_2);
    memset(lost_first, 0, sizeof lost_first);
    memset(lost_bytes, 0, sizeof lost_bytes);
    memset(stage_parts, 0, sizeof stage_parts);
    memset(lfo_parts, 0, sizeof lfo_parts);
    memset(effect_parts, 0, sizeof effect_parts);
    memset(effect_bytes, 0, sizeof effect_bytes);
    memset(engine_parts, 0, sizeof engine_parts);
    memset(engine_bytes, 0, sizeof engine_bytes);
    memset(drum_parts, 0, sizeof drum_parts);
    memset(drum_bytes, 0, sizeof drum_bytes);
    load = spare = 0;
    line_count = 0;
    memset(cards, 0, sizeof cards);
    op1f_cards_2.count = 4;
    for (u32 i = 0; i < 4; ++i) {
        strncpy(cards[i].name, NAMES[i], 15);
        op1f_cards_2.slots[i].card = &cards[i];
        op1f_cards_2.slots[i].first = 0x10000000u + i * 0x100000u;
        op1f_cards_2.slots[i].end = op1f_cards_2.slots[i].first + 1000u * (i + 1u);
    }
    mock_cycles = 0xfff00000u;                          // the counter wraps inside the first period
    op1f_usage_frame();                                 // the first frame: the start
}

// One period of `cycles` gone by: the frame that ends it.
static void next_period(u32 cycles) {
    mock_cycles += cycles;
    line_count = 0;
    op1f_usage_frame();
}

int main() {
    static_assert(sizeof(void*) == 4, "the card header's addresses are four bytes");
    {
        CASE("per mille from cycles and microseconds");
        CHECK(per_mille(0, 1600000000u) == 0);
        CHECK(per_mille(160000000u, 1600000000u) == 100);
        CHECK(per_mille(1600000000u, 1600000000u) == 1000);
        CHECK(per_mille(4000000000u, 1600000000u) == 1000);
        CHECK(per_mille(5, 0) == 0);
        CHECK(per_mille(1, 1000) == 1);
        CHECK(per_mille(1, 1600000000u) == 1);                         // a pack that ran at all is not free
        CHECK(per_mille(1599999u, 1600000000u) == 1);                  // rounded: 0.999...
        CHECK(per_mille(2500000u, 1600000000u) == 2);                  // 1.56, rounded up
        CHECK(per_mille(4194302u, 4194303u) == 1000);
        CHECK(per_mille(as_cycles(400000u), 1600000000u) == 100);      // 0.4 s of a 4 s period
        CHECK(as_cycles(0xffffffffu) == 0xffffffffu);
        CHECK(divided(1000u * 999u, 1000u) == 999u);
    }
    {
        CASE("a period's shares from the totals' growth, across a wrap of the counter and of a total");
        fresh_start();
        op1f_usage_cycles[0] = 0xffffff00u;             // a total near its wrap at the start
        unit.sound_at[0] = 0xffffff00u;
        next_period(1000000u);                          // not yet a period
        CHECK(all.periods == 0);
        op1f_usage_cycles[0] += 160000000u;             // 100 per mille of 1.6 G, wrapped
        op1f_usage_calls[1] += 16000000u;               // 10 per mille, a sequencer's calls
        op1f_usage_cycles[1] += 16000000u;              // and 10 more on the sound's thread
        op1f_usage_screen[1] += 80000u;                 // 80 ms of 4 s: 20 per mille
        next_period(1599000000u);
        CHECK(all.periods == 1);
        CHECK(all.count == 4);
        CHECK(op1f_usage_of(0)->sound_now == 100);
        CHECK(op1f_usage_of(1)->sound_now == 20);
        CHECK(op1f_usage_of(1)->screen_now == 20);
        CHECK(op1f_usage_of(2)->sound_now == 0);
        CHECK(op1f_usage_of(4) == 0);
        CHECK(strcmp(op1f_usage_of(1)->name, "maestro") == 0);
        CHECK(all.packs_now == 120);
    }
    {
        CASE("the first period begins at the first frame, not at the start's totals");
        fresh_start();
        CHECK(true);
        memset(&unit, 0, sizeof unit);
        op1f_usage_cycles[0] = 800000000u;              // counted before the first frame
        op1f_usage_frame();
        op1f_usage_cycles[0] += 16000000u;
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_now == 10);
    }
    {
        CASE("peaks hold the highest; new peaks start from the next period");
        fresh_start();
        u32 shares[4] = { 50, 300, 100, 20 };
        for (u32 p = 0; p < 4; ++p) {
            op1f_usage_cycles[0] += shares[p] * 1600000u;
            load = shares[p] + 100;
            next_period(1600000000u);
        }
        CHECK(op1f_usage_of(0)->sound_now == 20);
        CHECK(op1f_usage_of(0)->sound_peak == 300);
        CHECK(op1f_usage_all()->sound_peak == 400);
        op1f_usage_new_peaks();
        op1f_usage_cycles[0] += 10u * 1600000u;
        load = 110;
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_peak == 10);
        CHECK(op1f_usage_all()->sound_peak == 110);
        op1f_usage_cycles[0] += 40u * 1600000u;
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_peak == 40);
    }
    {
        CASE("the history ring: the newest last, the oldest dropped");
        fresh_start();
        for (u32 p = 1; p <= (u32)OP1F_USAGE_HISTORY + 3u; ++p) {
            op1f_usage_cycles[2] += p * 1600000u;
            op1f_usage_screen[2] += p * 4000u;          // p per mille of the screen
            next_period(1600000000u);
        }
        const Op1fUsage* r = op1f_usage_of(2);
        CHECK(r->sound_history[OP1F_USAGE_HISTORY - 1] == OP1F_USAGE_HISTORY + 3);
        CHECK(r->sound_history[0] == 4);
        CHECK(r->screen_history[OP1F_USAGE_HISTORY - 1] == OP1F_USAGE_HISTORY + 3);
        CHECK(r->screen_history[0] == 4);
    }
    {
        CASE("off: the first reason holds, and its line is said once");
        fresh_start();
        lost_first[3] = OP1F_LOST_MEMORY;
        next_period(1600000000u);
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_MEMORY);
        CHECK(line_count >= 1 && strcmp(lines[0], "usage: 'zz lost a' is off: no memory left (3)") == 0);
        lost_first[3] = OP1F_LOST_SLOW;                 // base 70 keeps its first; a record keeps it too
        next_period(1600000000u);
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_MEMORY);
        for (int k = 0; k < line_count; ++k) CHECK(strstr(lines[k], "is off") == 0);
        CHECK(op1f_usage_of(0)->off == 0);
    }
    {
        CASE("memory: itself from the slot, working from the asks and the blocks; the parts; the totals");
        fresh_start();
        lost_bytes[0] = 1000000u;
        effect_bytes[0] = 4096u;
        engine_bytes[0] = 6u * 512u;
        drum_bytes[1] = 8u * 256u;
        stage_parts[0] = 1;
        effect_parts[0] = 2;
        engine_parts[0] = 1;
        lfo_parts[2] = 4;
        drum_parts[1] = 1;
        spare = 60000000u;
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->itself == 1000u);
        CHECK(op1f_usage_of(3)->itself == 4000u);
        CHECK(op1f_usage_of(0)->working == 1000000u + 4096u + 3072u);
        CHECK(op1f_usage_of(1)->working == 2048u);
        CHECK(op1f_usage_of(0)->parts == 4);
        CHECK(op1f_usage_of(2)->parts == 4);
        CHECK(op1f_usage_of(1)->parts == 1);
        CHECK(op1f_usage_all()->held == 1000000u + 4096u + 3072u + 2048u);
        CHECK(op1f_usage_all()->free == 60000000u);
    }
    {
        CASE("the period line: the three costliest first, the totals, under 260 characters");
        fresh_start();
        op1f_usage_cycles[0] += 140u * 1600000u;        // fx train 140
        op1f_usage_cycles[1] += 10u * 1600000u;         // maestro 10 + screen 30
        op1f_usage_screen[1] += 30u * 4000u;
        op1f_usage_cycles[2] += 60u * 1600000u;         // lfo 60
        lost_bytes[0] = 2400000u;
        load = 412;
        next_period(1600000000u);
        int found = -1;
        for (int k = 0; k < line_count; ++k)
            if (strncmp(lines[k], "usage: 'fx train'", 17) == 0) found = k;
        CHECK(found >= 0);
        if (found >= 0) {
            const char* l = lines[found];
            printf("line: %s\n", l);
            CHECK(strstr(l, "'fx train' sound 140/140 screen 0/0 memory 2401000; 'lfo' sound 60/60") != 0);
            CHECK(strstr(l, "; 'maestro' sound 10/10 screen 30/30 memory 2000; unit 412/412 packs 210") != 0);
            CHECK(strstr(l, "'zz lost a'") == 0);
            CHECK(strlen(l) < 260u);
        }
        u32 top[SHOWN];
        CHECK(costliest(4, top) == 3 && top[0] == 0 && top[1] == 2 && top[2] == 1);
    }
    {
        CASE("a line cut at 260 characters");
        char line[LINE];
        Writer w = { line, line + LINE - 1 };
        for (int k = 0; k < 40; ++k) put(&w, "0123456789");
        CHECK(strlen(line) == 259u);
        put_u32(&w, 7);
        CHECK(strlen(line) == 259u);
        Writer v = { line, line + LINE - 1 };
        put_u32(&v, 0);
        put(&v, " ");
        put_u32(&v, 4294967295u);
        CHECK(strcmp(line, "0 4294967295") == 0);
    }
    if (failures == 0) printf("usage host test: ok, %d cases\n", cases);
    else printf("usage host test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
