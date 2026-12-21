// Base 85: the manuals' shortcut, the pinned manuals and the small file that keeps them over a restart (piece 83, the
// last part of the base's side; the contract's sections 6 and 7).
//
// The shortcut, from any screen (op1f_manuals_key, called by the cards unit's key path, module/build_r6d_cards.cpp,
// before the base's top page and the packs are offered a key): it opens the last manual read at its place when its
// pack and its notes file are still there, else the PACKS page; when PACKS or a manual is up it closes it, and the
// screen under it comes back as it was. Its form is the setting MANUAL KEY (the options unit's PACKS list,
// module/build_r8_options.cpp): SHIFT TWICE (shift pressed, let go and pressed again within TWICE_MS of the base's
// frame clock, op1f_ms, with no other key pressed and no knob turned between; shift's presses go on to the unit as
// ever), HELP + COM (COM pressed while help is held; that press of COM and its release are the shortcut's alone) or
// OFF. Nothing in the first QUIET_MS after a start, and nothing while another unit's top page (the door's own, PERFS)
// is up. The key thread only counts; the frame work (op1f_manuals_frame, from op1f_packs_frame) opens and closes.
//
// The pins: at most OP1F_MANUALS_PINS manuals, each a pack's name and its place. PACKS's grey press pins or unpins the
// chosen pack's manual (packs_pin); the reader's grey press the manual it shows, its grey turn goes to the next or the
// previous pinned manual at its own place (op1f_manuals_pin, op1f_manuals_pin_step). A pin whose pack or notes file is
// gone is passed over and left out of the next write.
//
// The file user/pf/.manuals (the contract's section 7): `VERSION 1`, `KEY <0|1|2>`, `LAST <name> <place>`, a
// `PIN <name> <place>` a pinned manual; a place is px down the manual's layout, -1 its first screen. Read once, at the
// first frame work after the start (out of form: read as empty); written whole by op1f_folders_write_base from the frame
// work when something changed, at most once every WRITE_MS, never in the disk mode; a line the unit does not know is
// not written again.
//
// No division but by powers of two, no runtime. Compiled for the PC with OP1F_HOST defined by
// tools/tests/host/state_test.cpp, for the pure parts: the detector, the file's text both ways, the pins' order.

#include "build_r6e_card.h"
#include "build_b85_packs.h"

