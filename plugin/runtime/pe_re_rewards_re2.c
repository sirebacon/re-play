/* RE2's rewards (Bio2/prog/ENDING.C: Ending_score_set, Ending_item_ck and Ending_next_set). RE2 hands them on in
 * the save it makes for the other scenario; RE-Play, where every scenario starts from the title, puts them in the
 * box of each new game. */
#include "pe_re_game_re2.h"
#include "pe_re_rewards.h"

enum { STAT_SCENARIO_B = 1, STAT_SPECIAL_RUN = 6, FULL = 100, RANK_A = 0, RANK_B = 1, ENDLESS = 0xFF };

/* Ending_next_set's order in the box, and what it puts there */
static const struct { uint32_t bit; uint16_t item, count; } k_items[] = {
    {PE_RE2_WON_SMG, 0x0F, ENDLESS}, {PE_RE2_WON_ROCKET, 0x11, ENDLESS}, {PE_RE2_WON_GATLING, 0x12, 1},
};
enum { ITEMS = sizeof k_items / sizeof *k_items };

/* Ending_item_ck: carried or in the box; the first two only as endless ones. */
static int has(const PeReProgress *p, uint16_t item) {
    const int any = item == 0x12;
    for (int i = 0; i < p->held; i++)
        if (p->pocket[i].item == item && (any || p->pocket[i].count == ENDLESS)) return 1;
    for (int i = 0; i < p->boxed; i++)
        if (p->box[i].item == item && (any || p->box[i].count == ENDLESS)) return 1;
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++)
        if (p->weapons[i].item == item && (any || p->weapons[i].loaded == ENDLESS)) return 1;
    return 0;
}

static void re2_finish(const PeReProgress *p, const PeReRunScore *score, int counted, PeReRewards *kept, PeReRewards *won) {
    *won = (PeReRewards){0};
    if (pe_re_flag(&p->flags, PE_RE_FG_STATUS, STAT_SPECIAL_RUN) || pe_re_flag(&p->flags, PE_RE_FG_STATUS, PE_RE_STAT_EASY_MODE)) return;
    const int b = pe_re_flag(&p->flags, PE_RE_FG_STATUS, STAT_SCENARIO_B) != 0;
    const int good = counted && score->rank <= RANK_B;
    uint32_t earned = 0;
    if (good && score->time_points == FULL) earned |= PE_RE2_WON_ROCKET;
    if (good && b && score->recovery_points == FULL) earned |= PE_RE2_WON_SMG;
    if (good && b && score->save_points == FULL) earned |= PE_RE2_WON_GATLING;
    for (int i = 0; i < ITEMS; i++) {
        if (has(p, k_items[i].item)) kept->items |= k_items[i].bit;
        else if (earned & k_items[i].bit) won->items |= k_items[i].bit;
    }
    kept->items |= won->items;
    if (b && counted && score->rank == RANK_A && !(kept->unlocked & PE_RE2_OPEN_4TH)) won->unlocked = PE_RE2_OPEN_4TH;
    kept->unlocked |= won->unlocked;
}

static void re2_new_game(PeReProgress *p, const PeReRewards *kept) {
    if (pe_re_flag(&p->flags, PE_RE_FG_STATUS, STAT_SPECIAL_RUN)) return;
    for (int i = 0; i < ITEMS; i++)                         /* the arrange game's kit has them already */
        if (kept->items & k_items[i].bit && !has(p, k_items[i].item)) pe_re_box_add(p, k_items[i].item, k_items[i].count);
}

const PeReRewardRules pe_re_rewards_re2 = {
    .finish = re2_finish, .new_game = re2_new_game,
    .extra_scenario = PE_RE2_OPEN_4TH, .extra_label = "4TH SURVIVOR",
};
