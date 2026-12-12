// Base 75: PERFS, what each pack costs, in the unit's own settings (shift + COM, T1). A unit of its own, new at base 75.
//
// The options unit (module/build_r8_options.cpp) adds a row "perfs" behind its own "packs" (op1f_perfs_row, a weak
// name there). Its right pane is the unit's own category screen with a summary in its name and value lines (SOUND,
// PEAK, FREE, OFF), or NOTHING MEASURED YET before the first period. The ochre knob's click there opens the page: the
// base's top page (module/build_r6d_cards.cpp, op1f_top_open) with the picture perfs.svg, whose white text places
// take the unit's own font; this unit paints the rest (bars, small words, the chosen band) on the frame and recolours
// each text place's pixels to its colour (op1f_perfs_frame, called by op1f_on_frame of module/build_r2_measure.cpp).
//
// The main page: two totals (SOUND: the unit's own share and the packs', a tick at the peak; MEMORY: held and free), a
// header, a row a pack (by the sorted column, largest first; a pack that is off first), at most ROWS rows: past them
// the smallest fold into one row "N MORE", which a blue click unfolds. One pack's page: its figures, its history.
// The knobs: blue turn a row (one pack's page: the next pack), blue click opens (the fold: unfolds); ochre turn the
// sort (SOUND, SCREEN, MEMORY), ochre click back from one pack's page; grey turn the figures NOW or PEAK; red click
// new peaks (op1f_usage_new_peaks). T1: one pack's page back to the main page, the main page back to the settings.
// While a pack is off, the page opens on PEAK and sorted by SOUND, the off rows a red band.
//
// The key thread only counts; the display thread does the rest. No division but by powers of two, no runtime.
// Compiled for the PC with OP1F_HOST defined by tools/tests/host/perfs_test.cpp, for the pure parts.

#include "build_r6e_card.h"
#include "build_b70_lost.h"
#include "build_b75_usage.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

enum { ROWS = 8, SORT_SOUND = 0, SORT_SCREEN = 1, SORT_MEMORY = 2, SORTS = 3, MOST = 128, WORD = 48 };

// ---------------------------------------------------------------- pure: figures in words

static char* put_s(char* at, const char* s) { while (*s) *at++ = *s++; *at = 0; return at; }
static u32 tenth_of(u32 x) { return (x * 0xcccdu) >> 19; }          // x / 10, exact for x below 81920
static u32 tenth_any(u32 x) { u32 q = 0; while (x >= 81920u) { x -= 81920u; q += 8192u; } return q + tenth_of(x); }
static char* put_u(char* at, u32 v) {
    char digits[12];
    u32 n = 0;
    do {
        u32 q = tenth_any(v);
        digits[n++] = (char)('0' + (v - q * 10u));
        v = q;
    } while (v && n < 11u);
    while (n) *at++ = digits[--n];
    *at = 0;
    return at;
}
// Per mille as a whole percent, rounded: 214 -> "21%".
static char* percent_text(char* at, u32 per_mille) { at = put_u(at, tenth_any(per_mille + 5u)); *at++ = '%'; *at = 0; return at; }
// Bytes: below a megabyte (as KB rounds it) in KB ("412 KB"); else MB with one decimal ("2.3 MB"), from 100 MB whole.
static char* bytes_text(char* at, u32 bytes) {
    u32 kb = (bytes + 512u) >> 10;
    if (kb < 1000u) { at = put_u(at, kb); return put_s(at, " KB"); }
    u32 tenths = (((bytes >> 10) * 10u) + 512u) >> 10;
    if (tenths >= 1000u) { at = put_u(at, tenth_any(tenths + 5u)); return put_s(at, " MB"); }
    u32 whole = tenth_of(tenths);
    at = put_u(at, whole);
    *at++ = '.';
    *at++ = (char)('0' + (tenths - whole * 10u));
    return put_s(at, " MB");
}
// Base 70's words for each reason (module/build_b70_lost.cpp).
static const char* const REASON[OP1F_LOST_ITS_MEMORY + 1] = { "", "SOUND BUDGET FULL", "TOO MANY SOUND PACKS", "NO MEMORY LEFT",
                                                             "ITS FILE IS NOT IN ORDER", "TOO SLOW, UNTIL RESTART", "NO MEMORY LEFT" };