namespace manuals {

typedef unsigned int u32;
typedef int i32;
typedef unsigned char u8;

enum { PINS_MOST = OP1F_MANUALS_PINS, NAME_ROOM = 17, FILE_MOST = 1024, PLACE_MOST = 0x40000000, KEY_HELP = 0,
       KEY_SHIFT = 38, KEY_COM = 44, TWICE_MS = 350, QUIET_MS = 3000, WRITE_MS = 2000 };
enum { SET_SHIFT_TWICE = OP1F_MANUALS_SHIFT_TWICE, SET_HELP_COM = OP1F_MANUALS_HELP_COM, SET_OFF = OP1F_MANUALS_OFF };

// ---------------------------------------------------------------- pure: names

static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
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
static void copy_name(char* out, const char* name) {
    u32 n = 0;
    while (name && name[n] && n < (u32)NAME_ROOM - 1u) { out[n] = name[n]; ++n; }
    out[n] = 0;
}

// ---------------------------------------------------------------- pure: the shortcut's detector (the key thread)

// What a key or a turn makes of the shortcut: TAKE, the event is the shortcut's and reaches nothing else; FIRE, the
// shortcut is asked (its frame work opens or closes).
enum { TAKE = 1, FIRE = 2 };
enum { P_NONE = 0, P_DOWN = 1, P_UP = 2 };
struct Detector { u32 phase, at, help, com_taken; };

// `ms` the base's frame clock (ms since its first frame); `blocked` another unit's top page is up.
static u32 detect(Detector* d, u32 setting, u32 what, u32 key, u32 ms, u32 blocked) {
    if (what == (u32)OP1F_UP) {
        if (key == (u32)KEY_COM && d->com_taken) { d->com_taken = 0; return TAKE; }   // the up of a COM the shortcut took
        if (key == (u32)KEY_HELP) d->help = 0;
        if (key == (u32)KEY_SHIFT && d->phase == (u32)P_DOWN) d->phase = P_UP;
        return 0;
    }
    if (what == (u32)OP1F_TURN) { d->phase = P_NONE; return 0; }
    if (what != (u32)OP1F_DOWN && what != (u32)OP1F_DOWN_SHIFT) return 0;
    if (key == (u32)KEY_HELP) { d->help = 1; d->phase = P_NONE; return 0; }
    if (ms < (u32)QUIET_MS || blocked || setting == (u32)SET_OFF) { d->phase = P_NONE; return 0; }
    if (setting == (u32)SET_HELP_COM) {
        d->phase = P_NONE;
        if (key == (u32)KEY_COM && d->help) { d->com_taken = 1; return TAKE | FIRE; }
        return 0;
    }
    if (setting != (u32)SET_SHIFT_TWICE) return 0;
    if (key != (u32)KEY_SHIFT) { d->phase = P_NONE; return 0; }
    if (d->phase == (u32)P_UP && ms - d->at <= (u32)TWICE_MS) { d->phase = P_NONE; return FIRE; }
    d->phase = P_DOWN;
    d->at = ms;
    return 0;
}

// ---------------------------------------------------------------- pure: the file's text

struct Manual { char name[NAME_ROOM]; i32 place; };
struct State { u32 key, has_last, pins; Manual last; Manual pin[PINS_MOST]; };

static void state_empty(State* st) {
    st->key = SET_SHIFT_TWICE;
    st->has_last = 0;
    st->pins = 0;
    st->last.name[0] = 0;
    st->last.place = -1;
}
static int starts(const char* p, u32 n, const char* word) {
    u32 i = 0;
    for (; word[i]; ++i) if (i >= n || p[i] != word[i]) return 0;
    return (int)i;
}
// A place: -1, or decimal digits up to PLACE_MOST.
static int parse_place(const char* p, u32 n, i32* out) {
    if (n == 2u && p[0] == '-' && p[1] == '1') { *out = -1; return 1; }
    if (n == 0 || n > 10u) return 0;
    u32 v = 0;
    for (u32 i = 0; i < n; ++i) {
        if (p[i] < '0' || p[i] > '9') return 0;
        if (v > 107374182u) return 0;                                         // past the most after this digit
        v = (v << 3) + (v << 1) + (u32)(p[i] - '0');
        if (v > (u32)PLACE_MOST) return 0;
    }
    *out = (i32)v;
    return 1;
}
// `<name> <place>`: the name one to sixteen plain characters, the place after the last space.
static int parse_manual(const char* p, u32 n, Manual* m) {
    u32 space = n;
    for (u32 i = 0; i < n; ++i) if (p[i] == ' ') space = i;
    if (space == n || space == 0 || space > 16u) return 0;
    if (!parse_place(p + space + 1, n - space - 1u, &m->place)) return 0;
    for (u32 i = 0; i < space; ++i) m->name[i] = p[i];
    m->name[space] = 0;
    if (m->name[0] == ' ' || m->name[space - 1u] == ' ') return 0;
    return 1;
}
// The file's text into `st`: 1 when in form; else 0 and `st` empty. A line the unit does not know is passed over; a pin
// past OP1F_MANUALS_PINS or a second pin of a name is left out.
static int parse_state(const char* text, u32 size, State* st) {
    state_empty(st);
    if (size > (u32)FILE_MOST) return 0;
    for (u32 i = 0; i < size; ++i) {
        u8 c = (u8)text[i];
        if (c != '\n' && c != '\r' && (c < 0x20 || c > 0x7e)) return 0;
    }
    u32 at = 0, line = 0;
    State got;
    state_empty(&got);
    while (at < size) {
        u32 end = at;
        while (end < size && text[end] != '\n') ++end;
        u32 n = end - at;
        if (n && text[at + n - 1u] == '\r') --n;
        const char* p = text + at;
        at = end + 1u;
        if (line++ == 0) {
            if (n != 9u || !starts(p, n, "VERSION 1")) return 0;
            continue;
        }
        if (n == 0) continue;
        int w;
        if ((w = starts(p, n, "KEY ")) != 0) {
            if (n != 5u || p[4] < '0' || p[4] > '2') return 0;
            got.key = (u32)(p[4] - '0');
        } else if ((w = starts(p, n, "LAST ")) != 0) {
            if (!parse_manual(p + w, n - (u32)w, &got.last)) return 0;
            got.has_last = 1;
        } else if ((w = starts(p, n, "PIN ")) != 0) {
            Manual m;
            if (!parse_manual(p + w, n - (u32)w, &m)) return 0;
            u32 twice = 0;
            for (u32 k = 0; k < got.pins; ++k) if (same_name(got.pin[k].name, m.name)) twice = 1;
            if (!twice && got.pins < (u32)PINS_MOST) got.pin[got.pins++] = m;
        }                                                                     // another line: not known, passed over
    }
    if (line == 0) return 0;
    *st = got;
    return 1;
}
static u32 put_text(char* out, u32 at, u32 room, const char* t) {
    while (*t && at < room) out[at++] = *t++;
    return at;
}
static u32 put_place(char* out, u32 at, u32 room, i32 place) {
    if (place < 0) return put_text(out, at, room, "-1");
    char digits[12];
    u32 n = 0, v = (u32)place;
    do {
        u32 q = 0, r = 0;                                                     // v / 10 by shift and subtraction
        for (int i = 31; i >= 0; --i) {
            r = (r << 1) | ((v >> i) & 1u);
            if (r >= 10u) { r -= 10u; q |= 1u << i; }
        }
        digits[n++] = (char)('0' + r);
        v = q;
    } while (v && n < 11u);
    while (n && at < room) out[at++] = digits[--n];
    return at;
}
// The file's text from `st`, pins with keep[i] 0 left out (keep 0: all kept): its length.
static u32 write_state(const State* st, const u8* keep, char* out, u32 room) {
    u32 at = put_text(out, 0, room, "VERSION 1\nKEY ");
    char k[2] = { (char)('0' + (st->key <= 2u ? st->key : 0u)), 0 };
    at = put_text(out, at, room, k);
    at = put_text(out, at, room, "\n");
    if (st->has_last && st->last.name[0]) {
        at = put_text(out, at, room, "LAST ");
        at = put_text(out, at, room, st->last.name);
        at = put_text(out, at, room, " ");
        at = put_place(out, at, room, st->last.place);
        at = put_text(out, at, room, "\n");
    }
    for (u32 i = 0; i < st->pins && i < (u32)PINS_MOST; ++i) {
        if (keep && !keep[i]) continue;
        at = put_text(out, at, room, "PIN ");
        at = put_text(out, at, room, st->pin[i].name);
        at = put_text(out, at, room, " ");
        at = put_place(out, at, room, st->pin[i].place);
        at = put_text(out, at, room, "\n");
    }
    return at;
}

// ---------------------------------------------------------------- pure: the pins

static i32 pin_of(const State* st, const char* name) {
    if (!name) return -1;
    for (u32 i = 0; i < st->pins; ++i) if (same_name(st->pin[i].name, name)) return (i32)i;
    return -1;
}
// The grey turn's pin: from the manual `from`, `by` pins on (wrapping), passing over those `ok` says are gone. From a
// manual that is not pinned (or gone): the first pin there. -1 when none is there.
static i32 pin_step(const State* st, const u8* ok, const char* from, i32 by) {
    u32 n = st->pins, there = 0;
    i32 first = -1;
    for (u32 i = 0; i < n; ++i) if (ok[i]) { ++there; if (first < 0) first = (i32)i; }
    if (!there) return -1;
    i32 at = pin_of(st, from);
    if (at < 0 || !ok[at]) return first;
    while (by > 0) { do { at = at + 1 >= (i32)n ? 0 : at + 1; } while (!ok[at]); --by; }
    while (by < 0) { do { at = at == 0 ? (i32)n - 1 : at - 1; } while (!ok[at]); ++by; }
    return at;
}
// A pin's rank among those there, from 1, and how many are there.
static u32 pin_rank(const State* st, const u8* ok, u32 index, u32* there) {
    u32 rank = 0;
    *there = 0;
    for (u32 i = 0; i < st->pins; ++i) if (ok[i]) { ++*there; if (i <= index) ++rank; }
    return rank;
}
// A pin put on (at the end) or taken off: 1 pinned now, 0 not pinned any more, -1 refused (OP1F_MANUALS_PINS already).
static int pin_toggle(State* st, const char* name, i32 place) {
    i32 at = pin_of(st, name);
    if (at >= 0) {
        for (u32 i = (u32)at; i + 1u < st->pins; ++i) st->pin[i] = st->pin[i + 1u];
        --st->pins;
        return 0;
    }
    if (st->pins >= (u32)PINS_MOST || !name || !name[0]) return -1;
    copy_name(st->pin[st->pins].name, name);
    st->pin[st->pins].place = place;
    ++st->pins;
    return 1;
}

}  // namespace manuals

