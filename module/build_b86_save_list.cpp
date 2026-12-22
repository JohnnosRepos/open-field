// Base 86: room in the unit's list of what can be saved, made early. Nothing in it is made for one pack.
//
// From regguard, a pack by atticusmas (https://github.com/atticusmas/open-field-regguard), who found the stop, replayed it in
// his emulator and ran the pack on his own unit (open-field issue 115). MIT License, Copyright (c) 2026 atticusmas: the notice
// is in builder/regguard.LICENSE, and THIRD-PARTY.md says what came from it.
//
// What it prevents. The unit saves changed sounds and settings in the background: its background worker goes through a
// list of everything that can be saved. After a start that list is nearly full, and the finger and the pattern
// sequencer join it only when they are first used. A list that is full moves to a bigger block, and a worker that is in
// the middle of a long save (a drum sound with a long recording) goes on reading the old one: the unit stops. So shift +
// T1 in the sequencer, soon after a drum sound was changed, could stop it.
//
// What it does (op1f_save_list_frame, once a frame from the base's frame function, on the display thread, until it is
// finished): once a start, while the worker rests, it asks the firmware for the two sequencers' data, as their first
// use does. The list then moves while nobody reads it, and has room for the rest of the session. Nothing is written to
// the disk by it, and no place of the firmware is changed for it.
//
// When. The base's first frame comes after the start's last step, so the settings are read and the sounds loaded. From
// there it waits until the worker rested in RESTED frames in a row with the disk mode closed; a frame in which the
// worker is busy or the disk mode is open begins the count again. One piece of the work a frame, each behind that same
// look, so that no frame takes long. After TRIES frames in all without it (those with the disk mode open not counted) it
// gives up and says so: the unit is then as it was without this part.
//
// When not. With ROOM_ENOUGH places free the list is left alone (a pack that does the same, regguard itself, came
// first). A sequencer that was used already answers at once and joins nothing again. And a sequencer is asked for only
// when the settings hold both its sections, the synth's and the drum's: the firmware stops the unit at its first use
// when one is missing, which must not become a stop at every start. Each section is read by the function the
// sequencer itself reads it by.
//
// The two functions are not held to a sum of their own. The loader holds every place of the base's table to its sum
// before it takes the base in, all of them or none, so this code runs in one firmware only, like every other call of
// the base's. And here nothing is called before the worker's name and the two places it rests at were all found as
// they are in that firmware.
//
// Threads: the display thread alone. The worker runs only while the display thread waits, so a save asked for meanwhile
// begins when this is done; the one wait in here is for another thread that has the settings in hand. No division, no
// runtime. Compiled for the PC with OP1F_HOST defined, by a harness
// (tools/tests/host/save_list_test.cpp) that defines the stand-ins named below before it takes this file in.

typedef unsigned int u32;
typedef unsigned char u8;

struct Json { u32 word; u8 kind, rest[11]; };                               // a value of the firmware's: 12 bytes, 16 kept
enum { JSON_NULL = 0, JSON_OBJECT = 7 };

typedef void (*JsonMakeFn)(void* value, int kind);
typedef void (*JsonDestroyFn)(void* value);
typedef int (*SettingsReadFn)(int file, const char* group, const char* name, void* value);   // 0x8d4f1b64: 0 when it is not there
typedef void* (*SequencerFn)();                                             // 0x8fc9bed8 the finger's data, 0x8fc9d988 the pattern's

#ifdef OP1F_HOST
// The harness's: RD32, op1f_log, STOCK_JSON_MAKE, STOCK_JSON_DESTROY, STOCK_SETTINGS_READ, STOCK_FINGER, STOCK_PATTERN.
#else
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) asm("op1f_log");
#define RD32(a) (*(const volatile u32*)(a))
#define STOCK_JSON_MAKE ((JsonMakeFn)0x8c085ba8u)
#define STOCK_JSON_DESTROY ((JsonDestroyFn)0x8c0844e0u)
#define STOCK_SETTINGS_READ ((SettingsReadFn)0x8d4f1b64u)
#define STOCK_FINGER ((SequencerFn)0x8fc9bed8u)
#define STOCK_PATTERN ((SequencerFn)0x8fc9d988u)
#endif