static char* off_text(char* at, u32 off) {
    at = put_s(at, "OFF: ");
    return put_s(at, off <= (u32)OP1F_LOST_ITS_MEMORY && off ? REASON[off] : "");
}
static const char* const SORT_NAME[SORTS] = { "SOUND", "SCREEN", "MEMORY" };
// "2 OF 16 IN SOUND"
static char* rank_text(char* at, u32 rank, u32 of, u32 sort) {
    at = put_u(at, rank);
    at = put_s(at, " OF ");
    at = put_u(at, of);
    at = put_s(at, " IN ");
    return put_s(at, SORT_NAME[sort < (u32)SORTS ? sort : 0u]);
}
// A card's name in capitals, at most 15 letters.
static char* name_text(char* at, const char* name) {
    for (u32 i = 0; i < 15u && name[i]; ++i) { char c = name[i]; *at++ = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
    *at = 0;
    return at;
}
// The value a row sorts by.
static u32 key_of(const Op1fUsage* u, u32 sort, u32 peak) {
    if (sort == (u32)SORT_SCREEN) return peak ? u->screen_peak : u->screen_now;
    if (sort == (u32)SORT_MEMORY) return u->itself + u->working;
    return peak ? u->sound_peak : u->sound_now;
}
// The order: packs that are off first (in slot order), then by the key, largest first; equal keys in slot order.
static u32 sort_rows(const Op1fUsage* const* rec, u32 n, u32 sort, u32 peak, u8* order) {
    u32 m = 0;
    for (u32 i = 0; i < n; ++i) {
        if (!rec[i]) continue;
        u32 k = key_of(rec[i], sort, peak), off = rec[i]->off != 0;
        u32 j = m;
        while (j > 0) {
            const Op1fUsage* p = rec[order[j - 1]];
            u32 poff = p->off != 0;
            if (poff > off || (poff == off && (off || key_of(p, sort, peak) >= k))) break;
            order[j] = order[j - 1];
            --j;
        }
        order[j] = (u8)i;
        ++m;
    }
    return m;
}
// How many packs show a row each: all when they fit or when unfolded, else ROWS - 1 and the fold's row.
static u32 rows_shown(u32 n, u32 unfolded) { return n <= (u32)ROWS || unfolded ? n : (u32)ROWS - 1u; }
struct Fold { u32 count, sound, screen, bytes; };
static Fold fold_of(const Op1fUsage* const* rec, const u8* order, u32 n, u32 from, u32 peak) {
    Fold f = { 0, 0, 0, 0 };
    for (u32 i = from; i < n; ++i) {
        const Op1fUsage* u = rec[order[i]];
        ++f.count;
        f.sound += peak ? u->sound_peak : u->sound_now;
        f.screen += peak ? u->screen_peak : u->screen_now;
        f.bytes += u->itself + u->working;
    }
    return f;
}
// a * wide / whole, by subtraction (wide at most 512).
static u32 share(u32 a, u32 whole, u32 wide) {
    while (whole > 0xffffu) { whole >>= 1; a >>= 1; }
    if (whole == 0) return 0;
    if (a >= whole) return wide;
    u32 x = a * wide, q = 0;
    while (x >= whole) { x -= whole; ++q; }
    return q;
}

#ifndef OP1F_HOST
// ---------------------------------------------------------------- the unit

extern "C" int op1f_paint_text_base(void* canvas, int x, int y, const char* text, unsigned colour, int scale) OP1F_NAMED("op1f_paint_text_base");
extern "C" void* op1f_base_picture(const char* name) OP1F_NAMED("op1f_base_picture");
extern "C" int op1f_text_base_set(void* document, const char* part, const char* text, int width, unsigned align) OP1F_NAMED("op1f_text_base_set");
extern "C" void op1f_top_open(void* document, int (*keys)(const Op1fInput* e)) OP1F_NAMED("op1f_top_open");
extern "C" void op1f_top_close() OP1F_NAMED("op1f_top_close");

typedef void* (*NewFn)(u32 bytes);
typedef void (*ScreenMakeFn)(void* screen, const char* name);
typedef void (*ScreenDrawFn)(void* screen, void* context);
typedef void (*LineFn)(void* screen, u32 line, const char* text);
#define STOCK_NEW ((NewFn)0x8d4e63bcu)                       // the allocator
#define STOCK_SCREEN_MAKE ((ScreenMakeFn)0x8fc64c68u)        // the category screen's maker
#define STOCK_SCREEN_DRAW ((ScreenDrawFn)0x8fc64de0u)        // its draw
#define STOCK_LINE_NAME ((LineFn)0x8fc64c2cu)                // a line's name into the shared seven
#define STOCK_LINE_VALUE ((LineFn)0x8fc64c08u)               // a line's value
#define SETTINGS_CHOSEN 0x84c9b928u                          // the settings' chosen row, an index into their list
#define SETTINGS_LIST 0x84c9b97cu                            // that list: +4 first, +8 end
#define RD32(a) (*(volatile u32*)(a))
#define WR32(a, v) (*(volatile u32*)(a) = (u32)(v))
#define BARRIER() asm volatile("" : : : "memory")
static const char LOG_FILE[] = "perfs";
enum { SCREEN_LINE = 0x08, SCREEN_COUNT = 0x0c, SCREEN_BYTES = 0x2c, KNOB_BLUE = 0, KNOB_OCHRE = 1, KNOB_GREY = 2, KNOB_RED = 3,
       KEY_T1 = 6, PRESS0 = 61, WIDE = 480, TALL = 224, LAST_X = WIDE - 1, ROW_TOP = 57, ROW_STEP = 19, STEP_SHIFT = 11 };

#define C(r, g, b) ((u16)OP1F_COLOUR(r, g, b))
static const u16 BLUE = C(0x3c, 0x60, 0x87), BLUE_L = C(0x4c, 0x7d, 0xa8), BLUE_D = C(0x2b, 0x42, 0x61);
static const u16 OCHRE = C(0x8a, 0x65, 0x3c), OCHRE_L = C(0xad, 0x89, 0x59), OCHRE_D = C(0x5e, 0x55, 0x4b);
static const u16 GREY = C(0xa2, 0xa4, 0xa6), GREY_L = C(0xcd, 0xd0, 0xc2), GREY_D = C(0x5b, 0x66, 0x70);
static const u16 RED = C(0xe5, 0x28, 0x17), WHITE = C(0xff, 0xff, 0xff), BAND = C(0x26, 0x2c, 0x31), BLACK = 0;

enum { P_SL = 0, P_ML = 1, P_SV = 2, P_MV = 3, P_ROW = 4, P_T = 36, P_PSL = 37, P_PSN = 38, P_PSP = 39, P_PCL = 40, P_PCN = 41,
       P_PCP = 42, P_PML = 43, P_PMV = 44, PLACES = 45 };
// The places of the picture (pictures/base/perfs.svg.make), in the order above.
static const char* const PLACE[PLACES] = {
    "pf_sl", "pf_ml", "pf_sv", "pf_mv",
    "pf_n0", "pf_s0", "pf_c0", "pf_m0", "pf_n1", "pf_s1", "pf_c1", "pf_m1", "pf_n2", "pf_s2", "pf_c2", "pf_m2",
    "pf_n3", "pf_s3", "pf_c3", "pf_m3", "pf_n4", "pf_s4", "pf_c4", "pf_m4", "pf_n5", "pf_s5", "pf_c5", "pf_m5",
    "pf_n6", "pf_s6", "pf_c6", "pf_m6", "pf_n7", "pf_s7", "pf_c7", "pf_m7",
    "pp_t", "pp_sl", "pp_sn", "pp_sp", "pp_cl", "pp_cn", "pp_cp", "pp_ml", "pp_mv" };

static struct {
    volatile u32 open_asked, blue, ochre, grey, blue_click, ochre_click, red_click, t1;   // the key thread's counts
    u32 blue_t, ochre_t, grey_t, blue_click_t, ochre_click_t, red_click_t, t1_t;          // taken
    int blue_raw, ochre_raw, grey_raw;
    u32 open, view, sort, peak, chosen, first, unfolded;
    void* document;
    void* screen;
    char said[PLACES][24];                               // the text last set in each place
} s;

static void say(u32 place, const char* text) {
    char* was = s.said[place];
    u32 i = 0;
    while (text[i] && was[i] == text[i]) ++i;
    if (text[i] == 0 && was[i] == 0) return;
    u32 n = 0;
    while (text[n] && n < 23u) { was[n] = text[n]; ++n; }
    was[n] = 0;
    u32 right = place >= (u32)P_ROW && place < (u32)P_T && ((place - (u32)P_ROW) & 3u) != 0;
    op1f_text_base_set(s.document, PLACE[place], was, 0, right ? (u32)OP1F_RIGHT : (u32)OP1F_LEFT);
}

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
            int r = gr + (((cr - gr) * c) >> 6), g = gg + (((cg - gg) * c) >> 6), b = gb + (((cb - gb) * c) >> 6);
            at[j] = (u16)((r << 11) | (g << 5) | b);
        }
    }
}
static void text(u16* fb, int x, int y, const char* t, u16 colour) { op1f_paint_text_base(fb, x, y, t, colour, 1); }
static void text_right(u16* fb, int right, int y, const char* t, u16 colour) {
    int n = 0;
    while (t[n]) ++n;
    text(fb, right - n * 6 + 1, y, t, colour);
}
static void dot(u16* fb, int x, int y, u16 colour) { fill(fb, x + 1, y, 3, 5, colour); fill(fb, x, y + 1, 5, 3, colour); }
static void arrow(u16* fb, int x, int y, u16 c) { fill(fb, x, y, 5, 1, c); fill(fb, x + 1, y + 1, 3, 1, c); fill(fb, x + 2, y + 2, 1, 1, c); }
// A bar `wide` pixels long for `full` per mille: now filled, up to the peak paler, a tick at the peak.
static void bar(u16* fb, int x, int y, int wide, int h, u32 now, u32 peak, u32 full, u16 dark, u16 colour, u16 light) {
    u32 n = share(now, full, (u32)wide), p = share(peak, full, (u32)wide);
    if (p > n) fill(fb, x + (int)n, y, (int)(p - n), h, dark);
    fill(fb, x, y, (int)n, h, colour);
    if (p) fill(fb, x + (int)p - 1, y - 1, 2, h + 2, light);
}
static void legend(u16* fb, const char* blue, const char* ochre, const char* ochre2) {
    fill(fb, 0, 209, WIDE, 1, GREY_D);
    dot(fb, 4, 214, BLUE); text(fb, 12, 213, blue, BLUE_L);
    dot(fb, 124, 214, OCHRE); int w = op1f_paint_text_base(fb, 132, 213, ochre, OCHRE_L, 1); text(fb, 132 + w + 1, 213, ochre2, OCHRE_L);
    dot(fb, 248, 214, GREY); text(fb, 256, 213, s.peak ? "SHOW: PEAK" : "SHOW: NOW", GREY_L);
    dot(fb, 360, 214, RED); text(fb, 368, 213, "PRESS: NEW PEAKS", RED);
}

