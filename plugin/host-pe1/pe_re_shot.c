#include "pe_re_shot.h"

#include "re_play_api.h"

/* The roles whose shot RE-Play draws and sounds itself: the flames (pe_re_esp_flamethrower) */
static int own_shot(int role) {
    return role == PE_RE_WEAPON_FLAMES;
}

int pe_re_shot_shown(int role, int part, int drawn, int *effect, int *sound) {
    if (!drawn || !own_shot(role) || (part != PE_RE_SHOT_PART_ROUND && part != PE_RE_SHOT_PART_HIT)) return 0;
    if (effect) *effect = 0;
    if (sound) *sound = 0;
    return 1;
}
