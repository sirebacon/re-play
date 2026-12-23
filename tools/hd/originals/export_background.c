/* Room pictures, one a camera: background/room/<room>/camera-<nn>. */
#include <stdio.h>
#include <stdlib.h>
#include "exporter.h"
#include "pe_imp.h"
#include "pe_imp_mdec.h"

static int write_room(const char *store, const char *asset, const char *local, const char *out, char *why, size_t n) {
    PeImpImageSet *set = NULL;
    if (pe_imp_catalog_imageset(store, asset, &set, why, n)) return -1;
    uint8_t *rgb = malloc((size_t)set->width * set->height * 3);
    int written = 0;
    for (uint32_t i = 0; rgb && i < set->count; i++) {
        uint32_t size;
        const uint8_t *frame = pe_imp_imageset_frame(set, i, &size);
        char key[160], path[1024];
        if (!size) continue;                              /* a camera with no picture */
        snprintf(key, sizeof key, "%s/camera-%02u", local, i);
        if (pe_imp_mdec_decode(frame, size, set->width, set->height, rgb, why, n) ||
            hd_out_path(path, sizeof path, out, "background", key, "ppm") ||
            hd_write_rgb(path, rgb, set->width, set->height)) {
            if (!*why) snprintf(why, n, "can't write %s", key);
            written = -1;
            break;
        }
        written++;
    }
    if (!rgb) { snprintf(why, n, "out of memory"); written = -1; }
    free(rgb);
    free(set);
    return written;
}

const HdExporter g_export_background = {"background", "ImageSet", {"room/"}, write_room, 0};
