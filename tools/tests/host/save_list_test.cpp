// Host test of the room made early in the unit's list of what can be saved (module/build_b86_save_list.cpp, base 86).
// The unit is a small model: the list (its entries, its room, and a move to a bigger block when a full one takes one
// more), the background worker (at rest, or in the middle of a save, when it reads the block it began with), the disk mode, the
// settings' sections, and the two sequencers, which join the list at their first use and stop the unit when a section of
// theirs is missing. A list that moves while the worker is in a save is the stop the part is there against. An address the
// part has no business with ends the test. Built with OP1F_BEFORE it is the unit without the part. For a 32-bit target:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/save_list_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_save_list.py runs it.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef unsigned int u32;

enum { AT_REST = 0, IN_A_SAVE = 1 };
enum { KEPT = 0x84934f7c, FRAME = 0x84934fa0, BLOCK = 0x8c26b3e8 };
struct Unit {
    u32 block, entries, room, made;          // the list
    int worker;                              // AT_REST, IN_A_SAVE
    u32 name, rests_in, rests_for, kept;     // what the worker's task shows
    u32 disk;                                // the disk mode
    int section[4];                          // the settings: 1 there, 0 not, 2 there and no section
    int used[2];                             // the two sequencers
    int asked[2];                            // calls of each
    int stopped;                             // the unit stopped
    int moves;
    int values;                              // settings' values made and not given back
    int most_pieces;                         // the most pieces of work in one frame
    int pieces;
};
static Unit u;
static char lines[8][320];
static int said;

static u32 read_word(u32 a) {
    switch (a) {
    case 0x84d21090u: return u.made;
    case 0x84d2109cu: return u.block;
    case 0x84d210a0u: return u.block + 4u * u.entries;
    case 0x84d210a4u: return u.block + 4u * u.room;
    case 0x84d25bccu: return u.disk;
    case 0x849350d0u: return u.kept;
    case 0x849350d0u + 52u: return u.name;
    case KEPT + 0xacu: return u.worker == AT_REST ? u.rests_in : 0x8c0a1234u;
    case KEPT + 0x18u: return FRAME;
    case FRAME + 4u: return u.worker == AT_REST ? u.rests_for : 0x8fca1eb0u;
    }
    printf("read of 0x%08x, where the part has no business\n", a);
    exit(3);
}
static void join() {
    if (u.entries == u.room) {
        u.room += u.room >> 1;
        u.block += 0x100000u;
        ++u.moves;
        if (u.worker == IN_A_SAVE) u.stopped = 1;               // the worker goes on through the block given back
    }
    ++u.entries;
}
static void* use(int k) {                                       // a sequencer's use, the owner's or the part's
    if (!u.used[k]) {
        if (u.section[2 * k] != 1 || u.section[2 * k + 1] != 1) { u.stopped = 1; return 0; }
        join();
        join();
        u.used[k] = 1;
    }
    return &u;
}
static void* ask(int k) { ++u.asked[k]; ++u.pieces; return use(k); }
static void* finger() { return ask(0); }
static void* pattern() { return ask(1); }
static void make_value(void* value, int kind) { memset(value, 0, 12); ((unsigned char*)value)[4] = (unsigned char)kind; ++u.values; }
static void drop_value(void* value) { (void)value; --u.values; }
static int read_settings(int file, const char* group, const char* name, void* value) {
    static const char* const NAMES[] = { "ok_synth", "ok_drum", "drumseq_synth", "drumseq_drum" };
    ++u.pieces;
    if (file != 0 || strcmp(group, "sequencers") != 0) return 0;
    for (int i = 0; i < 4; ++i)
        if (strcmp(name, NAMES[i]) == 0 && u.section[i]) { ((unsigned char*)value)[4] = u.section[i] == 1 ? 7 : 1; return 1; }
    return 0;
}
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) {
    (void)level; (void)file; (void)line;
    va_list more;
    va_start(more, format);
    vsnprintf(lines[said < 7 ? said : 7], sizeof lines[0], format, more);
    va_end(more);
    ++said;
}

#define RD32(a) read_word(a)
#define STOCK_JSON_MAKE make_value
#define STOCK_JSON_DESTROY drop_value
#define STOCK_SETTINGS_READ read_settings
#define STOCK_FINGER finger
#define STOCK_PATTERN pattern
#if defined(_MSC_VER)
#define asm(name)                                                // a name for the linker: this one program needs none
#endif
#include "../../../module/build_b86_save_list.cpp"

static int failures;
static void check(int ok, const char* name) { printf("check %s: %s\n", ok ? "ok" : "FAIL", name); if (!ok) ++failures; }

static void start(u32 entries, u32 room) {                       // a new start of the unit
    memset(&u, 0, sizeof u);
    memset(&at, 0, sizeof at);
    memset(lines, 0, sizeof lines);
    said = 0;
    u.block = BLOCK;
    u.entries = entries;
    u.room = room;
    u.made = 1;
    u.kept = KEPT;
    u.name = 0x6f576742u;
    u.rests_in = 0x8c04fea2u;
    u.rests_for = 0x8d4eadfeu;
    for (int i = 0; i < 4; ++i) u.section[i] = 1;
}
static void frames(int n) {
    for (int i = 0; i < n; ++i) {
        u.pieces = 0;
#ifndef OP1F_BEFORE
        op1f_save_list_frame();
#endif
        if (u.pieces > u.most_pieces) u.most_pieces = u.pieces;
    }
}
static int nothing_done() { return u.asked[0] == 0 && u.asked[1] == 0 && u.moves == 0 && !u.stopped && u.values == 0; }
static int line_is(const char* words) { return said == 1 && strcmp(lines[0], words) == 0; }

