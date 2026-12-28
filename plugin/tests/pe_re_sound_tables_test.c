/* The enemies' sound tables (pe_re_sound_tables.h): a fight that goes back and forth between banks reads
 * each table once, and a room's kinds name the banks they'll sound from. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_session.h"
#include "pe_re_sound_tables.h"

static int s_reads, s_bank[4];

static int read_table(const char *store, const char *asset, PeImpRoomLogic **t, char *why, size_t n) {
    assert(!strcmp(store, "one") || !strcmp(store, "two"));
    assert(!strncmp(asset, "re2:soundtable/enemy", 20));
    s_bank[s_reads++ % 4] = atoi(asset + 20);
    if (!strcmp(asset + 20, "42")) { snprintf(why, n, "none"); return -1; }
    *t = calloc(1, sizeof **t + 64);
    return 0;
}

static int banks_are(unsigned kind, int count, int bank) {
    uint8_t out[8];
    const int n = pe_re_enemy_sound_banks("re2", kind, out, 8);
    return n == count && (!n || out[0] == bank);
}

int main(void) {
    pe_re_enemy_sound_reader(read_table);
    assert(!pe_re_enemy_sound_table_kept("one", "re2", 0));
    const PeImpRoomLogic *zombie = pe_re_enemy_sound_table("one", "re2", 0);
    for (int i = 0; i < 200; i++) {
        assert(pe_re_enemy_sound_table("one", "re2", 8));
        assert(pe_re_enemy_sound_table("one", "re2", 0) == zombie && zombie);
        assert(!pe_re_enemy_sound_table("one", "re2", 42));
    }
    assert(s_reads == 3 && s_bank[0] == 0 && s_bank[1] == 8 && s_bank[2] == 42);   /* the missing one too */
    assert(pe_re_enemy_sound_table_kept("one", "re2", 42) && !pe_re_enemy_sound_table_kept("two", "re2", 0));
    assert(!pe_re_enemy_sound_table("one", "re2", PE_RE_ENEMY_BANKS) && !pe_re_enemy_sound_table(NULL, "re2", 0));

    /* through the session, as the game asks */
    PeReSession *s = calloc(1, sizeof *s);
    char ids[8][48];
    s->store = "one", s->game = pe_re_game_named("re2");
    for (int i = 0; i < 20; i++) pe_re_session_enemy_sound(s, i & 1 ? 0 : 8, 10, ids, NULL);
    assert(s_reads == 3);
    pe_re_session_end(s);                                  /* play ended: let go, and read again after */
    assert(!pe_re_enemy_sound_table_kept("one", "re2", 0));
    assert(pe_re_enemy_sound_table("one", "re2", 0) && pe_re_enemy_sound_table("two", "re2", 0) && s_reads == 5);
    pe_re_enemy_sound_clear();
    free(s);

    assert(banks_are(0x10, 1, 0) && banks_are(0x1F, 1, 0));   /* zombies */
    assert(banks_are(0x22, 1, 8) && banks_are(0x24, 1, 9) && banks_are(0x2A, 1, 12) && banks_are(0x2B, 1, 26));
    assert(banks_are(0x21, 1, 7) && banks_are(0x2D, 1, 42));  /* the crow, by both its lists; the wall arms */
    assert(banks_are(0x20, 1, 6) && banks_are(0x3B, 1, 27)); /* the dog, the larvae */
    assert(banks_are(0x34, 1, 24) && banks_are(0x36, 1, 25)); /* G's forms, in their scenes */
    assert(banks_are(0x28, 1, 59));                           /* the adult G's strike and scenes: one bank */
    assert(banks_are(0x23, 1, 17) && banks_are(0x25, 1, 11) && banks_are(0x26, 1, 11)); /* alligator, spiders */
    assert(banks_are(0x29, 1, 10) && banks_are(0x2E, 1, 13) && banks_are(0x39, 1, 13)); /* roaches, ivies */
    assert(banks_are(0x2F, 1, 14) && banks_are(0x30, 1, 20) && banks_are(0x37, 1, 25)); /* vine, G1, G arms */
    assert(banks_are(0x48, 0, 0));                            /* Kendo */
    printf("ok: each enemy sound table is read once\n");
    return 0;
}
