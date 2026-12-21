// Base 85: PACKS, every pack file on the unit and what is known of each, a full page of the base (piece 83, first part).
//
// Opened from the settings (shift + COM, T1): the options unit (module/build_r8_options.cpp) puts a first row ALL
// PACKS, with the count of packs as its value, in the list of its row PACKS; the ochre knob's click there asks the page
// open (op1f_packs_ask_open). The page is the base's top page (module/build_r6d_cards.cpp, op1f_top_open) with the
// picture packs.svg, whose white text places take the unit's own font (the title, nine rows of names, the chosen
// pack's name and its description); this unit paints the rest (the rules, the bands, the small words, the marks) on
// the frame and recolours each text place's pixels to its colour (op1f_packs_frame, called by op1f_on_frame of
// module/build_r2_measure.cpp), as the PERFS page does (module/build_b75_perfs.cpp).
//
// The list (module/build_b85_packs.h): every *.pack of user/pk but base.pack, at most OP1F_PACKS_MOST, sorted by the
// name its header gives. The folder is listed in one frame; then a pack a frame: its size, its header (96 bytes: the
// name and the version), its notes file's head (user/pf/manuals/<name>.ofn, 256 bytes, the contract's section 3: the
// author, the kind, the description, the chapters), and whether a card of its name is among the cards in use
// (running). Read again each time the page opens; first when the settings' row asks the count. Never in the disk
// mode, never from the key thread.
//
// The keys: the blue turn a row (the list scrolls with it), the ochre turn the next or the previous first letter; the
// blue, grey and red clicks and T4 are handed on (packs_open_manual, packs_pin, packs_mark, packs_remove_marked) for
// the units behind them; T1 back to the settings. A screen key (tempo, synth, drum, tape, mixer, the sequencer, COM,
// with or without shift) closes the page and opens that screen; shift passes and the page stays.
//
// No division but by powers of two, no runtime. Compiled for the PC with OP1F_HOST defined by
// tools/tests/host/packs_test.cpp, for the pure parts.

#include "build_r6e_card.h"
#include "build_b85_packs.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

enum { MOST = OP1F_PACKS_MOST, FILE_ROOM = 48, NAME_ROOM = 17, AUTHOR = 32, KIND = 16, DESCRIPTION = 144, LINE_MOST = 28,
       LINES_A = 7, LINES_B = 6, NOTES_HEAD = 256, NOTES_MOST = 1048576, CHAPTERS_MOST = 25, PICTURES_MOST = 12, HEADER = 96 };

// ---------------------------------------------------------------- pure: names, numbers, the notes file

