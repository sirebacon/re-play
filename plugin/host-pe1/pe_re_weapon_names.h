/* A carried weapon of the played game named by that game in the host's menus (RE2's guns in Aya's
 * equipment list), when its game pack asks for it (weapon_names). Only the records the weapons ride on
 * are named: the host's own weapons of the same kind keep the host's names. Game-neutral and free of
 * the host's kit, so the tests build it; pe_re_weapons.c asks it from the host's text lookup. */
#ifndef PE_RE_WEAPON_NAMES_H
#define PE_RE_WEAPON_NAMES_H

#include <stdint.h>
#include "pe_re_rules.h"

#define PE_RE_WEAPON_NAME_SLOTS PE_RE_OWNED_WEAPONS   /* one per owned weapon */
#define PE_RE_WEAPON_NAME_CHARS 24       /* the longest name kept, in letters */

/* The game's name for its item: 0 with the name in out, or -1 (pe_re_play_item_name). */
typedef int (*PeReWeaponNamer)(const char *game, unsigned item, char *out, unsigned n);

/* The host's text (glyph code, 0xFF-terminated) naming owned-weapon slot `slot`, which holds `item` of
 * `game`; kept for that slot until it holds another item. NULL when the slot is out of range, the
 * game's pack doesn't name its weapons, or the game has no name for it: the host names it as usual. */
const unsigned char *pe_re_weapon_name_text(unsigned slot, const char *game, uint16_t item, PeReWeaponNamer namer);
/* Forget every kept name (the game stops, or its weapons unload). */
void pe_re_weapon_names_forget(void);

/* The host's side: the carried record its menu is naming right now, NULL for none or a host that can't
 * say (re_plugin_entry.c, from the PE1 kit). */
const void *pe_re_named_record(void);
struct PeHookTextLookup;
/* The same, or on a PE whose kit can't say, the record in the bag row being drawn (pe_re_pocket_pe1.c) */
const void *pe_re_record_named(const struct PeHookTextLookup *lookup);

#endif
