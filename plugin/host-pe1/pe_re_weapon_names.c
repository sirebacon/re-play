#include "pe_re_weapon_names.h"
#include "pe_re_game_pack.h"
#include "pe_gametext.h"
#include <string.h>

/* One kept name per owned-weapon slot: the item it names, and its text in the host's glyph code. */
typedef struct {
    const char *game;
    uint16_t item;
    unsigned char text[PE_RE_WEAPON_NAME_CHARS + 1];
} KeptName;
static KeptName s_kept[PE_RE_WEAPON_NAME_SLOTS];

static int names_its_weapons(const char *game) {
    const PeReGamePack *pack = game ? pe_re_game_pack(game) : NULL;
    return pack && pack->weapon_names;
}

const unsigned char *pe_re_weapon_name_text(unsigned slot, const char *game, uint16_t item, PeReWeaponNamer namer) {
    if (slot >= PE_RE_WEAPON_NAME_SLOTS || !item || !namer || !names_its_weapons(game)) return NULL;
    KeptName *k = &s_kept[slot];
    if (k->item == item && k->game && !strcmp(k->game, game)) return k->text;
    char name[64];
    k->item = 0;
    if (namer(game, item, name, sizeof name) || !name[0]) return NULL;   /* asked again next time */
    pe_text_from_ascii(k->text, sizeof k->text, name);
    k->game = game, k->item = item;
    return k->text;
}

void pe_re_weapon_names_forget(void) { memset(s_kept, 0, sizeof s_kept); }
