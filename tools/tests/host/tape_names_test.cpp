// Host test of the part that finds the tape of a folder by its whole name (module/build_b86_tape_names.cpp, as it is): the
// disk mode's folders over a model of the unit's eight places for tapes.
//
// The model is the firmware's way as far as our code meets it: the text objects of 28 bytes, their characters inside while
// the room is under 16, else in a block of the heap (every block is counted); the lookup of a label, letter for letter; the
// name's first 12 letters in lower case; and what stands behind the place 0x8fcbbe16: the tape of that label, else a new
// tape in the first free place, else no folder. The folder keeps the name it was found by, and a delete or a new name from
// the computer goes to the tape that has it.
// Built with OP1F_BEFORE defined, the place runs the firmware's own call: the checks of the mend fail then.
// Built for a 32-bit target, once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/tape_names_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_tape_names.py runs it.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

struct Held { unsigned head; union { char inside[16]; char* block; } chars; unsigned length, room; };     // a text object, as the unit lays it out
static_assert(sizeof(Held) == 28, "a 32-bit target");

static std::vector<std::string> lines;
static int wrong;                                             // a block given back twice, or a text used that was not made
extern "C" void op1f_log(int, const char*, int, const char* format, ...) {
    char line[600];
    va_list a; va_start(a, format); vsnprintf(line, sizeof line, format, a); va_end(a);
    lines.push_back(line);
}

// ---------------------------------------------------------------- the texts
static std::set<char*> blocks;
static const char* chars_of(const void* text) { const Held* t = (const Held*)text; if (t->room >= 16 && !blocks.count(t->chars.block)) { ++wrong; return ""; } return t->room < 16 ? t->chars.inside : t->chars.block; }
static void model_make(void* out, const char* text) {
    Held* t = (Held*)out;
    memset(t, 0xa5, sizeof *t);                               // what the caller hands over is not zeroed
    t->length = (unsigned)strlen(text);
    t->room = t->length < 16 ? 15 : (t->length | 15);
    char* to = t->chars.inside;
    if (t->room >= 16) { to = (char*)malloc(t->room + 1); blocks.insert(to); t->chars.block = to; }
    memcpy(to, text, t->length + 1);
}
static void give_back(Held* t) { if (t->room >= 16) { if (!blocks.erase(t->chars.block)) ++wrong; else free(t->chars.block); } }

// ---------------------------------------------------------------- the unit's tapes
enum { PLACES = 8 };
static const char EMPTY[] = "(empty)";
static std::string labels[PLACES];
static int made;                                              // the new tapes since fresh()
static int place_of(const std::string& name) { for (int i = 0; i < PLACES; ++i) if (labels[i] == name) return i; return -1; }
static int model_known(const void* text) { return place_of(chars_of(text)) >= 0; }
static std::string shortened(const std::string& name) {
    std::string s;
    size_t at = 0;
    for (int letters = 0; letters < 12 && at < name.size(); ++letters) {
        unsigned char c = (unsigned char)name[at];
        size_t n = c < 0x80 ? 1 : (c & 0xe0) == 0xc0 ? 2 : (c & 0xf0) == 0xe0 ? 3 : (c & 0xf8) == 0xf0 ? 4 : 1;
        for (size_t i = 0; i < n && at < name.size(); ++i, ++at) s += name[at] >= 'A' && name[at] <= 'Z' ? (char)(name[at] + 32) : name[at];
    }
    return s;
}
static void model_short(void* out, const void* text) { model_make(out, shortened(chars_of(text)).c_str()); }

#define STOCK_LABEL_KNOWN model_known
#define STOCK_TEXT_MAKE model_make
#define STOCK_NAME_SHORT model_short
#include "build_b86_tape_names.cpp"

#ifdef OP1F_BEFORE
#define AT_THE_PLACE model_short
#else
#define AT_THE_PLACE op1f_tape_folder_name
#endif

// The firmware's function around the place: the folder of a name, its object holding the name it was found by; none when
// no tape has it and no place is free.
struct Folder { bool there; std::string holds; };
static Folder folder(const char* name) {
    Held whole, asked;
    model_make(&whole, name);
    AT_THE_PLACE(&asked, &whole);
    give_back(&whole);
    Folder f = { true, chars_of(&asked) };
    if (!model_known(&asked)) {
        int free_place = place_of(EMPTY);
        if (free_place < 0) f.there = false;
        else { labels[free_place] = f.holds; ++made; }
    }
    give_back(&asked);
    return f;
}
static int opens(const char* name) { Folder f = folder(name); return f.there ? place_of(f.holds) : -1; }
static void deleted(const Folder& f) { int at = place_of(f.holds); if (at >= 0) labels[at] = EMPTY; }                            // by the computer
static void renamed(Folder& f, const char* name) { int at = place_of(f.holds); f.holds = shortened(name); if (at >= 0) labels[at] = f.holds; }
static void fresh(std::vector<const char*> names) {
    for (int i = 0; i < PLACES; ++i) labels[i] = i < (int)names.size() ? names[i] : EMPTY;
    made = 0;
    lines.clear();
}

