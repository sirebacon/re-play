/* Finesse's menu entry in PE's menus (pe_re_finesse_menu_pe1.h). */
#include "pe_re_finesse_menu_pe1.h"

#include "pe_re_finesse.h"
#include "pe_re_stand_in_pe1.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef PE_RE_FINESSE_MENU_NO_GAME
#include "pe1/battle.h"
#include "pe1/battle_runtime.h"
#include "pe1/draw_state.h"
#include "pe1/field_actor.h"
#include "pe1/player_entity.h"
#include "pe1/game_state_types.h"
#include "pe1/inventory.h"
#include "pe1/inventory_slots.h"
#include "pe1/menu_item_rows.h"
#include "pe1/menu_state.h"
#include "pe1/text.h"
#include "pe_gametext.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#endif

#define SPELL_BASE 0x183        /* PE_SPELL_COMMAND_BASE: a power's queued command */
#define PLAIN_SHOT 1            /* a queued act of her weapon (battle/turn.c Battle_SetupEntityTarget) */

/* The menu's rule while one with it is played, NULL otherwise */
static const PeReFinesseRule *menu_rule(void) { return pe_re_stand_in_menu_rule(); }

int pe_re_finesse_menu_list(short *packed, int *count) {
    if (!menu_rule() || !packed || !count) return 0;
    packed[0] = PE_RE_FINESSE_CARRIER;
    *count = 1;
    return 1;
}

/* It costs no PE: she has none to spend */
int pe_re_finesse_menu_cost(int power, int *cost) {
    if (!menu_rule() || power != PE_RE_FINESSE_CARRIER || !cost) return 0;
    *cost = 0;
    return 1;
}

/* Only in a fight, and only at her steadiest; the game's own say (a gun with shots in it) stands */
int pe_re_finesse_menu_available(int power, int in_battle, int *enabled) {
    if (!menu_rule() || !enabled) return 0;
    const int was = *enabled;
    if (power != PE_RE_FINESSE_CARRIER || !in_battle || !pe_re_stand_in_aim_ready()) *enabled = 0;
    return *enabled != was;
}

const char *pe_re_finesse_menu_text(unsigned table, unsigned index) {
    const PeReFinesseRule *r = menu_rule();
    if (!r || index != PE_RE_FINESSE_NAMES + PE_RE_FINESSE_CARRIER) return NULL;
    if (table == 8) return r->aim_menu;
    if (table == 12) return r->aim_about;
    return NULL;
}

const char *pe_re_finesse_menu_tab(int action) {
    const PeReFinesseRule *r = menu_rule();
    if (!r || action != PE_RE_FINESSE_TAB) return NULL;
    return r->name && r->name[0] ? r->name : "Finesse";
}

int pe_re_finesse_menu_commit(short *command, int count, int *dispatch) {
    int dummy, found = 0, plain = 0;
    if (!dispatch) dispatch = &dummy;
    *dispatch = 0;
    if (!menu_rule() || !command) return 0;
    for (int i = 0; i < count; i++) {
        if (command[i] == SPELL_BASE + PE_RE_FINESSE_CARRIER) command[i] = PLAIN_SHOT, found = 1;
        else if (command[i] == 1 || command[i] == 2) plain = 1;
    }
    *dispatch = found && !plain;
    return found;
}

#ifndef PE_RE_FINESSE_MENU_NO_GAME
#define MOD_ID "pe_re_play"

/* PE_HOOK_LIST_ROWS: the P.E. tab's list (Menu_CreateSkillActionScreen, the one list Menu_DrawEquipModList draws)
 * holds her entry alone */
static int on_list_rows(void *ctx, void *user) {
    PeHookListRows *rows = ctx;
    (void)user;
    if (!rows || !rows->node || !rows->count || rows->node->draw != Menu_DrawEquipModList) return 0;
    int n = g_InvPackedListCount;
    if (pe_re_finesse_menu_list(g_InvPackedList, &n)) g_InvPackedListCount = n, *rows->count = n;
    return 0;
}

static int on_power_cost(void *ctx, void *user) {
    PeHookPowerCost *q = ctx;
    (void)user;
    if (q) pe_re_finesse_menu_cost(q->power, q->cost);
    return 0;
}

