// Host test of the base's measuring unit (module/build_b75_usage.cpp, base 75): per mille from cycles and from
// microseconds over a period, the totals' growth across a wrap, the first period's start, peaks and new peaks, the
// history ring, `off` following base 70's earliest reason still standing (base 76: and back to 0, the pack on again,
// its line once), the memory sums (itself, asks and blocks), the parts, the unit's totals, the order and the cut of the
// period line, the off line once. The other units' answers and the cycle
// counter are stand-ins. Built for a 32-bit target (the card header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/usage_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_b75_usage.py runs it.
#include <cstdio>
#include <cstring>
#include <cstdarg>

typedef unsigned int u32;

enum { MOCK_SLOTS = 128 };
u32 mock_cycles, mock_cycles_high;
static u32 verdicts[MOCK_SLOTS];             // op1f_cards_verdict: 0 the card is used
static u32 lost_first[MOCK_SLOTS], lost_bytes[MOCK_SLOTS], stage_parts[MOCK_SLOTS], lfo_parts[MOCK_SLOTS];
static u32 effect_parts[MOCK_SLOTS], effect_bytes[MOCK_SLOTS], engine_parts[MOCK_SLOTS], engine_bytes[MOCK_SLOTS];
static u32 drum_parts[MOCK_SLOTS], drum_bytes[MOCK_SLOTS];
static u32 spare;
static char lines[16][400];
static int line_count;

#include "../../../module/build_r6e_card.h"
#ifndef OP1F_BUILD_R3_CARD_H
#define OP1F_BUILD_R3_CARD_H
#endif
#include "../../../module/build_r3_base.h"