#ifndef OP1F_HOST
// ---------------------------------------------------------------- the unit

using namespace manuals;

extern "C" int op1f_folders_write_base(const char* path, const void* data, unsigned bytes) OP1F_NAMED("op1f_folders_write_base");

static const char LOG_FILE[] = "../src/main/op1f_manuals.cpp";
static const char PATH[] = "user/pf/.manuals";

static struct {
    volatile u32 setting;                       // the key thread reads it
    Detector d;                                 // the key thread's
    volatile u32 fired;                         // shortcuts asked, the key thread's count
    u32 fired_t;
    u32 read, dirty, changed_ms, wrote_ms, written, failed;
    State st;
    u8 ok[PINS_MOST];
    char shown_name[NAME_ROOM];                 // the manual the reader showed at the last frame work
} m;

// A pack's manual still there: its notes file, and its pack among the listed ones (when the list was read).
static int manual_there(const char* name) {
    char path[OP1F_PACKS_PATH];
    static const char FOLDER[] = "user/pf/manuals/", TAIL[] = ".ofn";
    u32 n = 0, at = 0;
    while (name[n]) { if (name[n] == '/' || name[n] == '\\' || name[n] == '.') return 0; ++n; }
    if (!n || n + sizeof FOLDER + sizeof TAIL > sizeof path) return 0;
    for (u32 i = 0; FOLDER[i]; ++i) path[at++] = FOLDER[i];
    for (u32 i = 0; name[i]; ++i) path[at++] = name[i];
    for (u32 i = 0; TAIL[i]; ++i) path[at++] = TAIL[i];
    path[at] = 0;
    if (B85_FILE_SIZE(path) < 256) return 0;
    return op1f_packs_has(name) != 0;           // -1, not listed yet: taken as there
}
static void check_pins() {
    for (u32 i = 0; i < m.st.pins; ++i) m.ok[i] = (u8)manual_there(m.st.pin[i].name);
}
static void changed() {
    if (!m.dirty) m.changed_ms = op1f_ms();
    m.dirty = 1;
}

