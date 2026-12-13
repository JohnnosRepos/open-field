// Host test of the PERFS page's pure parts (module/build_b75_perfs.cpp, base 75): the figures in words ("21%", "412 kb",
// "2.3 mb", the unit's own font takes small letters), base 70's reason words after "OFF: ", the rank, a name in small
// letters cut at 15, the order (packs that are off first, then the sorted column largest first, now or peak), the fold
// of the smallest into one row and its sums, and a share by subtraction. Built for a 32-bit target, once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/perfs_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_b75_perfs.py runs it.
#include <cstdio>
#include <cstring>

#include "../../../module/build_b75_perfs.cpp"

static int failed;
static void same(const char* what, const char* got, const char* want) {
    printf("case: %s: %s\n", what, got);
    if (strcmp(got, want) != 0) { printf("FAILED: %s: got '%s', want '%s'\n", what, got, want); ++failed; }
}
static void equal(const char* what, unsigned got, unsigned want) {
    printf("case: %s: %u\n", what, got);
    if (got != want) { printf("FAILED: %s: got %u, want %u\n", what, got, want); ++failed; }
}

static Op1fUsage make(const char* name, unsigned sound, unsigned sound_peak, unsigned screen, unsigned screen_peak, unsigned bytes, unsigned off) {
    Op1fUsage u;
    memset(&u, 0, sizeof u);
    strncpy(u.name, name, 15);
    u.sound_now = sound; u.sound_peak = sound_peak; u.screen_now = screen; u.screen_peak = screen_peak;
    u.itself = bytes; u.off = (unsigned short)off;
    return u;
}

