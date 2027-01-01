/* The room's solid things (pe_re_solid.h): what pushes one and what doesn't, her push from squaring up to letting
 * go, a crate that falls, climbing on and off, and whose a held button is (pe_re_pad.h). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_pack.h"
#include "pe_re_pad.h"
#include "pe_re_solid.h"
#include "pe_re_tank.h"

static int s_failed;
#define CHECK(expr) do { if (!(expr)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); s_failed = 1; } } while (0)

static PeReScdRun run;
static PeReFlags flags;
static PeRe2RoomCollision walls;
static const PeRePushRule *rule;
static PeReSolidPlayer p;

static int16_t *thing(int n, unsigned bits, int id, int x, int z, int floor) {
    int16_t *w = run.works[18 + n];
    w[0] = (int16_t)bits;
    w[PE_RE_MEMBER_ID] = (int16_t)id;
    w[PE_RE_MEMBER_POS_X] = (int16_t)x, w[PE_RE_MEMBER_POS_Y] = (int16_t)(-1800 * floor), w[PE_RE_MEMBER_POS_Z] = (int16_t)z;
    w[PE_RE_MEMBER_NFLOOR] = (int16_t)floor;
    w[PE_RE2_MEMBER_OFS_Y] = -900;
    w[PE_RE2_MEMBER_AT_W] = w[PE_RE2_MEMBER_AT_D] = w[PE_RE2_MEMBER_AT_H] = 900;
    return w;
}
/* A crate to push and climb at (2000, 0), she west of it, facing it (+x) */
static int16_t *set(int z) {
    memset(&run, 0, sizeof run), memset(&flags, 0, sizeof flags), memset(&walls, 0, sizeof walls);
    p = (PeReSolidPlayer){.x = 2000 - 900 - 451, .z = z, .floor = 0, .facing = 3072, .walk = PE_RE_TANK_WALK};
    return thing(0, 0x181, 2, 2000, 0, 0);
}
static void wall(int x0, int x1, int z0, int z1, unsigned shape, unsigned floors, unsigned id) {
    walls.entries[walls.count++] = (PeRe2Collider){.x0 = (int16_t)x0, .x1 = (int16_t)x1, .z0 = (int16_t)z0, .z1 = (int16_t)z1,
                                                   .shape = (uint8_t)shape, .floors = floors, .id = (uint16_t)id};
}
static void step(double dx, double dz) {
    p.old_x = p.x, p.old_z = p.z;
    p.x += dx, p.z += dz;
    pe_re_solid_step(&run, &flags, rule, &walls, &p);
}
static int goes(void) { return pe_re_flag(&flags, PE_RE_FG_STATUS, PE_RE_STAT_OM_MOVE); }
/* Walks 30 frames; how far the crate went */
static int walked(double dx, double dz) {
    const int16_t *w = run.works[18];
    const int x = w[PE_RE_MEMBER_POS_X];
    for (int f = 0; f < 30; f++) step(dx, dz);
    return w[PE_RE_MEMBER_POS_X] - x;
}