// ---------------------------------------------------------------- the records

static const Op1fUsage* rec[MOST];
static u8 order[MOST];
static u32 records() {
    const Op1fUsageAll* all = op1f_usage_all();
    u32 n = all ? all->count : 0u;
    if (n > (u32)MOST) n = (u32)MOST;
    for (u32 i = 0; i < n; ++i) rec[i] = op1f_usage_of(i);
    return n;
}

// ---------------------------------------------------------------- the keys (the key thread: counts only)

static int keys(const Op1fInput* e) {
    if (e->what == (u32)OP1F_TURN) {
        if (e->key == (u32)KNOB_BLUE) s.blue = s.blue + (u32)e->turn;
        else if (e->key == (u32)KNOB_OCHRE) s.ochre = s.ochre + (u32)e->turn;
        else if (e->key == (u32)KNOB_GREY) s.grey = s.grey + (u32)e->turn;
    } else if (e->what == (u32)OP1F_DOWN) {
        if (e->key == (u32)KEY_T1) s.t1 = s.t1 + 1u;
        else if (e->key == (u32)(PRESS0 + KNOB_BLUE)) s.blue_click = s.blue_click + 1u;
        else if (e->key == (u32)(PRESS0 + KNOB_OCHRE)) s.ochre_click = s.ochre_click + 1u;
        else if (e->key == (u32)(PRESS0 + KNOB_RED)) s.red_click = s.red_click + 1u;
    }
    return 1;
}
// Whole steps of a knob's count: 2048 a step.
static int steps(int* raw, u32 counted, u32* taken) {
    *raw += (int)(counted - *taken);
    *taken = counted;
    int st = *raw >> STEP_SHIFT;
    *raw -= st << STEP_SHIFT;
    return st;
}

