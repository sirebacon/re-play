/* Models' textures, in the strips 128 wide the games keep them in: model_texture/<asset>/strip-<n>. A strip has the
 * palette row of its own number. A player's weapon is part of the texture: "weapon/pl00w02" is Leon's, holding it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "exporter.h"
#include "pe_imp.h"
#include "rebirth_name.h"

static int write_model(const char *store, const char *asset, const char *local, const char *out, char *why, size_t n) {
    static uint8_t bgra[REBIRTH_STRIP_BYTES], rgb[REBIRTH_STRIP_W * REBIRTH_STRIP_H * 3];
    PeImpModel m = {0};
    if (pe_imp_catalog_model(store, asset, &m, why, n)) return -1;
    const int loaded = !strncmp(local, "doormodel/", 10) || !strncmp(local, "object/", 7);
    int written = 0;
    for (uint32_t s = 0; m.pal_rows && m.h <= REBIRTH_STRIP_H && s * REBIRTH_STRIP_W < m.w; s++) {
        const uint16_t *pal = m.pal[s < m.pal_rows ? s : m.pal_rows - 1];
        char key[160], path[1024], name[16];
        for (uint32_t y = 0, i = 0; y < REBIRTH_STRIP_H; y++)
            for (uint32_t x = s * REBIRTH_STRIP_W; x < (s + 1) * REBIRTH_STRIP_W; x++, i += 3) {
                const unsigned v = y < m.h && x < m.w ? pal[m.image[(size_t)y * m.w + x]] : 0;
                for (int c = 0; c < 3; c++) rgb[i + c] = (uint8_t)((v >> 5 * c & 31) << 3 | (v >> 5 * c & 31) >> 2);
            }
        snprintf(key, sizeof key, "%s/strip-%u", local, s);
        if (hd_out_path(path, sizeof path, out, "model_texture", key, "ppm") ||
            hd_write_rgb(path, rgb, REBIRTH_STRIP_W, REBIRTH_STRIP_H)) {
            snprintf(why, n, "can't write %s", key);
            written = -1;
            break;
        }
        rebirth_strip(bgra, m.image, m.w, m.h, s, pal, loaded);
        snprintf(name, sizeof name, "%08X", rebirth_crc(0, bgra, sizeof bgra));
        hd_out_name("model_texture", key, name);
        written++;
    }
    pe_imp_model_free(&m);
    return written;
}

const HdExporter g_export_model_texture = {
    "model_texture", "Model", {"player/", "enemy/", "weapon/", "doormodel/", "object/"}, write_model, 1};