static char* put_s(char* at, const char* s) { while (*s) *at++ = *s++; *at = 0; return at; }
// a / d by shift and subtraction (d below 2^31).
static u32 udiv(u32 a, u32 d) {
    if (!d) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return q;
}
static char* put_u(char* at, u32 v) {
    char digits[12];
    u32 n = 0;
    do { u32 q = udiv(v, 10u); digits[n++] = (char)('0' + (v - q * 10u)); v = q; } while (v && n < 11u);
    while (n) *at++ = digits[--n];
    *at = 0;
    return at;
}
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static char up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static void upper(char* t) { for (; *t; ++t) *t = up(*t); }
static void lower(char* t) { for (; *t; ++t) *t = low(*t); }
// The same name as the unit takes it: letters in either case, an underscore a space, at most 16 characters.
static int same_name(const char* a, const char* b) {
    for (u32 i = 0; i < 16u; ++i) {
        char x = low(a[i]), y = low(b[i]);
        if (x == '_') x = ' ';
        if (y == '_') y = ' ';
        if (x != y) return 0;
        if (x == 0) return 1;
    }
    return 1;
}
// a before b: by letters in either case, then as they are.
static int name_before(const char* a, const char* b) {
    for (u32 i = 0;; ++i) {
        char x = low(a[i]), y = low(b[i]);
        if (x != y) return (u8)x < (u8)y;
        if (x == 0) break;
    }
    for (u32 i = 0;; ++i) {
        if (a[i] != b[i]) return (u8)a[i] < (u8)b[i];
        if (a[i] == 0) return 0;
    }
}
// A file of the list: <name>.pack, not base.pack, not hidden. Its name less .pack into `name` (16 at most).
static int pack_file(const char* file, char* name) {
    u32 n = 0;
    while (file[n] && n < (u32)FILE_ROOM) ++n;
    if (n < 6u || n >= (u32)FILE_ROOM || file[0] == '.') return 0;
    const char* tail = file + n - 5;
    if (tail[0] != '.' || low(tail[1]) != 'p' || low(tail[2]) != 'a' || low(tail[3]) != 'c' || low(tail[4]) != 'k') return 0;
    if (n == 9u && low(file[0]) == 'b' && low(file[1]) == 'a' && low(file[2]) == 's' && low(file[3]) == 'e') return 0;
    u32 m = n - 5u > 16u ? 16u : n - 5u;
    for (u32 i = 0; i < m; ++i) name[i] = file[i];
    name[m] = 0;
    return 1;
}
static u32 load16(const u8* p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 load32(const u8* p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
// A pack file's header: 1 and its name (printable bytes, sixteen at most) and version when the loader would read it
// as a pack of format 3 (its magic, its format, its header's size); 0 otherwise.
static int pack_header(const u8* h, u32 got, char* name, u32* version) {
    if (got < (u32)HEADER || load32(h) != 0x4631504fu || load32(h + 4) != 0x4b434150u || load32(h + 8) != 3u || load32(h + 12) != (u32)HEADER) return 0;
    u32 n = 0;
    for (u32 i = 0; i < 16u; ++i) {
        u8 c = h[40 + i];
        if (c < 0x20 || c >= 0x7f) break;
        name[n++] = (char)c;
    }
    name[n] = 0;
    *version = load32(h + 72);
    return n > 0;
}
// A text field of the notes file: up to `room` bytes, ended by a zero inside the field (else cut at the field's end).
static void field(char* out, const u8* p, u32 room) {
    u32 n = 0;
    while (n < room && p[n]) { out[n] = (char)p[n]; ++n; }
    out[n] = 0;
}
// What the page shows of a notes file (its head, the contract's section 3).
struct Notes {
    u32 pack_version, chapters, pictures, height, ops_at, ops_bytes, manual;
    char author[AUTHOR + 1], kind[KIND + 1], description[DESCRIPTION + 1];
};
// The head of a notes file: 1 when in form, 0 when refused (larger than a megabyte, another format's version, sizes
// that do not add up). `got` the bytes read from its start, `size` the file's size on the disk.
static int notes_parse(const u8* p, u32 got, u32 size, Notes* n) {
    if (size > (u32)NOTES_MOST || size < (u32)NOTES_HEAD || got < (u32)NOTES_HEAD) return 0;
    if (p[0] != 'O' || p[1] != 'F' || p[2] != 'N' || p[3] != '1' || load16(p + 4) != 1u) return 0;
    if (load32(p + 8) != size) return 0;
    n->pack_version = load16(p + 16);
    n->chapters = p[18];
    n->pictures = p[19];
    n->height = load32(p + 20);
    n->ops_at = load32(p + 24);
    n->ops_bytes = load32(p + 28);
    u32 pictures_at = load32(p + 32);
    if (n->chapters > (u32)CHAPTERS_MOST || n->pictures > (u32)PICTURES_MOST) return 0;
    u32 table_end = (u32)NOTES_HEAD + 32u * n->chapters;
    if (table_end > size) return 0;
    if (n->ops_bytes) {
        if (n->ops_at < table_end || n->ops_at > size || n->ops_bytes > size - n->ops_at) return 0;
    } else if (n->ops_at != 0 && n->ops_at > size) return 0;
    if (n->pictures) {
        if (pictures_at < table_end || pictures_at > size || 12u * n->pictures > size - pictures_at) return 0;
    }
    n->manual = n->chapters > 0 && n->ops_bytes > 0 && n->height > 0;
    field(n->author, p + 64, (u32)AUTHOR);
    field(n->kind, p + 96, (u32)KIND);
    field(n->description, p + 112, (u32)DESCRIPTION);
    return 1;
}
// A character of the contract's codes as the unit's own letters can draw it (they take the plain ones alone): the
// dashes a '-', the quotes plain, a bullet a '-', anything else outside the plain ones a '?'.
static char plain(u8 c) {
    if (c >= 0x20 && c < 0x7f) return (char)c;
    if (c == 0x84 || c == 0x86 || c == 0x87) return '-';
    if (c == 0x88 || c == 0x89) return '\'';
    if (c == 0x8a || c == 0x8b) return '"';
    if (c == 0xa0) return ' ';
    return '?';
}
// The description wrapped at whole words into lines of at most LINE_MOST characters (a longer word cut), at most
// `most` lines: how many. Each line ended, in small letters for the unit's own font.
static u32 wrap(const char* text, char lines[][LINE_MOST + 1], u32 most) {
    u32 count = 0, at = 0;
    while (count < most) {
        while (text[at] == ' ') ++at;
        if (!text[at]) break;
        u32 len = 0, end = at, best = 0;          // best: the characters up to the last whole word that fits
        while (text[end] && len < (u32)LINE_MOST + 1u) {
            if (text[end] == ' ') best = len;
            ++end; ++len;
        }
        u32 take;
        if (!text[end] && len <= (u32)LINE_MOST) take = len;               // the rest fits
        else if (len == (u32)LINE_MOST + 1u && text[at + LINE_MOST] == ' ') take = LINE_MOST;   // a word ends on the edge
        else take = best ? best : (u32)LINE_MOST;                          // the last whole word, or a long word cut
        while (take && text[at + take - 1] == ' ') --take;
        for (u32 i = 0; i < take; ++i) lines[count][i] = low(plain((u8)text[at + i]));
        lines[count][take] = 0;
        at += take ? take : 1u;
        ++count;
    }
    return count;
}
// The size as the sheet shows it: "491 KB" (thousands of bytes, rounded), "1.2 MB" from a million.
static char* size_text(char* at, u32 bytes) {
    if (bytes < 999500u) { at = put_u(at, udiv(bytes + 500u, 1000u)); return put_s(at, " KB"); }
    u32 tenths = udiv(bytes + 50000u, 100000u), whole = udiv(tenths, 10u);
    at = put_u(at, whole);
    *at++ = '.';
    *at++ = (char)('0' + (tenths - whole * 10u));
    return put_s(at, " MB");
}

// ---------------------------------------------------------------- pure: the list

struct Entry {
    char file[FILE_ROOM];          // its file's name in user/pk
    char name[NAME_ROOM];          // its header's name, or its file's less .pack
    u32 version, bytes;            // the header's version (0xffffffff when not read), the file's size
    u8 done, head, notes, manual, running, chapters;
};
static Entry entry[MOST];
static u8 order[MOST];             // the entries by name
// The order by name, by insertion (128 at most).
static void sort_entries(const Entry* e, u32 n, u8* ord) {
    for (u32 i = 0; i < n; ++i) {
        u32 j = i;
        while (j > 0 && name_before(e[i].name, e[ord[j - 1]].name)) { ord[j] = ord[j - 1]; --j; }
        ord[j] = (u8)i;
    }
}
static char first_letter(const Entry* e) { return low(e->name[0]); }
// The ochre turn's step: by > 0 the first row of the next first letter (held at the last row), by < 0 the first row
// of the letter before the chosen row's (held at the first).
static u32 letter_jump(const Entry* e, const u8* ord, u32 n, u32 chosen, int by) {
    if (!n) return 0;
    if (chosen >= n) chosen = n - 1u;
    while (by > 0) {
        char c = first_letter(&e[ord[chosen]]);
        u32 j = chosen;
        while (j < n && first_letter(&e[ord[j]]) == c) ++j;
        if (j >= n) break;
        chosen = j;
        --by;
    }
    while (by < 0) {
        char c = first_letter(&e[ord[chosen]]);
        u32 j = chosen;
        while (j > 0 && first_letter(&e[ord[j - 1]]) == c) --j;       // the first row of this letter
        if (j == 0) { chosen = 0; break; }
        char d = first_letter(&e[ord[j - 1]]);
        while (j > 0 && first_letter(&e[ord[j - 1]]) == d) --j;       // the first row of the letter before
        chosen = j;
        ++by;
    }
    return chosen;
}

// The keys while the page is up (the key thread): counts only. A knob's click is counted once, by its own key (54 to
// 57, at its release).
enum { KNOB_BLUE = 0, KNOB_OCHRE = 1, KNOB_GREY = 2, KNOB_RED = 3, KEY_T1 = 6, KEY_T4 = 9, CLICK0 = 54, STEP_SHIFT = 12 };
struct Counts { volatile u32 blue, ochre, blue_click, grey_click, red_click, t1, t4; };
static void count_key(Counts* k, u32 what, u32 key, int turn) {
    if (what == (u32)OP1F_TURN) {
        if (key == (u32)KNOB_BLUE) k->blue = k->blue + (u32)turn;
        else if (key == (u32)KNOB_OCHRE) k->ochre = k->ochre + (u32)turn;
    } else if (what == (u32)OP1F_DOWN || what == (u32)OP1F_DOWN_SHIFT) {
        if (key == (u32)KEY_T1) k->t1 = k->t1 + 1u;
        else if (key == (u32)KEY_T4) k->t4 = k->t4 + 1u;
        else if (key == (u32)(CLICK0 + KNOB_BLUE)) k->blue_click = k->blue_click + 1u;
        else if (key == (u32)(CLICK0 + KNOB_GREY)) k->grey_click = k->grey_click + 1u;
        else if (key == (u32)(CLICK0 + KNOB_RED)) k->red_click = k->red_click + 1u;
    }
}
// Where a key goes while the page is up, as on PERFS: the screen keys close the page and go on to the unit, shift
// passes and the page stays, everything else is the page's.
enum { KEY_TAKEN = 0, KEY_CLOSES = 1, KEY_PASSES = 2, KEY_SHIFT = 38 };
static int key_route(u32 what, u32 key) {
    if (what != (u32)OP1F_DOWN && what != (u32)OP1F_DOWN_SHIFT) return KEY_TAKEN;
    if ((key >= 1u && key <= 5u) || key == 21u || key == 44u) return KEY_CLOSES;
    return key == (u32)KEY_SHIFT ? KEY_PASSES : KEY_TAKEN;
}
// Whole steps of a knob's count since the last call, 4096 a step, rounded toward zero either way (as PERFS).
static int steps(int* raw, u32 counted, u32* taken) {
    *raw += (int)(counted - *taken);
    *taken = counted;
    int st = *raw >= 0 ? *raw >> STEP_SHIFT : -((-*raw) >> STEP_SHIFT);
    *raw -= st * (1 << STEP_SHIFT);
    return st;
}

// ---------------------------------------------------------------- the state

enum { L_NONE = 0, L_ASKED = 1, L_READING = 2, L_DONE = 3 };
static struct {
    volatile u32 open_asked, from_settings_asked, list_asked;
    Counts k;
    u32 blue_t, ochre_t, blue_click_t, grey_click_t, red_click_t, t1_t, t4_t;
    int blue_raw, ochre_raw;
    u32 open, from_settings, chosen_id, first, chosen_name_set;
    char chosen_name[NAME_ROOM];
    volatile u32 listed, count;               // listed: the folder was listed once; count: the entries
    u32 listing, next, with_notes, running;
    u32 facts_id, facts_ok;                   // the entry whose notes' facts are in `facts`, + 1; 0 none
    Notes facts;
    void* document;
} s;

// ---------------------------------------------------------------- what the next units read

extern "C" int op1f_packs_count() {
    if (!s.listed) { s.list_asked = 1; return -1; }
    return (int)s.count;
}
extern "C" const char* op1f_packs_name(unsigned index) {
    return index < s.count ? entry[order[index]].name : 0;
}
extern "C" int op1f_packs_has_manual(unsigned index) {
    return index < s.count && entry[order[index]].manual ? 1 : 0;
}
static int notes_path_of(const char* name, char* out, u32 room) {
    char* at = out;
    static const char FOLDER[] = "user/pf/manuals/", TAIL[] = ".ofn";
    u32 n = 0;
    while (name[n]) { if (name[n] == '/' || name[n] == '\\' || name[n] == '.') return 0; ++n; }
    if (!n || n + sizeof FOLDER + sizeof TAIL > room) return 0;
    at = put_s(at, FOLDER);
    at = put_s(at, name);
    at = put_s(at, TAIL);
    return (int)(at - out);
}
extern "C" int op1f_packs_notes_path(unsigned index, char* out, unsigned room) {
    if (index >= s.count || !out) return 0;
    return notes_path_of(entry[order[index]].name, out, room);
}
static u32 index_of(u32 id) {
    u32 n = s.count;
    for (u32 i = 0; i < n; ++i) if (order[i] == id) return i;
    return 0;
}
extern "C" unsigned op1f_packs_chosen() { return index_of(s.chosen_id); }
extern "C" void op1f_packs_ask_open(unsigned from_settings) {
    s.from_settings_asked = from_settings;
    s.open_asked = 1;
}
extern "C" void op1f_packs_back() {
    s.from_settings_asked = s.from_settings;
    s.open_asked = 1;
}
extern "C" int op1f_packs_is_open() { return s.open ? 1 : 0; }

// The presses handed on: empty until the units behind them (the pins, the removal); the blue press's,
// packs_open_manual, is the manual reader's (module/build_b85_reader.cpp).
extern "C" void packs_pin(unsigned index) { (void)index; }
extern "C" void packs_mark(unsigned index) { (void)index; }
extern "C" void packs_remove_marked() {}

#ifndef OP1F_HOST
// ---------------------------------------------------------------- the unit

extern "C" int op1f_paint_text_base(void* canvas, int x, int y, const char* text, unsigned colour, int scale) OP1F_NAMED("op1f_paint_text_base");
extern "C" void* op1f_base_picture(const char* name) OP1F_NAMED("op1f_base_picture");
extern "C" int op1f_text_base_set(void* document, const char* part, const char* text, int width, unsigned align) OP1F_NAMED("op1f_text_base_set");
extern "C" void op1f_top_open(void* document, int (*keys)(const Op1fInput* e)) OP1F_NAMED("op1f_top_open");
extern "C" unsigned op1f_top_is(void* document) OP1F_NAMED("op1f_top_is");
extern "C" void op1f_top_close_of(void* document) OP1F_NAMED("op1f_top_close_of");
extern "C" int op1f_cards_in_use(unsigned slot) OP1F_NAMED("op1f_cards_in_use");
#ifndef OP1F_BUILD_R3_BASE_H
enum { OP1F_SLOTS_MOST = 128 };
struct Op1fCards2 { unsigned count, more; Op1fCardSlot slots[OP1F_SLOTS_MOST]; };
extern "C" Op1fCards2 op1f_cards_2 OP1F_NAMED("op1f_cards_2");
extern "C" void op1f_cards_lists() OP1F_NAMED("op1f_cards_lists");
#endif

static const char LOG_FILE[] = "../src/main/op1f_packs.cpp";
static const char FOLDER[] = "user/pk";
static const char PREFIX[] = "user/pk/";
enum { WIDE = 480, TALL = 224, LAST_X = WIDE - 1, ROWS = 9, ROW0 = 32, ROW_STEP = 19, PANE_R = 168, DIVIDER = 174, INFO_X = 182,
       INFO_R = 472, NAME_WIDE = 148, INFO_WIDE = 290, SAID = 40, LEGEND_Y = 209 };

#define C(r, g, b) ((u16)OP1F_COLOUR(r, g, b))
static const u16 BLUE = C(0x3c, 0x60, 0x87), BLUE_L = C(0x4c, 0x7d, 0xa8);
static const u16 OCHRE = C(0x8a, 0x65, 0x3c), OCHRE_L = C(0xad, 0x89, 0x59);
static const u16 GREY = C(0xa2, 0xa4, 0xa6), GREY_L = C(0xcd, 0xd0, 0xc2), GREY_D = C(0x5b, 0x66, 0x70);
static const u16 RED = C(0xe5, 0x28, 0x17), WHITE = C(0xff, 0xff, 0xff), BAND = C(0x26, 0x2c, 0x31), BLACK = 0;

enum { P_T = 0, P_ROW = 1, P_NAME = P_ROW + ROWS, P_A = P_NAME + 1, P_B = P_A + LINES_A, PLACES = P_B + LINES_B };
// The places of the picture (pictures/base/packs.svg.make), in the order above.
static const char* const PLACE[PLACES] = {
    "pk_t", "pk_r0", "pk_r1", "pk_r2", "pk_r3", "pk_r4", "pk_r5", "pk_r6", "pk_r7", "pk_r8", "pk_n",
    "pk_a0", "pk_a1", "pk_a2", "pk_a3", "pk_a4", "pk_a5", "pk_a6", "pk_b0", "pk_b1", "pk_b2", "pk_b3", "pk_b4", "pk_b5" };
static char said[PLACES][SAID];

static void say(u32 place, const char* text) {
    char* was = said[place];
    u32 i = 0;
    while (text[i] && was[i] == text[i]) ++i;
    if (text[i] == 0 && was[i] == 0) return;
    u32 n = 0;
    while (text[n] && n < (u32)SAID - 1u) { was[n] = text[n]; ++n; }
    was[n] = 0;
    int width = place >= (u32)P_ROW && place < (u32)P_NAME ? (int)NAME_WIDE : place >= (u32)P_NAME ? (int)INFO_WIDE : 0;
    op1f_text_base_set(s.document, PLACE[place], was, width, (u32)OP1F_LEFT);   // a longer one shortened with a mark
}
static void say_none(u32 from, u32 to) { for (u32 i = from; i < to; ++i) say(i, ""); }

// ---------------------------------------------------------------- painting (the canvas: 480 columns of 256 pixels)

static void fill(u16* fb, int x, int y, int w, int h, u16 colour) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > WIDE) w = WIDE - x;
    if (y + h > TALL) h = TALL - y;
    for (int cx = x; cx < x + w; ++cx) {
        u16* at = fb + (((u32)(LAST_X - cx)) << 8) + (u32)y;
        for (int j = 0; j < h; ++j) at[j] = colour;
    }
}
// The picture's white text on black, in a rectangle, made `colour` on `ground`: each pixel's green is its cover.
static void recolour(u16* fb, int x, int y, int w, int h, u16 colour, u16 ground) {
    if (x < 0) { w += x; x = 0; }
    if (x + w > WIDE) w = WIDE - x;
    if (y + h > TALL) h = TALL - y;
    int cr = colour >> 11, cg = (colour >> 5) & 63, cb = colour & 31, gr = ground >> 11, gg = (ground >> 5) & 63, gb = ground & 31;
    for (int cx = x; cx < x + w; ++cx) {
        u16* at = fb + (((u32)(LAST_X - cx)) << 8) + (u32)y;
        for (int j = 0; j < h; ++j) {
            int c = (at[j] >> 5) & 63;
            c += c >> 5;
            int r = gr + (((cr - gr) * c) >> 6), g = gg + (((cg - gg) * c) >> 6), b = gb + (((cb - gb) * c) >> 6);
            at[j] = (u16)((r << 11) | (g << 5) | b);
        }
    }
}
static int text(u16* fb, int x, int y, const char* t, u16 colour) { return op1f_paint_text_base(fb, x, y, t, colour, 1); }
static void text_right(u16* fb, int right, int y, const char* t, u16 colour) {
    int n = 0;
    while (t[n]) ++n;
    text(fb, right - n * 6 + 1, y, t, colour);
}
static void dot(u16* fb, int x, int y, u16 colour) { fill(fb, x + 1, y, 3, 5, colour); fill(fb, x, y + 1, 5, 3, colour); }
// Small solid triangles on the divider: the list goes on above, below.
static void arrow_up(u16* fb, int cx, int y, u16 c) { for (int i = 0; i < 4; ++i) fill(fb, cx - i, y + i, 2 * i + 1, 1, c); }
static void arrow_down(u16* fb, int cx, int y, u16 c) { for (int i = 0; i < 4; ++i) fill(fb, cx - 3 + i, y + i, 7 - 2 * i, 1, c); }