static void open_page(u32 n) {
    if (!s.document) s.document = op1f_base_picture("perfs.svg");
    if (!s.document) { op1f_log(1, LOG_FILE, 1, "perfs: the picture perfs.svg was not made"); return; }
    for (u32 i = 0; i < (u32)PLACES; ++i) { s.said[i][0] = (char)1; s.said[i][1] = 0; }   // every place set again
    s.view = 0;
    s.chosen = 0;
    s.first = 0;
    s.unfolded = 0;
    u32 off = 0;
    for (u32 i = 0; i < n; ++i) if (rec[i] && rec[i]->off) off = 1;
    if (off) { s.peak = 1; s.sort = SORT_SOUND; }
    s.blue_t = s.blue; s.ochre_t = s.ochre; s.grey_t = s.grey;
    s.blue_click_t = s.blue_click; s.ochre_click_t = s.ochre_click; s.red_click_t = s.red_click; s.t1_t = s.t1;
    s.blue_raw = s.ochre_raw = s.grey_raw = 0;
    s.open = 1;
    op1f_top_open(s.document, keys);
    op1f_log(3, LOG_FILE, 2, "perfs: the page opens, %u pack(s) measured", n);
}

// ---------------------------------------------------------------- the main page

struct Lines { u32 m, shown, lines; };
static Lines lines_of(u32 n) {
    Lines l;
    l.m = sort_rows(rec, n, s.sort, s.peak, order);
    l.shown = rows_shown(l.m, s.unfolded);
    l.lines = l.shown + (l.shown < l.m ? 1u : 0u);
    return l;
}

