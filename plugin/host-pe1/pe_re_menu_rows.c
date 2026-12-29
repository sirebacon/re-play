/* Rows of Aya's menu left out while an imported game is played (pe_re_menu_rows.h). */
#include "pe_re_menu_rows.h"

#include "main_menu_rows_api.h"
#include "pe1/game_state.h"
#include "pe_mod_api.h"

#define OWNER "pe_re_play"
#define MENU_OPEN 4u   /* g_GameStateFlags: Aya's menu is up */

/* by the titles their mods gave them */
static const char *const k_rows[] = {"Mod Catalog", "Key Items"};
#define ROWS ((int)(sizeof k_rows / sizeof k_rows[0]))

static int s_shown, s_out[ROWS];

static void leave_out(int on) {
    const PeMainMenuRowsApi *api = NULL;
    for (int i = 0; i < ROWS; i++) {
        if (s_out[i] == on) continue;
        /* no service: asked again next frame, it costs a lookup */
        if (!api && !(api = pe_service_get(PE_MAIN_MENU_ROWS_SERVICE, PE_MAIN_MENU_ROWS_VERSION))) return;
        if (api->struct_size < offsetof(PeMainMenuRowsApi, set_aside) + sizeof api->set_aside || !api->set_aside) return;
        if (api->set_aside(OWNER, k_rows[i], on)) continue;
        s_out[i] = on;
        pe_mod_log(OWNER, on ? "Aya's menu: %s left out while the game plays" : "Aya's menu: %s back", k_rows[i]);
    }
}

void pe_re_menu_rows_play(void) {
    if (!(g_GameStateFlags & MENU_OPEN)) leave_out(!s_shown);
}
void pe_re_menu_rows_leave(void) { leave_out(0); }
int *pe_re_menu_rows_shown(void) { return &s_shown; }
