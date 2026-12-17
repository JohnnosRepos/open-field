// Host test of the memory unit's spare memory (module/build_r5_memory.cpp): where packs' asks and the base's own are
// given, stretch by stretch, with the stretches of memory found at the start. One case a run (the unit keeps its state
// in its own statics), named by the first argument; `list` names them all. Built for a 32-bit target (the card header
// holds four-byte addresses):
//   em++ -std=c++17 -DOP1F_HOST -DOP1F_SPARE_R19_HOST -sALLOW_MEMORY_GROWTH=1 -I module -I tools/tests/host/spare
//        tools/tests/host/spare_test.cpp -o <out>.js && node <out>.js <case>
// tools/tests/test_spare.py runs it, every case.
//
// The stand-ins: the unit's addresses 0x82000000..0x8a000000 are PC memory (mock_spare_words); heap 0 hands out PC
// memory up to its free count; heap 1 hands out the unit's addresses from where its last block ended, as the C
// runtime's heap does from its top; the door answers the rest of the loader's room as a case sets it; the cards list
// holds the cases' cards. Every heap call must come with interrupts masked.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef unsigned int u32;

static const u32 RAM_FROM = 0x82000000u, RAM_TO = 0x8a000000u;
static u32* ram;
static int failures;
static char lines[256][200];
static int line_count;

#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

unsigned* mock_spare_words(unsigned address, unsigned bytes) {
    if (address < RAM_FROM || address > RAM_TO || bytes > RAM_TO - address) {
        std::printf("FAIL: spare words outside the stand-in: 0x%08x, %u bytes\n", address, bytes);
        std::exit(2);
    }
    return ram + ((address - RAM_FROM) >> 2);
}

static unsigned masked;
static int unmasked_heap_calls;
unsigned mock_mask() {
    ++masked;
    return 0;
}
void mock_unmask(unsigned) {
    --masked;
}

// Heap 0: PC memory. Heap 1: the unit's addresses, from heap1_next on, heap1_free bytes free.
static u32 heap0_free = 0;
static u32 heap1_next = 0x82c00048u, heap1_free = 0, heap1_takes = 0, heap1_largest_cut = 0;
void* mock_heap_take(int index, unsigned bytes) {
    if (!masked) ++unmasked_heap_calls;
    if (index == 0) {
        if (bytes > heap0_free) return 0;
        heap0_free -= bytes;
        return std::calloc(1, bytes);
    }
    if (index == 1) {
        ++heap1_takes;
        if (bytes + 8u > heap1_free - heap1_largest_cut || heap1_free < 8u) return 0;
        u32 at = heap1_next + 8u;                       // a block's head before it, as the runtime's heap keeps one
        heap1_next += bytes + 8u;
        heap1_free -= bytes + 8u;
        return (void*)(unsigned long)at;
    }
    return 0;
}
int mock_heap_free(int index) {
    if (!masked) ++unmasked_heap_calls;
    return index == 0 ? (int)heap0_free : index == 1 ? (int)heap1_free : -1;
}

#include "../../../module/build_r5_memory.cpp"

// The cards unit, the log, the lost-place box and the door.
Op1fCards2 op1f_cards_2;
static u32 cards_used;
extern "C" void op1f_cards_lists() {}
extern "C" int op1f_cards_verdict(unsigned slot) {
    return slot < cards_used ? 0 : 1;
}
extern "C" void op1f_log(int, const char*, int, const char* format, ...) {
    va_list a;
    va_start(a, format);
    if (line_count < 256) std::vsnprintf(lines[line_count++], sizeof lines[0], format, a);
    va_end(a);
}
extern "C" void op1f_lost_told(unsigned, const char*, unsigned, unsigned, unsigned) {}
extern "C" void op1f_lost_hold(unsigned, const char*, unsigned, unsigned) {}
static int door_answers = 0;
static u32 door_first = 0, door_end = 0;
extern "C" int op1f_door_room_rest(unsigned* first, unsigned* end) {
    if (!door_answers) return 0;
    *first = door_first;
    *end = door_end;
    return 1;
}

