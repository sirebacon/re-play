/* See pe_re_clips.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_clips.h"

static struct {
    char asset[PE_IMP_ID_MAX];                /* "": free */
    char why[160];                            /* why it couldn't be read, or "" */
    PeImpAnimation moves;
    uint32_t used;                            /* when it was last asked for */
} s_set[PE_RE_CLIPS_KEPT];
static uint32_t s_now;
static char s_from[1024];                     /* the store they came from */
static PeReClipsRead s_read;

void pe_re_clips_reader(PeReClipsRead read) { s_read = read; }

const PeImpAnimation *pe_re_clips(const char *store, const char *asset, char *why, size_t n) {
    if (n) why[0] = 0;
    if (!store || !asset || !*asset || strlen(asset) >= sizeof s_set->asset) {
        snprintf(why, n, "no such moves");
        return NULL;
    }
    if (strcmp(s_from, store)) {
        pe_re_clips_clear();
        snprintf(s_from, sizeof s_from, "%s", store);
    }
    int at = -1, oldest = 0;
    for (int i = 0; i < PE_RE_CLIPS_KEPT && at < 0; i++) {
        if (!strcmp(s_set[i].asset, asset)) at = i;
        else if (s_now - s_set[i].used > s_now - s_set[oldest].used) oldest = i;
    }
    if (at < 0) {
        at = oldest;
        pe_imp_animation_free(&s_set[at].moves);
        s_set[at].why[0] = 0;
        snprintf(s_set[at].asset, sizeof s_set[at].asset, "%s", asset);
        if ((s_read ? s_read : pe_imp_catalog_animation)(store, asset, &s_set[at].moves, s_set[at].why, sizeof s_set[at].why)) {
            pe_imp_animation_free(&s_set[at].moves);
            if (!s_set[at].why[0]) snprintf(s_set[at].why, sizeof s_set[at].why, "can't be read");
        } else {
            s_set[at].why[0] = 0;
        }
    }
    s_set[at].used = ++s_now;
    if (!s_set[at].why[0]) return &s_set[at].moves;
    snprintf(why, n, "%s", s_set[at].why);
    return NULL;
}

int pe_re_clips_kept(const char *store, const char *asset) {
    if (!store || !asset || !*asset || strcmp(s_from, store)) return 0;
    for (int i = 0; i < PE_RE_CLIPS_KEPT; i++) if (!strcmp(s_set[i].asset, asset)) return 1;
    return 0;
}

void pe_re_clips_clear(void) {
    for (int i = 0; i < PE_RE_CLIPS_KEPT; i++) pe_imp_animation_free(&s_set[i].moves);
    memset(s_set, 0, sizeof s_set);
    s_now = 0;
}

int pe_re_clips_copy(const PeImpAnimation *from, PeImpAnimation *to) {
    *to = (PeImpAnimation){.bones = from->bones, .fps = from->fps};
    if (!(to->move = calloc(from->moves ? from->moves : 1, sizeof *to->move))) return -1;
    to->moves = from->moves;
    for (uint32_t m = 0; m < from->moves; m++) {
        const PeImpMove *a = &from->move[m];
        PeImpMove *b = &to->move[m];
        const size_t frames = a->frames, pose = 3 + 3 * (size_t)from->bones;
        if (!frames) continue;
        b->data = malloc(frames * pose * sizeof *b->data);
        b->event = a->event ? malloc(frames * sizeof *b->event) : NULL;
        b->speed = a->speed ? malloc(frames * 3 * sizeof *b->speed) : NULL;
        if (!b->data || (a->event && !b->event) || (a->speed && !b->speed)) {
            pe_imp_animation_free(to);
            return -1;
        }
        memcpy(b->data, a->data, frames * pose * sizeof *b->data);
        if (a->event) memcpy(b->event, a->event, frames * sizeof *b->event);
        if (a->speed) memcpy(b->speed, a->speed, frames * 3 * sizeof *b->speed);
        b->frames = a->frames;
    }
    return 0;
}