static const char LOG_FILE[] = "../src/main/op1f_save_list.cpp";
static const u32 LIST_MADE = 0x84d21090u;                    // not 0 once the list is there (its first byte)
static const u32 LIST = 0x84d21098u;                         // the list: +4 its first entry, +8 its end, +0xc the end of its room
static const u32 DISK_OPEN = 0x84d25bccu;                    // not 0 while the disk mode is open
static const u32 WORKER = 0x849350d0u;                       // the background worker's task: +0 where its registers are kept, +52 its name
static const u32 WORKER_NAME = 0x6f576742u;                  // "BgWo", the name's first four letters
static const u32 RESTS_IN = 0x8c04fea2u;                     // the address a task that waits goes on from
static const u32 RESTS_FOR = 0x8d4eadfeu;                    // and the one the worker's own wait for a job answers to
enum { KEPT_PC = 0xac, KEPT_FP = 0x18, MEMORY = 0x84000000, MEMORY_END = 0x90000000 };
enum { RESTED = 30, TRIES = 3600, ROOM_ENOUGH = 16 };        // half a second; a minute; places
enum { FINGER = 0, PATTERN = 1, SEQUENCERS = 2 };
enum { ASK = 2, FINISHED = SEQUENCERS << 2 };                // a step: the sequencer << 2, and its piece: 0 and 1 its sections, ASK

// The settings' sections of the two, the synth's and the drum's.
static const char* const SECTIONS[SEQUENCERS][2] = { { "ok_synth", "ok_drum" }, { "drumseq_synth", "drumseq_drum" } };

static struct {
    u32 step;                                                // the step that comes next; FINISHED
    u32 rested;                                              // frames in a row the worker rested in
    u32 tries;                                               // frames looked at
    u32 before, room;                                        // the list's entries and places at the first step
    u32 left;                                                // a bit a sequencer left alone
} at;

static u32 entries() { return (RD32(LIST + 8u) - RD32(LIST + 4u)) >> 2; }
static u32 places() { return (RD32(LIST + 12u) - RD32(LIST + 4u)) >> 2; }

static int in_memory(u32 a) { return a >= (u32)MEMORY && a < (u32)MEMORY_END && (a & 3u) == 0; }

// 1 while the background worker waits for its next job.
static int worker_rests() {
    if (RD32(WORKER + 52u) != WORKER_NAME) return 0;
    u32 kept = RD32(WORKER);
    if (!in_memory(kept) || RD32(kept + (u32)KEPT_PC) != RESTS_IN) return 0;
    u32 frame = RD32(kept + (u32)KEPT_FP);
    return in_memory(frame) && RD32(frame + 4u) == RESTS_FOR;
}

// 1 when the settings hold this section.
static int section_there(const char* section) {
    Json value;
    STOCK_JSON_MAKE(&value, JSON_NULL);
    int there = STOCK_SETTINGS_READ(0, "sequencers", section, &value) != 0 && value.kind == (u8)JSON_OBJECT;
    STOCK_JSON_DESTROY(&value);
    return there;
}

extern "C" void op1f_save_list_frame() asm("op1f_save_list_frame");
extern "C" void op1f_save_list_frame() {
    if (at.step == (u32)FINISHED) return;
    if (RD32(DISK_OPEN) != 0) { at.rested = 0; return; }
    if (at.tries == (u32)TRIES) {
        at.step = FINISHED;
        op1f_log(2, LOG_FILE, 1, "save list: the background worker did not rest in %u frames: nothing done, %u of %u", at.tries, entries(), places());
        return;
    }
    ++at.tries;
    if ((RD32(LIST_MADE) & 0xffu) == 0 || !worker_rests()) { at.rested = 0; return; }
    if (at.rested < (u32)RESTED) { ++at.rested; return; }
    if (at.step == 0) {
        at.before = entries();
        at.room = places();
        if (at.room - at.before >= (u32)ROOM_ENOUGH) {
            at.step = FINISHED;
            op1f_log(3, LOG_FILE, 2, "save list: %u of %u, room enough: left alone (frame %u)", at.before, at.room, at.tries);
            return;
        }
    }
    u32 k = at.step >> 2, piece = at.step & 3u;
    if (piece != (u32)ASK) {
        if (!section_there(SECTIONS[k][piece])) at.left |= 1u << k;
        ++at.step;
        return;
    }
    if (((at.left >> k) & 1u) == 0) (k == (u32)FINGER ? STOCK_FINGER : STOCK_PATTERN)();
    at.step = (k + 1u) << 2;
    if (at.step != (u32)FINISHED) return;
    op1f_log(at.left ? 2 : 3, LOG_FILE, 3, "save list: %u of %u before, %u of %u after (finger %s, pattern %s; frame %u)", at.before, at.room, entries(), places(),
             at.left & 1u ? "not in the settings: left" : "ready", at.left & 2u ? "not in the settings: left" : "ready", at.tries);
}