static void paint_main(u16* fb, u32 n, const Op1fUsageAll* all) {
    char t[WORD];
    Lines l = lines_of(n);
    if (s.chosen >= l.lines) s.chosen = l.lines ? l.lines - 1u : 0u;
    if (s.chosen < s.first) s.first = s.chosen;
    if (s.chosen >= s.first + (u32)ROWS) s.first = s.chosen + 1u - (u32)ROWS;
    if (s.first + (u32)ROWS > l.lines) s.first = l.lines > (u32)ROWS ? l.lines - (u32)ROWS : 0u;
    fill(fb, 0, 0, WIDE, TALL, BLACK);
    for (u32 i = (u32)P_T; i < (u32)PLACES; ++i) say(i, "");
    // the totals
    say(P_SL, "SOUND");
    say(P_ML, "MEMORY");
    u32 measured = all && all->periods;
    u32 snow = all ? all->sound_now : 0u, speak = all ? all->sound_peak : 0u, packs = all ? all->packs_now : 0u;
    if (measured) percent_text(t, s.peak ? speak : snow); else t[0] = 0;
    say(P_SV, t);
    if (measured) bytes_text(t, all->held); else t[0] = 0;
    say(P_MV, t);
    fill(fb, 78, 4, 222, 12, GREY_D);
    fill(fb, 79, 5, 220, 10, BLACK);
    u32 wu = share(snow > packs ? snow - packs : 0u, 1000u, 220u), wp = share(packs, 1000u, 220u);
    if (wu + wp > 220u) wp = 220u - wu;
    fill(fb, 79, 5, (int)wu, 10, GREY_D);
    fill(fb, 79 + (int)wu, 5, (int)wp, 10, BLUE);
    u32 wk = share(speak, 1000u, 220u);
    if (wk > 218u) wk = 218u;
    if (measured) fill(fb, 79 + (int)wk, 2, 2, 16, RED);
    text(fb, 82, 7, "OP-1", WHITE);
    if (wp > 34u) text(fb, 84 + (int)wu, 7, "PACKS", WHITE);
    if (measured) { char* a = put_s(t, "PEAK "); percent_text(a, speak); text_right(fb, 472, 6, t, RED); }
    else text_right(fb, 472, 6, "NOTHING MEASURED YET", GREY);
    u32 held = all ? all->held : 0u, room = held + (all ? all->free : 0u);
    fill(fb, 78, 22, 222, 12, GREY_D);
    fill(fb, 79, 23, 220, 10, BLACK);
    u32 wh = share(held, room, 220u);
    fill(fb, 79, 23, (int)wh, 10, GREY_D);
    text(fb, 82, 25, "HELD", WHITE);
    if (measured) { char* a = bytes_text(t, all->free); put_s(a, " FREE"); text_right(fb, 472, 24, t, GREY); }
    fill(fb, 0, 39, WIDE, 1, GREY_D);
    // the header
    text(fb, 8, 44, "PACK", GREY_L);
    text(fb, 118, 44, "SOUND", s.sort == (u32)SORT_SOUND ? WHITE : BLUE_L);
    text(fb, 270, 44, "SCREEN", s.sort == (u32)SORT_SCREEN ? WHITE : OCHRE_L);
    text_right(fb, 472, 44, "MEMORY", s.sort == (u32)SORT_MEMORY ? WHITE : GREY_L);
    if (s.sort == (u32)SORT_SOUND) arrow(fb, 150, 45, WHITE);
    else if (s.sort == (u32)SORT_SCREEN) arrow(fb, 308, 45, WHITE);
    else arrow(fb, 428, 45, WHITE);
    // the rows
    for (u32 r = 0; r < (u32)ROWS; ++r) {
        u32 line = s.first + r, p = (u32)P_ROW + (r << 2);
        int y = ROW_TOP + (int)r * ROW_STEP;
        if (line >= l.lines) { say(p, ""); say(p + 1, ""); say(p + 2, ""); say(p + 3, ""); continue; }
        u32 chosen = line == s.chosen;
        if (line >= l.shown) {                                    // the fold
            Fold f = fold_of(rec, order, l.m, l.shown, s.peak);
            if (chosen) fill(fb, 0, y - 1, WIDE, ROW_STEP, BAND);
            put_s(put_u(t, f.count), " MORE");
            say(p, t);
            percent_text(t, f.sound); say(p + 1, t);
            percent_text(t, f.screen); say(p + 2, t);
            bytes_text(t, f.bytes); say(p + 3, t);
            text(fb, 118, y + 3, "ALL TOGETHER", chosen ? WHITE : GREY_D);
            continue;
        }
        const Op1fUsage* u = rec[order[line]];
        name_text(t, u->name);
        say(p, t);
        if (u->off) {
            if (s.peak) fill(fb, 0, y - 1, WIDE, ROW_STEP, RED);
            else if (chosen) fill(fb, 0, y - 1, WIDE, ROW_STEP, BAND);
            char* a = s.peak ? put_s(t, "IS ") : t;
            off_text(a, u->off);
            text(fb, 118, y + 3, t, s.peak ? WHITE : RED);
            say(p + 1, ""); say(p + 2, ""); say(p + 3, "");
            continue;
        }
        if (chosen) fill(fb, 0, y - 1, WIDE, ROW_STEP, BAND);
        percent_text(t, s.peak ? u->sound_peak : u->sound_now); say(p + 1, t);
        percent_text(t, s.peak ? u->screen_peak : u->screen_now); say(p + 2, t);
        bytes_text(t, u->itself + u->working); say(p + 3, t);
        bar(fb, 118, y + 3, 56, 8, u->sound_now, u->sound_peak, 400u, BLUE_D, BLUE, BLUE_L);
        bar(fb, 270, y + 3, 24, 8, u->screen_now, u->screen_peak, 100u, OCHRE_D, OCHRE, OCHRE_L);
    }
    legend(fb, "PRESS: OPEN", "SORT:", SORT_NAME[s.sort]);
}

