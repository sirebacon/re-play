/* The Bonus Point row of Aya's menu (host-pe1/pe_re_shop_row.c), on made-up menu flags: there while the preset
 * has a shop, gone in Classic and for a stand-in, never changed under an open menu, given back on the way out. */
#include <assert.h>

#include "pe1/game_state.h"
#include "pe1/menu_inventory.h"
#include "pe_re_shop_row.h"
#include "pe_re_tuning.h"
#include "re_host.h"

#undef g_GameStateBlock
GameStateBlock g_GameStateBlock;
const ReHost *re_host(void) { return 0; }
static int s_rows = 0x3F, s_sets;
int Menu_GetItemContextFlag(void) { return s_rows; }
int Menu_ClampRange(int value) { return s_sets++, s_rows = value, 0; }

int main(void) {
    /* a new player gets a preset with a shop */
    assert(pe_re_tuning_get_preset() == PE_RE_TUNING_PE_RPG);

    /* the row comes, set once and not every frame, and the other rows stay */
    pe_re_shop_row_play("re2", 0), pe_re_shop_row_play("re2", 0);
    assert(s_rows == 0x13F && s_sets == 1);

    /* Classic has nothing to buy; an open menu keeps its rows until it closes */
    pe_re_tuning_set_preset(PE_RE_TUNING_CLASSIC);
    g_GameStateFlags = 4;
    pe_re_shop_row_play("re2", 0);
    assert(s_rows == 0x13F);
    g_GameStateFlags = 0;
    pe_re_shop_row_play("re2", 0);
    assert(s_rows == 0x3F);
    pe_re_tuning_set_preset(PE_RE_TUNING_SURVIVAL_HARD);
    pe_re_shop_row_play("re2", 0);
    assert(s_rows == 0x13F);

    /* somebody else is played: her points are Aya's; and a game with no shop of its own */
    pe_re_shop_row_play("re2", 1);
    assert(s_rows == 0x3F);
    pe_re_shop_row_play("re3", 0);
    assert(s_rows == 0x3F);

    /* the way out: PE's menu as it was, with the row or without it */
    pe_re_shop_row_play("re2", 0);
    pe_re_shop_row_leave(0), pe_re_shop_row_leave(0);
    assert(s_rows == 0x3F);
    s_rows = 0x1EF;
    pe_re_shop_row_play("re2", 1);
    assert(s_rows == 0xEF);
    pe_re_shop_row_leave(0);
    assert(s_rows == 0x1EF);

    /* a save loaded over the game brought its own rows: not touched */
    s_rows = 0x3F;
    pe_re_shop_row_play("re2", 0);
    s_rows = 0x1EF;
    pe_re_shop_row_leave(1);
    assert(s_rows == 0x1EF);
    return 0;
}