Op1fCards2 op1f_cards_2;
extern "C" int op1f_cards_verdict(unsigned slot) { return (int)verdicts[slot]; }
extern "C" void op1f_cards_lists() {}
static char stack_line[400];                     // base 77: the stack's line, kept apart from the packs' lines
static int stack_lines;
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) {
    (void)level; (void)file;
    va_list a;
    va_start(a, format);
    if (line == 4) {
        vsnprintf(stack_line, sizeof stack_line, format, a);
        ++stack_lines;
        va_end(a);
        return;
    }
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
extern "C" void op1f_guard_frame() {}                   // base 76: the guard's frame (tools/tests/test_b76_guard.py tests it)

#include "../../../module/build_b75_usage.cpp"

volatile unsigned op1f_usage_audio[3];                  // op1f_audio: the audio handler's cycles, blocks and longest block
u32 op1f_measure_block_most;
extern "C" {
u32 mock_record_start[2];                               // base 77: records 3 and 5's start words
u32 mock_record_last[4];                                // the engine's, the effect's, the master's and the tape's last durations
volatile unsigned op1f_usage_extra_now;                 // base 59's extra sound + 1 while it renders
}

static int failures, cases;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
#define CASE(name) do { ++cases; printf("case: %s\n", name); } while (0)

static Op1fCard cards[4];
static const char* const NAMES[4] = { "fx train", "maestro", "lfo", "zz lost a" };

static void fresh_start() {
    memset(&unit, 0, sizeof unit);
    memset(records, 0, sizeof records);
    memset(&all, 0, sizeof all);
    memset(op1f_usage_sound, 0, sizeof op1f_usage_sound);
    memset(op1f_usage_screen_most, 0, sizeof op1f_usage_screen_most);
    op1f_measure_block_most = 0;
    op1f_usage_audio[1] = op1f_usage_audio[2] = 0;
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
    spare = 0;
    op1f_usage_audio[0] = 0;
    memset(verdicts, 0, sizeof verdicts);
    mock_cycles_high = 7;
    line_count = 0;
    memset(cards, 0, sizeof cards);
    op1f_cards_2.count = 4;
    for (u32 i = 0; i < 4; ++i) {
        strncpy(cards[i].name, NAMES[i], 15);
        op1f_cards_2.slots[i].card = &cards[i];
        op1f_cards_2.slots[i].first = 0x10000000u + i * 0x100000u;
        op1f_cards_2.slots[i].end = op1f_cards_2.slots[i].first + 1000u * (i + 1u);
    }
    memset(&sa, 0, sizeof sa);                          // base 77: the stack
    memset(&sd, 0, sizeof sd);
    memset(&stack, 0, sizeof stack);
    memset(op1f_usage_parts, 0, sizeof op1f_usage_parts);
    op1f_usage_phase = 0;
    op1f_usage_extra_now = 0;
    stack_lines = 0;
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
        op1f_usage_sound[0].cycles = 0xffffff00u;             // a total near its wrap at the start
        unit.sound_at[0] = 0xffffff00u;
        next_period(1000000u);                          // not yet a period
        CHECK(all.periods == 0);
        op1f_usage_sound[0].cycles += 160000000u;             // 100 per mille of 1.6 G, wrapped
        op1f_usage_calls[1] += 16000000u;               // 10 per mille, a sequencer's calls
        op1f_usage_sound[1].cycles += 16000000u;              // and 10 more on the sound's thread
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
        op1f_usage_sound[0].cycles = 800000000u;              // counted before the first frame
        op1f_usage_frame();
        op1f_usage_sound[0].cycles += 16000000u;
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_now == 10);
    }
    {
        CASE("peaks: the heaviest block, its parts summed within it; the tripping call above 1000; frames; new peaks");
        fresh_start();
        op1f_usage_audio[1] = 10;
        op1f_usage_add(0, 100000u);                     // block 10: two parts, 290,000 together: 500 of a block
        op1f_usage_add(0, 190000u);
        op1f_usage_audio[1] = 11;
        op1f_usage_add(0, 200000u);                     // block 11: 200,000, not added to block 10's
        op1f_usage_add(1, 601130u);                     // the call that trips the watchdog: one block of 601,130
        op1f_usage_sub(1, 1130u);                       // a run inside it, another pack's, taken off within the block
        op1f_usage_add(2, 1130u);
        op1f_measure_block_most = 638548u;              // the unit's heaviest block: 1.1 blocks
        op1f_usage_screen_most[2] = 20000u;             // 20 ms in one frame
        op1f_usage_screen_most[3] = 60000u;             // 60 ms in one frame
        for (u32 f = 0; f < 99u; ++f) { mock_cycles += 16000000u; op1f_usage_frame(); }   // 100 frames of 40 ms
        next_period(16000000u);
        CHECK(op1f_usage_of(0)->sound_peak == 500);
        CHECK(op1f_usage_of(0)->sound_now == 1);        // the same adds in the average: 490,000 of 1.6 G, at least 1
        CHECK(op1f_usage_of(1)->sound_peak == 1034);   // 600,000 of 580,498: above 1000
        CHECK(op1f_usage_of(1)->sound_now == 1);        // and the period's average, at least 1
        CHECK(op1f_usage_of(2)->sound_peak == 2);
        CHECK(op1f_usage_of(2)->screen_peak == 0);     // the first period's frames, the start's, give no screen peak
        CHECK(op1f_usage_of(3)->screen_peak == 0);
        CHECK(op1f_usage_all()->sound_peak == 1100);
        for (u32 p = 1; p < 6u; ++p) {                  // nor the next five: the start's first 24 seconds
            op1f_usage_screen_most[2] = 20000u;
            op1f_usage_screen_most[3] = 60000u;
            for (u32 f = 0; f < 99u; ++f) { mock_cycles += 16000000u; op1f_usage_frame(); }
            next_period(16000000u);
            CHECK(op1f_usage_of(2)->screen_peak == 0);
            CHECK(op1f_usage_of(3)->screen_peak == 0);
        }
        op1f_usage_screen_most[2] = 20000u;             // the same frames in the second period: peaks
        op1f_usage_screen_most[3] = 60000u;
        for (u32 f = 0; f < 99u; ++f) { mock_cycles += 16000000u; op1f_usage_frame(); }
        next_period(16000000u);
        CHECK(op1f_usage_of(2)->screen_peak == 500);     // the seventh period's frames: peaks
        CHECK(op1f_usage_of(3)->screen_peak == 1500);
        CHECK(op1f_usage_sound[0].most == 0 && op1f_usage_sound[0].sum == 0);   // read and cleared
        op1f_usage_audio[1] = 12;
        op1f_usage_add(0, 58050u);                      // 100 of a block: lower, the peak holds
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_peak == 500);
        CHECK(op1f_usage_of(1)->sound_peak == 1034);
        op1f_usage_new_peaks();
        op1f_usage_audio[1] = 13;
        op1f_usage_add(0, 58050u);
        op1f_usage_audio[2] = 290249u;                      // the unit's: 500
        next_period(1600000000u);
        CHECK(op1f_usage_of(0)->sound_peak == 100);
        CHECK(op1f_usage_of(1)->sound_peak == 0);
        CHECK(op1f_usage_of(3)->screen_peak == 0);
        CHECK(op1f_usage_all()->sound_peak == 500);
        CHECK(per_mille_over(580498u * 70u, 580498u) == 65535u);
        CHECK(per_mille_over(580498u * 2u + 58050u, 580498u) == 2100u);
    }
    {
        CASE("the history ring: the newest last, the oldest dropped");
        fresh_start();
        for (u32 p = 1; p <= (u32)OP1F_USAGE_HISTORY + 3u; ++p) {
            op1f_usage_sound[2].cycles += p * 1600000u;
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
        CASE("off: base 70's earliest reason still standing, its line said once; a reason giving way to another says none");
        fresh_start();
        lost_first[3] = OP1F_LOST_MEMORY;
        next_period(1600000000u);
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_MEMORY);
        CHECK(line_count >= 1 && strcmp(lines[0], "usage: 'zz lost a' is off: no memory left (3)") == 0);
        lost_first[3] = OP1F_LOST_SLOW;                 // base 76: the memory back in, the slowness still standing
        next_period(1600000000u);
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_SLOW);
        for (int k = 0; k < line_count; ++k) CHECK(strstr(lines[k], "is off") == 0 && strstr(lines[k], "is on again") == 0);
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
        op1f_usage_sound[0].cycles += 140u * 1600000u;        // fx train 140
        op1f_usage_sound[1].cycles += 10u * 1600000u;         // maestro 10 + screen 30
        op1f_usage_screen[1] += 30u * 4000u;
        op1f_usage_sound[2].cycles += 60u * 1600000u;         // lfo 60
        lost_bytes[0] = 2400000u;
        op1f_usage_audio[0] += 412u * 1600000u;
        next_period(1600000000u);
        int found = -1;
        for (int k = 0; k < line_count; ++k)
            if (strncmp(lines[k], "usage: unit ", 12) == 0) found = k;
        CHECK(found >= 0);
        if (found >= 0) {
            const char* l = lines[found];
            printf("line: %s\n", l);
            CHECK(strncmp(l, "usage: unit 412/0 packs 210 held 2400000 free 0 off 0 of 4; 'fx train' sound 140/0 screen 0/0 memory 2401000; 'lfo' sound 60/0", 122) == 0);
            CHECK(strstr(l, "; 'maestro' sound 10/0 screen 30/0 memory 2000") != 0);
            CHECK(strstr(l, "'zz lost a'") == 0);
            CHECK(strlen(l) < 260u);
        }
        u32 top[SHOWN];
        CHECK(costliest(4, top) == 3 && top[0] == 0 && top[1] == 2 && top[2] == 1);
    }
    {
        CASE("an uneven period: the shares are of the cycles that went by, not of four seconds");
        fresh_start();
        op1f_usage_sound[0].cycles += 100000000u;             // 100 M of 2 G: 50 per mille (80 had it been of 1.25 G)
        op1f_usage_screen[0] += 250000u;                // 0.25 s of 5 s: 50 per mille
        op1f_usage_audio[0] += 400000000u;                  // 200 per mille
        next_period(2000000000u);
        CHECK(op1f_usage_of(0)->sound_now == 50);
        CHECK(op1f_usage_of(0)->screen_now == 50);
        CHECK(op1f_usage_all()->sound_now == 200);
        op1f_usage_sound[0].cycles += 100000000u;
        op1f_usage_audio[0] += 100000000u;
        next_period(1700000000u);                       // a later frame: 1.7 G
        CHECK(op1f_usage_of(0)->sound_now == 59);
        CHECK(op1f_usage_all()->sound_now == 59);
    }
    {
        CASE("a total that went down (a pack's subtraction before the add around it) gives 0 and keeps its start");
        fresh_start();
        op1f_usage_sound[1].cycles += 16000000u;              // maestro: 10 per mille
        next_period(1600000000u);
        CHECK(op1f_usage_of(1)->sound_now == 10);
        op1f_usage_calls[1] -= 3200000u;                // a note heard inside its tick, taken off; the tick's add comes later
        op1f_usage_sound[0].cycles += 3200000u;               // to the pack whose code ran
        next_period(1600000000u);
        CHECK(op1f_usage_of(1)->sound_now == 0);
        CHECK(op1f_usage_of(0)->sound_now == 2);
        op1f_usage_calls[1] += 3200000u + 8000000u;     // the tick: its own 5 per mille and the note's 2 inside it
        next_period(1600000000u);
        CHECK(op1f_usage_of(1)->sound_now == 5);
        CHECK(op1f_usage_all()->packs_now == 5);
    }
    {
        CASE("no frame for 2^32 cycles or more: the period is dropped, the next begins anew");
        fresh_start();
        op1f_usage_sound[0].cycles += 500000000u;
        mock_cycles += 1700000000u;                     // 2^32 + 1.7 G cycles went by: the low word wraps, the high word
        mock_cycles_high += 2;                          // counts two
        line_count = 0;
        op1f_usage_frame();
        CHECK(all.periods == 0);
        op1f_usage_sound[0].cycles += 16000000u;
        next_period(1600000000u);
        CHECK(all.periods == 1);
        CHECK(op1f_usage_of(0)->sound_now == 10);
        mock_cycles_high = 0;                           // a high word that does not count: the low word's difference stands
        op1f_usage_frame();
        op1f_usage_sound[0].cycles += 32000000u;
        next_period(1600000000u);
        CHECK(all.periods == 2);
        CHECK(op1f_usage_of(0)->sound_now == 20);
    }
    {
        CASE("a slot whose card the base does not use is named '?', its pointer never read");
        fresh_start();
        verdicts[2] = 1;
        op1f_cards_2.slots[2].card = (const Op1fCard*)0x10;      // an address no read may touch
        next_period(1600000000u);
        CHECK(strcmp(op1f_usage_of(2)->name, "?") == 0);
        CHECK(strcmp(op1f_usage_of(1)->name, "maestro") == 0);
    }
    {
        CASE("off reaches the record at the next frame, not the next period (a stage switched off while playing)");
        fresh_start();
        next_period(1600000000u);
        CHECK(op1f_usage_of(3)->off == 0);
        lost_first[3] = OP1F_LOST_SLOW;
        mock_cycles += 16000000u;                       // one frame later, mid-period
        line_count = 0;
        op1f_usage_frame();
        CHECK(all.periods == 1);
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_SLOW);
        CHECK(line_count == 1 && strcmp(lines[0], "usage: 'zz lost a' is off: too slow, until the next start (5)") == 0);
        next_period(1600000000u);
        for (int k = 0; k < line_count; ++k) CHECK(strstr(lines[k], "is off") == 0);
    }
    {
        CASE("base 76: off follows a back at the next frame: the pack runs again, its line once; a later off says its own again");
        fresh_start();
        next_period(1600000000u);
        lost_first[3] = OP1F_LOST_BUDGET;               // a stage left aside for the budget
        mock_cycles += 16000000u;
        line_count = 0;
        op1f_usage_frame();
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_BUDGET);
        CHECK(line_count == 1 && strcmp(lines[0], "usage: 'zz lost a' is off: the sound budget was full (1)") == 0);
        lost_first[3] = 0;                              // it came in later: every part back in
        mock_cycles += 16000000u;
        line_count = 0;
        op1f_usage_frame();
        CHECK(all.periods == 1);
        CHECK(op1f_usage_of(3)->off == 0);
        CHECK(line_count == 1 && strcmp(lines[0], "usage: 'zz lost a' is on again") == 0);
        next_period(1600000000u);                       // said once, and nothing for the packs never off
        for (int k = 0; k < line_count; ++k) CHECK(strstr(lines[k], "is on again") == 0 && strstr(lines[k], "is off") == 0);
        CHECK(op1f_usage_of(3)->off == 0);
        lost_first[3] = OP1F_LOST_SLOW;                 // off again later: its line again
        mock_cycles += 16000000u;
        line_count = 0;
        op1f_usage_frame();
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_SLOW);
        CHECK(line_count == 1 && strcmp(lines[0], "usage: 'zz lost a' is off: too slow, until the next start (5)") == 0);
        lost_first[3] = 0;                              // and back once more, seen at a period's end: the same one line
        next_period(1600000000u);
        int on = 0;
        for (int k = 0; k < line_count; ++k) if (strcmp(lines[k], "usage: 'zz lost a' is on again") == 0) ++on;
        CHECK(on == 1 && op1f_usage_of(3)->off == 0);
    }
    {
        CASE("base 76: an effect or a wave off for one call is too slow until a pick, not until the next start");
        fresh_start();
        next_period(1600000000u);
        lost_first[3] = OP1F_LOST_SLOW_PICK;
        mock_cycles += 16000000u;
        line_count = 0;
        op1f_usage_frame();
        CHECK(op1f_usage_of(3)->off == OP1F_LOST_SLOW_PICK);
        CHECK(line_count == 1 && strcmp(lines[0], "usage: 'zz lost a' is off: too slow (7)") == 0);
    }
    {
        CASE("the gate holds no measure: shares that wobble under the same packs say no line past the first and the hold");
        fresh_start();
        int said = 0;
        for (u32 p = 0; p < 12; ++p) {
            op1f_usage_sound[0].cycles += (100u + (p & 1u) * 90u) * 1600000u;   // 100, 190, 100, ...: the order stays
            op1f_usage_sound[2].cycles += (20u + (p & 1u) * 30u) * 1600000u;
            next_period(1600000000u);
            if (p >= (u32)QUIET_FIRST)
                for (int k = 0; k < line_count; ++k)
                    if (strncmp(lines[k], "usage: unit", 11) == 0) ++said;
        }
        CHECK(said == 0);
        op1f_usage_sound[1].cycles += 500u * 1600000u;        // another pack among the three: a line
        next_period(1600000000u);
        CHECK(line_count == 1 && strncmp(lines[0], "usage: unit", 11) == 0);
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
    {
        CASE("base 77: a pack's part is placed by its kind and the phase, and taken off the unit's row it ran in");
        fresh_start();
        op1f_usage_audio[1] = 100;                                      // block 100
        op1f_usage_part_add(0, 5000, OP1F_USAGE_KIND_STAGE);            // before the live render: the master's stage
        op1f_usage_part_add(0, 7000, OP1F_USAGE_KIND_EFFECT);           // the master's effect, a pack's
        op1f_usage_extra_now = 3;                                       // an extra on synth 3
        op1f_usage_part_add(1, 2000, OP1F_USAGE_KIND_ENGINE);
        op1f_usage_extra_now = 0;
        op1f_usage_live();
        op1f_usage_part_add(1, 30000, OP1F_USAGE_KIND_ENGINE);          // the live engine
        mock_record_start[0] = 1000; mock_record_start[1] = 900;        // record 5 not yet begun: an LFO in the voice loop
        op1f_usage_part_add(2, 1000, OP1F_USAGE_KIND_LFO);
        mock_record_start[1] = 1100;                                    // record 5 begun: the lane LFO
        op1f_usage_part_add(2, 500, OP1F_USAGE_KIND_LFO);
        op1f_usage_part_add(0, 20000, OP1F_USAGE_KIND_EFFECT);          // fx train's train in the sound's effect
        op1f_usage_sub(0, 4000);                                        // kind 0 here: the same pack's run inside it
        u32 keys = 0;
        for (u32 k = 0; k < (u32)OP1F_USAGE_PARTS; ++k) if (op1f_usage_parts[k].key) ++keys;
        CHECK(keys == 8);                                               // the sub of kind 0 a part of its own
        mock_record_last[0] = 100000; mock_record_last[1] = 40000; mock_record_last[2] = 30000; mock_record_last[3] = 8000;
        u32 sounds[1] = { 2 }, costs[1] = { 50000 };
        op1f_usage_audio[0] = 1000000;
        op1f_usage_block(1, 1, sounds, costs);
        CHECK(sa.pending.unit[U_ENGINE] == 100000u - 30000u - 1000u);
        CHECK(sa.pending.unit[U_EFFECT] == 40000u - 500u - 20000u);
        CHECK(sa.pending.unit[U_MASTER] == 30000u - 7000u);
        CHECK(sa.pending.unit[U_TAPE] == 8000u);
        CHECK(sa.pending.extra[0] == 48000u);
        CHECK(sa.pending.parts == 7u);                                  // the kind-0 sub alone stands below 0: left out
        op1f_usage_audio[1] = 101;                                      // the next block: the one before gets its whole
        op1f_usage_audio[0] = 1000000 + 400000;
        op1f_usage_block(1, 0, sounds, costs);
        CHECK(sa.top_n == 1 && sa.top[0].whole == 400000u && sa.top[0].block == 100u);
        CHECK(sa.rest_most == 400000u - (69000u + 19500u + 23000u + 8000u + 48000u + 5000u + 7000u + 2000u + 30000u + 1000u + 500u + 20000u));
    }
    {
        CASE("base 77: the moment is a window's eighth heaviest block; the stack adds up; FREE; the line");
        fresh_start();
        u32 busy = 0, sounds[1] = { 0 }, costs[1] = { 0 };
        for (u32 b = 512; b < 512u * 3u + 2u; ++b) {                     // two windows whole, of blocks 300,000 cycles
            op1f_usage_audio[1] = b;
            op1f_usage_live();
            op1f_usage_part_add(0, 60000, OP1F_USAGE_KIND_ENGINE);
            mock_record_last[0] = 160000; mock_record_last[1] = 40000; mock_record_last[2] = 30000; mock_record_last[3] = 20000;
            op1f_usage_block(3, 0, sounds, costs);
            busy += (b == 600u || b == 700u) ? 560000u : 300000u;       // two heavy blocks in the first window: no moment
            op1f_usage_audio[0] = busy;
        }
        CHECK(sa.peak_seq >= 1u && sa.peak.whole == 300000u);
        op1f_usage_audio[0] += 0;
        next_period(1600000000u);
        CHECK(stack.total_peak == 517u);                                // 300,000 of 580,498
        CHECK(stack.free == 0u);                                        // the period's two heavy blocks in the replay: the
        CHECK(op1f_sound_free() == 0u);                                 // rest's heaviest block 534 + the other rows' 430
        u32 sum = 0, found = 0;
        for (u32 i = 0; i < stack.count; ++i) {
            sum += stack.row[i].peak;
            if (strcmp(stack.row[i].name, "fx train") == 0 && strcmp(stack.row[i].where, "ENGINE") == 0 && stack.row[i].unit == 0) found = 1;
            if (i > 0) CHECK(stack.row[i - 1u].peak >= stack.row[i].peak);
        }
        CHECK(found);
        CHECK(sum == stack.total_peak);
        CHECK(strcmp(stack.row[stack.count - 1u].name, "THE REST") == 0 || stack.row[stack.count - 1u].peak <= stack.row[0].peak);
        CHECK(stack.live == 3u);
        CHECK(stack_lines == 1 && strncmp(stack_line, "usage: stack synth 4: ", 22) == 0 && strlen(stack_line) < 260u);
        printf("  %s\n", stack_line);
        // A pack's effect coupled after the moment, in the same window (no new moment): its heaviest block counts at once.
        for (u32 b = 512u * 3u + 2u; b < 1900u; ++b) {
            op1f_usage_audio[1] = b;
            op1f_usage_live();
            op1f_usage_part_add(0, 60000, OP1F_USAGE_KIND_ENGINE);
            op1f_usage_part_add(1, 58050, OP1F_USAGE_KIND_EFFECT);      // 100 per mille, inside the effect's record
            mock_record_last[1] = 40000u + 58050u;
            op1f_usage_block(3, 0, sounds, costs);
            busy += 300000u + 58050u;
            op1f_usage_audio[0] = busy;
        }
        u32 seq = sa.peak_seq;
        next_period(1600000000u);
        CHECK(sa.peak_seq == seq && stack.total_peak == 517u);          // the moment as it was
        CHECK(stack.free == 900u - (430u + 87u + 100u));                 // the replay: 617
        CHECK(op1f_sound_free() == 283u);
        for (u32 b = 1900u; b < 2000u; ++b) {                           // the effect taken off again
            op1f_usage_audio[1] = b;
            op1f_usage_live();
            op1f_usage_part_add(0, 60000, OP1F_USAGE_KIND_ENGINE);
            mock_record_last[1] = 40000u;
            op1f_usage_block(3, 0, sounds, costs);
            busy += 300000u;
            op1f_usage_audio[0] = busy;
        }
        next_period(1600000000u);
        CHECK(stack.free == 900u - 517u);                               // a part gone drops out
    }
    {
        CASE("base 77: the widest stack line stays under 260 characters with its prefix");
        fresh_start();
        stack.count = OP1F_STACK_ROWS;
        stack.live = 8;
        stack.total_now = 65535; stack.total_peak = 65535;
        for (u32 i = 0; i < stack.count; ++i) {
            memcpy(stack.row[i].name, "ABCDEFGHIJKLMNO", 16);
            memcpy(stack.row[i].where, "EXTRA 16", 9);
            stack.row[i].now = 65535; stack.row[i].peak = 65535;
        }
        say_stack(1);
        CHECK(stack_lines == 1 && strlen(stack_line) + 36u <= 260u + 36u && strlen(stack_line) == 259u);
    }
    if (failures == 0) printf("usage host test: ok, %d cases\n", cases);
    else printf("usage host test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
