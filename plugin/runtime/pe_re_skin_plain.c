/* The plain skin (pe_re_skin.h): dark panels and light letters, for any game and as every skin's fallback. */
#include "pe_re_skin.h"

static const PeReSkinColours k_colours = {
    .panel = {0.06f, 0.08f, 0.11f, 0.95f}, .border = {0.26f, 0.34f, 0.46f, 0.95f},
    .column = {0.09f, 0.11f, 0.16f, 0.92f}, .tab = {0.10f, 0.13f, 0.18f, 0.80f},
    .select = {0.24f, 0.38f, 0.58f, 0.92f}, .select_idle = {0.18f, 0.22f, 0.30f, 0.72f},
    .select_text = {1.0f, 1.0f, 1.0f, 1.0f},
    .text = {0.93f, 0.95f, 0.98f, 1.0f}, .muted = {0.60f, 0.65f, 0.73f, 1.0f}, .accent = {0.86f, 0.36f, 0.30f, 1.0f},
    .equipped = {0.95f, 0.80f, 0.35f, 1.0f}, .mixes = {0.35f, 0.85f, 0.60f, 1.0f},
    .backing = {0.0f, 0.0f, 0.0f, 1.0f},
    .prompt = {0.06f, 0.08f, 0.12f, 0.88f}, .caption = {0.0f, 0.0f, 0.0f, 0.62f},
    .category = {
        [PE_RE_CAT_KEY] = {0.92f, 0.76f, 0.28f, 1.0f},      [PE_RE_CAT_WEAPON] = {0.86f, 0.30f, 0.32f, 1.0f},
        [PE_RE_CAT_AMMO] = {0.90f, 0.56f, 0.24f, 1.0f},     [PE_RE_CAT_RECOVERY] = {0.28f, 0.78f, 0.48f, 1.0f},
        [PE_RE_CAT_UPGRADE] = {0.32f, 0.74f, 0.92f, 1.0f},  [PE_RE_CAT_SAVE_TOKEN] = {0.72f, 0.48f, 0.90f, 1.0f},
        [PE_RE_CAT_FILE] = {0.42f, 0.72f, 0.95f, 1.0f},     [PE_RE_CAT_MISC] = {0.55f, 0.62f, 0.72f, 1.0f},
    },
};

static const PeReSkinWords k_words = {
    .tab = {"Inventory", "Map", "Files", "System"},
    .title = "RE-PLAY", .box_title = "ITEM BOX",
    .slots = "Pocket %d/%d", .slots_life = "HP %u/%u   |   Pocket %d/%d",
    .carried = "CARRIED (%d/%d)", .stored = "ITEM BOX (%d/%d)",
    .carried_none = "(Pocket empty)", .stored_none = "(Item box empty)",
    .equipped = "[EQUIP]", .mixes = "[MIX]",
    .floor_up = "Up: the floor above", .floor_down = "Down: the floor below",
    .hint = "[Up/Down] Move   [X] Confirm   [O] Back",
    .hint_box = "[L/R] Switch side   [Up/Down] Move   [X] Put in/Take out   [O] Close",
    .hint_choice = "[D-pad] Move   [X] Choose   [O] Back",
    .pick_title = "Fight %d of %d", .pick_full = "%d at most in a fight",
    .pick_go = "Let go of R1 to fight", .pick_back = "Let go of R1 to go back", .pick_nearest = "Nearest",
    .pick_hint = "[Left/Right] Move   [X] On/off   [Square] All/none   [O] Back",
    .add_title = "Add %d of %d", .add_full = "Room for %d more", .add_go = "Let go of R1 to add",
    .category = {
        [PE_RE_CAT_KEY] = "KEY", [PE_RE_CAT_WEAPON] = "WEP", [PE_RE_CAT_AMMO] = "AMO", [PE_RE_CAT_RECOVERY] = "MED",
        [PE_RE_CAT_UPGRADE] = "UPG", [PE_RE_CAT_SAVE_TOKEN] = "SAV", [PE_RE_CAT_FILE] = "FIL", [PE_RE_CAT_MISC] = "ITM",
    },
};

static const PeReSkinPage k_page = {.wide = 256, .tall = 176, .cover_x = 75, .cover_y = 30};

#define LIST {.w = 480, .h = 380, .text = 14, .row = 28, .row_icons = 36}
const PeReSkin pe_re_skin_plain = {
    .colours = &k_colours, .words = &k_words, .page = &k_page,
    .screen = {
        [PE_RE_SCREEN_NONE] = LIST,          [PE_RE_SCREEN_STATUS] = LIST,  [PE_RE_SCREEN_ITEM_ACTIONS] = LIST,
        [PE_RE_SCREEN_ROUND_ACTIONS] = LIST, [PE_RE_SCREEN_COMBINE] = LIST, [PE_RE_SCREEN_KEY_PICKER] = LIST,
        [PE_RE_SCREEN_MAP] = LIST,           [PE_RE_SCREEN_PAUSE] = LIST,   [PE_RE_SCREEN_BATTLE_RECOVERY] = LIST,
        [PE_RE_SCREEN_DOCUMENT] = LIST,      [PE_RE_SCREEN_HELP] = LIST,
        [PE_RE_SCREEN_ITEM_BOX] = {.w = 660, .h = 430, .text = 13.5f, .row = 26, .row_icons = 34},
        [PE_RE_SCREEN_CHOICE] = {.w = 440, .h = 430, .text = 14, .row = 28, .row_icons = 28},
    },
};

const PeReSkinColours *pe_re_skin_colours(const PeReSkin *skin) { return skin && skin->colours ? skin->colours : &k_colours; }
const PeReSkinWords *pe_re_skin_words(const PeReSkin *skin) { return skin && skin->words ? skin->words : &k_words; }
const PeReSkinPage *pe_re_skin_page(const PeReSkin *skin) { return skin && skin->page ? skin->page : &k_page; }

const PeReSkinScreen *pe_re_skin_screen(const PeReSkin *skin, PeReScreenKind kind) {
    if ((unsigned)kind >= PE_RE_SKIN_SCREENS) kind = PE_RE_SCREEN_NONE;
    return skin && skin->screen[kind].w > 0 ? &skin->screen[kind] : &pe_re_skin_plain.screen[kind];
}

const char *const pe_re_menu_style_names[PE_RE_MENU_STYLES] = {"Game's own", "Plain"};
static int s_menu_style = PE_RE_MENU_STYLE_GAME;

int *pe_re_menu_style(void) { return &s_menu_style; }

const PeReSkin *pe_re_skin_chosen(const PeReSkin *game) {
    return s_menu_style == PE_RE_MENU_STYLE_PLAIN ? NULL : game;
}
