/* Effects that ride on a part of the player's body (runtime/pe_re_ride.c): blood a blow starts on her stays on
 * her as she falls, and is let go when its effect ends. RE-Play's own test. */
#include <stdio.h>
#include <string.h>

#include "pe_re_ride.h"

static int s_failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failed++; } } while (0)

/* Her part: where a test says it is now */
static int32_t s_part[3];
static int s_known = 1;
static unsigned s_asked = 0xFFFF;
static int part_at(void *ctx, unsigned part, int32_t out[3]) {
    (void)ctx;
    s_asked = part;
    if (!s_known) return 0;
    memcpy(out, s_part, sizeof s_part);
    return 1;
}

static void start(PeReEspPool *pool, unsigned slot, uint8_t id, uint8_t type, uint16_t flags, int x, int y, int z) {
    PeReEspWork *w = &pool->slot[slot];
    memset(w, 0, sizeof *w);
    w->Be_flg = (uint16_t)(PE_RE_ESP_RUN | flags), w->Id = id, w->Type = type, w->Wk_no = (uint8_t)slot;
    w->Hot_x = (int16_t)x, w->Hot_y = (int16_t)y, w->Hot_z = (int16_t)z;
    w->Pos_x = (int16_t)x, w->Pos_y = (int16_t)y, w->Pos_z = (int16_t)z;
}

/* She is knocked down: the blood on her neck goes down with it, the effect and its children alike; a stranger
 * in the pool stays where it is. */
static void test_follows(void) {
    static PeReEspPool pool;
    PeReRiders r;
    memset(&pool, 0, sizeof pool);
    pe_re_riders_clear(&r);
    start(&pool, 10, 0x0C, 2, 0, 100, -1500, 200);          /* the blood */
    start(&pool, 9, 0x0C, 2, 0, 100, -1500, 200);           /* its second move group */
    pool.slot[9].Wk_no = 10;
    start(&pool, 8, 0x0C, 2, 0x800, 100, -1500, 200);       /* a third that takes its matrix again each frame */
    pool.slot[8].Wk_no = 10;
    start(&pool, 20, 0x0C, 2, 0, 500, -1000, 500);          /* someone else's, same kind */
    s_part[0] = 100, s_part[1] = -1500, s_part[2] = 200;
    CHECK(pe_re_riders_add(&r, &pool, 10, 8, s_part) == 1);
    CHECK(pe_re_riders_step(&r, &pool, part_at, NULL) == 0);     /* still: nothing moves */
    CHECK(s_asked == 8);
    CHECK(pool.slot[10].t[1] == 0 && pool.slot[10].Pos_y == -1500);
    s_part[0] = 400, s_part[1] = -200, s_part[2] = 260;           /* she lies down, her head beside her */
    CHECK(pe_re_riders_step(&r, &pool, part_at, NULL) == 1);
    CHECK(pool.slot[10].t[0] == 300 && pool.slot[10].t[1] == 1300 && pool.slot[10].t[2] == 60);
    CHECK(pool.slot[10].Pos_x == 400 && pool.slot[10].Pos_y == -200 && pool.slot[10].Pos_z == 260);
    CHECK(pool.slot[9].t[0] == 300 && pool.slot[9].t[1] == 1300);
    CHECK(pool.slot[8].t[0] == 0 && pool.slot[8].Hot_x == 400 && pool.slot[8].Hot_y == -200 && pool.slot[8].Hot_z == 260);
    CHECK(pool.slot[20].t[0] == 0 && pool.slot[20].Pos_x == 500 && pool.slot[20].Hot_y == -1000);
    /* a host that can't say this frame: the blood stays, and goes on from where it is next time */
    s_known = 0;
    CHECK(pe_re_riders_step(&r, &pool, part_at, NULL) == 0);
    CHECK(pool.slot[10].Pos_x == 400);
    s_known = 1, s_part[0] = 410;
    CHECK(pe_re_riders_step(&r, &pool, part_at, NULL) == 1);
    CHECK(pool.slot[10].Pos_x == 410 && pool.slot[10].t[0] == 310);
    /* its effect ends, and another takes the slot: that one isn't hers */
    start(&pool, 10, 0x20, 1, 0, 0, 0, 0);
    s_part[0] = 900;
    CHECK(pe_re_riders_step(&r, &pool, part_at, NULL) == 0);
    CHECK(pool.slot[10].Pos_x == 0 && pool.slot[10].t[0] == 0);
    CHECK(!r.rider[0].on);
}

/* Only a running effect rides; when all of them ride, the oldest gives way */
static void test_add(void) {
    static PeReEspPool pool;
    PeReRiders r;
    const int32_t at[3] = {0, 0, 0};
    memset(&pool, 0, sizeof pool);
    pe_re_riders_clear(&r);
    CHECK(pe_re_riders_add(&r, &pool, 3, 0, at) == 0);
    CHECK(pe_re_riders_add(&r, &pool, PE_RE_ESP_SLOTS, 0, at) == 0);
    for (unsigned i = 0; i <= PE_RE_RIDERS_MAX; i++) {
        start(&pool, 40 + i, 0x0C, 2, 0, 0, 0, 0);
        CHECK(pe_re_riders_add(&r, &pool, 40 + i, 0, at) == 1);
    }
    CHECK(r.rider[0].slot == 41 && r.rider[PE_RE_RIDERS_MAX - 1].slot == 40 + PE_RE_RIDERS_MAX);
    /* one that ended leaves its place to the next */
    pool.slot[43].Be_flg = 0;
    start(&pool, 70, 0x0C, 2, 0, 0, 0, 0);
    CHECK(pe_re_riders_add(&r, &pool, 70, 0, at) == 1);
    CHECK(r.rider[2].slot == 70 && r.rider[0].slot == 41);
}

int main(void) {
    test_follows();
    test_add();
    if (s_failed) return 1;
    printf("re-ride: ok\n");
    return 0;
}