// ---------------------------------------------------------------- the reading

static void path_in(char* out, const char* prefix, const char* name) { put_s(put_s(out, prefix), name); }
static int read_head(const char* path, void* buffer, u32 bytes) {
    int descriptor = B85_FILE_OPEN(path, B85_READ_MODE);
    if (descriptor < 0) return -1;
    int got = B85_FILE_READ(buffer, 1, (int)bytes, descriptor);
    B85_FILE_CLOSE(descriptor);
    return got;
}
// A pack's notes file read and held: 1 when there and in form.
static int read_notes(const char* name, Notes* n) {
    char path[OP1F_PACKS_PATH];
    if (!notes_path_of(name, path, sizeof path)) return 0;
    int size = B85_FILE_SIZE(path);
    if (size < (int)NOTES_HEAD || size > (int)NOTES_MOST) return 0;
    u32 head[NOTES_HEAD / 4];
    int got = read_head(path, head, (u32)NOTES_HEAD);
    return got == (int)NOTES_HEAD && notes_parse((const u8*)head, (u32)got, (u32)size, n);
}
static int running(const char* name) {
    op1f_cards_lists();
    u32 n = op1f_cards_2.count > (u32)OP1F_SLOTS_MOST ? (u32)OP1F_SLOTS_MOST : op1f_cards_2.count;
    for (u32 i = 0; i < n; ++i) {
        const Op1fCard* c = op1f_cards_2.slots[i].card;
        if (c && op1f_cards_in_use(i) && same_name(c->name, name)) return 1;
    }
    return 0;
}
// The folder listed: the names, sorted by their files' names for now.
static void list_folder() {
    u32 n = 0;
    void* dir = B85_DIR_OPEN(FOLDER);
    if (dir) {
        for (;;) {
            const char* e = (const char*)B85_DIR_NEXT(dir);
            if (!e) break;
            const char* name = e + B85_DIR_NAME_AT;
            if (n >= (u32)MOST) continue;
            Entry* t = &entry[n];
            if (!pack_file(name, t->name)) continue;
            u32 k = 0;
            for (; name[k] && k < (u32)FILE_ROOM - 1u; ++k) t->file[k] = name[k];
            t->file[k] = 0;
            t->version = 0xffffffffu; t->bytes = 0; t->done = t->head = t->notes = t->manual = t->running = t->chapters = 0;
            ++n;
        }
        B85_DIR_CLOSE(dir);
    }
    sort_entries(entry, n, order);
    s.count = n;
    s.listed = 1;
    s.next = 0;
    s.with_notes = s.running = 0;
    s.facts_id = 0;
    s.listing = n ? L_READING : L_DONE;
    if (s.chosen_id >= n || !s.chosen_name_set) s.chosen_id = n ? order[0] : 0u;   // the last visit's pack is found again once read
}
// One pack's facts: its size, its header, its notes' head, whether it runs.
static void read_one(u32 id) {
    Entry* t = &entry[id];
    char path[8 + FILE_ROOM];
    path_in(path, PREFIX, t->file);
    int size = B85_FILE_SIZE(path);
    t->bytes = size > 0 ? (u32)size : 0u;
    u8 head[HEADER];
    int got = size >= (int)HEADER ? read_head(path, head, (u32)HEADER) : -1;
    char name[NAME_ROOM];
    u32 version = 0;
    if (got == (int)HEADER && pack_header(head, (u32)got, name, &version)) {
        put_s(t->name, name);
        t->version = version;
        t->head = 1;
    }
    Notes n;
    t->notes = (u8)read_notes(t->name, &n);
    t->manual = (u8)(t->notes && n.manual);
    t->chapters = (u8)(t->notes ? n.chapters : 0u);
    t->running = (u8)(t->head && running(t->name));
    t->done = 1;
    if (t->notes) ++s.with_notes;
    if (t->running) ++s.running;
}

