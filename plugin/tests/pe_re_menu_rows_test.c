/* The rows of Aya's menu left out while an imported game is played (host-pe1/pe_re_menu_rows.c), against a
 * made-up main_menu_rows service: out by default, back on F1's word and on every way out, never changed under
 * an open menu, harmless when the host has no such service or an older one. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "main_menu_rows_api.h"
#include "pe1/game_state.h"
#include "pe_re_menu_rows.h"

#undef g_GameStateBlock
GameStateBlock g_GameStateBlock;

static int s_kit = 1, s_calls, s_refuse_keys;
static int s_catalog, s_keys;   /* 1: left out */
static size_t s_size = sizeof(PeMainMenuRowsApi);

static int set_aside(const char *owner, const char *title, int on) {
    s_calls++;
    assert(owner && *owner);
    if (!strcmp(title, "Mod Catalog")) { s_catalog = on; return 0; }
    assert(!strcmp(title, "Key Items"));
    if (s_refuse_keys) return -1;
    s_keys = on;
    return 0;
}
static int aside(const char *title) { return !strcmp(title, "Key Items") ? s_keys : s_catalog; }
static PeMainMenuRowsApi s_api = {sizeof s_api, set_aside, aside};

const void *pe_service_get(const char *name, int version) {
    s_api.struct_size = s_size;
    return s_kit && !strcmp(name, PE_MAIN_MENU_ROWS_SERVICE) && version == PE_MAIN_MENU_ROWS_VERSION ? &s_api : NULL;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }

int main(void) {
    /* Out by default, asked once and not again every frame; leaving gives both back, once. */
    assert(!*pe_re_menu_rows_shown());
    pe_re_menu_rows_play(), pe_re_menu_rows_play();
    assert(s_catalog && s_keys && s_calls == 2);
    pe_re_menu_rows_leave(), pe_re_menu_rows_leave();
    assert(!s_catalog && !s_keys && s_calls == 4);

    /* F1's toggle, turned with Aya's menu up: the open menu keeps its rows until it closes. */
    pe_re_menu_rows_play();
    *pe_re_menu_rows_shown() = 1;
    g_GameStateFlags = 4;
    pe_re_menu_rows_play();
    assert(s_catalog && s_keys);
    g_GameStateFlags = 0;
    pe_re_menu_rows_play();
    assert(!s_catalog && !s_keys);
    *pe_re_menu_rows_shown() = 0;
    pe_re_menu_rows_play();
    assert(s_catalog && s_keys);

    /* The game ended from the menu (a save loaded): given back at once. */
    g_GameStateFlags = 4;
    pe_re_menu_rows_leave();
    assert(!s_catalog && !s_keys);
    g_GameStateFlags = 0;

    /* One row refused (the host's list is full): the other is still left out, the refused one asked again. */
    s_refuse_keys = 1;
    pe_re_menu_rows_play();
    assert(s_catalog && !s_keys);
    s_refuse_keys = 0, s_calls = 0;
    pe_re_menu_rows_play();
    assert(s_keys && s_calls == 1);
    pe_re_menu_rows_leave();

    /* A host before the service, or with a smaller table: nothing asked, and it works once it is there. */
    s_calls = 0, s_kit = 0;
    pe_re_menu_rows_play();
    s_kit = 1, s_size = offsetof(PeMainMenuRowsApi, set_aside);
    pe_re_menu_rows_play();
    assert(!s_calls && !s_catalog);
    s_size = sizeof(PeMainMenuRowsApi);
    pe_re_menu_rows_play();
    assert(s_catalog && s_keys);
    return 0;
}
