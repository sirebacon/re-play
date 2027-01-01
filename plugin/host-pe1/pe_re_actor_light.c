/* An actor lit with a cut's own lights (pe_re_actor_light.h). */
#include <string.h>

#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_actor_light.h"
#include "pe_re_scd.h"

static struct {
    const void *object;
    PeReGteLight light;
} s_lit;

void pe_re_actor_light_set(const void *object, const PeReRoomLight *light, double x, double y, double z) {
    PeReModelLight model;
    pe_re_light_model(light, x, y, z, &model);      /* SUB.C Set_light at the root part's place */
    pe_re_light_gte(&model, &s_lit.light);
    s_lit.object = s_lit.light.on ? object : NULL;
}

void pe_re_actor_light_off(void) { memset(&s_lit, 0, sizeof s_lit); }

int pe_re_actor_light_apply(PeHookActorLight *ask) {
    if (!ask || !s_lit.object || ask->object != s_lit.object) return 0;
    /* JOINT.C Joint_trans2: the game turns the light matrix by each part's own as it draws, as RE2 does */
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) ask->light[i][j] = s_lit.light.light[i][j], ask->color[i][j] = s_lit.light.color[i][j];
    for (int c = 0; c < 3; c++) ask->back[c] = s_lit.light.back[c];
    ask->on = 1;
    return 1;
}

static int on_actor_light(void *ctx, void *user) {
    (void)user;
    (void)pe_re_actor_light_apply(ctx);
    return 0;
}

int pe_re_actor_light_hooks(const char *mod_id) {
    return pe_hook_add(PE_HOOK_ACTOR_LIGHT, on_actor_light, NULL, PE_PRIORITY_LATE, mod_id) == 0;
}