static void test_what_pushes(void) {
    int16_t *w = set(0);
    for (int f = 0; f < 5; f++) { step(40, 0); CHECK(!goes()); }
    CHECK(w[PE_RE_MEMBER_POS_X] == 2000 && p.x == 649);
    step(40, 0);
    CHECK(goes() && w[PE_RE_MEMBER_POS_X] == 2000);          /* free to go, and stays this once */
    step(40, 0);
    CHECK(goes() && w[PE_RE_MEMBER_POS_X] == 2040 && p.x == 689);

    static const int others[] = {PE_RE_TANK_STAND, PE_RE_TANK_RUN, PE_RE_TANK_BACK};
    for (unsigned i = 0; i < 3; i++) { set(0), p.walk = others[i]; CHECK(walked(40, 0) == 0 && !goes()); }
    set(0), p.facing = 1024;                                  /* her back to it */
    CHECK(walked(40, 0) == 0);
    set(0), p.facing = 2048;                                  /* along its side */
    CHECK(walked(40, 0) == 0);
    set(1300);                                                /* only her shoulder on its corner */
    CHECK(walked(40, 0) == 0);
    set(0)[0] = 0x101;                                        /* one that isn't for pushing */
    CHECK(walked(40, 0) == 0 && p.x == 649);

    set(900), thing(1, 0x181, 2, 2000, 1810, 0);              /* two at once */
    CHECK(walked(40, 0) == 0);
    set(0), wall(2950, 3400, -900, 900, 0, 1, 0xC000);        /* a wall 50 behind it */
    CHECK(walked(40, 0) == 40 && !goes());
    set(0), wall(2950, 3400, -900, 900, 0, 1, 0x8000);        /* one only for people */
    CHECK(walked(40, 0) == 24 * 40);
    set(0), thing(1, 1, 0, 3850, 0, 0);                       /* another thing 50 behind it */
    CHECK(walked(40, 0) == 40);
    set(0), run.works[2][0] = 1, run.works[2][PE_RE_MEMBER_POS_X] = 3400;      /* somebody in the way */
    CHECK(walked(40, 0) == 40);
    set(0), run.works[2][0] = 1, run.works[2][PE_RE_MEMBER_POS_X] = 3400;      /* the same one beaten in a fight: gone */
    run.em_dead[0] = 1;
    CHECK(walked(40, 0) == 24 * 40);
    set(0), run.works[2][0] = 1, run.works[2][PE_RE_MEMBER_POS_X] = 3400;      /* beaten, and lying there (em_prone) */
    run.em_dead[0] = 1, run.em_prone = 1;
    CHECK(walked(40, 0) == 40);

    set(0), walked(40, 0);                                    /* the count starts over when she stops */
    p.walk = PE_RE_TANK_STAND, step(0, 0);
    CHECK(!goes() && run.om_push_cnt[0] == 0);
}

/* A frame as RE-Play runs it: her side, then the things' */
static int frame(int asked, PeRePushStep *out) {
    const int pushes = pe_re_solid_push(&run, &flags, rule, &p, asked, out);
    p.facing = out->facing;
    step(pushes ? out->dx : 40, pushes ? out->dz : 0);
    return pushes;
}
static void test_her_push(void) {
    PeRePushStep out;
    unsigned move, at;
    int back;
    int16_t *w = set(0);
    p.facing = 3072 + 300;                                    /* a little off the crate's face */
    for (int f = 0; f < 6; f++) CHECK(!frame(1, &out));
    int n = 0;
    while (frame(1, &out) && !pe_re_solid_push_clip(&run, rule, &move, &at, &back) && n < 30) {
        CHECK(!out.dx && !out.dz && !out.sound);
        n++;
    }
    CHECK(n > 1 && n < 30 && p.facing == 3072);               /* squared up, then */
    CHECK(move == 7 && at == 0 && !back);
    for (unsigned f = 1; f < 10; f++) {
        CHECK(frame(1, &out) && pe_re_solid_push_clip(&run, rule, &move, &at, &back) && move == 7 && at == f);
        CHECK(!out.dx && !out.sound && !out.rumble);
    }
    const double was = p.x;
    double gone = 0;
    for (unsigned f = 0; f < 50; f++) {                       /* two rounds */
        const double x = p.x;
        CHECK(frame(1, &out) && pe_re_solid_push_clip(&run, rule, &move, &at, &back) && move == 8 && at == f % 25);
        CHECK(out.dx == rule->step[f % 25 < 15 ? f % 25 : 14] && !out.dz && p.x - x == out.dx);
        CHECK(!!out.sound == (f % 25 == 1) && out.rumble == (f % 25 == 1) && (!out.sound || out.sound == 0x2040001));
        gone += out.dx;
    }
    CHECK(p.x == was + gone && w[PE_RE_MEMBER_POS_X] == (int)p.x + 1351);
    const int stays = w[PE_RE_MEMBER_POS_X];
    for (unsigned f = 0; f < 10; f++) {                       /* Up let go: the lean played back */
        CHECK(frame(0, &out) && pe_re_solid_push_clip(&run, rule, &move, &at, &back) && move == 7 && at == f && back);
        CHECK(!out.dx && out.sound == (f ? 0 : 0x2000001u) && out.rumble_off == !f);
    }
    p.walk = PE_RE_TANK_STAND;
    CHECK(!pe_re_solid_push(&run, &flags, rule, &p, 0, &out) && !pe_re_solid_pushing(&run));
    CHECK(w[PE_RE_MEMBER_POS_X] == stays);

    set(0), wall(3000, 3400, -900, 900, 0, 1, 0xC000);        /* it comes to a wall: she lets go by herself */
    int pushed = 0, ended = 0;
    for (int f = 0; f < 120 && !ended; f++) {
        if (frame(1, &out)) pushed = 1;
        ended = out.rumble_off;
    }
    CHECK(pushed && ended && run.works[18][PE_RE_MEMBER_POS_X] + 900 <= 3000);
}

