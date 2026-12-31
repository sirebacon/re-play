/* Decoded menu pictures (pe_re_pics.h). */
#include "pe_re_pics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_pictures.h"

static PeRePicsHd s_pics_hd;

void pe_re_pics_set_hd(PeRePicsHd fn) { s_pics_hd = fn; }

int pe_re_pics_hd(const char *asset, int index, int palette, uint8_t **rgba, unsigned *w, unsigned *h) {
    *rgba = NULL;
    return s_pics_hd && s_pics_hd(asset, index, palette, rgba, w, h) && *rgba;
}

void pe_re_pics_clear(PeRePics *p) {
    for (int i = 0; i < PE_RE_PICS_MAX; i++) free(p->pic[i].rgba);
    free(p->record);
    memset(p, 0, sizeof *p);
}

void pe_re_pics_keep(PeRePics *p, int a, int b) {
    for (int i = 0; i < PE_RE_PICS_MAX; i++)
        if (i != a && i != b) free(p->pic[i].rgba), p->pic[i].rgba = NULL;
}

/* 1 when `asset` is the record held. */
static int hold(PeRePics *p, const char *store, const char *asset) {
    if (!store || !store[0] || !asset || !asset[0]) return 0;
    if (strcmp(p->asset, asset)) {
        pe_re_pics_clear(p);
        if (snprintf(p->asset, sizeof p->asset, "%s", asset) >= (int)sizeof p->asset) return 0;
        if (pe_imp_catalog_pictures(store, asset, &p->record, NULL, 0)) p->record = NULL;
    }
    return p->record != NULL;
}

const uint8_t *pe_re_pics_tim(PeRePics *p, const char *store, const char *asset, int index, uint32_t *size) {
    return index >= 0 && hold(p, store, asset) ? pe_imp_picture_tim(p->record, (uint32_t)index, size) : NULL;
}

const uint8_t *pe_re_pics_get(PeRePics *p, const char *store, const char *asset, int index, unsigned *w, unsigned *h) {
    if (index < 0 || index >= PE_RE_PICS_MAX || !hold(p, store, asset) || p->pic[index].bad) return NULL;
    if (!p->pic[index].rgba) {
        unsigned pw = 0, ph = 0;
        uint8_t *rgba = NULL;
        if (!pe_re_pics_hd(asset, index, -1, &rgba, &pw, &ph)) {
            uint32_t size = 0;
            const uint8_t *tim = pe_imp_picture_tim(p->record, (uint32_t)index, &size);
            rgba = tim ? pe_imp_tim_decode(tim, size, &pw, &ph) : NULL;
        }
        if (!rgba) { p->pic[index].bad = 1; return NULL; }
        p->pic[index].rgba = rgba, p->pic[index].w = (uint16_t)pw, p->pic[index].h = (uint16_t)ph;
    }
    if (w) *w = p->pic[index].w;
    if (h) *h = p->pic[index].h;
    return p->pic[index].rgba;
}