static int failures, faults;
#define HOLD(x) do { if (!(x)) { ++faults; printf("  line %d: %s\n", __LINE__, #x); } } while (0)
static void done(const char* name) { printf("check %s: %s\n", faults ? "FAIL" : "ok", name); failures += faults != 0; faults = 0; }

int main() {
    static const char LONGEST[] = "the longest name the unit lets me ty";                                        // 36
    fresh({ "2026-257#01", "i go home fin" });
    HOLD(opens("i go home fin") == 1); HOLD(made == 0); HOLD(labels[2] == EMPTY);
    HOLD(opens("2026-257#01") == 0); HOLD(made == 0);
    done("a tape with a long name: its folder opens it, and no tape is made");

    fresh({ "i go home final", "i go home fi", "i go home fin" });
    HOLD(opens("i go home fin") == 2); HOLD(opens("i go home final") == 0); HOLD(opens("i go home fi") == 1); HOLD(made == 0);
    done("two tapes with the same first twelve letters, and one named by those twelve: each its own folder");

    fresh({ "tape1", "abcdefghijkl", "tape2" });
    HOLD(opens("tape1") == 0); HOLD(opens("abcdefghijkl") == 1); HOLD(opens("tape2") == 2); HOLD(made == 0);
    done("a name of twelve letters or fewer opens its own tape, as before");

    fresh({ "Draft", "draft" });
    HOLD(opens("Draft") == 0); HOLD(opens("draft") == 1); HOLD(made == 0);
    fresh({ "DRAFT" });
    HOLD(opens("DRAFT") == 0); HOLD(made == 0); HOLD(labels[1] == EMPTY);
    done("a short name with capitals, as a pack may give: its own tape too");

    fresh({ LONGEST, "123456789012345", "1234567890123456", "\xc3\xa5ngstr\xc3\xb6m \xc3\xa9t\xc3\xa9 la nuit" });       // 36 bytes; 15, inside the text; 16, in a block; letters of two bytes
    HOLD(strlen(LONGEST) == 36);
    for (int i = 0; i < 4; ++i) { std::string name = labels[i]; HOLD(opens(name.c_str()) == i); }
    HOLD(made == 0);
    done("thirty-six letters, fifteen and sixteen bytes, letters of two bytes: whole");

    fresh({ "one", "i go home fin", "three", "four", "five", "six", "seven", "eight" });
    HOLD(opens("i go home fin") == 1); HOLD(opens("eight") == 7);
    HOLD(!folder("a folder of the computer's").there); HOLD(made == 0);
    done("all eight places taken: the long name has its folder, and a folder of the computer's gets none");

    fresh({ "one" });
    HOLD(folder("From The Computer").holds == "from the com"); HOLD(made == 1); HOLD(labels[1] == "from the com");
    HOLD(opens("From The Computer") == 1); HOLD(opens("from the com") == 1); HOLD(made == 1);
    HOLD(folder("\xc3\xa9t\xc3\xa9 \xc3\xa9t\xc3\xa9 \xc3\xa9t\xc3\xa9 \xc3\xa9t\xc3\xa9").holds == "\xc3\xa9t\xc3\xa9 \xc3\xa9t\xc3\xa9 \xc3\xa9t\xc3\xa9 "); HOLD(made == 2);
    done("a folder made on the computer: its name shortened as before, one tape made, and found again");

    fresh({ "one", "i go home fin" });
    { Folder f = folder("i go home fin"); deleted(f); HOLD(labels[0] == "one"); HOLD(labels[1] == EMPTY); HOLD(place_of("i go home fin") < 0);
      HOLD(folder("i go home fin").holds == "i go home fi"); HOLD(made == 1); }
    done("a long name's folder deleted on the computer: its own tape goes; the same name brought again is a new one's");

    fresh({ "i go home fin", "i go home final" });
    { Folder f = folder("i go home fin"); renamed(f, "A New Name For It"); HOLD(labels[0] == "a new name f"); HOLD(labels[1] == "i go home final"); HOLD(place_of(f.holds) == 0); HOLD(made == 0); }
    done("a long name's folder given a new name on the computer: its own tape gets it, shortened as before");

    fresh({ "", "one" });
    HOLD(opens("") == 0); HOLD(made == 0); HOLD(folder(EMPTY).holds == EMPTY); HOLD(made == 0);
    fresh({ "one" });
    HOLD(folder("").holds.empty()); HOLD(made == 1);
    done("no name at all, and the words of an empty place: as before");

    fresh({ LONGEST, "tape1" });
    opens("tape1"); HOLD(lines.empty());
    opens(LONGEST); HOLD(lines.size() == 1 && strstr(lines[0].c_str(), LONGEST));
    { std::string most; for (int i = 0; i < 36; ++i) most += "\xf0\x9f\x8e\xb9"; labels[2] = most; HOLD(opens(most.c_str()) == 2);       // 144 bytes
      HOLD(lines.size() == 2 && lines[1].size() + 36 < 260 && strstr(lines[1].c_str(), most.c_str())); }
    done("one line in the log for a long name, whole at its longest");

    HOLD(!wrong); HOLD(blocks.empty());
    done("every block of a text given back once");
    printf("tape names host test: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
