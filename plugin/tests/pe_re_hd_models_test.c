/* The HD packs' model textures as the "model_pictures" service (host-pe1/pe_re_hd_models.c). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hd_host.h"
#include "pe_model_hd.h"
#include "pe_re_hd_models.h"

static const PeModelPicturesApi *s_api;
static int s_on = 1, s_packs = 1;
static char s_asked[160];

int pe_service_publish(const char *name, int version, const void *api, const char *mod) {
    assert(!strcmp(name, PE_MODEL_PICTURES) && version == PE_MODEL_PICTURES_VERSION && !strcmp(mod, "pe_re_play"));
    s_api = api;
    return 0;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }
const void *pe_service_get(const char *name, int version) { (void)name, (void)version; return NULL; }
int pe_hd_host_on(void) { return s_on; }
int pe_hd_pack_count(void) { return s_packs; }
int pe_hd_host_picture(const char *game, PeHdKind kind, const char *key, PeImage *out) {
    assert(kind == PE_HD_MODEL_TEXTURE);
    snprintf(s_asked, sizeof s_asked, "%s %s", game, key);
    if (strcmp(game, "re2")) return 0;
    *out = (PeImage){1, 1, malloc(4)};
    return 1;
}

int main(void) {
    PeImage im = {0};
    pe_re_hd_models_start();
    assert(s_api && s_api->struct_size == sizeof *s_api);
    const unsigned first = s_api->version();
    assert(first && s_api->version() == first);
    pe_re_hd_models_again();
    assert(s_api->version() && s_api->version() != first);
    s_on = 0;
    assert(!s_api->version());                             /* switched off */
    s_on = 1, s_packs = 0;
    assert(!s_api->version());                             /* no pack */
    assert(s_api->picture("re2:enemy/em10", 2, &im) == 1 && !strcmp(s_asked, "re2 enemy/em10/strip-2"));
    s_api->release(&im);
    assert(!im.rgba);
    s_asked[0] = 0;
    assert(s_api->picture("re2:enemy/em10", 2, &im) == 1 && im.rgba && !s_asked[0]);          /* kept */
    for (int i = 0; i < 40; i++) assert(s_api->picture("re2:enemy/em11", i, &im) == 1);
    assert(s_api->picture("re2:enemy/em10", 2, &im) == 1 && !strcmp(s_asked, "re2 enemy/em10/strip-2"));   /* pushed out */
    pe_re_hd_models_again();
    s_asked[0] = 0;
    assert(s_api->picture("re2:enemy/em10", 2, &im) == 1 && s_asked[0]);                      /* the packs changed */
    assert(!s_api->picture("re9:door/1", 0, &im) && !strcmp(s_asked, "re9 door/1/strip-0"));
    s_asked[0] = 0;
    assert(!s_api->picture("no game", 0, &im) && !s_asked[0]);
    char longest[PE_HD_KEY_MAX + 40] = "re2:";
    memset(longest + 4, 'a', sizeof longest - 5);
    assert(!s_api->picture(longest, 0, &im) && !s_asked[0]);
    pe_re_hd_models_again();                               /* lets go of them all */
    puts("pe_re_hd_models_test: all tests passed");
    return 0;
}