// ---------------------------------------------------------------- the keys (the key thread: counts only)

static int keys(const Op1fInput* e) {
    int route = key_route(e->what, e->key);
    if (route == KEY_CLOSES) op1f_top_close_of(s.document);   // the page closes and the key goes on to the unit
    if (route != KEY_TAKEN) return 0;
    count_key(&s.k, e->what, e->key, e->turn);
    return 1;
}

static void open_page() {
    if (!s.document) s.document = op1f_base_picture("packs.svg");
    if (!s.document) { op1f_log(1, LOG_FILE, 1, "packs: the picture packs.svg was not made"); return; }
    for (u32 i = 0; i < (u32)PLACES; ++i) { said[i][0] = (char)1; said[i][1] = 0; }   // every place set again
    s.blue_t = s.k.blue; s.ochre_t = s.k.ochre; s.blue_click_t = s.k.blue_click; s.grey_click_t = s.k.grey_click;
    s.red_click_t = s.k.red_click; s.t1_t = s.k.t1; s.t4_t = s.k.t4;
    s.blue_raw = s.ochre_raw = 0;
    s.from_settings = s.from_settings_asked;
    s.first = 0;
    s.open = 1;
    if (s.count > 0 && s.chosen_id < s.count) { put_s(s.chosen_name, entry[s.chosen_id].name); s.chosen_name_set = 1; }
    s.listing = L_ASKED;                                       // read again at each visit
    op1f_top_open(s.document, keys);
    op1f_log(3, LOG_FILE, 2, "packs: the page opens%s", s.from_settings ? " from the settings" : "");
}

