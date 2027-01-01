/* RE2's flash of light from a shot, as GAME.C Gun_light_set and Gun_light_reset set it (pe_re_gun_light.h): the cut's
 * third light becomes a point light 1200 ahead of the player, at the room's height -2400, with a kido of 6000, at least
 * 255, 230, 160 for the first frame and half that (127, 115, 80) for the second, and then is the cut's own again.
 * RE-Play's own table of those numbers. */
#include "pe_re_gun_light.h"
#include "pe_re_game_re2.h"

const PeReGunLightRule pe_re_gun_light_re2 = {
    .slot = 2,
    .frames = 2,
    .rgb = {{255, 230, 160}, {127, 115, 80}},
    .type = 0,
    .ahead = 1200,
    .y = -2400,
    .reach = 6000,
};
