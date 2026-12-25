/* The host's shot left out for a weapon RE-Play draws itself (host-pe1/pe_re_shot.c) */
#include <assert.h>
#include <stdio.h>

#include "pe_re_shot.h"
#include "re_play_api.h"

int main(void) {
    int effect = 1, sound = 1;
    /* the flames: no flash, no gunfire, no sparks on what they burn */
    assert(pe_re_shot_shown(PE_RE_WEAPON_FLAMES, PE_RE_SHOT_PART_ROUND, 1, &effect, &sound) && !effect && !sound);
    effect = sound = 1;
    assert(pe_re_shot_shown(PE_RE_WEAPON_FLAMES, PE_RE_SHOT_PART_HIT, 1, &effect, &sound) && !effect && !sound);
    /* flames RE-Play can't draw this time: the host's shot stays, so the round is still seen */
    effect = sound = 1;
    assert(!pe_re_shot_shown(PE_RE_WEAPON_FLAMES, PE_RE_SHOT_PART_ROUND, 0, &effect, &sound) && effect && sound);
    /* every other role keeps the host's shot */
    const int others[] = {PE_RE_WEAPON_DEFAULT, PE_RE_WEAPON_CLOSE_SHOTGUN, PE_RE_WEAPON_GRENADE_SPLASH,
                          PE_RE_WEAPON_SPARK_BEAM, PE_RE_WEAPON_PIERCING, PE_RE_WEAPON_ROCKET};
    for (unsigned i = 0; i < sizeof others / sizeof *others; i++)
        for (int part = PE_RE_SHOT_PART_ROUND; part <= PE_RE_SHOT_PART_HIT; part++) {
            effect = sound = 1;
            assert(!pe_re_shot_shown(others[i], part, 1, &effect, &sound) && effect && sound);
        }
    /* a part it doesn't know, and no fields to clear */
    effect = sound = 1;
    assert(!pe_re_shot_shown(PE_RE_WEAPON_FLAMES, 7, 1, &effect, &sound) && effect && sound);
    assert(pe_re_shot_shown(PE_RE_WEAPON_FLAMES, PE_RE_SHOT_PART_HIT, 1, NULL, NULL));
    puts("re-shot: the flames hide the host's shot, its sound and its hits; every other gun keeps them");
    return 0;
}
