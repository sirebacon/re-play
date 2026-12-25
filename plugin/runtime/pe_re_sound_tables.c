/* See pe_re_sound_tables.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_battle_rules.h"
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
#include "pe_re_reach.h"
#include "pe_re_sound_tables.h"

static PeImpRoomLogic *s_table[PE_RE_ENEMY_BANKS];
static uint8_t s_asked[PE_RE_ENEMY_BANKS];
static char s_from[1024], s_game[16];         /* the store and game they came from */
static PeReSoundTableRead s_read;

void pe_re_enemy_sound_reader(PeReSoundTableRead read) { s_read = read; }

void pe_re_enemy_sound_clear(void) {
    for (int i = 0; i < PE_RE_ENEMY_BANKS; i++) free(s_table[i]);
    memset(s_table, 0, sizeof s_table);
    memset(s_asked, 0, sizeof s_asked);
}

int pe_re_enemy_sound_table_kept(const char *store, const char *game, unsigned bank) {
    return store && game && bank < PE_RE_ENEMY_BANKS && s_asked[bank] && !strcmp(s_from, store) && !strcmp(s_game, game);
}

const PeImpRoomLogic *pe_re_enemy_sound_table(const char *store, const char *game, unsigned bank) {
    if (!store || !game || bank >= PE_RE_ENEMY_BANKS) return NULL;
    if (strcmp(s_from, store) || strcmp(s_game, game)) {
        pe_re_enemy_sound_clear();
        snprintf(s_from, sizeof s_from, "%s", store);
        snprintf(s_game, sizeof s_game, "%s", game);
    }
    if (!s_asked[bank]) {
        char id[48], why[120];
        snprintf(id, sizeof id, "%s:soundtable/enemy%02u", game, bank);
        if ((s_read ? s_read : pe_imp_catalog_roomlogic)(store, id, &s_table[bank], why, sizeof why)) {
            free(s_table[bank]);
            s_table[bank] = NULL;
        }
        s_asked[bank] = 1;
    }
    return s_table[bank];
}

static int add_bank(uint8_t *out, int n, int max, int bank) {
    if (bank < 0 || bank >= PE_RE_ENEMY_BANKS || n >= max) return n;
    for (int i = 0; i < n; i++) if (out[i] == bank) return n;
    out[n] = (uint8_t)bank;
    return n + 1;
}

int pe_re_enemy_sound_banks(const char *game, unsigned kind, uint8_t *out, int max) {
    const PeReGamePack *pack = pe_re_game_pack(game);
    const PeReCueRules *cues = pack ? pack->cues : NULL;
    int n = 0;
    for (size_t i = 0; cues && i < cues->cues; i++) {
        const PeReCue *c = &cues->cue[i];
        if (c->what == PE_RE_CUE_SOUND && kind >= c->lo && kind <= c->hi) n = add_bank(out, n, max, c->bank);
    }
    const PeReReachRules *reach = pe_re_reach_rules(game);
    const PeReWallArmRule *arm = reach ? pe_re_wall_arm(reach, kind) : NULL;
    const PeReFlyInRule *fly = reach ? pe_re_fly_in(reach, kind) : NULL;
    if (arm) n = add_bank(out, n, max, arm->sound_bank);
    if (fly) n = add_bank(out, n, max, fly->sound_bank);
    const PeReBattleRules *battle = pe_re_battle_rules(game);
    unsigned first = 0;
    const int own = battle && battle->battle_sounds ? battle->battle_sounds(kind, &first) : -1;
    if (own >= 0) n = add_bank(out, n, max, own);
    return n;
}
