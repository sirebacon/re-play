/* Where a model's own texture starts in its faces' page and palette numbers (pe_re_model_origin).
 * PE_TEST_RE_STORE=<an import store with Resident Evil 2 in it> also reads every RE2 model from its disc. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_objects.h"
#include "pe_src_re2.h"

void pe_mod_log(const char *mod_id, const char *fmt, ...) { (void)mod_id, (void)fmt; }

static PeImpFace s_tri[2], s_quad[1];
static PeImpPart s_part = {.tri = s_tri, .quad = s_quad, .tris = 2, .quads = 1};
static PeImpModel s_model = {.parts = 1, .part = &s_part};

static void faces(unsigned row_a, unsigned row_b, unsigned page, unsigned palettes) {
    s_tri[0].clut = s_quad[0].clut = (uint16_t)(row_a << 6), s_tri[1].clut = (uint16_t)(row_b << 6 | 3);
    s_tri[0].page = s_tri[1].page = s_quad[0].page = (uint16_t)(0x80 | page);
    s_model.pal_rows = palettes;
}

static void test_rule(void) {
    unsigned page, row;
    faces(481, 481, 0, 2);                                  /* the lift's hatch: its picture's second palette */
    pe_re_model_origin("re2:object/400-2", &s_model, &page, &row);
    assert(page == 0 && row == 480);
    faces(480, 482, 0, 3);
    pe_re_model_origin("re2:object/x", &s_model, &page, &row);
    assert(page == 0 && row == 480);
    faces(483, 483, 1, 4);                                  /* and only its picture's second page */
    pe_re_model_origin("re2:object/604-3", &s_model, &page, &row);
    assert(page == 0 && row == 480);
    faces(511, 511, 5, 1);                                  /* stored with its place: the lowest it uses */
    pe_re_model_origin("re2:doormodel/28", &s_model, &page, &row);
    assert(page == 5 && row == 511);
    faces(481, 482, 2, 3);                                  /* a game that doesn't say */
    pe_re_model_origin("re9:object/1", &s_model, &page, &row);
    assert(page == 2 && row == 481);
}

/* Every RE2 model's faces take a palette it has */
static void test_disc(const char *store) {
    static const PeImpReader *const k_readers[] = {&g_re2_objects_ps1, &g_re2_door_models_ps1, &g_re2_pld_ps1, &g_re2_emd_ps1};
    for (unsigned i = 0; i < sizeof k_readers / sizeof *k_readers; i++) assert(!pe_imp_add_reader(k_readers[i]));
    PeImpAsset *a = NULL;
    const int n = pe_imp_catalog_assets(store, "re2", &a);
    unsigned models = 0, later = 0, placed = 0;
    for (int i = 0; i < n; i++) {
        static const char *const k_drawn[] = {"re2:object/", "re2:doormodel/", "re2:enemy/", "re2:player/"};
        int drawn = 0;
        for (unsigned k = 0; k < 4; k++) drawn |= !strncmp(a[i].id, k_drawn[k], strlen(k_drawn[k]));
        if (!drawn || strcmp(a[i].type, "Model")) continue;
        PeImpModel m;
        char why[200] = "";
        memset(&m, 0, sizeof m);
        if (pe_imp_catalog_model(store, a[i].id, &m, why, sizeof why)) { printf("%s: %s\n", a[i].id, why); abort(); }
        unsigned page, row, lowest = 1024;
        pe_re_model_origin(a[i].id, &m, &page, &row);
        for (uint32_t b = 0; b < m.parts; b++)
            for (int quad = 0; quad < 2; quad++) {
                const PeImpFace *f = quad ? m.part[b].quad : m.part[b].tri;
                for (uint32_t j = 0; j < (quad ? m.part[b].quads : m.part[b].tris); j++) {
                    const unsigned at = f[j].clut >> 6;
                    assert(at >= row && at - row < m.pal_rows && (f[j].page & 15u) >= page);
                    if (at < lowest) lowest = at;
                }
            }
        models++, later += lowest > row, placed += row != 480;
        pe_imp_model_free(&m);
    }
    free(a);
    printf("%u models, %u of them not from their first palette, %u stored with their place\n", models, later, placed);
    assert(models && later && placed == 1);
}

int main(void) {
    test_rule();
    const char *store = getenv("PE_TEST_RE_STORE");
    if (store && *store) test_disc(store);
    printf("model origin: ok\n");
    return 0;
}
