/* RE2's status screen art (src/pe_src_re2/world/pe_src_re2_files.c) on made-up files: what is cataloged, under
 * which name, unchanged; and a file of another shape, or cut short anywhere, is left out without an error.
 * The reader's own source is built here with its pe_imp_emit going to the one below. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_logic.h"
#include "pe_imp_pictures.h"
#include "pe_src_re2.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static PeImpRoomLogic *s_got;
static char s_id[40];
static int s_count;
int test_emit(PeImpSink *sink, uint32_t type, const char *id, const char *name, void *obj);
int test_emit(PeImpSink *sink, uint32_t type, const char *id, const char *name, void *obj) {
    (void)sink;
    CHECK(type == PE_IMP_PICTURES && name && name[0]);
    free(s_got);
    s_got = obj, s_count++;
    snprintf(s_id, sizeof s_id, "%s", id);
    return 0;
}

static void le(uint8_t *p, uint32_t v, int bytes) { for (int i = 0; i < bytes; i++) p[i] = (uint8_t)(v >> 8 * i); }
static uint32_t make_tim(uint8_t *o, uint32_t flags, uint32_t colours, uint32_t rows, uint32_t w, uint32_t h, unsigned seed) {
    const uint32_t clut = 12 + 2 * colours * rows, image = 12 + 2 * w * h;
    for (uint32_t i = 0; i < 8 + clut + image; i++) o[i] = (uint8_t)(i * 7 + seed);
    le(o, 0x10, 4), le(o + 4, flags, 4), le(o + 8, clut, 4), le(o + 16, colours, 2), le(o + 18, rows, 2);
    le(o + 8 + clut, image, 4), le(o + 8 + clut + 8, w, 2), le(o + 8 + clut + 10, h, 2);
    return 8 + clut + image;
}

static int read_file(const uint8_t *d, uint32_t n, const char *path) {
    char why[80] = "";
    s_count = 0, s_id[0] = 0;
    return g_re2_status_ps1.read(d, n, path, NULL, why, sizeof why);
}

int main(void) {
    static uint8_t file[90000], odd[90000];
    const uint32_t first = make_tim(file, 9, 256, 4, 128, 256, 1), size = first + make_tim(file + first, 8, 16, 21, 64, 72, 90);
    CHECK(size == 77536);                                    /* the size RE2's own table gives (FILE_LOC.H) */
    static const char *const k_file[][2] = {{"COMMON/DATA/ST0.TIM", "status/st0"}, {"COMMON/DATA/ST1.TIM", "status/st1"},
                                            {"COMMON/DATA/ST1_.TIM", "status/st1_"}};
    for (int i = 0; i < 3; i++) {
        uint32_t n = 0;
        CHECK(!read_file(file, size, k_file[i][0]) && s_count == 1 && !strcmp(s_id, k_file[i][1]));
        const uint8_t *tim = pe_imp_picture_tim(s_got, 0, &n);
        CHECK(tim && n == first && !memcmp(tim, file, n));
        tim = pe_imp_picture_tim(s_got, 1, &n);
        CHECK(tim && n == size - first && !memcmp(tim, file + first, n));
        CHECK(!pe_imp_picture_tim(s_got, 2, &n));
    }
    CHECK(!read_file(file, size, "COMMON/DATA/ST2.TIM") && !s_count);      /* no such sheet */
    CHECK(g_re2_status_extra_ps1.read == g_re2_status_ps1.read);
    for (uint32_t n = 0; n < size; n += n < 64 || n > size - 64 || (n > first - 64 && n < first + 800) ? 1 : 997) {   /* cut short */
        uint8_t *cut = malloc(n + 1);                        /* its own block, so a read past the end is seen */
        if (!cut) return 1;
        memcpy(cut, file, n);
        CHECK(!read_file(cut, n, k_file[0][0]) && !s_count);
        free(cut);
    }
    const struct { uint32_t flags, colours, rows, w, h; } k_odd[] = {{8, 256, 4, 128, 256}, {9, 256, 3, 128, 256}, {9, 256, 4, 64, 256}, {9, 256, 4, 128, 255}, {9, 128, 8, 128, 256}};
    for (int i = 0; i < 5; i++) {
        uint32_t n = make_tim(odd, k_odd[i].flags, k_odd[i].colours, k_odd[i].rows, k_odd[i].w, k_odd[i].h, 3);
        n += make_tim(odd + n, 8, 16, 21, 64, 72, 9);
        CHECK(!read_file(odd, n, k_file[0][0]) && !s_count);
    }
    /* the item box's screen: the object of a room file with a texture and no mesh */
    enum { SECTION = 128, TIM = 256, BOX = 8 + 12 + 512 + 12 + 128 * 256 };
    static uint8_t room[TIM + BOX + 16];
    char why[80] = "";
#define READ_ROOM(n) (s_count = 0, g_re2_box_screen_ps1.read(room, n, "PL0/RDT/ROOM10F0.RDT", NULL, why, sizeof why))
    room[2] = 2;                                             /* two objects */
    for (int i = 0; i < 23; i++) le(room + 8 + 4 * i, i == 10 ? SECTION : i > 10 ? TIM : 100, 4);
    CHECK(make_tim(room + TIM, 9, 256, 1, 64, 256, 5) == BOX);
    le(room + SECTION, TIM, 4), le(room + SECTION + 4, 200, 4);          /* one with a mesh: not it */
    le(room + SECTION + 8, TIM, 4), le(room + SECTION + 12, 0, 4);
    CHECK(!READ_ROOM(sizeof room) && s_count == 1 && !strcmp(s_id, "status/itembox"));
    uint32_t got = 0;
    const uint8_t *box = pe_imp_picture_tim(s_got, 0, &got);
    CHECK(box && got == BOX && !memcmp(box, room + TIM, BOX));
    for (uint32_t n = 0; n < sizeof room; n += n < 300 || n > TIM + BOX - 8 ? 1 : 509) {
        uint8_t *cut = malloc(n + 1);
        if (!cut) return 1;
        memcpy(cut, room, n), s_count = 0;
        CHECK(!g_re2_box_screen_ps1.read(cut, n, "PL0/RDT/ROOM10F0.RDT", NULL, why, sizeof why) && s_count == (n >= TIM + BOX));
        free(cut);
    }
    le(room + SECTION + 12, 200, 4);
    CHECK(!READ_ROOM(sizeof room) && !s_count);              /* every object has its mesh: no item box here */
    le(room + SECTION + 12, 0, 4), make_tim(room + TIM, 9, 256, 1, 128, 128, 5);
    CHECK(!READ_ROOM(sizeof room) && !s_count);              /* another shape */
    free(s_got);
    if (s_fail) { printf("%d checks failed\n", s_fail); return 1; }
    puts("re2 status art passed");
    return 0;
}