static void scroll(u32 lines, u32 chosen) {
    if (chosen < s.first) s.first = chosen;
    if (chosen >= s.first + (u32)ROWS) s.first = chosen + 1u - (u32)ROWS;
    if (s.first + (u32)ROWS > lines) s.first = lines > (u32)ROWS ? lines - (u32)ROWS : 0u;
}

// ---------------------------------------------------------------- the page

// The bottom line as PERFS draws its own; its four words being longer than PERFS's places, the first dot where PERFS's
// is, the last word ending 6 px from the edge and the room left shared evenly (the sheet's centres 6, 118, 207, 343).
static void legend(u16* fb, u32 manual) {
    fill(fb, 0, LEGEND_Y, WIDE, 1, GREY_D);
    dot(fb, 4, 214, manual ? BLUE : GREY_D); text(fb, 12, 213, "PRESS: MANUAL", manual ? BLUE_L : GREY_D);
    dot(fb, 116, 214, OCHRE); text(fb, 124, 213, "TURN: A-Z", OCHRE_L);
    dot(fb, 205, 214, manual ? GREY : GREY_D); text(fb, 213, 213, "PRESS: PIN MANUAL", manual ? GREY_L : GREY_D);
    dot(fb, 341, 214, RED); text(fb, 349, 213, "PRESS: MARK TO REMOVE", RED);
}

