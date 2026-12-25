/* See pe_re_hd_models.h. */
#include "pe_re_hd_models.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "pe_hd_host.h"
#include "pe_model_hd.h"

static unsigned s_changes = 1;

/* The last pictures read: reading one takes 15 to 40 ms, a door is six models with the same one, and a fight
 * and its room draw the same enemies. About 2 MB each. */
enum { KEPT = 12 };
static struct { char name[PE_HD_KEY_MAX + 32]; PeImage im; unsigned used; } s_kept[KEPT];
static unsigned s_uses;

static unsigned version(void) { return pe_hd_host_on() && pe_hd_pack_count() ? s_changes : 0; }

/* "<game>:enemy/<name>" and a column: the packs' "enemy/<name>/strip-<n>". */
static int picture(const char *asset, int column, PeImage *out) {
    char game[32], key[PE_HD_KEY_MAX];
    const char *colon = strchr(asset, ':');
    if (!colon || (size_t)(colon - asset) >= sizeof game) return 0;
    memcpy(game, asset, (size_t)(colon - asset));
    game[colon - asset] = 0;
    const int n = snprintf(key, sizeof key, "%s/strip-%d", colon + 1, column);
    if (n <= 0 || (size_t)n >= sizeof key) return 0;
    char name[sizeof s_kept[0].name];
    snprintf(name, sizeof name, "%s:%s", game, key);
    int at = 0;
    for (int i = 0; i < KEPT; i++) {
        if (s_kept[i].im.rgba && !strcmp(s_kept[i].name, name)) {
            s_kept[i].used = ++s_uses;
            *out = s_kept[i].im;
            return 1;
        }
        if (s_kept[i].used < s_kept[at].used) at = i;
    }
    const clock_t start = clock();
    PeImage im;
    const int found = pe_hd_host_picture(game, PE_HD_MODEL_TEXTURE, key, &im);
    if (getenv("PE_TEST_RE_HD"))                 /* the in-game checks: what was read, and what it took */
        pe_mod_log("pe_re_play", "hd models: %s: %s, %d ms", name, found ? "HD" : "none",
                   (int)((clock() - start) * 1000 / CLOCKS_PER_SEC));
    if (!found) return 0;
    free(s_kept[at].im.rgba);
    memcpy(s_kept[at].name, name, sizeof name);
    s_kept[at].im = im, s_kept[at].used = ++s_uses;
    *out = im;
    return 1;
}

static void release(PeImage *p) { p->rgba = NULL; }       /* it stays in s_kept */

void pe_re_hd_models_start(void) {
    static const PeModelPicturesApi api = {sizeof api, version, picture, release};
    pe_service_publish(PE_MODEL_PICTURES, PE_MODEL_PICTURES_VERSION, &api, "pe_re_play");
}

void pe_re_hd_models_again(void) {
    if (!++s_changes) ++s_changes;
    for (int i = 0; i < KEPT; i++) free(s_kept[i].im.rgba);
    memset(s_kept, 0, sizeof s_kept);
}
