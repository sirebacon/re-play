/* A zombie's torn parts (enemy/pe_enemy_stump_re2.c), on a made-up model. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pe_enemy_build.h"
#include "pe_enemy_stump_re2.h"

enum { BONES = 15, PARTS = 17 };
static PeImpFace s_face[PARTS];
static PeImpPart s_part[PARTS];
static int16_t s_parent[BONES];
static int32_t s_rel[BONES][3];
static uint16_t s_pal[2][256];
static uint8_t s_image[256 * 256];

static PeImpModel made_up(void) {
    for (int i = 0; i < PARTS; i++) {   /* a triangle each, told apart by its size and its place in the picture */
        PeImpFace *f = &s_face[i];
        memset(f, 0, sizeof *f);
        f->page = 0x80, f->clut = (uint16_t)(i >= BONES ? 1 << 6 : 0);
        for (int k = 0; k < 3; k++) f->uv[k][0] = (uint8_t)(10 * i + k), f->uv[k][1] = (uint8_t)i;
        f->v[1][0] = (int16_t)(100 + i), f->v[2][1] = (int16_t)(100 + i);
        s_part[i] = (PeImpPart){.tri = f, .tris = 1};
        if (i < BONES) s_parent[i] = (int16_t)(i ? 0 : -1);
    }
    return (PeImpModel){.bones = BONES, .parent = s_parent, .rel = s_rel, .pos = s_rel, .parts = PARTS, .part = s_part,
                        .pal_rows = 2, .pal = s_pal, .w = 256, .h = 256, .image = s_image};
}

/* The size of the triangle bone `b` wears, by the first set's own corners; 0 for none, -1 for two */
static int worn_by(const PeEnemyVertex *v, const PeEnemyTriangle *t, int triangles, int b) {
    int size = 0;
    for (int i = 0; i < triangles; i++) {
        if (v[t[i].v[0]].bone != b) continue;
        if (size) return -1;
        for (int k = 0; k < 3; k++) size = v[t[i].v[k]].x > size ? v[t[i].v[k]].x : size;
    }
    return size;
}

int main(void) {
    char why[160];
    PeImpModel m = made_up();
    PeEnemyPack pack;
    PeRe2Stumps s;
    PeEnemyVertex v[200];
    PeEnemyTriangle t[100];
    int nv, nt;
    assert(!pe_enemy_build_model(&pack, &m, NULL, why, sizeof why) && pack.triangles == BONES);
    assert(pe_re2_stumps_make(&s, &pack, &m));   /* its size isn't known */
    pack.source_scale = 1;
    assert(!pe_re2_stumps_make(&s, &pack, &m));

    pe_re2_stumps_wear(&s, &pack, PE_RE2_STUMP_BODY, v, &nv, t, &nt);
    assert(nt == BONES && nv == pack.vertices + s.vertices);
    assert(worn_by(v, t, nt, 0) == 116 && worn_by(v, t, nt, 9) == 109 && worn_by(v, t, nt, 12) == 112);
    assert(!memcmp(v, pack.vertex, (size_t)pack.vertices * sizeof *v));   /* its own corners stay in place */
    assert(t[nt - 1].palette == 1 && t[nt - 1].t[0] == 16);

    pe_re2_stumps_wear(&s, &pack, PE_RE2_STUMP_ARM_R, v, &nv, t, &nt);
    assert(worn_by(v, t, nt, 0) == 100 && worn_by(v, t, nt, 9) == 109 && worn_by(v, t, nt, 12) == 115);
    pe_re2_stumps_free(&s);

    for (int i = 0; i < pack.vertices; i++) pack.vertex[i].x /= 4, pack.vertex[i].y /= 4;   /* a fight's, made smaller */
    pack.source_scale = 0.25;
    assert(!pe_re2_stumps_make(&s, &pack, &m));
    pe_re2_stumps_wear(&s, &pack, PE_RE2_STUMP_BODY, v, &nv, t, &nt);
    assert(worn_by(v, t, nt, 0) == 29 && worn_by(v, t, nt, 9) == 27);
    pe_re2_stumps_free(&s);

    m.parts = BONES;                        /* a model without them */
    assert(pe_re2_stumps_make(&s, &pack, &m) && !s.vertex);
    m.parts = PARTS, m.w = 128;             /* another picture */
    assert(pe_re2_stumps_make(&s, &pack, &m) && !s.vertex);
    pe_enemy_pack_free(&pack);
    puts("enemy stump ok");
    return 0;
}