static void paint(u16* fb) {
    char t[64];
    u32 n = s.count, chosen = index_of(s.chosen_id);
    scroll(n, chosen);
    const Entry* c = n ? &entry[s.chosen_id] : 0;
    u32 notes = c && c->done && c->notes && s.facts_id == s.chosen_id + 1u && s.facts_ok;
    u32 banner = c && c->done && !c->running;
    // the texts, for the next frame's picture
    say(P_T, "packs");
    for (u32 r = 0; r < (u32)ROWS; ++r) {
        u32 line = s.first + r;
        if (line >= n) { say(P_ROW + r, ""); continue; }
        put_s(t, entry[order[line]].name); lower(t); say(P_ROW + r, t);
    }
    if (c) { put_s(t, c->name); lower(t); say(P_NAME, t); } else say(P_NAME, "");
    char lines[LINES_A][LINE_MOST + 1];
    u32 count = notes ? wrap(s.facts.description, lines, banner ? (u32)LINES_B : (u32)LINES_A) : 0u;
    for (u32 k = 0; k < (u32)LINES_A; ++k) say(P_A + k, !banner && k < count ? lines[k] : "");
    for (u32 k = 0; k < (u32)LINES_B; ++k) say(P_B + k, banner && k < count ? lines[k] : "");
    if (!fb) return;                                    // not a frame to paint: the texts only
    // the head
    recolour(fb, 0, 0, 160, 28, GREY_L, BLACK);
    put_s(put_u(t, n), " ON THE UNIT");
    text_right(fb, 471, 6, t, GREY_L);
    fill(fb, 0, 30, WIDE, 1, GREY_D);
    // the list
    for (u32 r = 0; r < (u32)ROWS && s.first + r < n; ++r) {
        u32 line = s.first + r, id = order[line], is = line == chosen;
        const Entry* e = &entry[id];
        int top = ROW0 + (int)r * ROW_STEP;
        u16 ground = is ? BAND : BLACK;
        u16 colour = is ? GREY_L : e->done && !e->running ? GREY_D : BLUE_L;
        recolour(fb, 0, top, 156, ROW_STEP, colour, ground);
        if (is) fill(fb, 156, top, PANE_R - 156, ROW_STEP, BAND);
        if (e->manual) fill(fb, PANE_R - 11, top + 6, 5, 5, GREY);
    }
    fill(fb, DIVIDER, 39, 1, LEGEND_Y - 9 - 39, GREY_D);
    if (s.first > 0) arrow_up(fb, DIVIDER, 33, GREY);
    if (s.first + (u32)ROWS < n) arrow_down(fb, DIVIDER, LEGEND_Y - 7, GREY);
    // the chosen pack
    if (!c) {
        text(fb, INFO_X, 40, s.listing == L_DONE ? "NO PACKS ON THE UNIT" : "READING THE PACKS...", GREY);
        legend(fb, 0);
        return;
    }
    recolour(fb, INFO_X - 4, 33, INFO_R - INFO_X + 8, 22, GREY_L, BLACK);
    int y = 59;
    if (banner) {
        fill(fb, INFO_X - 2, y - 2, INFO_R - INFO_X + 2, 11, RED);
        text(fb, INFO_X + 2, y, "NOT RUNNING", WHITE);
        y += 14;
    }
    char* a = t;
    *a = 0;
    if (c->head) { a = put_s(a, "VERSION "); a = put_u(a, c->version); }
    if (notes && s.facts.kind[0]) { if (a != t) a = put_s(a, " - "); char* k = a; a = put_s(a, s.facts.kind); upper(k); }
    if (notes && s.facts.author[0]) { if (a != t) a = put_s(a, " - "); char* k = a; a = put_s(a, "BY "); a = put_s(a, s.facts.author); upper(k); }
    for (char* p = t; *p; ++p) *p = up(plain((u8)*p));
    if ((u32)(a - t) > 48u) t[48] = 0;
    text(fb, INFO_X, y, t, GREY);
    y += 14;
    if (notes) {
        if (count) { recolour(fb, INFO_X - 4, y - 2, INFO_R - INFO_X + 8, (int)count * 16 + 2, GREY_L, BLACK); y += (int)count * 16 + 4; }
        const char* note = c->manual ? op1f_reader_note(c->name) : 0;   // the reader's line: being read, or not shown
        if (c->manual) { a = put_s(t, "MANUAL: "); a = put_u(a, c->chapters); put_s(a, c->chapters == 1u ? " CHAPTER" : " CHAPTERS"); }
        else put_s(t, "NO MANUAL");
        if (note) text(fb, INFO_X, y, note, RED);
        else text(fb, INFO_X, y, t, GREY);
        y += 11;
    } else {
        text(fb, INFO_X, y, "NO DESCRIPTION OR MANUAL YET.", GREY);
        text(fb, INFO_X, y + 10, "CONNECT TO THE INSTALL PAGE TO GET THEM.", GREY);
        y += 20;
    }
    if (c->done) { size_text(t, c->bytes); text(fb, INFO_X, y, t, GREY); }
    legend(fb, c->manual);
}