// A pack's card with its memory asks (up to eight), in the cards list's next slot; its pack's room from `first` to `end`.
struct Pack {
    Op1fCard card;
    Op1fAsk asks[8];
    Op1fMemory tables[8];
};
static Pack packs[32];
static void pack(const char* name, const u32* bytes, u32 count, u32 first = 0x85000000u, u32 end = 0x85010000u) {
    Pack* p = &packs[cards_used];
    std::memset(p, 0, sizeof *p);
    p->card.bytes = OP1F_CARD_LEVEL_4_BYTES;
    p->card.level = 6;
    std::snprintf(p->card.name, sizeof p->card.name, "%s", name);
    for (u32 k = 0; k < count; ++k) {
        Op1fMemory* t = &p->tables[k];
        t->head.bytes = sizeof(Op1fMemory);
        std::snprintf(t->head.name, sizeof t->head.name, "m%u", k);
        t->bytes = bytes[k];
        t->align = 32;
        p->asks[k].kind = OP1F_ASK_MEMORY;
        p->asks[k].bytes = sizeof(Op1fMemory);
        p->asks[k].what = t;
    }
    p->card.asks = p->asks;
    p->card.ask_count = count;
    op1f_cards_2.slots[cards_used].card = &p->card;
    op1f_cards_2.slots[cards_used].first = first;
    op1f_cards_2.slots[cards_used].end = end;
    op1f_cards_2.count = ++cards_used;
}

// The frames until every block is handed over (at most `most`).
static void frames(int most = 2000) {
    for (int f = 0; f < most; ++f) op1f_memory_frame();
}

// Where the line of ask `ask` of `name` says it was given (its unit address, spare or heap), or 0 when refused.
static u32 given_at(const char* name, u32 ask) {
    char head[64];
    std::snprintf(head, sizeof head, "memory: 'm%u' of '%s' is given ", ask, name);
    for (int i = 0; i < line_count; ++i) {
        if (std::strncmp(lines[i], head, std::strlen(head)) != 0) continue;
        const char* at = std::strstr(lines[i], " at 0x");
        return at ? (u32)std::strtoul(at + 4, 0, 16) : 0;
    }
    return 0;
}
static int refused(const char* name, u32 ask) {
    char head[64];
    std::snprintf(head, sizeof head, "memory: 'm%u' of '%s' is refused", ask, name);
    for (int i = 0; i < line_count; ++i)
        if (std::strncmp(lines[i], head, std::strlen(head)) == 0) return 1;
    return 0;
}
static int line_has(const char* part) {
    for (int i = 0; i < line_count; ++i)
        if (std::strstr(lines[i], part)) return 1;
    return 0;
}
static void dump() {
    for (int i = 0; i < line_count; ++i) std::printf("  | %s\n", lines[i]);
}

// Every block a case's packs were given: handed over whole and cleared, and none overlapping another (unit addresses).
static void blocks_whole() {
    u32 n = 0, from[64], to[64];
    for (u32 c = 0; c < cards_used; ++c) {
        const Pack* p = &packs[c];
        for (u32 k = 0; k < p->card.ask_count; ++k) {
            u32 at = given_at(p->card.name, k);
            if (at == 0) continue;
            u32* block = (u32*)op1f_memory(&p->card, k);
            CHECK(block != 0);
            if (block == 0) continue;
            int zero = 1;
            for (u32 w = 0; w < (p->tables[k].bytes + 3u) >> 2; w += 4093) zero &= block[w] == 0;
            CHECK(zero);
            CHECK((at & 31u) == 0);
            if (at >= RAM_FROM && at < RAM_TO) {
                from[n] = at;
                to[n++] = at + p->tables[k].bytes;
            }
        }
    }
    for (u32 i = 0; i < n; ++i)
        for (u32 j = i + 1; j < n; ++j) CHECK(to[i] <= from[j] || to[j] <= from[i]);
}

static const u32 MIB = 1u << 20;

// Today's first fit with nothing found: the two fixed stretches in order, then heap 0.
static void case_fixed_first_fit() {
    u32 a[] = {9 * MIB, 30000000u, 20 * MIB};            // each larger than any stretch found here
    pack("alpha", a, 3);
    frames();
    CHECK(given_at("alpha", 0) == 0x86000000u);
    CHECK(given_at("alpha", 1) == 0x88040000u);
    CHECK(given_at("alpha", 2) == 0x86900000u);
    blocks_whole();
    CHECK(op1f_memory_spare_bytes() >= 66846720u - 9 * MIB - 30000000u - 20 * MIB);
}

