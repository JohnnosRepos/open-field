// Host test of the manual reader's pure parts (module/build_b85_reader.cpp, base 85): a notes file held to every
// refusal of the PC's model (tools/unit_notes.py, `read`), the window of its layout drawn into a frame of the unit's
// form (480 columns of 256 pixels) as the model's `draw` draws it, the scroll mark, and the place (T1, T4, PG DN, PG UP,
// a turn). Built for a 32-bit target, once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/reader_test.cpp -o <out>.js && node <out>.js <jobs>
// or Visual Studio's compiler for x86. tools/tests/test_b85_reader.py runs it, with a file of jobs, one a line:
//   check <file.ofn>                  prints "verdict: <file>: read" or "verdict: <file>: refused: <why>"
//   draw <file.ofn> <top> <out.raw>   the frame shown at that place: 480 x 224 pixels, row by row, 16 bits each (LE)
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../../module/build_b85_reader.cpp"

using namespace reader;

static int failed;
static void equal(const char* what, long got, long want) {
    printf("case: %s: %ld\n", what, got);
    if (got != want) { printf("FAILED: %s: got %ld, want %ld\n", what, got, want); ++failed; }
}

static unsigned char* load(const char* path, unsigned* size) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(n > 0 ? (size_t)n : 1u);
    *size = (unsigned)fread(d, 1, (size_t)n, f);
    fclose(f);
    return d;
}

static void put32(unsigned char* p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }

// The place: a layout 1000 px tall with chapters at 0, 300, 900 (900 lies past the deepest place, 776).
static void places() {
    unsigned char d[256 + 3 * 32];
    memset(d, 0, sizeof d);
    d[18] = 3;
    put32(d + 256, 0); put32(d + 288, 300); put32(d + 320, 900);
    unsigned h = 1000;
    equal("the deepest place", deepest(h), 776);
    equal("a layout shorter than the window: the deepest is 0", deepest(100), 0);
    equal("T4 from the first screen: the first chapter", chapter_after(d, -1, h), 0);
    equal("T4 from 0: the second chapter", chapter_after(d, 0, h), 300);
    equal("T4 from 300: the third, held at the deepest", chapter_after(d, 300, h), 776);
    equal("T4 at the deepest: stays", chapter_after(d, 776, h), 776);
    equal("T1 from 776: the second chapter", chapter_before(d, 776, h), 300);
    equal("T1 from 450: the second chapter", chapter_before(d, 450, h), 300);
    equal("T1 from 300: the first chapter", chapter_before(d, 300, h), 0);
    equal("T1 from the first chapter's top: the first screen", chapter_before(d, 0, h), -1);
    equal("T1 from the first screen: the first screen", chapter_before(d, -1, h), -1);
    equal("PG DN from the first screen: the top", moved(-1, 190, h), 0);
    equal("PG DN from 0", moved(0, 190, h), 190);
    equal("PG DN past the end: the deepest", moved(700, 190, h), 776);
    equal("PG UP from 100: the top", moved(100, -190, h), 0);
    equal("PG UP from the top: the first screen", moved(0, -190, h), -1);
    equal("PG UP from the first screen: stays", moved(-1, -190, h), -1);
    equal("a turn of 3 steps", moved(0, 57, h), 57);
    equal("clamp below 0", clamp(-5, h), 0);
    unsigned a, n;
    thumb(0, h, &a, &n);
    equal("the thumb at the top: its first row", (long)a, 0);
    equal("the thumb: 224 * 224 / 1000 rows", (long)n, 50);
    thumb(776, h, &a, &n);
    equal("the thumb at the deepest: it ends at the bottom", (long)(a + n), 224);
    thumb(388, h, &a, &n);
    equal("the thumb half way", (long)a, 87);
    thumb(0, 200, &a, &n);
    equal("a short layout: the thumb is the whole track", (long)n, 224);
    for (unsigned v = 0; v < 1000; ++v)
        if (fifteenth(v) != v / 15) { equal("the fifteenths", (long)v, -1); break; }
    equal("the fifteenths: v * 1093 >> 14 is v / 15 up to 999", 1, 1);
}

int main(int argc, char** argv) {
    places();
    static unsigned short window[WIDE * TALL];
    static unsigned short fb[WIDE * 256];
    if (argc > 1) {
        FILE* jobs = fopen(argv[1], "r");
        if (!jobs) { printf("FAILED: no jobs file\n"); return 1; }
        char line[2048];
        while (fgets(line, sizeof line, jobs)) {
            char* nl = strchr(line, '\n');
            if (nl) *nl = 0;
            char* tab1 = strchr(line, '\t');
            if (!tab1) continue;
            *tab1 = 0;
            char* path = tab1 + 1;
            char* tab2 = strchr(path, '\t');
            if (tab2) *tab2 = 0;
            unsigned size = 0;
            unsigned char* d = load(path, &size);
            if (!d) { printf("FAILED: %s does not open\n", path); ++failed; continue; }
            const char* why = refused(d, size);
            if (strcmp(line, "check") == 0) {
                if (why) printf("verdict: %s: refused: %s\n", path, why);
                else printf("verdict: %s: read\n", path);
            } else if (strcmp(line, "draw") == 0 && tab2) {
                char* tab3 = strchr(tab2 + 1, '\t');
                if (!tab3) continue;
                *tab3 = 0;
                unsigned top = (unsigned)strtoul(tab2 + 1, 0, 10);
                if (why) { printf("FAILED: %s is refused (%s), not drawn\n", path, why); ++failed; free(d); continue; }
                for (unsigned i = 0; i < WIDE * 256u; ++i) fb[i] = 0x1234;      // what the frame held: every visible pixel is drawn
                draw_window(window, d, top);
                show_window(fb, window, (int)top, load32(d + 20), 0x2104, 0xa514);
                FILE* out = fopen(tab3 + 1, "wb");
                for (unsigned y = 0; y < (unsigned)TALL; ++y)
                    for (unsigned x = 0; x < (unsigned)WIDE; ++x) {
                        unsigned short v = fb[((LAST_X - x) << 8) + y];
                        unsigned char b[2] = { (unsigned char)v, (unsigned char)(v >> 8) };
                        fwrite(b, 1, 2, out);
                    }
                fclose(out);
                printf("drawn: %s at %u\n", path, top);
            }
            free(d);
        }
        fclose(jobs);
    }
    if (failed) { printf("reader host test: %d FAILED\n", failed); return 1; }
    printf("reader host test: ok\n");
    return 0;
}