// Once a frame from op1f_on_frame (module/build_r2_measure.cpp), after PERFS's.
extern "C" void op1f_packs_frame(u16* fb) OP1F_NAMED("op1f_packs_frame");
extern "C" void op1f_packs_frame(u16* fb) {
    op1f_reader_frame(fb);                              // the manual reader first: its ochre press asks this page open
    // the reading: the folder in one frame, then a pack a frame; never in the disk mode
    if (s.list_asked && s.listing == L_NONE) s.listing = L_ASKED;
    s.list_asked = 0;
    if (s.open_asked && !s.open) { s.open_asked = 0; open_page(); }
    s.open_asked = 0;
    if (B85_DISK_OPEN == 0) {
        if (s.listing == L_ASKED) list_folder();
        else if (s.listing == L_READING) {
            u32 n = s.count;
            if (s.next < n) read_one(s.next++);              // by the folder's order: the sorted order moves as names come in
            sort_entries(entry, n, order);
            if (s.next >= n) {
                s.listing = L_DONE;
                if (s.chosen_name_set) {                         // the pack chosen at the last visit, chosen again
                    for (u32 i = 0; i < n; ++i) if (same_name(entry[i].name, s.chosen_name)) { s.chosen_id = i; break; }
                    s.chosen_name_set = 0;
                }
                op1f_log(3, LOG_FILE, 3, "packs: %u pack file(s) in user/pk, %u with notes, %u running", n, s.with_notes, s.running);
            }
        }
    }
    if (!s.open) return;
    u32 top = op1f_top_is(s.document);
    if (top == 0) {                                     // the top page is another's (the door's) or was taken off
        s.open = 0;
        say_none(0, PLACES);
        op1f_log(3, LOG_FILE, 4, "packs: the page is closed");
        return;
    }
    if (s.k.t1 != s.t1_t) {                             // back to the settings (or closed): the places emptied first
        s.t1_t = s.k.t1;
        s.open = 0;
        say_none(0, PLACES);
        op1f_top_close_of(s.document);
        return;
    }
    u32 n = s.count;
    u32 chosen = index_of(s.chosen_id);
    int b = steps(&s.blue_raw, s.k.blue, &s.blue_t);
    if (n && b) {
        int j = (int)chosen + b;
        if (j < 0) j = 0;
        if (j >= (int)n) j = (int)n - 1;
        chosen = (u32)j;
    }
    int o = steps(&s.ochre_raw, s.k.ochre, &s.ochre_t);
    if (n && o) chosen = letter_jump(entry, order, n, chosen, o);
    if (n) s.chosen_id = order[chosen];
    if (s.k.blue_click != s.blue_click_t) { s.blue_click_t = s.k.blue_click; if (n && entry[s.chosen_id].manual) packs_open_manual(chosen); }
    if (s.k.grey_click != s.grey_click_t) { s.grey_click_t = s.k.grey_click; if (n && entry[s.chosen_id].manual) packs_pin(chosen); }
    if (s.k.red_click != s.red_click_t) { s.red_click_t = s.k.red_click; if (n) packs_mark(chosen); }
    if (s.k.t4 != s.t4_t) { s.t4_t = s.k.t4; packs_remove_marked(); }
    // the chosen pack's facts, read when it changed (a file, the display thread)
    if (n && entry[s.chosen_id].done && s.facts_id != s.chosen_id + 1u && B85_DISK_OPEN == 0) {
        s.facts_id = s.chosen_id + 1u;
        s.facts_ok = (u32)read_notes(entry[s.chosen_id].name, &s.facts);
    }
    paint(top == 2u ? fb : 0);                          // only a frame drawn from our page, twice in a row, with no popup
}
#endif