int main() {
    start(92, 94);
    frames(200);
    check(u.used[0] && u.used[1] && u.entries == 96 && u.room == 141 && u.moves == 1 && !u.stopped && u.values == 0
          && line_is("save list: 92 of 94 before, 96 of 141 after (finger ready, pattern ready; frame 36)"),
          "a start with 92 of 94: both sequencers ready within a second, 96 of 141, one line");
    check(u.most_pieces == 1, "one piece of the work a frame");

    start(93, 94);
    frames(200);
    u.worker = IN_A_SAVE;
    use(0);
    check(!u.stopped, "a full list, a long save, and the finger sequencer's first use: the unit goes on");
    start(92, 94);
    frames(200);
    u.worker = IN_A_SAVE;
    use(0);
    use(1);
    check(!u.stopped, "both sequencers' first use in one long save: the unit goes on");

    start(92, 94);
    u.worker = IN_A_SAVE;
    frames(100);
    int before = nothing_done() && said == 0;
    u.worker = AT_REST;
    frames(30);
    before = before && u.pieces == 0 && nothing_done();
    frames(6);
    check(before && u.asked[0] == 1 && u.asked[1] == 1 && u.room == 141 && said == 1, "a busy worker: nothing until it rested in thirty frames in a row");

    start(92, 94);
    for (int i = 0; i < 40; ++i) { u.worker = AT_REST; frames(29); u.worker = IN_A_SAVE; frames(1); }
    check(nothing_done() && said == 0, "a worker that rests twenty-nine frames at a time: nothing yet");

    start(92, 94);
    u.worker = IN_A_SAVE;
    frames(3700);
    int gave_up = nothing_done() && line_is("save list: the background worker did not rest in 3600 frames: nothing done, 92 of 94");
    u.worker = AT_REST;
    frames(5000);
    check(gave_up && nothing_done() && said == 1, "a worker that never rests: given up after 3600 frames with one line, and nothing later");

    start(92, 94);
    u.disk = 1;
    frames(9000);
    int shut = nothing_done() && said == 0;
    u.disk = 0;
    frames(30);
    shut = shut && nothing_done();
    frames(6);
    check(shut && u.room == 141 && said == 1, "the disk mode open: nothing and no frame counted; closed again: done after thirty frames");

    start(92, 94);
    frames(33);                                                   // the finger's three pieces are done
    int half = u.used[0] && !u.used[1] && u.entries == 94 && u.moves == 0;
    u.disk = 1;
    frames(500);
    half = half && !u.used[1];
    u.disk = 0;
    u.worker = IN_A_SAVE;
    frames(500);
    half = half && !u.used[1] && said == 0;
    u.worker = AT_REST;
    frames(200);
    check(half && u.used[1] && u.room == 141 && !u.stopped && said == 1, "a disk mode opened, then a save begun between two pieces: the rest waits for both");

    start(92, 94);
    u.made = 0;
    frames(100);
    int waits = nothing_done();
    u.made = 1;
    frames(100);
    check(waits && u.room == 141, "a list the start has not made yet: waited for");

    int none = 1;
    for (int which = 0; which < 5; ++which) {
        start(92, 94);
        if (which == 0) u.name = 0x6e69616du;
        if (which == 1) u.rests_in = 0x8c04fea4u;
        if (which == 2) u.rests_for = 0x8d4eae00u;
        if (which == 3) u.kept = 0x11802ff4u;
        if (which == 4) u.kept = 0;
        frames(4000);
        none = none && nothing_done() && said == 1;
    }
    check(none, "a firmware whose worker is not the one known (its name, where it rests, where its registers are kept): nothing is called");

    int kept = 1;
    for (int which = 0; which < 8; ++which) {
        start(92, 94);
        u.section[which & 3] = which < 4 ? 0 : 2;
        frames(4000);
        int k = (which & 3) >> 1;
        kept = kept && !u.stopped && u.asked[k] == 0 && u.asked[1 - k] == 1 && u.values == 0 && said == 1 && strstr(lines[0], "not in the settings: left") != 0;
    }
    check(kept, "settings without one of the four sections: that sequencer is left to its first use, and the unit does not stop at the start");

    start(92, 94);
    use(0);
    frames(200);
    check(u.entries == 96 && u.room == 141 && u.moves == 1 && !u.stopped && line_is("save list: 94 of 94 before, 96 of 141 after (finger ready, pattern ready; frame 36)"),
          "the finger sequencer used already: it joins nothing again");
    start(92, 94);
    use(0);
    use(1);
    frames(200);
    check(u.entries == 96 && u.room == 141 && nothing_done() == 0 && u.asked[0] == 0 && u.asked[1] == 0 && line_is("save list: 96 of 141, room enough: left alone (frame 31)"),
          "both used already, or a pack made the room: left alone");

    start(92, 94);
    frames(20000);
    check(u.asked[0] == 1 && u.asked[1] == 1 && said == 1, "once a start");

    if (!failures) printf("save list host test: ok\n");
    return failures ? 1 : 0;
}
