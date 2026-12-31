/* People repainted (pe_re_repaint.h) and RE2's wounded ones (pe_re_repaint_re2.c) */
#include <stdio.h>
#include <string.h>
#include "pe_re_repaint_re2.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int in_order(const uint8_t *n, unsigned count) {
    for (unsigned i = 1; i < count; i++) if (n[i] <= n[i - 1]) return 0;
    return !count || n;
}

int main(void) {
    uint8_t du, dv;
    static const uint8_t tri[] = {2, 5}, quad[] = {1};
    static const PeReRepaintFaces of[] = {{3, 250, 10, 2, 1, tri, quad}, {3, 10, 250, 0, 1, NULL, quad}, {4, 0, 0, PE_RE_REPAINT_ALL, 0, NULL, NULL}};
    static const PeReRepaint r = {.mark = 1, .page = 2, .palette = 2, .count = 3, .of = of};
    CHECK(pe_re_repaint_face(&r, 3, 0, 5, &du, &dv) && du == 250 && dv == 10);
    CHECK(pe_re_repaint_face(&r, 3, 1, 1, &du, &dv) && du == 4 && dv == 4);       /* named twice: both, wrapping */
    CHECK(!pe_re_repaint_face(&r, 3, 0, 1, &du, &dv) && !du && !dv);
    CHECK(pe_re_repaint_face(&r, 4, 1, 99, &du, &dv) && !pe_re_repaint_face(&r, 5, 0, 0, &du, &dv) && !pe_re_repaint_face(NULL, 3, 0, 5, &du, &dv));

    /* who, by which mark: Spl_mv48 -> Spl_chenge02 (Kendo), Spl_mv44 -> Spl_chenge05 (Ben), Spl_mv47 -> Spl_chenge06 and
     * Spl_mv49 -> Spl_chenge07 (Annette), Spl_mv41 -> Spl_chenge09 and Spl_chenge10 (Ada), Spl_chenge08 (Irons), Spl_mv50 */
    static const struct { uint8_t kind; uint16_t mark; } who[] = {{0x48, 0x100}, {0x44, 0x100}, {0x46, 0x100}, {0x47, 0x100}, {0x49, 0x100},
        {0x43, 0x100}, {0x43, 0x200}, {0x41, 0x200}, {0x40, 0x200}, {0x50, 0x100}, {0x5A, 0x100}};
    for (size_t i = 0; i < sizeof who / sizeof *who; i++) {
        const PeReRepaint *p = pe_re2_repaint(who[i].kind, who[i].mark | 0x800u);
        CHECK(p && p->mark == who[i].mark && p->page == 2 && p->palette == 2 && p->keeps == (who[i].kind == 0x40));
        CHECK(!pe_re2_repaint(who[i].kind, 0x800));
        for (unsigned k = 0; k < p->count; k++) {
            const PeReRepaintFaces *f = &p->of[k];
            CHECK(f->part < 15 && (f->tris == PE_RE_REPAINT_ALL || (in_order(f->tri, f->tris) && in_order(f->quad, f->quads))));
        }
    }
    CHECK(!pe_re2_repaint(0x4A, 0x300) && !pe_re2_repaint(0x51, 0x100) && !pe_re2_repaint(0x10, 0x100));
    CHECK(pe_re2_repaint(0x43, 0x200) != pe_re2_repaint(0x43, 0x100));
    /* Ben's eyes (Spl_chenge05's me3): 0x44 over, 0x38 down */
    CHECK(pe_re_repaint_face(pe_re2_repaint(0x44, 0x100), 8, 0, 17, &du, &dv) && du == 0x44 && dv == 0x38);

    PeReFlags flags = {0};
    CHECK(!pe_re2_repaint_waits(&flags, 0x50));
    memset(flags.bits[PE_RE2_FLAG_ZAPPING], 0xFF, sizeof flags.bits[0]);
    CHECK(pe_re2_repaint_waits(&flags, 0x50) && !pe_re2_repaint_waits(&flags, 0x48));
    printf("ok: people repainted\n");
    return 0;
}
