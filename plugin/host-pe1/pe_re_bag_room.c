/* See pe_re_bag_room.h. */
#include "pe_re_bag_room.h"

#include "pe1/aya.h"
#include "pe1/inventory_queries.h"
#include "pe1/inventory_slots.h"


static int s_room[PE_RE_BAG_ROOM_KINDS];

static int bag_limit(void) {
    const int limit = Inv_GetAyaSlotLimit();
    return limit < 50 ? limit : 50;
}

static void apply(int extra) {
    g_InvExtraSlotCount = extra;
    if (g_InvItemPtr == g_AyaInventoryItems) g_InvSlotLimit = Inv_GetAyaSlotLimit();
}

/* Bag places [to, from) are going: move what is in them down to free places below `to`. 1 when they are empty. */
static int clear_tail(int to, int from) {
    for (int i = to; i < from; i++) {
        if (!g_AyaInventoryItems[i]) continue;
        int j = 0;
        while (j < to && g_AyaInventoryItems[j]) j++;
        if (j == to) return 0;
        g_AyaInventoryItems[j] = g_AyaInventoryItems[i];
        g_AyaInventoryItems[i] = 0;
        if (g_AyaSaveState.equipped_weapon_slot == i) g_AyaSaveState.equipped_weapon_slot = (s8)j;
        if (g_AyaSaveState.equipped_armor_slot == i) g_AyaSaveState.equipped_armor_slot = (s8)j;
    }
    return 1;
}

int pe_re_bag_room_set(PeReBagRoomKind kind, int n) {
    if ((unsigned)kind >= PE_RE_BAG_ROOM_KINDS) return 0;
    if (n < 0) n = 0;
    if (n == s_room[kind]) return n;
    int total = 0;
    for (int k = 0; k < PE_RE_BAG_ROOM_KINDS; k++) total += k == (int)kind ? n : s_room[k];
    if (n < s_room[kind]) {
        const int from = bag_limit();
        const int to = from - (s_room[kind] - n);
        if (to >= 0 && to < from && !clear_tail(to, from)) return s_room[kind];   /* full: kept until there is room */
    }
    s_room[kind] = n;
    apply(total);
    return n;
}