static void recolour_main(u16* fb, u32 n) {
    Lines l = lines_of(n);
    recolour(fb, 4, 2, 72, 16, GREY_L, BLACK);
    recolour(fb, 4, 20, 72, 16, GREY_L, BLACK);
    recolour(fb, 304, 2, 80, 16, WHITE, BLACK);
    recolour(fb, 304, 20, 80, 16, WHITE, BLACK);
    for (u32 r = 0; r < (u32)ROWS && s.first + r < l.lines; ++r) {
        u32 line = s.first + r, chosen = line == s.chosen;
        int y = ROW_TOP + (int)r * ROW_STEP - 1;
        u16 g = chosen ? BAND : BLACK;
        if (line >= l.shown) {
            recolour(fb, 4, y, 110, ROW_STEP, chosen ? WHITE : GREY_D, g);
            recolour(fb, 186, y, 58, ROW_STEP, chosen ? WHITE : BLUE_D, g);
            recolour(fb, 312, y, 44, ROW_STEP, chosen ? WHITE : OCHRE_D, g);
            recolour(fb, 380, y, 96, ROW_STEP, chosen ? WHITE : GREY_D, g);
            continue;
        }
        const Op1fUsage* u = rec[order[line]];
        if (u->off) {
            g = s.peak ? RED : g;
            recolour(fb, 4, y, 110, ROW_STEP, s.peak || chosen ? WHITE : RED, g);
            continue;
        }
        recolour(fb, 4, y, 110, ROW_STEP, chosen ? WHITE : GREY_L, g);
        recolour(fb, 186, y, 58, ROW_STEP, chosen ? WHITE : BLUE_L, g);
        recolour(fb, 312, y, 44, ROW_STEP, chosen ? WHITE : OCHRE_L, g);
        recolour(fb, 380, y, 96, ROW_STEP, chosen ? WHITE : GREY_L, g);
    }
}

// ---------------------------------------------------------------- one pack's page

