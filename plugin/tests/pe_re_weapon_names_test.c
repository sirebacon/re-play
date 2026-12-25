/* A carried weapon of the played game named by that game in the host's menus (pe_re_weapon_names.h):
 * only when its pack asks, only its own slot, kept until the slot holds another weapon, in the host's
 * glyph code. */
#include "pe_re_weapon_names.h"
#include "pe_re_game_pack.h"
#include "pe_gametext.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int asked;
static int namer(const char *game, unsigned item, char *out, unsigned n) {
    asked++;
    (void)game;
    if (item == 0x03) { snprintf(out, n, "Custom Handgun"); return 0; }
    if (item == 0x02) { snprintf(out, n, "Handgun"); return 0; }
    if (item == 0x0B) { snprintf(out, n, "A gun with a name far too long to keep whole"); return 0; }
    return -1;
}

static int same_text(const unsigned char *text, const char *ascii) {
    unsigned char want[64];
    pe_text_from_ascii(want, sizeof want, ascii);
    for (unsigned i = 0;; i++) {
        if (text[i] != want[i]) return 0;
        if (want[i] == G_END) return 1;
    }
}

int main(void) {
    const PeReGamePack *re2 = pe_re_game_pack("re2");
    CHECK(re2 && re2->weapon_names);

    /* RE2's gun takes RE2's name, asked once and kept for its slot */
    const unsigned char *t = pe_re_weapon_name_text(2, "re2", 0x03, namer);
    CHECK(t && same_text(t, "Custom Handgun") && asked == 1);
    CHECK(pe_re_weapon_name_text(2, "re2", 0x03, namer) == t && asked == 1);
    /* another slot is its own weapon; the first keeps its name */
    const unsigned char *u = pe_re_weapon_name_text(0, "re2", 0x02, namer);
    CHECK(u && u != t && same_text(u, "Handgun") && same_text(t, "Custom Handgun") && asked == 2);
    /* the slot's weapon changed (a part made it the custom gun): its new name */
    CHECK(pe_re_weapon_name_text(0, "re2", 0x03, namer) == u && same_text(u, "Custom Handgun") && asked == 3);
    /* a name the game doesn't have: the host names it as usual, and it's asked again next time */
    CHECK(!pe_re_weapon_name_text(1, "re2", 0x7F, namer) && asked == 4);
    CHECK(!pe_re_weapon_name_text(1, "re2", 0x7F, namer) && asked == 5);
    /* a long name is cut to the letters kept, still ending as the host's text ends */
    const unsigned char *l = pe_re_weapon_name_text(3, "re2", 0x0B, namer);
    CHECK(l && l[PE_RE_WEAPON_NAME_CHARS] == G_END && memchr(l, G_END, PE_RE_WEAPON_NAME_CHARS) == NULL);
    /* nothing for a slot past the owned weapons, no item, no namer, or a game whose pack doesn't ask */
    CHECK(!pe_re_weapon_name_text(PE_RE_WEAPON_NAME_SLOTS, "re2", 0x03, namer));
    CHECK(!pe_re_weapon_name_text(4, "re2", 0, namer) && !pe_re_weapon_name_text(4, "re2", 0x03, NULL));
    static PeReGamePack quiet;
    memset(&quiet, 0, sizeof quiet);
    quiet.game = "quiet";
    CHECK(pe_re_game_pack_register(&quiet) == 0);
    const int before = asked;
    CHECK(!pe_re_weapon_name_text(4, "quiet", 0x03, namer) && !pe_re_weapon_name_text(4, "nothing", 0x03, namer));
    CHECK(asked == before);
    /* forgotten when the game's weapons unload: asked again */
    pe_re_weapon_names_forget();
    CHECK(pe_re_weapon_name_text(2, "re2", 0x03, namer) && asked == before + 1);

    /* the game's table names only what it has: no table, no name, and nothing written */
    char name[32] = "";
    CHECK(pe_re_item_find_name(NULL, 0x03, name, sizeof name) == -1 && !name[0]);
    puts("weapon names ok");
    return 0;
}
