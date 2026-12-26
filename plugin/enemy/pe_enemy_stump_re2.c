/* RE2's torn zombie parts (pe_enemy_stump_re2.h) */
#include "pe_enemy_stump_re2.h"
#include "pe_enemy_build.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { BODY = 0, ARM_L = 9, ARM_R = 12, TORN_ARM = 15, TORN_BODY = 16, HEAD = 8 };

static int part_of(const PeEnemyVertex *vertex, const PeEnemyTriangle *t) { return vertex[t->v[0]].bone; }
static int worn_part(int part, unsigned worn) {
    return (part == BODY && worn & PE_RE2_STUMP_BODY) || (part == ARM_L && worn & PE_RE2_STUMP_ARM_L) ||
           (part == ARM_R && worn & PE_RE2_STUMP_ARM_R);
}
static const PeEnemyTriangle *first_of(const PeEnemyPack *p, int part) {
    for (int i = 0; i < p->triangles; i++)
        if (part_of(p->vertex, &p->triangle[i]) == part) return &p->triangle[i];
    return NULL;
}

/* A fight's pack is in the game's own size, a model just built in its source's */
static int16_t sized(int v, double by) { return (int16_t)lround(v * by); }

int pe_re2_stumps_make(PeRe2Stumps *s, const PeEnemyPack *pack, const PeImpModel *model) {
    char why[160];
    PeEnemyPack torn;
    memset(s, 0, sizeof *s);
    if (model->bones != TORN_ARM || model->parts <= TORN_BODY || pack->bones != TORN_ARM || pack->source_scale <= 0) return -1;
    PeImpModel m = *model;
    m.part = malloc(model->parts * sizeof *m.part);
    if (!m.part) return -1;
    memcpy(m.part, model->part, model->parts * sizeof *m.part);
    m.part[BODY] = model->part[TORN_BODY], m.part[ARM_L] = m.part[ARM_R] = model->part[TORN_ARM];
    const int bad = pe_enemy_build_model(&torn, &m, NULL, why, sizeof why);
    free(m.part);
    if (bad) return -1;
    /* the same picture, and counted from the same page and palette: a part both have looks the same */
    const PeEnemyTriangle *is = first_of(&torn, HEAD), *was = first_of(pack, HEAD);
    if (is && was && torn.tex_w == pack->tex_w && torn.tex_h == pack->tex_h && !memcmp(is->u, was->u, sizeof is->u) &&
        !memcmp(is->t, was->t, sizeof is->t) && is->palette == was->palette) {
        s->vertex = malloc((size_t)torn.vertices * sizeof *s->vertex);
        s->triangle = malloc((size_t)torn.triangles * sizeof *s->triangle);
    }
    if (s->vertex && s->triangle) {
        for (int i = 0; i < torn.vertices; i++) {
            PeEnemyVertex *v = &s->vertex[i];
            *v = torn.vertex[i];
            v->x = sized(v->x, pack->source_scale), v->y = sized(v->y, pack->source_scale), v->z = sized(v->z, pack->source_scale);
        }
        memcpy(s->triangle, torn.triangle, (size_t)torn.triangles * sizeof *s->triangle);
        s->vertices = torn.vertices, s->triangles = torn.triangles;
    } else pe_re2_stumps_free(s);
    pe_enemy_pack_free(&torn);
    return s->vertex ? 0 : -1;
}

void pe_re2_stumps_free(PeRe2Stumps *s) {
    free(s->vertex), free(s->triangle);
    memset(s, 0, sizeof *s);
}

void pe_re2_stumps_wear(const PeRe2Stumps *s, const PeEnemyPack *pack, unsigned worn, PeEnemyVertex *vertex, int *vertices,
                        PeEnemyTriangle *triangle, int *triangles) {
    int n = 0;
    memcpy(vertex, pack->vertex, (size_t)pack->vertices * sizeof *vertex);
    memcpy(vertex + pack->vertices, s->vertex, (size_t)s->vertices * sizeof *vertex);
    for (int i = 0; i < pack->triangles; i++)
        if (!worn_part(part_of(pack->vertex, &pack->triangle[i]), worn)) triangle[n++] = pack->triangle[i];
    for (int i = 0; i < s->triangles; i++) {
        if (!worn_part(part_of(s->vertex, &s->triangle[i]), worn)) continue;
        triangle[n] = s->triangle[i];
        for (int k = 0; k < 3; k++) triangle[n].v[k] = (uint16_t)(triangle[n].v[k] + pack->vertices);
        n++;
    }
    *vertices = pack->vertices + s->vertices, *triangles = n;
}
