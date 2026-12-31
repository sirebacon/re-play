/* RE2's key shapes, from the enemy archive its model came from (pe_src_re2_emd.c finds them there). Reading the
 * archive again keeps them out of the import catalog, so discs already scanned have them too. */
#include <stdio.h>
#include <stdlib.h>

#include "pe_re_shape_re2.h"
#include "pe_re_shapes.h"
#include "pe_src_re2.h"

typedef struct { uint8_t *b; uint32_t size, at, len, mesh, bones; } Archive;

/* The enemy's archive from its next disc source that has one: 1 with it (the caller frees b), or 0 */
static int next_archive(const PeImpDiscSource *from, int count, int *i, unsigned kind, Archive *a, char *why, size_t n) {
    while (*i < count) {
        const char *path = from[*i].path;
        PeImpDisc *d = pe_imp_disc_open(from[(*i)++].disc_file, why, n);
        *a = (Archive){0};
        if (!d) continue;
        const int bad = pe_re2_enemy_shape_data(d, path, kind, &a->b, &a->size, &a->at, &a->len, &a->mesh, &a->bones);
        pe_imp_disc_close(d);
        if (!bad) return 1;
        free(a->b);
        snprintf(why, n, "%s doesn't have it", path);
    }
    return 0;
}

static int sources(const char *store, const char *asset, PeImpDiscSource from[4], char *why, size_t n) {
    const int count = pe_imp_catalog_disc_sources(store, asset, PE_IMP_MODEL, from, 4, why, n);
    if (!count) snprintf(why, n, "its disc isn't there");
    return count;
}

static int read_shapes(const char *store, const char *asset, unsigned kind, PeReShapes *out, char *why, size_t n) {
    PeImpDiscSource from[4];
    Archive a;
    const int count = sources(store, asset, from, why, n);
    for (int i = 0; next_archive(from, count, &i, kind, &a, why, n);) {
        const int bad = pe_re2_shapes_parse(a.b, a.size, a.at, a.len, a.mesh, a.bones, out);
        if (!bad) pe_re2_shape_slides(kind, a.b, a.size, a.mesh, out);   /* its eyes, if it has any */
        free(a.b);
        if (!bad) return 0;
        snprintf(why, n, "%s has none that read", from[i - 1].path);
    }
    return -1;
}

static int read_points(const char *store, const char *asset, unsigned kind, unsigned part, int16_t (**out)[3],
                       char *why, size_t n) {
    PeImpDiscSource from[4];
    Archive a;
    const int count = sources(store, asset, from, why, n);
    for (int i = 0; next_archive(from, count, &i, kind, &a, why, n);) {
        const int points = pe_re2_mesh_points(a.b, a.size, a.mesh, part, out);
        free(a.b);
        if (points > 0) return points;
        snprintf(why, n, "%s has no such part", from[i - 1].path);
    }
    return -1;
}

const PeReShapeSource pe_re_shape_source_re2 = {"re2", pe_re2_shape_kind, read_shapes, read_points};
