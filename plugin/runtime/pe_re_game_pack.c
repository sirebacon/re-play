/* The game packs (pe_re_game_pack.h): the compiled ones, then any registered at run time. */
#include "pe_re_game_pack.h"
#include "pe_re_aside.h"
#include "pe_re_game_re2.h"

#include <string.h>

/* the games with a pack of their own (each pe_re_game_<game>.c); the first is the one the title opens */
extern const PeReGamePack pe_re_game_pack_re1, pe_re_game_pack_re3, pe_re_game_pack_dc1;
static const PeReGamePack *const k_compiled[] = {&pe_re_game_pack_re2, &pe_re_game_pack_re1, &pe_re_game_pack_re3,
                                                 &pe_re_game_pack_dc1};

enum { MAX_ADDED = 8 };
static const PeReGamePack *s_added[MAX_ADDED];

const PeReGamePack *pe_re_game_pack(const char *game) {
    if (!game || !game[0]) return NULL;
    for (size_t i = 0; i < sizeof k_compiled / sizeof *k_compiled; i++)
        if (!strcmp(k_compiled[i]->game, game)) return k_compiled[i];
    for (int i = 0; i < MAX_ADDED; i++)
        if (s_added[i] && !strcmp(s_added[i]->game, game)) return s_added[i];
    return NULL;
}

const PeReGamePack *pe_re_session_pack(const PeReSession *s) {
    return s && s->game ? pe_re_game_pack(s->game->game) : NULL;
}

const PeReSubPlayer *pe_re_sub_player(const PeReGamePack *pack, unsigned id) {
    for (unsigned i = 0; pack && i < pack->sub_player_count; i++) if (pack->sub_players[i].id == id) return &pack->sub_players[i];
    return NULL;
}

int pe_re_game_pack_hand_moves(const PeReGamePack *pack, unsigned player, unsigned item, char *out, size_t size) {
    char own[64];
    if (item && pack->weapon_moves && !pack->weapon_moves(player, item, out, size)) return 0;
    if (!pack->player_moves || !pack->moves_stand || pack->player_moves(player, own, sizeof own)) return -1;
    return pack->moves_stand(own, out, size) < 0 ? -1 : 0;   /* (she stands with empty arms in the empty hand's) */
}

const PeReGamePack *pe_re_game_pack_first(void) { return k_compiled[0]; }

int pe_re_game_pack_count(void) {
    int n = (int)(sizeof k_compiled / sizeof *k_compiled);
    for (int i = 0; i < MAX_ADDED; i++)
        if (s_added[i]) n++;
    return n;
}

const PeReGamePack *pe_re_game_pack_at(int index) {
    if (index < 0) return NULL;
    const int compiled = (int)(sizeof k_compiled / sizeof *k_compiled);
    if (index < compiled) return k_compiled[index];
    int at = compiled;
    for (int i = 0; i < MAX_ADDED; i++) {
        if (!s_added[i]) continue;
        if (at == index) return s_added[i];
        at++;
    }
    return NULL;
}

int pe_re_game_pack_register(const PeReGamePack *pack) {
    if (!pack || !pack->game || !pack->game[0] || pe_re_game_pack(pack->game)) return -1;
    for (int i = 0; i < MAX_ADDED; i++)
        if (!s_added[i]) { s_added[i] = pack; return 0; }
    return -1;
}

void pe_re_game_pack_unregister(const char *game) {
    for (int i = 0; game && i < MAX_ADDED; i++)
        if (s_added[i] && !strcmp(s_added[i]->game, game)) s_added[i] = NULL;
}

const char *pe_re_player_name(const PeReGamePack *pack, unsigned player) {
    if (pack && player < 2 && pack->player_names[player]) return pack->player_names[player];
    return player ? "Player 2" : "Player 1";
}
