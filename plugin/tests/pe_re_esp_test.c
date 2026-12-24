/* RE2's effect pool (mods/pe_re_play/pe_re_esp.c, ported from ESP.C and ESP_R.C): starting an effect
 * and its children, the move steps, Esp_pos's motion and animation, a work's matrix, Esp_call3's
 * late start, and Esp_kill / Esp_kill2 / Esp_ctrl, against a made-up effect. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_esp.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

/* the data block: frame count, sprite count, Clut, Tpage, then the frames (SSEQUENCE: pGp, nSpr,
 * Time, Twh, Hotx, Hoty); the third frame is a loop back to the first (Time 0xFF, pGp 0) */
static const uint8_t s_block[] = {
    3, 0, 1, 0, 0x40, 0x01, 0x3e, 0,
    0, 1, 2, 0, 0, 0, 0, 0,
    0, 1, 1, 0, 0, 0, 0, 0,
    0, 0, 0xff, 0, 0, 0, 0, 0,
};

/* a step: Routine0, Routine1, Free0, Free1, Transx, Transy, Add xyz, Free2, Speed xyz, Free3-5 */
#define STEP(r0, f0, f2, add_x, speed_x, speed_y, free3) \
    r0, 0, f0, 0, 0x00, 0x10, 0x00, 0x10, add_x, 0, 0, f2, \
    (uint8_t)(speed_x), (uint8_t)((speed_x) >> 8), (uint8_t)(speed_y), (uint8_t)((speed_y) >> 8), 0, 0, \
    (uint8_t)(free3), (uint8_t)((free3) >> 8), 0, 0, 0, 0

/* type 0: two groups, the parent's two steps (Esp_01 to Be_flg 0xA003, then Esp_00 moving +10 x,
 * speeding up by 2) and a child's one (Esp_00 moving -5 y); type 1: one group of one step, still */
static const uint8_t s_moves[] = {
    4, 0, 25, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0,
    2, 0, 0, 0,
    2, 0, 0, 0, STEP(1, 0, 1, 0, 0, 0, 0xA003), STEP(0, 0, 0, 2, 10, 0, 0),
    1, 0, 0, 0, STEP(0, 0, 0, 0, 0, -5, 0),
    1, 0, 0, 0,
    1, 0, 0, 0, STEP(0, 0, 0, 0, 0, 0, 0),
};

static int fake_data(void *ctx, unsigned id, unsigned type, PeReEspData *out) {
    (void)ctx, (void)type;
    if (id != 0x30) return -1;
    *out = (PeReEspData){s_block + 8, 3, s_moves, sizeof s_moves, 0x0140, 0x3e, 7};
    return 0;
}

static int fake_matrix(void *ctx, PeReEspMat mat, PeReEspMatrix *out) {
    (void)ctx;
    if (mat.kind != 3) return -1;
    /* RotY(0x400) at (1000, 0, 0) */
    *out = (PeReEspMatrix){{{0, 0, 4096}, {0, 4096, 0}, {-4096, 0, 0}}, {1000, 0, 0}};
    return 0;
}

static int s_asked, s_burnt;
static int burns(const int32_t pos[3], int dir, int reach) {
    s_asked++;
    CHECK(pos[0] == 100 && dir == 0 && reach == 600);
    return s_burnt;
}

