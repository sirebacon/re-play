/* Somebody else is played (pe_re_aside.h): ROOM.C's change of player as a room starts, STATUS.C St_chenge_pl's things,
 * the host's part of it, and what a save keeps of it. */
#include <stdio.h>
#include <string.h>

#include "pe_re_aside.h"
#include "pe_re_game_pack.h"
#include "pe_re_session.h"
#include "re_host.h"

static int s_failed;
#define CHECK(x) do { if (!(x)) printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x), s_failed++; } while (0)

enum { GREEN = 0x20, PLANT = 0x23, SHERRYS = 0x31, FILES = 0x57, HERS = 0x03, HIS = 0x02, BOXED = 0x07, ROUNDS = 0x14, SHELLS = 0x15, PAPER = 0x70 };
static int widths(uint16_t item) { return item == PAPER ? 0 : 1; }

/* A host with a life and a reserve */
static int s_life, s_poisoned, s_healed;
static unsigned s_rounds[256];
static int life(void) { return s_life; }
static void set_life(int l, int p) { s_life = l, s_poisoned = p; }
static int poisoned(void) { return s_poisoned; }
static void heal(void) { s_life = 200, s_poisoned = 0, s_healed++; }
static int entries(const char *game, ReRoundEntry *out, int most) {
    int n = 0;
    (void)game;
    for (unsigned i = 0; i < 256 && n < most; i++) if (s_rounds[i]) memset(&out[n], 0, sizeof *out), out[n++].item = (uint16_t)i;
    return n;
}
static int store(const char *game, uint16_t item, unsigned *rounds, char *why, size_t n) {
    (void)game, (void)why, (void)n;
    *rounds = s_rounds[item], s_rounds[item] = 0;
    return 1;
}
static int withdraw(const char *game, uint16_t item, unsigned rounds, char *why, size_t n) {
    (void)game, (void)why, (void)n;
    s_rounds[item] += rounds;
    return 1;
}
static const ReHost k_host = {.struct_size = sizeof(ReHost), .ammo_entries = entries, .ammo_store = store, .ammo_withdraw = withdraw,
                              .player_life = life, .set_player_life = set_life, .player_poisoned = poisoned, .player_heal = heal};
static int s_let_go;
static void let_go(void) { s_let_go++; }

static int count_of(const PeReProgress *p, uint16_t item) {
    for (int i = 0; i < p->held; i++) if (p->pocket[i].item == item) return p->pocket[i].count;
    return 0;
}

static PeReSession s, s_back;

static void start(void) {
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.let_go = let_go;
    s.progress.slot_width = widths;
    s.progress.pocket[0] = (PeReHeld){GREEN, 2}, s.progress.pocket[1] = (PeReHeld){PAPER, 1}, s.progress.held = 2;
    s.progress.weapons[0] = (PeReOwnedWeapon){HIS, 7, ROUNDS, 0, {1, 2, 3}};
    s.progress.weapons[1] = (PeReOwnedWeapon){BOXED, 5, SHELLS, 1, {0}};
    s.progress.equipped_weapon = HIS;
    memset(s_rounds, 0, sizeof s_rounds);
    s_rounds[ROUNDS] = 40, s_life = 77, s_poisoned = 1, s_healed = s_let_go = 0;
}