static int on_power_available(void *ctx, void *user) {
    PeHookPowerAvailable *q = ctx;
    (void)user;
    if (q) pe_re_finesse_menu_available(q->power, Menu_GetBattleEquipMode() != 0, q->enabled);
    return 0;
}

/* PE_HOOK_TEXT_LOOKUP: the entry's name and help; the words are kept here, as the game reads them after */
static int on_text(void *ctx, void *user) {
    static unsigned char name[40], about[120];
    PeHookTextLookup *lookup = ctx;
    (void)user;
    if (!lookup || !lookup->text || lookup->persistent) return 0;
    const char *say = pe_re_finesse_menu_text(lookup->table, lookup->index);
    if (!say) return 0;
    unsigned char *out = lookup->table == 8 ? name : about;
    *lookup->text = pe_text_from_ascii(out, lookup->table == 8 ? sizeof name : sizeof about, say);
    return 0;
}

/* PE_HOOK_MAIN_MENU_ICON: the tab's picture reads "P.E."; her Finesse's name is written in its place */
static int on_tab(void *ctx, void *user) {
    static unsigned char label[24];
    PeHookMainMenuIcon *icon = ctx;
    (void)user;
    const char *say = icon ? pe_re_finesse_menu_tab(icon->action) : NULL;
    if (!say) return 0;
    Draw_OffsetCursor(2, 2);        /* the icon is drawn 2 up and left of the row, its words aren't */
    Draw_PrintRawText(pe_text_from_ascii(label, sizeof label, say));
    Draw_OffsetCursor(-2, -2);
    icon->sprite = -1;
    return 0;
}

/* PE_HOOK_PLAYER_ACTION, before the rules that read her act: the entry, queued as Energy Shot on the foe she picked,
 * goes as a plain shot of her gun. FinishAction left its shot unset, and marked it as a power's, when it came first */
static int on_act(void *ctx, void *user) {
    (void)user;
    if (!menu_rule() || !g_PlayerEntity || ctx != g_PlayerEntity->state || !g_BattleActionQueueCount) return 0;
    short command[45];
    const int n = g_BattleActionQueueCount < 45 ? g_BattleActionQueueCount : 45;
    const int first_power = (unsigned)((unsigned short)g_BattleActionQueue[0].command - SPELL_BASE) < 21;
    int dispatch = 0;
    for (int i = 0; i < n; i++) command[i] = g_BattleActionQueue[i].command;
    if (!pe_re_finesse_menu_commit(command, n, &dispatch)) return 0;
    for (int i = 0; i < n; i++) g_BattleActionQueue[i].command = command[i];
    if (first_power && g_BattleActionQueue[0].command == PLAIN_SHOT) g_GameStateFlags &= ~0x100u;
    if (dispatch) Battle_DispatchEntityEffect();
    pe_re_stand_in_menu_shot();
    pe_mod_log(MOD_ID, "battle: %s queued as a plain shot", menu_rule()->aim_menu);
    return 0;
}

/* The game shares the menu's and the fight's parts this needs (pe_kit_pe1.h, past their kits' first fields) */
#define HAS(kit, type, field) ((kit) && (kit)->struct_size >= offsetof(type, field) + sizeof (kit)->field)
static int kit_has_menu(void) {
    return HAS(pe1_ui, Pe1UiKit, powers_list_draw) && HAS(pe1_inventory, Pe1InventoryKit, packed_count) &&
           HAS(pe1_battle, Pe1BattleKit, dispatch_effect);
}

void pe_re_finesse_menu_hooks(void) {
    if (!kit_has_menu()) {
        pe_mod_log(MOD_ID, "finesse: this game doesn't share its P.E. tab and action queue, so no Finesse menu");
        return;
    }
    pe_re_stand_in_menu_on(1);
    pe_hook_add(PE_HOOK_LIST_ROWS, on_list_rows, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_POWER_COST, on_power_cost, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_POWER_AVAILABLE, on_power_available, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, on_text, NULL, PE_PRIORITY_LATE + 2, MOD_ID);
    pe_hook_add(PE_HOOK_MAIN_MENU_ICON, on_tab, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_PLAYER_ACTION, on_act, NULL, PE_PRIORITY_EARLY, MOD_ID);
}
#endif
