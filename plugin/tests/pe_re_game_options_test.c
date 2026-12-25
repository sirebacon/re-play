/* Unit tests for PeReGamePack enumeration and game-specific PeReGameOption menus. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_pack.h"

static int s_toggle = 1;
static int s_choice = 0;
static int get_choice(void) { return s_choice; }
static int set_choice(int v) { s_choice = v; return 0; }

int main(void) {
    const int base = pe_re_game_pack_count();
    assert(base >= 4);
    assert(pe_re_game_pack_at(0) == pe_re_game_pack_first());
    assert(pe_re_game_pack_at(-1) == NULL && pe_re_game_pack_at(base) == NULL);

    static const char *const k_modes[] = {"Classic", "Assisted"};
    static const PeReGameOption k_opts[] = {
        {"dodge", "Dodge assist", "Widens the dodge window.", PE_RE_OPT_TOGGLE, NULL, 0, 1, &s_toggle, NULL, NULL},
        {"mode", "Live selection", "How branching prompts behave.", PE_RE_OPT_CHOICE, k_modes, 2, 0, NULL, get_choice, set_choice},
    };
    static const PeReGamePack k_custom = {
        .game = "custom_test",
        .menu_title = "Custom Game",
        .player_names = {"Hero A", "Hero B"},
        .options = k_opts,
        .option_count = 2,
    };

    assert(pe_re_game_pack_register(&k_custom) == 0);
    assert(pe_re_game_pack_count() == base + 1);
    const PeReGamePack *p = pe_re_game_pack_at(base);
    assert(p == &k_custom && !strcmp(p->menu_title, "Custom Game"));
    assert(!strcmp(pe_re_player_name(p, 0), "Hero A") && !strcmp(pe_re_player_name(p, 1), "Hero B"));
    assert(p->option_count == 2 && p->options[0].storage == &s_toggle);
    assert(p->options[1].set(1) == 0 && p->options[1].get() == 1);

    pe_re_game_pack_unregister("custom_test");
    assert(pe_re_game_pack_count() == base);
    puts("pe_re_game_options_test: OK");
    return 0;
}