static void test_fall(void) {
    int16_t *w = set(0);                                      /* pushed over a drop, two floors to the ground */
    w[PE_RE_MEMBER_POS_Y] = -5400, p.floor = 3;
    wall(2950, 6000, -900, 900, 10, 8, 0xC000);               /* the drop; and one that isn't for crates */
    wall(2000, 2900, -900, 900, 10, 8, 0xC100);
    wall(2000, 8000, -900, 900, 0, 1, 0xC000);
    for (int f = 0; f < 60 && !w[PE_RE_MEMBER_ROUTINE0]; f++) step(40, 0);
    CHECK(w[PE_RE_MEMBER_ROUTINE0] == 1 && run.om_fall[0].dx == 1 && !run.om_fall[0].dz);
    const int x = w[PE_RE_MEMBER_POS_X];
    int y = -5400, along = 13, down = 0, frames = 0, far = 0, sunk = 0;
    p.x = -20000;
    for (; frames < 60 && w[PE_RE_MEMBER_ROUTINE0]; frames++) {
        pe_re_solid_fall(&run, &flags, &walls);
        if (frames < 12) {
            far += along, along += 13, y += along / 3;
            CHECK(w[PE_RE_MEMBER_POS_X] == x + far && w[PE_RE_MEMBER_POS_Y] == y);
        } else if (w[PE_RE_MEMBER_ROUTINE0] == 2) {
            y += down, down += 160;
            CHECK(w[PE_RE_MEMBER_POS_Y] == y);
        }
        sunk = w[PE_RE_MEMBER_POS_Y];
    }
    CHECK(frames > 14 && frames < 60 && sunk == run.om_fall[0].ground && run.om_fall[0].turned >= 0x400);
    const int tilt = w[PE_RE_MEMBER_CDIR_Y + 1] & 4095;       /* on its next side: square again */
    CHECK(((tilt + 4) & 1023) <= 8);
}

static void test_climb(void) {
    PeReSolidClimb to;
    set(0);
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 1, &to));           /* nothing to climb off */
    CHECK(pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));
    CHECK(to.floor == 1 && to.facing == 3072 && to.x == 1649 && to.z == 0);
    p.facing = 1024;
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));           /* behind her */
    p.facing = 3072;
    run.works[18][0] = 0x81;
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));           /* one to push only */
    run.works[18][0] = 0x181;
    int16_t *em = run.works[2];                                          /* somebody up there */
    em[0] = 1, em[PE_RE_MEMBER_POS_X] = to.x, em[PE_RE_MEMBER_POS_Y] = -1800, em[PE_RE_MEMBER_POS_Z] = 0;
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));
    em[0] = 3;                                                           /* a body nothing touches (Be_flg 2) */
    CHECK(pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));
    memset(em, 0, sizeof run.works[2]);
    thing(1, 0x181, 2, 2000, 0, 1);
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 0, &to));           /* another on top of it */
    run.works[19][0] = 0;

    p.x = to.x, p.floor = 1;
    pe_re_solid_landed(&run, rule, &p);
    CHECK(run.on_thing == 1 && p.x == 1649);
    p.walk = PE_RE_TANK_WALK;
    for (int f = 0; f < 40; f++) step(40, 0);                            /* it carries her, and its edge holds her */
    CHECK(p.x == 2000 + 900 - 225 && run.on_thing == 1 && run.works[18][PE_RE_MEMBER_POS_X] == 2000);
    thing(1, 0x181, 2, 2000 + 1800 + 100, 0, 0);                         /* one beside it: over to that */
    for (int f = 0; f < 40; f++) step(40, 0);
    CHECK(run.on_thing == 2 && p.x > 3000);
    for (int f = 0; f < 40; f++) step(-40, 0);
    CHECK(run.on_thing == 1);

    run.works[19][0] = 0;
    p.x = 2000 + 675, p.facing = 3072;
    CHECK(pe_re_solid_climb(&run, rule, &walls, &p, 1, &to) && to.floor == 0 && to.x == 3675);
    p.x = 2000 - 600;
    CHECK(!pe_re_solid_climb(&run, rule, &walls, &p, 1, &to));           /* not at the edge */
    p.x = to.x, p.floor = 0;
    pe_re_solid_landed(&run, rule, &p);
    CHECK(!run.on_thing);
}

