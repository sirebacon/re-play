/* The Bonus Point row of Aya's menu while an imported game is played (pe_re_shop_row.h). */
#include "pe_re_shop_row.h"

#include "pe1/battle_status.h"
#include "pe1/game_state.h"
#include "pe1/menu_inventory.h"
#include "pe_re_shop.h"

#define MENU_OPEN 4u    /* g_GameStateFlags: Aya's menu is up */
#define BP_ROW 0x100    /* Menu_GetItemContextFlag: the main menu's ninth action, spending Bonus Points */

static int s_playing, s_before;

static void set_row(int on) {
    const int rows = Menu_GetItemContextFlag();
    const int want = on ? rows | BP_ROW : rows & ~BP_ROW;
    if (want != rows) Menu_ClampRange(want);
}

void pe_re_shop_row_play(const char *game, int powerless) {
    if (g_GameStateFlags & MENU_OPEN) return;
    if (!s_playing) s_before = (Menu_GetItemContextFlag() & BP_ROW) != 0;
    s_playing = 1;
    set_row(!powerless && pe_re_shop_open(game));
}

void pe_re_shop_row_leave(int replaced) {
    if (s_playing && !replaced) set_row(s_before);
    s_playing = 0;
}
