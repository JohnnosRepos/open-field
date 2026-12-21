// Host test of the PACKS page's pure parts (module/build_b85_packs.cpp, base 85): which files are listed, a pack file's
// header, the sort by name, the ochre knob's letter jump, a notes file's head and its refusals (the contract of piece 83,
// section 3), the description wrapped at whole words, the size in words. Built for a 32-bit target, once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/packs_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_b85_packs.py runs it.
#include <cstdio>
#include <cstring>

#include "../../../module/build_b85_packs.cpp"

static int failed;
static void same(const char* what, const char* got, const char* want) {
    printf("case: %s: %s\n", what, got);
    if (strcmp(got, want) != 0) { printf("FAILED: %s: got '%s', want '%s'\n", what, got, want); ++failed; }
}
static void equal(const char* what, unsigned got, unsigned want) {
    printf("case: %s: %u\n", what, got);
    if (got != want) { printf("FAILED: %s: got %u, want %u\n", what, got, want); ++failed; }
}
static void put32(unsigned char* p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void put16(unsigned char* p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }

// A notes file's head: facts alone, or with a manual of `chapters` chapters and `ops` bytes of ops.
static unsigned char head[256];
static unsigned make_notes(unsigned chapters, unsigned ops, const char* description) {
    memset(head, 0, sizeof head);
    memcpy(head, "OFN1", 4);
    put16(head + 4, 1);
    unsigned at = 256 + 32 * chapters, size = at + ops;
    put32(head + 8, size);
    put16(head + 16, 33);
    head[18] = (unsigned char)chapters;
    put32(head + 20, chapters ? 2000 : 0);
    put32(head + 24, ops ? at : 0);
    put32(head + 28, ops);
    head[36] = 0xff;
    strcpy((char*)head + 64, "faust");
    strcpy((char*)head + 96, "effect");
    strncpy((char*)head + 112, description, 144);
    return size;
}

int main() {
    char t[64];
    char name[20];
    // the files listed
    equal("fx train.pack listed", (unsigned)pack_file("fx train.pack", name), 1); same("its name less .pack", name, "fx train");
    equal("base.pack left out", (unsigned)pack_file("base.pack", name), 0);
    equal("BASE.PACK left out", (unsigned)pack_file("BASE.PACK", name), 0);
    equal("bases.pack listed", (unsigned)pack_file("bases.pack", name), 1);
    equal("a hidden file left out", (unsigned)pack_file(".x.pack", name), 0);
    equal("another kind left out", (unsigned)pack_file("notes.txt", name), 0);
    equal(".pack alone left out", (unsigned)pack_file(".pack", name), 0);
    equal("LFO.PACK listed", (unsigned)pack_file("LFO.PACK", name), 1);
    // a pack file's header
    unsigned char h[96];
    memset(h, 0, sizeof h);
    put32(h, 0x4631504fu); put32(h + 4, 0x4b434150u); put32(h + 8, 3); put32(h + 12, 96); put32(h + 72, 33);
    memcpy(h + 40, "fx train", 8);
    unsigned version = 0;
    equal("a header read", (unsigned)pack_header(h, 96, name, &version), 1); same("its name", name, "fx train"); equal("its version", version, 33);
    equal("a header cut short", (unsigned)pack_header(h, 95, name, &version), 0);
    put32(h + 8, 2);
    equal("a header of format 2", (unsigned)pack_header(h, 96, name, &version), 0);
    put32(h + 8, 3); memcpy(h + 40, "abcdefghijklmnopq", 16);
    equal("a name of sixteen", (unsigned)pack_header(h, 96, name, &version), 1); same("cut at sixteen", name, "abcdefghijklmnop");
    // names
    equal("same name, case and underscore", (unsigned)same_name("FX_TRAIN", "fx train"), 1);
    equal("not the same name", (unsigned)same_name("fx train", "fx trains"), 0);
    equal("8 tracks before fx train", (unsigned)name_before("8 tracks", "fx train"), 1);
    equal("Lfo before maestro", (unsigned)name_before("Lfo", "maestro"), 1);
    equal("maestro not before LFO", (unsigned)name_before("maestro", "LFO"), 0);
    // the sort and the letter jump
    static const char* const NAMES[8] = { "lfo", "fx train", "Felt", "maestro", "fugue", "lanes", "8 tracks", "footage" };
    for (unsigned i = 0; i < 8; ++i) { memset(&entry[i], 0, sizeof entry[i]); strcpy(entry[i].name, NAMES[i]); }
    sort_entries(entry, 8, order);
    t[0] = 0;
    for (unsigned i = 0; i < 8; ++i) { strcat(t, entry[order[i]].name); strcat(t, i < 7 ? "," : ""); }
    same("sorted by name", t, "8 tracks,Felt,footage,fugue,fx train,lanes,lfo,maestro");
    equal("jump from 8 to f", letter_jump(entry, order, 8, 0, 1), 1);
    equal("jump from felt to l", letter_jump(entry, order, 8, 1, 1), 5);
    equal("jump from fugue to l", letter_jump(entry, order, 8, 3, 1), 5);
    equal("two jumps from 8", letter_jump(entry, order, 8, 0, 2), 5);
    equal("jump past the end holds", letter_jump(entry, order, 8, 7, 1), 7);
    equal("back from lfo to f", letter_jump(entry, order, 8, 6, -1), 1);
    equal("back from felt to 8", letter_jump(entry, order, 8, 1, -1), 0);
    equal("back from the first holds", letter_jump(entry, order, 8, 0, -1), 0);
    equal("back from maestro to l", letter_jump(entry, order, 8, 7, -1), 5);
    // the notes file's head
    Notes n;
    unsigned size = make_notes(13, 4000, "A chain of effects on every sound and on the master, with its presets kept as files.");
    equal("notes with a manual read", (unsigned)notes_parse(head, 256, size, &n), 1);
    equal("its manual", n.manual, 1); equal("its chapters", n.chapters, 13); equal("its pack version", n.pack_version, 33);
    same("its author", n.author, "faust"); same("its kind", n.kind, "effect");
    size = make_notes(0, 0, "Four loopers.");
    equal("notes with facts alone read", (unsigned)notes_parse(head, 256, size, &n), 1);
    equal("no manual", n.manual, 0);
    same("the description", n.description, "Four loopers.");
    equal("a file of another size refused", (unsigned)notes_parse(head, 256, size + 1, &n), 0);
    head[4] = 2;
    equal("another format's version refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(0, 0, "x"); head[0] = 'X';
    equal("another magic refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(2, 100, "x"); put32(head + 8, 2000000);
    equal("over a megabyte refused", (unsigned)notes_parse(head, 256, 2000000, &n), 0);
    size = make_notes(2, 100, "x"); put32(head + 28, 200);
    equal("ops past the end refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(2, 100, "x"); head[18] = 26;
    equal("26 chapters refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(2, 100, "x"); put32(head + 24, 256);
    equal("ops over the chapters refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(0, 0, "x"); head[19] = 1; put32(head + 32, 256);
    equal("a picture table past the end refused", (unsigned)notes_parse(head, 256, size, &n), 0);
    size = make_notes(0, 0, "x");
    equal("a head read short refused", (unsigned)notes_parse(head, 255, size, &n), 0);
    size = make_notes(0, 0, "x"); memset(head + 112, 'a', 144);
    equal("a description with no zero, read", (unsigned)notes_parse(head, 256, size, &n), 1);
    equal("cut at its field", (unsigned)strlen(n.description), 144);
    // the description wrapped
    char lines[7][LINE_MOST + 1];
    unsigned k = wrap("A chain of effects on every sound and on the master, with its presets kept as files.", lines, 7);
    equal("fx train's lines", k, 4);
    same("line 1", lines[0], "a chain of effects on every");
    same("line 2", lines[1], "sound and on the master,");
    same("line 3", lines[2], "with its presets kept as");
    same("line 4", lines[3], "files.");
    k = wrap("abcdefghijklmnopqrstuvwxyzabcdefgh ij", lines, 7);
    equal("a long word cut", k, 2); same("its first part", lines[0], "abcdefghijklmnopqrstuvwxyzab"); same("its rest", lines[1], "cdefgh ij");
    k = wrap("exactly twenty eight letters on the next", lines, 7);
    same("a word ending on the edge", lines[0], "exactly twenty eight letters");
    k = wrap("one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty", lines, 3);
    equal("held to the lines asked", k, 3);
    k = wrap("", lines, 7); equal("nothing", k, 0);
    k = wrap("a \x86 b \x8a" "c\x8b", lines, 7); same("the codes folded", lines[0], "a - b \"c\"");
    // the size
    size_text(t, 491289); same("491 KB", t, "491 KB");
    size_text(t, 12000); same("12 KB", t, "12 KB");
    size_text(t, 499); same("0 KB", t, "0 KB");
    size_text(t, 1234567); same("1.2 MB", t, "1.2 MB");
    // the notes path
    notes_path_of("fx train", t, sizeof t); same("the notes path", t, "user/pf/manuals/fx train.ofn");
    equal("a name with a slash makes none", (unsigned)notes_path_of("a/b", t, sizeof t), 0);
    equal("too small a room makes none", (unsigned)notes_path_of("fx train", t, 20), 0);
    // the keys
    equal("synth closes", (unsigned)key_route(OP1F_DOWN, 2), (unsigned)KEY_CLOSES);
    equal("com closes", (unsigned)key_route(OP1F_DOWN_SHIFT, 44), (unsigned)KEY_CLOSES);
    equal("shift passes", (unsigned)key_route(OP1F_DOWN, 38), (unsigned)KEY_PASSES);
    equal("t4 taken", (unsigned)key_route(OP1F_DOWN, 9), (unsigned)KEY_TAKEN);
    Counts c; memset((void*)&c, 0, sizeof c);
    count_key(&c, OP1F_DOWN, 56, 0); count_key(&c, OP1F_DOWN, 57, 0); count_key(&c, OP1F_DOWN, 9, 0); count_key(&c, OP1F_TURN, 1, 4096);
    equal("grey click counted", c.grey_click, 1); equal("red click counted", c.red_click, 1); equal("t4 counted", c.t4, 1); equal("ochre turned", c.ochre, 4096);
    if (failed) { printf("packs host test: %d FAILED\n", failed); return 1; }
    printf("packs host test: ok\n");
    return 0;
}