// The two fixed stretches full and nothing found: a further ask goes to heap 0, and with heap 0 short it is refused.
static void case_fixed_full_then_heap() {
    heap0_free = 20 * MIB;                              // 8 MiB kept: 12 MiB can be given
    u32 a[] = {32 * MIB, 33292288u, 9 * MIB, 11 * MIB};
    pack("alpha", a, 4);
    frames();
    CHECK(given_at("alpha", 0) == 0x86000000u);
    CHECK(given_at("alpha", 1) == 0x88040000u);
    CHECK(given_at("alpha", 2) != 0 && given_at("alpha", 2) < RAM_FROM);   // heap 0's PC memory
    CHECK(refused("alpha", 3));
    blocks_whole();
}

// Heap 1's rest: taken once at the first frame, less what it keeps free, and a stretch of its own.
static void case_heap1_rest() {
    heap1_free = 12582912u;                             // 8 tracks' cache took the other 12 MiB before the base's first frame
    u32 a[] = {32 * MIB, 33292288u, 11000000u};
    pack("alpha", a, 3);
    frames();
    u32 at = given_at("alpha", 2);
    CHECK(at >= 0x82c00048u && at + 11000000u <= 0x83800000u);
    CHECK(heap1_takes == 1);
    CHECK(heap1_free >= 1 * MIB && heap1_free < 1 * MIB + 64 * 1024);     // about a megabyte kept free in heap 1
    CHECK(unmasked_heap_calls == 0);
    CHECK(line_has("of heap 1"));
    blocks_whole();
}

// Heap 1 with less than a stretch's least free, or a take it answers 0 for: nothing taken from it, a line, no stretch.
static void case_heap1_none() {
    heap1_free = 1 * MIB + 512 * 1024;
    u32 a[] = {32 * MIB, 33292288u, 9 * MIB};
    pack("alpha", a, 3);
    frames();
    CHECK(heap1_takes == 0);
    CHECK(refused("alpha", 2));
    CHECK(line_has("heap 1"));
}
static void case_heap1_refuses() {
    heap1_free = 12582912u;
    heap1_largest_cut = 12582912u;                      // free, but in no block large enough
    u32 a[] = {32 * MIB, 33292288u, 9 * MIB};
    pack("alpha", a, 3);
    frames();
    CHECK(heap1_takes == 1);
    CHECK(refused("alpha", 2));
    CHECK(line_has("heap 1"));
    CHECK(unmasked_heap_calls == 0);
}

// The base's own asks use the found stretches too, and the spare memory's count holds them.
static void case_base_own() {
    heap1_free = 12582912u;
    u32 a[] = {32 * MIB, 33292288u};
    pack("alpha", a, 2);
    frames(1);                                          // the registration
    u32 left = op1f_memory_spare_bytes();
    CHECK(left > 10 * MIB);                             // heap 1's stretch, less the fixed stretches' bytes
    int handle = op1f_memory_more(4 * MIB, 32, "test");
    CHECK(handle > 0);
    CHECK(op1f_memory_spare_bytes() == left - 4 * MIB);
    frames();
    CHECK(op1f_memory_block(handle) != 0);
}

struct Case { const char* name; void (*run)(); };
static const Case CASES[] = {
    {"fixed_first_fit", case_fixed_first_fit}, {"fixed_full_then_heap", case_fixed_full_then_heap},
    {"heap1_rest", case_heap1_rest}, {"heap1_none", case_heap1_none}, {"heap1_refuses", case_heap1_refuses},
    {"base_own", case_base_own},
};

int main(int argc, char** argv) {
    if (argc < 2 || std::strcmp(argv[1], "list") == 0) {
        for (const Case& c : CASES) std::printf("%s\n", c.name);
        return 0;
    }
    ram = (u32*)std::calloc((RAM_TO - RAM_FROM) >> 2, 4);
    if (!ram) return 3;
    for (const Case& c : CASES) {
        if (std::strcmp(c.name, argv[1]) != 0) continue;
        c.run();
        if (failures) dump();
        std::printf("case: %s %s\n", c.name, failures ? "FAILED" : "ok");
        return failures ? 1 : 0;
    }
    std::printf("no case %s\n", argv[1]);
    return 4;
}
