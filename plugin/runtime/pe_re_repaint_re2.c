/* RE2's wounded people (SPL.C Spl_chenge02 and 05 to 10, Spl_mv50): faces that move to the second page of the person's
 * picture and its third palette (EM_SUB.C Texture_Move, _GT3 and _GT4), by the numbers RE2's code names. Spl_chenge04 (Irons
 * as 0x42) isn't here: no room of either disc places him so. RE-Play's own tables of those numbers. */
#include "pe_re_repaint_re2.h"

#define N(a) (uint8_t)sizeof(a)
#define ALL(p) {(p), 0, 0, PE_RE_REPAINT_ALL, 0, 0, 0}
static const uint8_t k_ben_kuchi3[] = {4, 5, 6, 7, 8, 9, 10, 11, 16, 18, 19, 22, 33, 34, 35, 37, 40, 41, 44, 52, 53,
    54, 55, 56, 57};
static const uint8_t k_ben_kuchi4[] = {18, 19, 20, 21, 45};
static const uint8_t k_ben_kubi3[] = {13, 14, 23};
static const uint8_t k_ben_kubi4[] = {8, 25, 36, 50};
static const uint8_t k_ben_me3[] = {17, 20, 28, 39, 42, 49, 50, 51};
static const uint8_t k_ben_me4[] = {5, 12, 13, 14, 24, 40, 41, 47, 48, 51, 52, 54, 55};
static const PeReRepaintFaces k_ben[] = {
    ALL(9),
    ALL(0),
    ALL(12),
    {8, 0x00, 0x85, N(k_ben_kuchi3), N(k_ben_kuchi4), k_ben_kuchi3, k_ben_kuchi4},
    {8, 0x50, 0x00, N(k_ben_kubi3), N(k_ben_kubi4), k_ben_kubi3, k_ben_kubi4},
    {8, 0x44, 0x38, N(k_ben_me3), N(k_ben_me4), k_ben_me3, k_ben_me4}
};
static const uint8_t k_annette_body3[] = {0, 4, 8, 9, 13, 15, 16, 21, 23, 25, 26, 27, 36, 40, 45, 46, 47, 48, 51, 52,
    57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67};
static const uint8_t k_annette_body4[] = {0, 2, 5, 10, 11, 12, 13, 17, 30, 31, 32, 33, 34};
static const uint8_t k_annette_kao3[] = {6, 8, 11, 50, 62, 63, 64, 65, 68, 69, 70};
static const uint8_t k_annette_kao4[] = {31, 32, 34, 37};
static const uint8_t k_annette_atama4[] = {2, 3, 8, 9, 12, 18, 19, 20, 28};
static const PeReRepaintFaces k_annette[] = {
    ALL(12),
    ALL(9),
    {0, 0x00, 0x00, N(k_annette_body3), N(k_annette_body4), k_annette_body3, k_annette_body4},
    {8, 0x46, 0xAC, N(k_annette_kao3), N(k_annette_kao4), k_annette_kao3, k_annette_kao4},
    {8, 0x04, 0xDA, 0, N(k_annette_atama4), 0, k_annette_atama4}
};
static const uint8_t k_annette_last_body3[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 19, 20,
    21, 22, 23, 24, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
    50, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68};
static const uint8_t k_annette_last_body4[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35};
static const uint8_t k_annette_last_mune3[] = {0, 1, 2, 3, 4};
static const uint8_t k_annette_last_mune4[] = {0, 4, 6, 8, 9};
static const uint8_t k_annette_last_kao3[] = {6, 13, 14, 16, 17, 18, 32, 33, 34, 35, 40, 43, 44, 45, 46, 47, 48, 49,
    50, 62, 63, 68, 69, 70, 71, 74, 75, 76, 77, 78, 79};
static const uint8_t k_annette_last_kao4[] = {10, 14, 15, 16, 34, 35, 36, 37};
static const PeReRepaintFaces k_annette_last[] = {
    ALL(12),
    ALL(9),
    ALL(1),
    ALL(10),
    ALL(13),
    {0, 0x00, 0x00, N(k_annette_last_body3), N(k_annette_last_body4), k_annette_last_body3, k_annette_last_body4},
    {2, 0x00, 0x00, N(k_annette_last_mune3), N(k_annette_last_mune4), k_annette_last_mune3, k_annette_last_mune4},
    {5, 0x00, 0x00, N(k_annette_last_mune3), N(k_annette_last_mune4), k_annette_last_mune3, k_annette_last_mune4},
    {8, 0x46, 0xAC, N(k_annette_last_kao3), N(k_annette_last_kao4), k_annette_last_kao3, k_annette_last_kao4}
};
static const uint8_t k_irons_kuchi3[] = {1, 8, 9, 10, 12, 13, 21, 22, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 37, 38,
    39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 67};