static void read_file() {
    static char text[FILE_MOST + 1];
    int size = B85_FILE_SIZE(PATH);
    state_empty(&m.st);
    if (size < 0) { op1f_log(3, LOG_FILE, 1, "manuals: no %s yet: the shortcut is SHIFT TWICE, no manual pinned", PATH); return; }
    int got = -1;
    if (size <= (int)FILE_MOST) {
        int fd = B85_FILE_OPEN(PATH, B85_READ_MODE);
        if (fd >= 0) { got = B85_FILE_READ(text, 1, size, fd); B85_FILE_CLOSE(fd); }
    }
    if (got != size || !parse_state(text, (u32)size, &m.st)) {
        state_empty(&m.st);
        op1f_log(2, LOG_FILE, 2, "manuals: %s is out of form (%d bytes, %d read): read as empty", PATH, size, got);
        return;
    }
    for (u32 i = 0; i < m.st.pins; ++i) op1f_reader_keep(m.st.pin[i].name, m.st.pin[i].place);
    if (m.st.has_last) op1f_reader_keep(m.st.last.name, m.st.last.place);
    op1f_log(3, LOG_FILE, 3, "manuals: %s read: the shortcut %u, %u manual(s) pinned, the last read '%s' at %d", PATH, m.st.key, m.st.pins,
             m.st.has_last ? m.st.last.name : "", m.st.has_last ? m.st.last.place : -1);
}

static void write_file() {
    static char text[FILE_MOST];
    check_pins();
    u32 n = write_state(&m.st, m.ok, text, sizeof text);
    int answer = op1f_folders_write_base(PATH, text, n);
    if (answer == OP1F_NOT_NOW) return;                       // the disk mode: at a later frame
    m.dirty = 0;
    m.wrote_ms = op1f_ms();
    m.written = 1;
    u32 k = 0;                                                // the pins gone, left out of what was written
    for (u32 i = 0; i < m.st.pins; ++i) if (m.ok[i]) m.st.pin[k++] = m.st.pin[i];
    if (k != m.st.pins) op1f_log(3, LOG_FILE, 4, "manuals: %u pinned manual(s) gone with their pack or notes file, no longer pinned", m.st.pins - k);
    m.st.pins = k;
    if (answer != (int)n && m.failed < 4u) { ++m.failed; op1f_log(1, LOG_FILE, 5, "manuals: %s could NOT be written (%d)", PATH, answer); }
}