static void test_ada(void) {
    start();
    PeReProgress *p = &s.progress;
    CHECK(pe_re_session_sub_player(&s) == 0 && !s.player_id && !s_let_go);
    p->flags.work[0x20] = 2;                             /* a costume is still him */
    CHECK(pe_re_session_sub_player(&s) == 0 && !s.player_id);
    p->flags.work[0x20] = 0x0E;
    CHECK(pe_re_session_sub_player(&s) == 1 && s.player_id == 0x0E && s_let_go == 1);
    CHECK(pe_re_flag(&p->flags, 4, 0x7F));
    CHECK(p->equipped_weapon == HERS && p->weapons[0].item == HERS && p->weapons[0].loaded == 13);
    CHECK(count_of(p, ROUNDS) == 45 && count_of(p, PLANT) == 1 && count_of(p, FILES) == 15 && !count_of(p, GREEN));
    CHECK(count_of(p, PAPER) == 1 && p->weapons[1].item == BOXED && pe_re_pocket_capacity(p) == 8);
    CHECK(pe_re_session_sub_player(&s) == 0 && s.player_id == 0x0E && s_let_go == 1);     /* the next room */
    CHECK(pe_re_aside_host(p, "re2", &k_host) && !pe_re_aside_host(p, "re2", &k_host));
    CHECK(s_healed == 1 && s_life == 200 && !s_poisoned && !s_rounds[ROUNDS]);

    /* a save made meanwhile */
    uint8_t kept[PE_RE_ASIDE_SIZE];
    pe_re_aside_encode(p, kept);
    s_back.progress = *p;
    memset(&s_back.progress.aside, 0xEE, sizeof s_back.progress.aside);
    pe_re_aside_decode(kept, &s_back.progress);
    s = s_back;
    s.game = pe_re_game_named("re2"), s.let_go = let_go;
    CHECK(pe_re_session_sub_player(&s) == 0 && s.player_id == 0x0E);

    s_rounds[ROUNDS] = 9, s_life = 30;                   /* hers, spent */
    p->flags.work[0x20] = 0;
    CHECK(pe_re_session_sub_player(&s) == 2 && !s.player_id && !pe_re_flag(&p->flags, 4, 0x7F));
    CHECK(p->equipped_weapon == HIS && count_of(p, GREEN) == 2 && count_of(p, PAPER) == 1 && !count_of(p, PLANT) && p->held == 2);
    int his = -1, hers = 0, boxed = 0;
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) {
        if (p->weapons[i].item == HIS) his = i;
        hers += p->weapons[i].item == HERS, boxed += p->weapons[i].item == BOXED && p->weapons[i].stored;
    }
    CHECK(his >= 0 && !hers && boxed == 1);
    if (his >= 0) CHECK(p->weapons[his].loaded == 7 && p->weapons[his].plus[0] == 1 && p->weapons[his].plus[2] == 3);
    CHECK(pe_re_aside_host(p, "re2", &k_host));
    CHECK(s_rounds[ROUNDS] == 40 && s_life == 77 && s_poisoned == 1);
    pe_re_aside_encode(p, kept);
    for (size_t i = 0; i < sizeof kept; i++) CHECK(!kept[i]);
}

static void test_sherry(void) {
    start();
    s.player = 1;
    s.progress.flags.work[0x20] = 0x0F;
    CHECK(pe_re_session_sub_player(&s) == 1 && s.player_id == 0x0F && !s.progress.equipped_weapon);
    CHECK(count_of(&s.progress, PLANT) == 1 && count_of(&s.progress, SHERRYS) == 1 && !count_of(&s.progress, GREEN));
    /* back before the host was ever asked: it has given nothing up, and loses nothing */
    s.progress.flags.work[0x20] = 1;
    CHECK(pe_re_session_sub_player(&s) == 2 && count_of(&s.progress, GREEN) == 2);
    CHECK(!pe_re_aside_host(&s.progress, "re2", &k_host) && s_rounds[ROUNDS] == 40 && s_life == 77);
}

static void test_who(void) {
    const PeReGamePack *pack = pe_re_game_pack("re2");
    CHECK(pack && pe_re_sub_player(pack, 0x0E) && pe_re_sub_player(pack, 0x0E)->body == 0x41);
    CHECK(pack && !pe_re_sub_player(pack, 0) && !pe_re_sub_player(pack, 12) && !pe_re_sub_player(NULL, 0x0E));
    if (!pack || !pack->player_kind) { CHECK(0); return; }
    CHECK(pack->player_kind(0, 0x50) && pack->player_kind(0, 0x54) && !pack->player_kind(0, 0x51) && !pack->player_kind(0, 0x41));
    CHECK(pack->player_kind(1, 0x51) && !pack->player_kind(1, 0x50));
    char id[64];
    CHECK(pack->player_moves && !pack->player_moves(0x0E, id, sizeof id) && !strcmp(id, "re2:player/pl0e/moves"));
}

int main(void) {
    test_ada();
    test_sherry();
    test_who();
    if (!s_failed) printf("ok: somebody else is played for a while\n");
    return s_failed != 0;
}