int main() {
    char t[64];
    percent_text(t, 214); same("percent 214", t, "21%");
    percent_text(t, 215); same("percent 215 rounds up", t, "22%");
    percent_text(t, 0); same("percent 0", t, "0%");
    percent_text(t, 1000); same("percent 1000", t, "100%");
    percent_text(t, 1); same("percent 1", t, "0%");
    bytes_text(t, 412u * 1024u); same("bytes 412 KB", t, "412 kb");
    bytes_text(t, 596); same("bytes 596", t, "1 kb");
    bytes_text(t, 0); same("bytes 0", t, "0 kb");
    bytes_text(t, 2411724u); same("bytes 2.3 MB", t, "2.3 mb");
    bytes_text(t, 1048576u); same("bytes 1 MB", t, "1.0 mb");
    bytes_text(t, 63484672u); same("bytes 60.5 MB", t, "60.5 mb");
    bytes_text(t, 200u * 1048576u); same("bytes 200 MB", t, "200 mb");
    put_u(t, 4000000000u); same("a large number", t, "4000000000");
    off_text(t, OP1F_LOST_BUDGET); same("off budget", t, "OFF: SOUND BUDGET FULL");
    off_text(t, OP1F_LOST_SLOW); same("off slow", t, "OFF: TOO SLOW, UNTIL RESTART");
    off_text(t, OP1F_LOST_ITS_MEMORY); same("off its memory", t, "OFF: NO MEMORY LEFT");
    off_text(t, OP1F_LOST_SLOW_PICK); same("off slow until a pick", t, "OFF: TOO SLOW");    // base 76
    off_text(t, OP1F_LOST_SLOW_PICK + 1); same("off a reason it does not know", t, "OFF: ");
    rank_text(t, 2, 16, SORT_SOUND); same("rank", t, "2 OF 16 IN SOUND");
    rank_text(t, 5, 12, SORT_SCREEN); same("rank screen", t, "5 OF 12 IN SCREEN");
    name_text(t, "FX_Train is a long name"); same("name", t, "fx train is a l");
    strcpy(t, "60.5 mb free"); upper(t); same("upper", t, "60.5 MB FREE");
    equal("share 1 of 2 in 220", share(500, 1000, 220), 110);
    equal("share over", share(2000, 1000, 220), 220);
    equal("share of nothing", share(5, 0, 220), 0);
    equal("share of large", share(850000u, 64334672u, 220), 2);

    // The screen keys: a press of tempo, synth, drum, tape, mixer, the sequencer or COM, shifted or not, closes the page.
    const unsigned screen[7] = { 1, 2, 3, 4, 5, 21, 44 };
    for (int i = 0; i < 7; ++i) {
        equal("a screen key closes", key_route(OP1F_DOWN, screen[i]), KEY_CLOSES);
        equal("a screen key with shift closes", key_route(OP1F_DOWN_SHIFT, screen[i]), KEY_CLOSES);
        equal("a screen key's release is the page's (its down went on, so its up goes there too)", key_route(OP1F_UP, screen[i]), KEY_TAKEN);
    }
    equal("shift goes on and the page stays", key_route(OP1F_DOWN, 38), KEY_PASSES);
    const unsigned kept[10] = { 0, 6, 7, 18, 20, 22, 43, 45, 54, 57 };   // help, T1, T2, record, a slot, a piano key, ...
    for (int i = 0; i < 10; ++i) equal("the page's key", key_route(OP1F_DOWN, kept[i]), KEY_TAKEN);
    equal("T1 with shift is the page's", key_route(OP1F_DOWN_SHIFT, 6), KEY_TAKEN);
    equal("a turn is the page's", key_route(OP1F_TURN, 2), KEY_TAKEN);

    // The order: off first in slot order, then largest first; equal keys in slot order.
    Op1fUsage u[12] = { make("a", 30, 40, 5, 9, 1000, 0), make("b", 210, 250, 20, 30, 412 * 1024, 0), make("c", 0, 0, 0, 0, 10, OP1F_LOST_BUDGET),
                        make("d", 140, 270, 30, 80, 2411724, 0), make("e", 30, 60, 1, 1, 5, 0), make("f", 0, 0, 0, 0, 10, OP1F_LOST_MEMORY),
                        make("g", 1, 1, 1, 1, 1, 0), make("h", 2, 2, 2, 2, 2, 0), make("i", 3, 3, 3, 3, 3, 0), make("j", 4, 4, 4, 4, 4, 0),
                        make("k", 5, 5, 5, 5, 5, 0), make("l", 6, 6, 6, 6, 6, 0) };
    const Op1fUsage* rec[12];
    for (int i = 0; i < 12; ++i) rec[i] = &u[i];
    u8 order[12];
    char got[16];
    unsigned m = sort_rows(rec, 12, SORT_SOUND, 0, order);
    for (unsigned i = 0; i < m; ++i) got[i] = rec[order[i]]->name[0];
    got[m] = 0;
    same("order by sound now", got, "cfbdaelkjihg");
    m = sort_rows(rec, 12, SORT_SOUND, 1, order);
    for (unsigned i = 0; i < m; ++i) got[i] = rec[order[i]]->name[0];
    got[m] = 0;
    same("order by sound peak", got, "cfdbealkjihg");
    m = sort_rows(rec, 12, SORT_MEMORY, 0, order);
    for (unsigned i = 0; i < m; ++i) got[i] = rec[order[i]]->name[0];
    got[m] = 0;
    same("order by memory", got, "cfdbalekjihg");
    const Op1fUsage* holes[3] = { &u[0], 0, &u[1] };
    m = sort_rows(holes, 3, SORT_SCREEN, 0, order);
    equal("a missing record left out", m, 2);
    equal("screen: the larger first", order[0], 2);

    // The fold: twelve packs, eight rows: seven packs and one row of the five smallest, summed.
    m = sort_rows(rec, 12, SORT_SOUND, 0, order);
    equal("rows shown folded", rows_shown(m, 0), 7);
    equal("rows shown unfolded", rows_shown(m, 1), 12);
    equal("rows shown when they fit", rows_shown(8, 0), 8);
    Fold f = fold_of(rec, order, m, rows_shown(m, 0), 0);
    equal("fold count", f.count, 5);
    equal("fold sound", f.sound, 1 + 2 + 3 + 4 + 5);
    equal("fold screen", f.screen, 1 + 2 + 3 + 4 + 5);
    equal("fold bytes", f.bytes, 1 + 2 + 3 + 4 + 5);
    put_s(put_u(t, f.count), " more"); same("fold words", t, "5 more");
    Fold fp = fold_of(rec, order, m, rows_shown(m, 0), 1);
    equal("fold count, peaks", fp.count, 5);
    equal("fold sound peak: the highest, not a sum", fp.sound, 5);     // k to g: 5, 4, 3, 2, 1 (a sum would be 15)
    equal("fold screen peak: the highest, not a sum", fp.screen, 5);
    equal("fold bytes, peaks: still added up", fp.bytes, f.bytes);

    // The row the page opens on: the first that runs, under the packs that are off (as mock 2c); all off: the first.
    m = sort_rows(rec, 12, SORT_SOUND, 1, order);
    equal("opens on the first running row", first_running(rec, order, m), 2);
    equal("that row is a running pack", rec[order[first_running(rec, order, m)]]->off, 0);
    const Op1fUsage* all_off[2] = { &u[2], &u[5] };
    m = sort_rows(all_off, 2, SORT_SOUND, 1, order);
    equal("all off: the first row", first_running(all_off, order, m), 0);

    // A knob's click counted once: the press (61 to 64) not, the click (54 to 57) once; T1 and turns counted.
    Counts k;
    memset((void*)&k, 0, sizeof k);
    count_key(&k, OP1F_DOWN, 61, 0);
    equal("a blue press is not counted", k.blue_click, 0);
    count_key(&k, OP1F_DOWN, 54, 0);
    equal("a blue click is counted once", k.blue_click, 1);
    count_key(&k, OP1F_DOWN, 62, 0);
    count_key(&k, OP1F_DOWN, 55, 0);
    equal("an ochre press and click: once", k.ochre_click, 1);
    count_key(&k, OP1F_DOWN, 64, 0);
    count_key(&k, OP1F_DOWN, 57, 0);
    equal("a red press and click: once", k.red_click, 1);
    count_key(&k, OP1F_UP, 54, 0);
    equal("an up is not a click", k.blue_click, 1);
    count_key(&k, OP1F_DOWN, 6, 0);
    equal("T1", k.t1, 1);
    count_key(&k, OP1F_TURN, 0, -1024);
    equal("a blue turn counted", k.blue, (unsigned)-1024);

    // Steps: 4096 a step, rounded toward zero both ways; one click each way comes back.
    int raw = 0;
    unsigned taken = 0, counted = 0;
    counted -= 1024u;
    equal("one click back: no step", (unsigned)steps(&raw, counted, &taken), 0);
    counted += 1024u;
    equal("and forward again: no step", (unsigned)steps(&raw, counted, &taken), 0);
    equal("nothing left over", (unsigned)raw, 0);
    counted += 3u * 1024u;
    equal("three clicks: no step", (unsigned)steps(&raw, counted, &taken), 0);
    counted += 1024u;
    equal("the fourth: a step", (unsigned)steps(&raw, counted, &taken), 1);
    counted -= 4u * 1024u;
    equal("four back: a step back", (unsigned)steps(&raw, counted, &taken), (unsigned)-1);
    counted -= 3u * 1024u;
    equal("three back: no step", (unsigned)steps(&raw, counted, &taken), 0);
    counted -= 9u * 1024u;
    equal("nine more back: three steps back", (unsigned)steps(&raw, counted, &taken), (unsigned)-3);

    if (failed) { printf("perfs host test: %d FAILED\n", failed); return 1; }
    printf("perfs host test: ok\n");
    return 0;
}