static void paint_pack(u16* fb, u32 n) {
    char t[WORD];
    Lines l = lines_of(n);
    if (s.chosen >= l.m) s.chosen = l.m ? l.m - 1u : 0u;
    for (u32 i = 0; i < (u32)P_T; ++i) say(i, "");
    fill(fb, 0, 0, WIDE, TALL, BLACK);
    if (!l.m) return;
    const Op1fUsage* u = rec[order[s.chosen]];
    name_text(t, u->name); say(P_T, t);
    say(P_PSL, "SOUND"); say(P_PCL, "SCREEN"); say(P_PML, "MEMORY");
    percent_text(t, u->sound_now); say(P_PSN, t);
    percent_text(t, u->sound_peak); say(P_PSP, t);
    percent_text(t, u->screen_now); say(P_PCN, t);
    percent_text(t, u->screen_peak); say(P_PCP, t);
    bytes_text(t, u->itself + u->working); say(P_PMV, t);
    if (u->off) { off_text(t, u->off); text_right(fb, 472, 6, t, RED); }
    else text_right(fb, 472, 6, "RUNNING", GREY_L);
    rank_text(t, s.chosen + 1u, l.m, s.sort);
    text_right(fb, 472, 16, t, GREY);
    fill(fb, 0, 30, WIDE, 1, GREY_D);
    text(fb, 70, 60, "NOW", GREY); text(fb, 160, 60, "PEAK", GREY);
    text(fb, 70, 108, "NOW", GREY); text(fb, 160, 108, "PEAK", GREY);
    { char* a = put_u(t, u->parts); put_s(a, u->parts == 1u ? " PART ON THE SOUND'S THREAD" : " PARTS ON THE SOUND'S THREAD"); }
    text(fb, 8, 180, t, GREY);
    // the last periods: sound and screen, a bar a period, the newest right
    text(fb, 216, 38, "LAST MINUTE", GREY);
    percent_text(t, u->sound_peak); text_right(fb, 472, 38, t, BLUE_L);
    text(fb, 216, 96, "LAST MINUTE", GREY);
    percent_text(t, u->screen_peak); text_right(fb, 472, 96, t, OCHRE_L);
    for (u32 i = 0; i < (u32)OP1F_USAGE_HISTORY; ++i) {
        u32 h = share(u->sound_history[i], 400u, 40u), c = share(u->screen_history[i], 100u, 20u);
        fill(fb, 216 + (int)i * 16, 88 - (int)h, 12, (int)h, BLUE);
        fill(fb, 216 + (int)i * 16, 128 - (int)c, 12, (int)c, OCHRE);
    }
    { char* a = put_s(t, "ITSELF "); bytes_text(a, u->itself); text(fb, 216, 140, t, GREY_L); }
    { char* a = put_s(t, "WORKING ROOM "); bytes_text(a, u->working); text_right(fb, 472, 140, t, GREY_L); }
    u32 wi = share(u->itself, u->itself + u->working, 256u);
    fill(fb, 216, 152, (int)wi, 16, GREY_D);
    if (wi < 255u) fill(fb, 216 + (int)wi + 1, 152, 255 - (int)wi, 16, GREY);
    legend(fb, "OTHER PACK", "PRESS: BACK", "");
}
static void recolour_pack(u16* fb) {
    recolour(fb, 4, 2, 200, 24, WHITE, BLACK);
    recolour(fb, 4, 36, 60, 16, BLUE, BLACK);
    recolour(fb, 4, 52, 62, 20, WHITE, BLACK);
    recolour(fb, 108, 52, 50, 20, BLUE_L, BLACK);
    recolour(fb, 4, 84, 70, 16, OCHRE, BLACK);
    recolour(fb, 4, 100, 62, 20, WHITE, BLACK);
    recolour(fb, 108, 100, 50, 20, OCHRE_L, BLACK);
    recolour(fb, 4, 132, 80, 16, GREY, BLACK);
    recolour(fb, 4, 148, 200, 20, WHITE, BLACK);
}

