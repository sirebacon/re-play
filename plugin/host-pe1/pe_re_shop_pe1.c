/* RE-Play's BP shop on PE1 (pe_re_shop.h): the price of each step on PE's own Bonus Point screen, and the
 * BP kills pay added to Aya's. Only while RE-Play is playing; otherwise PE's 100 a step stands.
 * Also the other side of it (pe_re_level_bag.h): a level-up leaves her Item Capacity as it was, so only the
 * shop and the game's bag item grow her bag. */
#include "pe_re_shop.h"
#include "pe_re_level_bag.h"
#include "pe_game.h"
#include "pe_mod_host.h"
#include "pe_mod_api.h"
#include "pe_hooks.h"
#include "pe1/aya.h"
#include "pe1/inventory.h"

#include <stddef.h>

const char *pe_re_weapon_game(void);

#define GUN_KIND_FIRST 1     /* PE records: 1 to 7 guns, 8 clubs */
#define GUN_KIND_LAST 7
#define CLUB_KIND 8
#define STAT_ATTACK 0
#define STAT_CAPACITY 6      /* Aya's Item Capacity (5 is Active Time) */
#define BP_LIMIT 0x1869F     /* AyaSaveState.bonus_points' own clamp, 99,999 */

/* What a step on PE's screen buys, in the shop's words */
static int buy_of(const PeHookBpPrice *q) {
    if (q->stat == STAT_CAPACITY) return PE_RE_BUY_CAPACITY;
    if (q->stat == STAT_ATTACK && q->item) {
        if (q->item->kind == CLUB_KIND) return PE_RE_BUY_MELEE_ATTACK;
        if (q->item->kind >= GUN_KIND_FIRST && q->item->kind <= GUN_KIND_LAST) return PE_RE_BUY_GUN_ATTACK;
    }
    return PE_RE_BUY_OTHER;
}

/* How many bag slots Aya's Item Capacity gives once this step is bought (PE's level table) */
static int bag_after_step(int value) {
    int distance = 0, level = 0;
    Aya_StatQueryDistanceAndSubLevel(STAT_CAPACITY, value, &distance, NULL);
    if (distance <= 0) return -1;
    Aya_StatQueryLevelAndSubLevel(STAT_CAPACITY, value + distance, &level, NULL);
    const AyaLevelStats *row = Aya_LookupLevelStats(level);
    return row ? row->inventoryCapacity : -1;
}

static int bp_price(void *ctx, void *user) {
    PeHookBpPrice *q = ctx;
    const char *game = pe_re_weapon_game();
    (void)user;
    if (!q || !game) return 0;
    const int buy = buy_of(q);
    int price = pe_re_shop_price(game, buy);
    if (price > 0 && buy == PE_RE_BUY_CAPACITY && !q->refund) {
        const int slots = bag_after_step(q->value);
        if (slots >= 0 && !pe_re_shop_bag_ok(game, slots)) price = 0;
    }
    q->price = price;
    return 0;
}

/* ---- a level-up leaves the bag alone (pe_re_level_bag.h) ----
 * PE's level-up (Aya_SetTotalExp, main_menu.c) adds 10 a level gained to all 7 of Aya's stats, Item Capacity
 * (STAT_CAPACITY) too, and writes them with her new level when its last panel is confirmed
 * (Menu_StepParasiteScreen), then Inv_RecalcSlotStats makes the bag that size. The kit doesn't reach the
 * panel's own numbers (g_MenuBonusStatWorkspace), so RE-Play notes the stat at Aya_SetTotalExp's start
 * (PE_HOOK_BATTLE_REWARDS) and, the frame after PE writes the new level, puts Item Capacity back and makes the
 * bag again. The level-up panel still shows the stat's bar grow; nothing else does. No BP can be spent
 * between the start and the write, so the stat put back is exactly the one she had. */
static PeReLevelBag s_level_bag;

static int capacity_stat(void) { return g_AyaSaveState.stats.levels[STAT_CAPACITY]; }

static int level_up_starts(void *ctx, void *user) {
    (void)ctx, (void)user;
    pe_re_level_bag_begin(&s_level_bag, pe_re_weapon_game(), g_AyaSaveState.level, capacity_stat());
    return 0;
}

static int level_up_check(void *ctx, void *user) {
    (void)ctx, (void)user;
    const int bag = capacity_stat();
    const int back = pe_re_level_bag_step(&s_level_bag, g_AyaSaveState.level, bag, pe_in_battle());
    if (back < 0) return 0;
    g_AyaSaveState.stats.levels[STAT_CAPACITY] = (u16)back;
    Inv_RecalcSlotStats();
    pe_mod_log("pe_re_play", "level-up: Item Capacity kept at %d (PE's level-up made it %d), bag %d slots", back, bag,
               (int)g_AyaSaveState.inventory_slot_count);
    return 0;
}

void pe_re_shop_hooks(void) {
    pe_hook_add(PE_HOOK_BP_PRICE, bp_price, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_BATTLE_REWARDS, level_up_starts, NULL, PE_PRIORITY_EARLY, "pe_re_play");
    pe_hook_add(PE_HOOK_BATTLE_UPDATE, level_up_check, NULL, PE_PRIORITY_EARLY, "pe_re_play");
    pe_hook_add(PE_HOOK_FRAME, level_up_check, NULL, PE_PRIORITY_EARLY, "pe_re_play");
}

/* re_host add_points: a kill's BP into Aya's own, up to the game's limit */
void pe_re_shop_add_points(unsigned points) {
    const unsigned before = g_AyaSaveState.bonus_points;
    const unsigned after = before + points > BP_LIMIT ? BP_LIMIT : before + points;
    g_AyaSaveState.bonus_points = after;
    pe_mod_log("pe_re_play", "shop: kill paid %u BP, %u now", after - before, after);
}
