/* A shot lights the room (pe_re_gun_light.h, plan item 30): RE2's numbers (GAME.C Gun_light_set and Gun_light_reset),
 * the two frames of a flash and how each raises the cut's third light, where the light stands ahead of the player, that a
 * shot in a flash lights none of its own, that a cut with no light of its own stays dark, that the bodies take the flash and
 * everything else the cut's own light, and that the effect pool's ask (Game.Plight_flg) starts one. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_esp.h"
#include "pe_re_game_re2.h"
#include "pe_re_gun_light.h"
#include "pe_re_scd.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static PeReRoomLight a_cut(void) {
    PeReRoomLight l;
    memset(&l, 0, sizeof l);
    l.active = 1, l.mag = 1;
    l.light[2] = (PeReRoomLightSource){.pos = {100, -1800, 200}, .kido = 3000, .rgb = {40, 250, 10}, .type = 1};
    return l;
}

static int same_source(const PeReRoomLightSource *a, const PeReRoomLightSource *b) {
    return !memcmp(a->pos, b->pos, sizeof a->pos) && a->kido == b->kido && !memcmp(a->rgb, b->rgb, 3) && a->type == b->type;
}

int main(void) {
    const PeReGamePack *pack = &pe_re_game_pack_re2;
    const PeReGunLightRule *rule = pack->gun_light;
    CHECK(rule == &pe_re_gun_light_re2);
    /* Gun_light_set: light 2, a point light, L 6000, 0x4B0 ahead, y -0x960; 255/230/160, then 0x7F/115/80; two frames */
    CHECK(rule->slot == 2 && rule->frames == 2 && rule->type == 0 && rule->reach == 6000);
    CHECK(rule->ahead == 1200 && rule->y == -2400);
    CHECK(rule->rgb[0][0] == 255 && rule->rgb[0][1] == 230 && rule->rgb[0][2] == 160);
    CHECK(rule->rgb[1][0] == 127 && rule->rgb[1][1] == 115 && rule->rgb[1][2] == 80);

    PeReGunLight g = {0};
    PeReRoomLight l = a_cut();
    const PeReRoomLight own = l;

    /* no flash: nothing changes, and the bodies are drawn with the cut's light itself */
    CHECK(!pe_re_gun_light_frame(&g, rule, &l, 0, 0, 0));
    CHECK(!l.flash && !memcmp(&l, &own, sizeof l));
    PeReRoomLight scratch;
    CHECK(pe_re_light_bodies(&l, &scratch) == &l);

    /* a shot: the first frame is at least 255/230/160 (the cut's 250 green stays), a point light ahead of her */
    pe_re_gun_light_fire(&g);
    CHECK(g.on && g.frame == 0);
    const double px = 5000, pz = -3000;
    CHECK(pe_re_gun_light_frame(&g, rule, &l, px, pz, 0));       /* facing 0: +x, as Rot_vector's (1200, 0, 0) */
    CHECK(l.flash == 1 && l.flash_slot == 2);
    CHECK(l.flash_light.rgb[0] == 255 && l.flash_light.rgb[1] == 250 && l.flash_light.rgb[2] == 160);
    CHECK(l.flash_light.pos[0] == 6200 && l.flash_light.pos[1] == -2400 && l.flash_light.pos[2] == -3000);
    CHECK(l.flash_light.kido == 6000 && l.flash_light.type == 0);
    CHECK(same_source(&l.light[2], &own.light[2]));            /* the cut's own light stays for the rest of the room */
    const PeReRoomLight *bodies = pe_re_light_bodies(&l, &scratch);
    CHECK(bodies == &scratch && !scratch.flash && same_source(&scratch.light[2], &l.flash_light));
    CHECK(same_source(&scratch.light[0], &l.light[0]) && same_source(&scratch.light[1], &l.light[1]));
    CHECK(!memcmp(scratch.ambient, l.ambient, 3) && scratch.mag == l.mag);

    /* a second shot in the flash lights none of its own: the flag is already up */
    pe_re_gun_light_fire(&g);
    CHECK(g.on && g.frame == 1);

    /* the second frame: half as bright (the cut's brighter green stays again); a quarter turn faces -z */
    l = a_cut();
    CHECK(pe_re_gun_light_frame(&g, rule, &l, px, pz, 1024));
    CHECK(l.flash_light.rgb[0] == 127 && l.flash_light.rgb[1] == 250 && l.flash_light.rgb[2] == 80);
    CHECK(l.flash_light.pos[0] == 5000 && l.flash_light.pos[2] == -4200);
    CHECK(!g.on && !g.frame);                                   /* Gun_light_reset: two frames, and it's over */

    /* over: the next frame is the cut's own */
    l = a_cut();
    CHECK(!pe_re_gun_light_frame(&g, rule, &l, px, pz, 0) && !l.flash);

    /* a cut with no light data of its own lights nothing, the flash neither, but the flash's frames still go by */
    pe_re_gun_light_fire(&g);
    PeReRoomLight dark;
    memset(&dark, 0, sizeof dark);
    CHECK(!pe_re_gun_light_frame(&g, rule, &dark, px, pz, 0) && !dark.flash);
    CHECK(!pe_re_gun_light_frame(&g, rule, NULL, px, pz, 0));
    CHECK(!g.on);

    /* a game with no flash rule: a shot lights nothing and leaves nothing on */
    pe_re_gun_light_fire(&g);
    l = a_cut();
    CHECK(!pe_re_gun_light_frame(&g, NULL, &l, px, pz, 0) && !l.flash && !g.on);

    /* the effect pool's ask (Game.Plight_flg): the Flamethrower asks with each flame, the ask is taken once */
    static PeReEspPool pool;
    pe_re_esp_init(&pool);
    CHECK(!pool.light && !pe_re_gun_light_take(&g, &pool) && !g.on);
    PeReEspHost host;
    memset(&host, 0, sizeof host);
    const int16_t nozzle[3] = {1000, -1900, 500};
    pe_re_esp_flamethrower(&pool, &host, 2, nozzle, 0, 0);     /* not a flame's frame */
    CHECK(!pool.light);
    pe_re_esp_flamethrower(&pool, &host, 1, nozzle, 0, 0);     /* a flame */
    CHECK(pool.light == 1);
    CHECK(pe_re_gun_light_take(&g, &pool) && g.on && !pool.light);
    CHECK(!pe_re_gun_light_take(&g, &pool));
    l = a_cut();
    CHECK(pe_re_gun_light_frame(&g, rule, &l, 0, 0, 0) && l.flash_light.rgb[0] == 255);

    puts("gun light ok");
    return 0;
}