// Once a frame from op1f_on_frame (module/build_r2_measure.cpp), after the cards' frame work, before the heap's notice.
extern "C" void op1f_perfs_frame(u16* fb) OP1F_NAMED("op1f_perfs_frame");
extern "C" void op1f_perfs_frame(u16* fb) {
    if (!s.open && !s.open_asked) return;
    u32 n = records();
    if (!s.open) { s.open_asked = 0; open_page(n); return; }
    s.open_asked = 0;
    if (s.t1 != s.t1_t) {
        s.t1_t = s.t1;
        if (s.view) s.view = 0;
        else { s.open = 0; op1f_top_close(); return; }
    }
    if (s.ochre_click != s.ochre_click_t) { s.ochre_click_t = s.ochre_click; s.view = 0; }
    if (s.red_click != s.red_click_t) { s.red_click_t = s.red_click; op1f_usage_new_peaks(); }
    int b = steps(&s.blue_raw, s.blue, &s.blue_t);
    if (b < 0 && (u32)(-b) > s.chosen) s.chosen = 0; else s.chosen = (u32)((int)s.chosen + b);
    int o = steps(&s.ochre_raw, s.ochre, &s.ochre_t);
    if (o && !s.view) { int v = (int)s.sort + (o > 0 ? 1 : -1); if (v < 0) v = 0; if (v >= SORTS) v = SORTS - 1; s.sort = (u32)v; }
    int g = steps(&s.grey_raw, s.grey, &s.grey_t);
    if (g > 0) s.peak = 1; else if (g < 0) s.peak = 0;
    if (s.blue_click != s.blue_click_t) {
        s.blue_click_t = s.blue_click;
        Lines l = lines_of(n);
        if (!s.view && s.chosen >= l.shown && l.shown < l.m) s.unfolded = 1;
        else if (!s.view && l.m) s.view = 1;
    }
    if (!fb) return;
    if (s.view) { paint_pack(fb, n); recolour_pack(fb); }
    else { paint_main(fb, n, op1f_usage_all()); recolour_main(fb, n); }
}

// ---------------------------------------------------------------- the row in the settings

static u32 chosen_screen() {
    u32 i = RD32(SETTINGS_CHOSEN), first = RD32(SETTINGS_LIST + 4u), end = RD32(SETTINGS_LIST + 8u);
    if (end < first || i >= (end - first) >> 2) return 0;
    return RD32(first + (i << 2));
}
// Our screen's draw (the display thread): the summary into the shared seven, then the unit's own draw.
static void row_draw(void* screen, void* context) {
    if (chosen_screen() != (u32)screen) return;
    const Op1fUsageAll* all = op1f_usage_all();
    u32 count;
    char v[WORD];
    if (!all || !all->periods) {
        STOCK_LINE_NAME(screen, 0, "NOTHING MEASURED");
        STOCK_LINE_VALUE(screen, 0, "YET");
        count = 1;
    } else {
        u32 n = records(), off = 0;
        for (u32 i = 0; i < n; ++i) if (rec[i] && rec[i]->off) ++off;
        percent_text(v, all->sound_now); STOCK_LINE_NAME(screen, 0, "SOUND"); STOCK_LINE_VALUE(screen, 0, v);
        percent_text(v, all->sound_peak); STOCK_LINE_NAME(screen, 1, "PEAK"); STOCK_LINE_VALUE(screen, 1, v);
        bytes_text(v, all->free); STOCK_LINE_NAME(screen, 2, "FREE"); STOCK_LINE_VALUE(screen, 2, v);
        count = 3;
        if (off) { put_s(put_u(v, off), off == 1u ? " PACK" : " PACKS"); STOCK_LINE_NAME(screen, 3, "OFF"); STOCK_LINE_VALUE(screen, 3, v); count = 4; }
    }
    BARRIER();
    if (chosen_screen() != (u32)screen) return;
    WR32((u32)screen + SCREEN_LINE, 0u);
    WR32((u32)screen + SCREEN_COUNT, count);
    STOCK_SCREEN_DRAW(screen, context);
}
static const char ROW_NAME[] = "perfs";
static const char* row_name(void*) { return ROW_NAME; }
static const void* const SCREEN_TABLE[2] = { (const void*)row_name, (const void*)row_draw };

static void row_turn(void*, u32, u32) {}
static void row_key(void*, u32) {}
static void row_click(void*, u32 knob) { if (knob == (u32)KNOB_OCHRE) s.open_asked = 1; }
static void row_nothing(void*) {}
static void* row_screen_of(void*) { return s.screen; }
static const void* const ROW_TABLE[8] = { (const void*)row_turn, (const void*)row_key, (const void*)row_click, (const void*)row_nothing,
                                          (const void*)row_nothing, (const void*)row_screen_of, (const void*)row_nothing, (const void*)row_nothing };
struct RowController { const void* const* table; };
static RowController row_controller = { ROW_TABLE };

// From the options unit at the start, behind its own row: our row's controller, or 0.
extern "C" void* op1f_perfs_row() OP1F_NAMED("op1f_perfs_row");
extern "C" void* op1f_perfs_row() {
    if (s.screen) return 0;
    void* screen = STOCK_NEW(SCREEN_BYTES);
    if (screen == 0) return 0;
    STOCK_SCREEN_MAKE(screen, ROW_NAME);
    WR32(screen, (u32)SCREEN_TABLE);
    s.screen = screen;
    return &row_controller;
}
#endif