static const uint8_t k_irons_kuchi4[] = {8, 10, 14, 16, 17, 18, 19, 21, 22, 30, 37};
static const uint8_t k_irons_kubi3[] = {6, 11, 14, 15, 16, 23, 24, 36, 54, 55, 61, 62, 66};
static const uint8_t k_irons_kubi4[] = {3, 5, 15, 35};
static const PeReRepaintFaces k_irons[] = {
    ALL(0),
    ALL(9),
    ALL(10),
    ALL(12),
    ALL(13),
    {8, 0xFA, 0xC0, N(k_irons_kuchi3), N(k_irons_kuchi4), k_irons_kuchi3, k_irons_kuchi4},
    {8, 0x00, 0x2F, N(k_irons_kubi3), N(k_irons_kubi4), k_irons_kubi3, k_irons_kubi4}
};
static const uint8_t k_ada_body3[] = {1, 2, 3, 6, 8, 9, 15, 16, 20, 22, 23, 24, 26, 49, 66, 79, 81, 84};
static const uint8_t k_ada_body4[] = {9, 14, 18, 26, 69, 75};
static const uint8_t k_ada_kao3[] = {0, 4, 6, 7, 9, 10, 14, 15, 16, 17, 22, 23, 32, 33, 34, 35, 38, 39, 40, 44, 48,
    53, 58, 60};
static const uint8_t k_ada_kao4[] = {4, 5, 8, 9, 10, 14, 23, 42, 43};
static const PeReRepaintFaces k_ada[] = {
    {0, 0x00, 0x00, N(k_ada_body3), N(k_ada_body4), k_ada_body3, k_ada_body4},
    {8, 0x4E, 0x34, N(k_ada_kao3), N(k_ada_kao4), k_ada_kao3, k_ada_kao4}
};
static const uint8_t k_ada_worse_body3[] = {1, 2, 3, 5, 6, 7, 8, 9, 10, 13, 15, 16, 18, 20, 21, 22, 23, 24, 26, 33,
    34, 45, 46, 47, 49, 66, 67, 79, 81, 97, 98, 110, 112};
static const uint8_t k_ada_worse_body4[] = {7, 8, 9, 10, 14, 16, 18, 19, 24, 26, 30, 31, 35, 69, 72, 75};
static const PeReRepaintFaces k_ada_worse[] = {
    {0, 0x00, 0x80, N(k_ada_worse_body3), N(k_ada_worse_body4), k_ada_worse_body3, k_ada_worse_body4},
    {8, 0x4E, 0x34, N(k_ada_kao3), N(k_ada_kao4), k_ada_kao3, k_ada_kao4}
};
static const PeReRepaintFaces k_kendo[] = {ALL(0), ALL(1), ALL(2), ALL(3), ALL(5), ALL(6), ALL(9), ALL(10), ALL(12), ALL(13)};
static const PeReRepaintFaces k_officer[] = {
    ALL(0)
};

#define PAINT(mark, keeps, of) {mark, keeps, 2, 2, (uint8_t)(sizeof(of) / sizeof *(of)), of}
static const PeReRepaint k_irons_burst = PAINT(0x200, 1, k_irons);      /* he starts out so (Spl_in40) */
static const PeReRepaint k_ada_paint[2] = {PAINT(0x100, 0, k_ada), PAINT(0x200, 0, k_ada_worse)};
static const PeReRepaint k_ben_paint = PAINT(0x100, 0, k_ben), k_annette_paint = PAINT(0x100, 0, k_annette),
                         k_kendo_paint = PAINT(0x100, 0, k_kendo), k_annette_last_paint = PAINT(0x100, 0, k_annette_last),
                         k_officer_paint = PAINT(0x100, 0, k_officer);

/* SPL_SP.C Spl_sp40_00 and Spl_sp44_00, as a young G comes out of Irons or Ben: at the room move's frame 40 the first
 * parts (Irons's chest, part 0; Ben's arm, part 9, and chest), at frame 50 the rest of the same faces. RE2 adds these
 * moves to the faces' pictures as they are, so a body wounded first takes them twice. */
const PeReRepaint pe_re2_irons_opening[2] = {{0, 0, 2, 2, 1, k_irons}, PAINT(0, 0, k_irons)};
const PeReRepaint pe_re2_ben_opening[2] = {{0, 0, 2, 2, 2, k_ben}, PAINT(0, 0, k_ben)};

const PeReRepaint *pe_re2_repaint(unsigned kind, unsigned marks) {
    const PeReRepaint *r = 0;
    switch (kind) {
    case 0x40: r = &k_irons_burst; break;
    case 0x41: case 0x43: r = &k_ada_paint[(marks & 0x200) != 0]; break;
    case 0x44: case 0x46: r = &k_ben_paint; break;
    case 0x47: r = &k_annette_paint; break;
    case 0x48: r = &k_kendo_paint; break;
    case 0x49: r = &k_annette_last_paint; break;
    default:
        if (kind >= 0x50 && kind <= 0x5A && !(kind & 1)) r = &k_officer_paint;    /* Leon, as the other player */
    }
    return r && (marks & r->mark) ? r : 0;
}

/* Leon isn't wounded in a second game whose first left either of two things done (Zapping_flg 5 and 15) */
int pe_re2_repaint_waits(const PeReFlags *flags, unsigned kind) {
    return kind >= 0x50 && (pe_re_flag(flags, PE_RE2_FLAG_ZAPPING, 5) || pe_re_flag(flags, PE_RE2_FLAG_ZAPPING, 15));
}
