/* Aya lit as RE2 lights its player (pe_re_actor_light.h, plan item 35): a cut's lights in the GTE's own form light a
 * corner as RE2's do (SUB.C Set_light, the GTE's NCCT), the game's ask is answered only for the actor the stage set,
 * nothing is lit once it is off or the cut has no light data, and the game's ask is listened for. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_actor_light.h"
#include "pe_re_scd.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static PeHookFn s_fn;
static int s_id = -1, s_refuse;
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)priority, (void)mod;
    if (s_refuse) return -1;
    s_id = id, s_fn = fn;
    return 0;
}

/* One corner as the GTE works it out from what the game loads (gte_ncct with RGBC 128, the game's base colour). */
static void gte_corner(const PeReGteLight *g, const double n[3], int out[3]) {
    double falls[3];
    for (int k = 0; k < 3; k++) {
        const double d = (g->light[k][0] * n[0] + g->light[k][1] * n[1] + g->light[k][2] * n[2]) / 4096.0;
        falls[k] = d < 0 ? 0 : d > 0x7FFF ? 0x7FFF : d;
    }
    for (int c = 0; c < 3; c++) {
        double sum = g->back[c] * 16.0;
        for (int k = 0; k < 3; k++) sum += g->color[c][k] * falls[k] / 4096.0;
        if (sum > 0x7FFF) sum = 0x7FFF;
        const int v = (int)(128 * sum / 4096.0);
        out[c] = v > 255 ? 255 : v;
    }
}

static PeReRoomLight a_cut(void) {
    PeReRoomLight l;
    memset(&l, 0, sizeof l);
    l.active = 1, l.mag = 1;
    l.ambient[0] = 30, l.ambient[1] = 24, l.ambient[2] = 40;
    l.light[0] = (PeReRoomLightSource){.pos = {1200, -2400, -300}, .kido = 9000, .rgb = {220, 120, 60}, .type = 0};
    l.light[1] = (PeReRoomLightSource){.pos = {-1000, 3000, 2000}, .kido = 1, .rgb = {20, 60, 210}, .type = 1};
    l.light[2] = (PeReRoomLightSource){.pos = {0, 0, 0}, .kido = 0, .rgb = {0, 0, 0}, .type = 0};
    return l;
}

int main(void) {
    const PeReRoomLight cut = a_cut();
    const double at[3] = {-400, -900, 700};
    PeReModelLight model;
    PeReGteLight g;
    pe_re_light_model(&cut, at[0], at[1], at[2], &model);
    pe_re_light_gte(&model, &g);
    CHECK(g.on);
    CHECK(g.back[0] == 30 && g.back[1] == 24 && g.back[2] == 40);
    for (int k = 0; k < 3; k++)
        for (int c = 0; c < 3; c++) CHECK(g.color[c][k] == model.color[k][c] && g.light[k][c] == model.dir[k][c]);

    /* every way a surface can face: the same colour as RE2's own for that corner */
    const uint8_t own[3] = {128, 128, 128};
    int lit_sides = 0;
    for (int i = 0; i < 26; i++) {
        const int d[3] = {i % 3 - 1, i / 3 % 3 - 1, i / 9 % 3 - 1};
        if (!d[0] && !d[1] && !d[2]) continue;
        const double len = sqrt((double)(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
        const double n[3] = {d[0] * 4096 / len, d[1] * 4096 / len, d[2] * 4096 / len};
        uint8_t want[3];
        int got[3];
        pe_re_light_corner(&model, n, own, want);
        gte_corner(&g, n, got);
        for (int c = 0; c < 3; c++) CHECK(abs(got[c] - want[c]) <= 1);
        lit_sides += want[0] > 30 * 128 * 16 / 4096 + 2;
    }
    CHECK(lit_sides > 0 && lit_sides < 25);          /* the lights fall on some sides of her and not the others */

    /* the game asks for each actor it draws; only hers is lit */
    int aya, other;
    pe_re_actor_light_set(&aya, &cut, at[0], at[1], at[2]);
    PeHookActorLight ask;
    memset(&ask, 0, sizeof ask);
    ask.object = &other;
    CHECK(!pe_re_actor_light_apply(&ask) && !ask.on);
    ask.object = &aya;
    CHECK(pe_re_actor_light_apply(&ask) && ask.on);
    CHECK(!memcmp(ask.light, g.light, sizeof g.light) && !memcmp(ask.color, g.color, sizeof g.color));
    CHECK(ask.back[0] == 30 && ask.back[1] == 24 && ask.back[2] == 40);
    CHECK(!pe_re_actor_light_apply(NULL));

    /* off, or a cut without light data: the game's own lights */
    pe_re_actor_light_off();
    memset(&ask, 0, sizeof ask), ask.object = &aya;
    CHECK(!pe_re_actor_light_apply(&ask) && !ask.on);
    PeReRoomLight dark;
    memset(&dark, 0, sizeof dark);
    pe_re_actor_light_set(&aya, &dark, at[0], at[1], at[2]);
    CHECK(!pe_re_actor_light_apply(&ask) && !ask.on);
    pe_re_actor_light_set(&aya, NULL, at[0], at[1], at[2]);
    CHECK(!pe_re_actor_light_apply(&ask) && !ask.on);

    /* the game's ask, through the hook */
    s_refuse = 1;
    CHECK(!pe_re_actor_light_hooks("re-play"));
    s_refuse = 0;
    CHECK(pe_re_actor_light_hooks("re-play") && s_id == PE_HOOK_ACTOR_LIGHT && s_fn);
    pe_re_actor_light_set(&aya, &cut, at[0], at[1], at[2]);
    memset(&ask, 0, sizeof ask), ask.object = &aya;
    CHECK(s_fn(&ask, NULL) == 0 && ask.on && !memcmp(ask.light, g.light, sizeof g.light));

    puts("re-actor-light: a cut's lights in the GTE's form light her as RE2's light its player, and only her");
    return 0;
}
