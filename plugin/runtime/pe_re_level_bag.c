/* RE-Play's level-ups leave the bag alone. See pe_re_level_bag.h. */
#include "pe_re_level_bag.h"
#include "pe_re_tuning.h"

#include <stddef.h>

void pe_re_level_bag_begin(PeReLevelBag *w, const char *game, int level, int bag) {
    if (!w) return;
    w->watching = game && !pe_re_tuning_active(game)->host_level_bag;
    w->level = level, w->bag = bag;
}

int pe_re_level_bag_step(PeReLevelBag *w, int level, int bag, int in_fight) {
    if (!w || !w->watching) return -1;
    if (level != w->level) {
        w->watching = 0;
        return bag > w->bag ? w->bag : -1;
    }
    if (!in_fight) w->watching = 0;
    return -1;
}