/* effect 3's type 5 as CORE00.ESP has it: Esp_01 to Be_flg 0xB403, then Esp_46 with Speed_y and Add_y 20 */
static const uint8_t s_flame_block[8 + 14 * 8] = {
    14, 0, 1, 0, 0x40, 0x01, 0x3e, 0, 0, 1, 4, 0, 0, 0, 0, 0, 0, 1, 4, 0, 0, 0, 0, 0, 0, 1, 4, 0, 0, 0, 0, 0, 0, 1, 4,
    [8 + 4 * 8 + 1] = 1, [8 + 4 * 8 + 2] = 4, [8 + 12 * 8 + 1] = 1, [8 + 12 * 8 + 2] = 4, [8 + 13 * 8 + 2] = 0xff,
};
static const uint8_t s_flame_moves[] = {
    4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0,
    1, 0, 0, 0,
    2, 0, 0, 0, STEP(1, 0, 1, 0, 0, 0, 0xB403),
    0, 0x46, 10, 0, 0x00, 0x10, 0x00, 0x10, 0, 20, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static int flame_data(void *ctx, unsigned id, unsigned type, PeReEspData *out) {
    (void)ctx, (void)type;
    if (id != 3) return -1;
    *out = (PeReEspData){s_flame_block + 8, 14, s_flame_moves, sizeof s_flame_moves, 0x0140, 0x3e, 7};
    return 0;
}
static uint32_t s_heard[8];
static int s_nheard, s_met, s_meets;
static void heard(void *ctx, uint32_t code, const int32_t pos[3]) {
    (void)ctx;
    if (s_nheard < 8 && pos) s_heard[s_nheard++] = code;
}
static int met(const int32_t pos[3], int dir) {
    s_met++;
    CHECK(pos[0] == 1000 && dir == 0x400);
    return s_meets;
}

int main(void) {
    static PeReEspPool pool;
    const PeReEspHost host = {.data = fake_data, .matrix = fake_matrix};
    const int16_t hot[3] = {100, 0, 0};
    pe_re_esp_init(&pool);

    /* Esp_call: the parent in the highest free slot, one child per further move group below it */
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL, 0x30000000u | 0x1000, 0, pe_re_esp_mat(0, 0), hot, NULL) == 95);
    const PeReEspWork *p = &pool.slot[95], *c = &pool.slot[94];
    CHECK(p->Be_flg == 0xA003 && p->Id == 0x30 && p->Mag == 0x1000 && p->Routine0 == 1 && p->tag == 7);
    CHECK(p->Clut == 0x0140 && p->Tpage == 0x3e && p->Anm_time == 2 && p->Hot_x == 100);
    CHECK(c->Be_flg == 0xA003 && c->Wk_no == 95 && c->Speed_y == -5 && c->Routine0 == 0);
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL, 0x31000000u, 0, pe_re_esp_mat(0, 0), hot, NULL) == 0xFF);
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL, 0x30000000u, 0, pe_re_esp_mat(5, 0), hot, NULL) == 0xFF);

    /* frame 1: Esp_01 loads step 1; Esp_pos places it at Hot, then moves it by Speed */
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Routine0 == 0 && p->Speed_x == 12 && p->Mov_x == 10 && p->Pos_x == 100 && p->Anm_cnt == 0);
    CHECK(c->Mov_y == -5 && pe_re_esp_shown(&pool, 95) && pe_re_esp_shown(&pool, 94));
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Mov_x == 22 && p->Pos_x == 110 && p->Anm_cnt == 0);
    /* frames of 2 and 1 game frames, then the loop back to the first */
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Anm_cnt == 1);
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Anm_cnt == 0 && p->Be_flg == 0xA003);

    /* the child ends with its parent (Esp_move's first pass), as when the parent's routine ends it */
    pool.slot[95].Be_flg = pool.slot[95].Routine0 = 0;
    pe_re_esp_move(&pool, &host, 0);
    CHECK(!c->Be_flg);

    /* on enemy 1's matrix (turned a quarter, at x 1000), type 1 standing still */
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL2, 0x30010000u, 0x00200009u, pe_re_esp_mat(3, 1), hot, NULL) == 95);
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Pos_x == 1000 && p->Pos_z == -100 && p->Id2 == 9 && p->DirY == 0x20);
    CHECK(p->pMat.kind == 3 && p->pMat.no == 1);
    /* Esp_ctrl and Esp_kill on another matrix touch nothing; on this one they do */
    const PeReEspMat other = pe_re_esp_mat(3, 2), mine = pe_re_esp_mat(3, 1);
    pe_re_esp_ctrl(&pool, 0x30, 1, 0x23, &other);
    CHECK(p->Routine0 == 0);
    pe_re_esp_ctrl(&pool, 0x30, 1, 0x23, &mine);
    CHECK(p->Routine0 == 0x23 && p->Be_flg);
    pe_re_esp_move(&pool, &host, 0);                                  /* Esp_23 ends it */
    CHECK(!p->Be_flg);

    /* Esp_call3 starts in Esp_move's second pass; Esp_kill2 takes it by Id2 (0 here) */
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL3, 0x30010000u, 0, pe_re_esp_mat(0, 0), hot, NULL) == 95);
    CHECK(p->Be_flg == 0x4000 && !pe_re_esp_shown(&pool, 95));
    pe_re_esp_move(&pool, &host, 0);
    CHECK(p->Be_flg == 0xA003 && pe_re_esp_shown(&pool, 95));
    pe_re_esp_kill2(&pool, 9);
    CHECK(p->Be_flg);
    pe_re_esp_kill2(&pool, 0);
    CHECK(!p->Be_flg);

    /* a flame on the floor (Esp_13) burns once it has stood 16 frames, while it's big enough, and stops at a foe */
    pe_re_esp_on_fire(burns);
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL, 0x30010000u, 0, pe_re_esp_mat(0, 0), hot, NULL) == 95);
    pool.slot[95].Pos_x = 100, pool.slot[95].Padd2 = 1, pool.slot[95].Padd0 = 3, pool.slot[95].Padd1 = 90;
    pool.slot[95].Routine0 = 0x13, pool.slot[95].Transx = 0x2000;
    for (int i = 0; i < 16; i++) pe_re_esp_move(&pool, &host, 0);
    CHECK(!s_asked);
    pe_re_esp_move(&pool, &host, 0);
    CHECK(s_asked == 1);
    s_burnt = 1, pool.slot[95].Speed_x = 0;
    pe_re_esp_move(&pool, &host, 0);
    CHECK(s_asked == 2 && pool.slot[95].Free0 == 0x40);
    pool.slot[95].Transx = 0x1000;
    pe_re_esp_move(&pool, &host, 0);
    CHECK(s_asked == 2);
    pe_re_esp_on_fire(NULL);
    pe_re_esp_kill_all(&pool);

    /* the Flamethrower: a flame every third frame, its two sounds a turn of its clip, along the barrel */
    {
        PeReEspHost flames = host;
        flames.data = flame_data, flames.sound = heard;
        const int16_t nozzle[3] = {1000, -1900, 500};
        for (int f = 1; f <= 21; f++) CHECK(!pe_re_esp_flamethrower(&pool, &flames, f, nozzle, 0x400, 0));
        int live = 0;
        for (int i = 0; i < PE_RE_ESP_SLOTS; i++) live += pool.slot[i].Be_flg != 0;
        CHECK(live == 7 && s_heard[0] == 0x1000001 && s_heard[1] == 0x10B0001 && s_nheard == 2);
        pe_re_esp_kill_all(&pool);
        pe_re_esp_on_flame(met);
        CHECK(!pe_re_esp_flamethrower(&pool, &flames, 1, nozzle, 0x400, 0));
        for (int i = 0; i < 6; i++) pe_re_esp_move(&pool, &flames, 0);
        const PeReEspWork *e = &pool.slot[95];
        CHECK(s_met && e->Pos_x == 1000 && e->Pos_y == -1900 && e->Pos_z < 500 && !e->Free1);
        s_meets = 1;
        pe_re_esp_move(&pool, &flames, 0);
        CHECK(e->Free1 == 1);                      /* it ends at a foe */
        const int asked = s_met;
        pe_re_esp_move(&pool, &flames, 0);
        CHECK(s_met == asked);
        pe_re_esp_on_flame(NULL);
        pe_re_esp_kill_all(&pool);
    }

    /* Stop_flg's pause holds all but a few ids */
    CHECK(pe_re_esp_call(&pool, &host, PE_RE_ESP_CALL, 0x30000000u, 0, pe_re_esp_mat(0, 0), hot, NULL) == 95);
    pe_re_esp_move(&pool, &host, 1);
    CHECK(p->Routine0 == 1 && p->Mov_x == 0);
    pe_re_esp_kill_all(&pool);
    for (int i = 0; i < PE_RE_ESP_SLOTS; i++) CHECK(!pool.slot[i].Be_flg);

    puts("re esp passed");
    return 0;
}