// ---------------------------------------------------------------- what the other units call

extern "C" int op1f_manuals_key(unsigned what, unsigned key, unsigned ms, unsigned top_up) {
    u32 blocked = top_up && !op1f_packs_is_open() && !op1f_reader_is_open() ? 1u : 0u;
    u32 r = detect(&m.d, m.setting, what, key, ms, blocked);
    if (r & FIRE) m.fired = m.fired + 1u;
    return (r & TAKE) ? 1 : 0;
}
extern "C" unsigned op1f_manuals_setting() { return m.setting; }
extern "C" void op1f_manuals_setting_set(unsigned value) {
    if (value > (u32)SET_OFF || value == m.setting) return;
    m.setting = value;
    m.st.key = value;
    changed();
    op1f_log(3, LOG_FILE, 6, "manuals: the shortcut is now %s", value == 0 ? "SHIFT TWICE" : value == 1 ? "HELP + COM" : "OFF");
}
extern "C" int op1f_manuals_pinned(const char* name) { return pin_of(&m.st, name) >= 0 ? 1 : 0; }
extern "C" unsigned op1f_manuals_pins() { return m.st.pins; }
extern "C" int op1f_manuals_pin(const char* name, int place) {
    int was = pin_toggle(&m.st, name, place);
    if (was >= 0) changed();
    op1f_log(3, LOG_FILE, 7, "manuals: '%s' %s, %u pinned", name ? name : "", was > 0 ? "pinned" : was == 0 ? "no longer pinned" : "NOT pinned: 16 already",
             m.st.pins);
    return was;
}
extern "C" void packs_pin(unsigned index) {
    const char* name = op1f_packs_name(index);
    if (!name || !op1f_packs_has_manual(index)) return;
    op1f_manuals_pin(name, op1f_reader_kept(name));
}
extern "C" const char* op1f_manuals_pin_step(const char* from, int by, int* place, unsigned* rank, unsigned* there) {
    check_pins();
    i32 at = pin_step(&m.st, m.ok, from, by);
    if (at < 0) return 0;
    *place = m.st.pin[at].place;
    *rank = pin_rank(&m.st, m.ok, (u32)at, there);
    return m.st.pin[at].name;
}

// ---------------------------------------------------------------- the frame work (the display thread)

static void shortcut() {
    if (op1f_reader_is_open()) { op1f_log(3, LOG_FILE, 8, "manuals: the shortcut closes the manual of '%s'", op1f_reader_name()); op1f_reader_close(); return; }
    if (op1f_packs_is_open()) { op1f_log(3, LOG_FILE, 8, "manuals: the shortcut closes %s", "PACKS"); op1f_packs_close(); return; }
    if (m.st.has_last && manual_there(m.st.last.name)) {
        op1f_log(3, LOG_FILE, 9, "manuals: the shortcut opens the manual of '%s' at %d", m.st.last.name, m.st.last.place);
        op1f_reader_open(m.st.last.name, m.st.last.place);
        return;
    }
    op1f_log(3, LOG_FILE, 9, "manuals: the shortcut opens %s", "PACKS");
    op1f_packs_ask_open(0u);
}

// Once a frame, from op1f_packs_frame, before the reader's.
extern "C" void op1f_manuals_frame() {
    if (!m.read) {
        if (B85_DISK_OPEN != 0) return;
        read_file();
        m.setting = m.st.key;
        m.read = 1;
        m.fired_t = m.fired;
        op1f_packs_count();                                   // the packs listed, for the pins and the last manual
        return;
    }
    if (m.fired != m.fired_t) { m.fired_t = m.fired; shortcut(); }
    if (op1f_reader_is_open()) {                              // the place as the owner reads: the last manual, its pin
        const char* name = op1f_reader_name();
        i32 place = op1f_reader_place();
        if (name && (!m.st.has_last || place != m.st.last.place || !same_name(name, m.st.last.name))) {
            copy_name(m.st.last.name, name);
            m.st.last.place = place;
            m.st.has_last = 1;
            changed();
        }
        i32 at = pin_of(&m.st, name);
        if (at >= 0 && m.st.pin[at].place != place) { m.st.pin[at].place = place; changed(); }
    }
    if (m.dirty && B85_DISK_OPEN == 0 && (!m.written || op1f_ms() - m.wrote_ms >= (u32)WRITE_MS)) write_file();
}
#endif
