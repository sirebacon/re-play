/* RE2's key shapes, from the enemy archive its model came from (pe_src_re2_emd.c finds them there). Reading the
 * archive again keeps them out of the import catalog, so discs already scanned have them too. */
#include <stdio.h>
#include <stdlib.h>

#include "pe_re_shape_re2.h"
#include "pe_re_shapes.h"
#include "pe_src_re2.h"

static int read_shapes(const char *store, const char *asset, unsigned kind, PeReShapes *out, char *why, size_t n) {
    PeImpDiscSource from[4];
    const int count = pe_imp_catalog_disc_sources(store, asset, PE_IMP_MODEL, from, 4, why, n);
    if (count <= 0) { if (!count) snprintf(why, n, "its disc isn't there"); return -1; }
    for (int i = 0; i < count; i++) {
        PeImpDisc *d = pe_imp_disc_open(from[i].disc_file, why, n);
        uint8_t *b = NULL;
        uint32_t size, at, len, mesh, bones;
        if (!d) continue;
        int bad = pe_re2_enemy_shape_data(d, from[i].path, kind, &b, &size, &at, &len, &mesh, &bones);
        pe_imp_disc_close(d);
        if (!bad) bad = pe_re2_shapes_parse(b, size, at, len, mesh, bones, out);
        if (!bad) pe_re2_shape_slides(kind, b, size, mesh, out);   /* its eyes, if it has any */
        free(b);
        if (!bad) return 0;
        snprintf(why, n, "%s has none that read", from[i].path);
    }
    return -1;
}

const PeReShapeSource pe_re_shape_source_re2 = {"re2", pe_re2_shape_kind, read_shapes};