static void test_pad(void) {
    enum { CROSS = 0x40, UP = 0x1000, STEER = 0xF000 };
    PeRePadGate g = {0};
    pe_re_pad_frame(&g);
    CHECK(pe_re_pad_ours(&g, CROSS | UP, 0, STEER) == UP);    /* the first frame: held since elsewhere */
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, CROSS, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, 0, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, CROSS, 0, STEER) == CROSS);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, CROSS, 0, STEER) == CROSS);
    pe_re_pad_frame(&g);                                      /* a frame of another screen's */
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, CROSS, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, 0, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, UP | CROSS, 1, STEER) == 0);   /* a box has it all */
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, UP | CROSS, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, 0, 0, STEER) == 0);
    pe_re_pad_frame(&g); CHECK(pe_re_pad_ours(&g, CROSS, 0, STEER) == CROSS);
}

static void test_actors_and_explode(void) {
    /* OBA.C Oba_ck_em_at / Oba_ck_em / Oba_ck_em2 */
    memset(&run, 0, sizeof run), memset(&walls, 0, sizeof walls);
    p = (PeReSolidPlayer){.x = 0, .z = 0, .floor = 0, .facing = 3072};
    int16_t *e1 = run.works[2], *e2 = run.works[3];
    e1[0] = 1, e1[PE_RE_MEMBER_POS_X] = 300, e1[PE_RE_MEMBER_POS_Y] = 0, e1[PE_RE_MEMBER_POS_Z] = 0;
    e2[0] = 1, e2[PE_RE_MEMBER_POS_X] = 500, e2[PE_RE_MEMBER_POS_Y] = 0, e2[PE_RE_MEMBER_POS_Z] = 0;
    CHECK(pe_re_solid_actor_at(&run, rule, &p, 0, 0, 0, 100, 100) == 2);
    CHECK(pe_re_solid_actor_at(&run, rule, NULL, 300, 0, 0, 100, 100) == 1);
    CHECK(pe_re_solid_actor_at(&run, rule, &p, 5000, 0, 0, 100, 100) == 0);
    const uint16_t mask = pe_re_solid_actors_apart(&run, rule, &p);
    CHECK((mask & (0x8000u >> 2)) != 0);
    CHECK(p.x < -500);                                                   /* pushed away from e1 */
    CHECK(e2[PE_RE_MEMBER_POS_X] - e1[PE_RE_MEMBER_POS_X] >= 2 * rule->half - 2);

    /* One beaten in a fight has left the room: nothing touches it (EM10_S0.C Em10_Dead sets Be_flg 2, which
     * OBA.C Oba_ck_hit passes by), neither her nor another enemy, and nobody stands where it was */
    memset(&run, 0, sizeof run);
    p = (PeReSolidPlayer){.x = 0, .z = 0, .floor = 0, .facing = 3072};
    e1[0] = 1, e1[PE_RE_MEMBER_POS_X] = 300, e1[PE_RE_MEMBER_POS_Y] = 0, e1[PE_RE_MEMBER_POS_Z] = 0;
    e2[0] = 1, e2[PE_RE_MEMBER_POS_X] = 1000, e2[PE_RE_MEMBER_POS_Y] = 0, e2[PE_RE_MEMBER_POS_Z] = 0;   /* in its reach, out of hers */
    run.em_dead[0] = 1;
    CHECK(pe_re_solid_actor_at(&run, rule, NULL, 300, 0, 0, 100, 100) == 0);
    CHECK(pe_re_solid_actors_apart(&run, rule, &p) == 0);
    CHECK(p.x == 0 && p.z == 0);                                         /* she stays where she is */
    CHECK(e1[PE_RE_MEMBER_POS_X] == 300 && e2[PE_RE_MEMBER_POS_X] == 1000);  /* nor does it shove the living */
    CHECK(pe_re_solid_actor_at(&run, rule, NULL, 1000, 0, 0, 100, 100) == 1);   /* the living one still stands there */
    /* beaten and kept lying there by the room (em_prone): its own flags say */
    run.em_prone = 1;
    CHECK(pe_re_solid_actor_at(&run, rule, NULL, 300, 0, 0, 100, 100) == 1);
    e1[0] |= 2;                                                          /* as mr_x_standin sets it: nothing touches it */
    CHECK(pe_re_solid_actor_at(&run, rule, NULL, 300, 0, 0, 100, 100) == 0);

    /* OMA.C Oma_Spl_updown_ck: partner climbs up onto a climbable crate toward floor 1, then down */
    memset(&run, 0, sizeof run), memset(&walls, 0, sizeof walls);
    thing(0, 0x181, 2, 2000, 0, 0);
    int16_t *spl = run.works[1];
    spl[0] = 1, spl[PE_RE_MEMBER_POS_X] = 649, spl[PE_RE_MEMBER_POS_Y] = 0, spl[PE_RE_MEMBER_POS_Z] = 0;
    spl[PE_RE_MEMBER_NFLOOR] = 0, spl[PE_RE_MEMBER_CDIR_Y] = 0;
    PeReSolidClimb to;
    CHECK(pe_re_solid_partner_climb_check(&run, rule, &walls, spl, 1, &to) == 1 && to.floor == 1);
    CHECK(spl[PE_RE_MEMBER_NFLOOR] == 0 && spl[PE_RE_MEMBER_POS_X] == 649);   /* the check alone moves her nowhere */
    CHECK(pe_re_solid_partner_climb_check(&run, rule, &walls, spl, 0, &to) == 0);   /* on her floor already */
    CHECK(pe_re_solid_partner_climb(&run, rule, &walls, spl, 1));
    CHECK(spl[PE_RE_MEMBER_NFLOOR] == 1 && spl[PE_RE_MEMBER_POS_Y] == -1800);
    spl[PE_RE_MEMBER_POS_X] = 2000 + 675;
    CHECK(pe_re_solid_partner_climb_check(&run, rule, &walls, spl, 0, &to) == 2 && to.floor == 0);
    spl[PE_RE_MEMBER_POS_X] = 2000 + 675;
    CHECK(pe_re_solid_partner_climb(&run, rule, &walls, spl, 0));
    CHECK(spl[PE_RE_MEMBER_NFLOOR] == 0 && spl[PE_RE_MEMBER_POS_Y] == 0);

    /* OM.C Om_explosion_set: charred (0x404040) flying-parts burst on object 1 */
    memset(&run, 0, sizeof run), memset(&walls, 0, sizeof walls);
    thing(1, 1, 0, 1000, 0, 0);
    run.works[19][PE_RE_MEMBER_CDIR_Y] = 0x200;
    pe_re_scd_object_explode(&run, 1);
    int frame = -1;
    const PeRePartCommand *b = pe_re_scd_object_bursting(&run, 1, &frame);
    CHECK(b && frame == 0 && b->rgb[0] == 0x40 && b->rgb[1] == 0x40 && b->rgb[2] == 0x40 &&
          b->gravity == -10 && b->heading == 0xA00);
}

int main(void) {
    const PeReGamePack *pack = pe_re_game_pack("re2");
    CHECK(pack && pack->push_rule);
    if (!pack || !pack->push_rule) return 1;
    rule = pack->push_rule(0);
    CHECK(rule->half == 450 && pack->push_rule(1)->half == 350 && pack->push_rule(14)->half == 350);
    test_what_pushes();
    test_her_push();
    test_fall();
    test_climb();
    test_pad();
    test_actors_and_explode();
    printf("re solid %s\n", s_failed ? "FAILED" : "ok");
    return s_failed;
}
