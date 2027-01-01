/* A following partner's climb onto a crate and drop off it (pe_re_partner_climb.h): squaring up, the frames she is held
 * and lifted at, the fall and the landing, by the RE2 pack's numbers (SPL_AUTO.C Aida_mv08, Aida_mv09). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_pack.h"
#include "pe_re_partner_climb.h"
#include "pe_re_scd.h"

static int s_failed;
#define CHECK(expr) do { if (!(expr)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); s_failed = 1; } } while (0)

/* Runs her climb until it ends as a clip of `frames` frames would play: the frame she shows is the one the last clip
 * started at, plus one a frame. Records the frame (of all of it) she is held from and to, and lifted at. */
typedef struct { int steps, held_from, held_to, lift, fell, land_clip; int32_t lowest; } Run;
static Run climb(PeRePartnerClimb *c, const PeRePartnerClimbRule *r, PeRePartnerClimbBody *b, unsigned frames) {
    Run out = {0, -1, -1, -1, -1, -1, b->y};
    unsigned frame = 0;
    int floor = b->floor;
    for (int i = 0; i < 1000; i++) {
        PeRePartnerClimbClip clip;
        const uint8_t part = c->part;
        const int on = pe_re_partner_climb_step(c, r, b, frame, frames, &clip);
        if (clip.start) frame = clip.from;
        if (clip.start && part == PE_RE_PCLIMB_LAND) out.land_clip = clip.move;
        if (c->held && out.held_from < 0) out.held_from = i;
        if (!c->held && out.held_from >= 0 && out.held_to < 0) out.held_to = i;
        if (b->floor != floor && out.lift < 0 && !c->down) out.lift = (int)frame;
        if (part == PE_RE_PCLIMB_FALL && out.fell < 0) out.fell = i;
        floor = b->floor;
        if (b->y > out.lowest) out.lowest = b->y;
        if (!on) { out.steps = i; return out; }
        frame++;
    }
    out.steps = -1;
    return out;
}

int main(void) {
    const PeReGamePack *pack = pe_re_game_pack("re2");
    CHECK(pack && pack->partner_climb);
    const PeRePartnerClimbRule *ada = pack->partner_climb(0x41), *sherry = pack->partner_climb(0x45);
    CHECK(ada && sherry && ada != sherry);
    CHECK(pack->partner_climb(0x20) == NULL);

    /* Aida_mv08's turn: a quarter of the way to the nearest quarter turn a frame, square once under 32 from it */
    int d = 100, n = 0;
    while (!pe_re_partner_climb_square(&d) && n < 40) n++;
    CHECK(d == 0 && n < 40);
    d = 1000, n = 0;
    while (!pe_re_partner_climb_square(&d) && n < 40) n++;
    CHECK(d == 1024 && n < 40);
    d = 2048;
    CHECK(pe_re_partner_climb_square(&d) && d == 2048);

    /* Up: Ada squares up (facing already square: one frame), plays the room's move 6; held from its frame 0x11, a floor
     * up and 800 ahead at 0x1D, free again at 49 */
    PeRePartnerClimb c;
    pe_re_partner_climb_start(&c, 0, 0);
    PeRePartnerClimbBody b = {.x = 1000, .z = 0, .y = 0, .dir = 0, .floor = 0};
    PeRePartnerClimbClip clip;
    CHECK(pe_re_partner_climb_step(&c, ada, &b, 0, 0, &clip) && clip.start && clip.bank == PE_RE_CLIP_SUB0 &&
          clip.move == 0 && clip.loop);
    CHECK(c.part == PE_RE_PCLIMB_UP);
    Run r = climb(&c, ada, &b, 70);
    CHECK(r.steps > 0 && !c.part && !c.held);
    CHECK(r.lift == 0x1D && r.held_from == 0x11 && r.held_to == 49);
    CHECK(b.floor == 1 && b.y == -1800 && fabs(b.x - 1800) < 0.01 && fabs(b.z) < 0.01);

    /* Facing +z (1024): the step ahead is -z */
    pe_re_partner_climb_start(&c, 0, 0);
    b = (PeRePartnerClimbBody){.x = 0, .z = 0, .y = 0, .dir = 1030, .floor = 0};
    r = climb(&c, ada, &b, 70);
    CHECK(b.dir == 1024 && fabs(b.z + 800) < 0.01 && fabs(b.x) < 0.01 && b.floor == 1);

    /* A move shorter than where she lets go, or one of no known length, still takes her up and lets her go */
    pe_re_partner_climb_start(&c, 0, 0);
    b = (PeRePartnerClimbBody){.dir = 0};
    r = climb(&c, ada, &b, 20);
    CHECK(r.steps > 0 && b.floor == 1 && !c.held);
    pe_re_partner_climb_start(&c, 0, 0);
    b = (PeRePartnerClimbBody){.dir = 0};
    r = climb(&c, ada, &b, 0);
    CHECK(r.steps > 0 && b.floor == 1 && !c.held);

    /* Sherry climbs slower: lifted at 99, free at 119, 600 ahead */
    pe_re_partner_climb_start(&c, 0, 0);
    b = (PeRePartnerClimbBody){.dir = 0};
    r = climb(&c, sherry, &b, 140);
    CHECK(r.lift == 99 && r.held_to - r.held_from == 119 - 0x11 && fabs(b.x - 600) < 0.01 && b.floor == 1);

    /* Down from floor 1 to the floor: move 7 until its frame 0x0E, then at once 1000 ahead and 550 down, falling
     * 5*30, 6*30... a frame; she lands on the ground with move 9 from its frame 4, held only while she falls */
    pe_re_partner_climb_start(&c, 1, 0);
    b = (PeRePartnerClimbBody){.x = 0, .z = 0, .y = -1800, .dir = 0, .floor = 1};
    r = climb(&c, ada, &b, 30);
    CHECK(r.steps > 0 && !c.part && !c.held);
    CHECK(b.y == 0 && b.floor == 0 && fabs(b.x - 1000) < 0.01);
    CHECK(r.fell == 1 + 0x0E);                  /* a frame squaring, then 0x0E of move 7 */
    CHECK(r.land_clip == 9 && r.lowest == 0);    /* the fall never takes her under the ground */
    CHECK(r.held_from == r.fell && r.held_to > r.held_from);

    /* The fall frame by frame: -1800 + 550 + 150 = -1100, + 180 = -920, ... landing once within 300 of the ground */
    pe_re_partner_climb_start(&c, 1, 0);
    c.part = PE_RE_PCLIMB_FALL;
    b = (PeRePartnerClimbBody){.y = -1800, .floor = 1};
    pe_re_partner_climb_step(&c, ada, &b, 0, 0, &clip);
    CHECK(clip.start && clip.move == 8 && clip.loop && c.held && b.y == -1100 && b.floor == 0);
    pe_re_partner_climb_step(&c, ada, &b, 1, 0, &clip);
    CHECK(!clip.start && b.y == -920 && c.part == PE_RE_PCLIMB_FALL);
    int steps = 0;
    while (c.part == PE_RE_PCLIMB_FALL && steps++ < 20) pe_re_partner_climb_step(&c, ada, &b, 0, 0, &clip);
    CHECK(c.part == PE_RE_PCLIMB_LAND && b.y > -300);
    pe_re_partner_climb_step(&c, ada, &b, 0, 0, &clip);
    CHECK(clip.start && clip.move == 9 && clip.from == 4 && b.y == 0 && !c.held);

    /* Not climbing, or no rule: nothing moves */
    memset(&c, 0, sizeof c);
    b = (PeRePartnerClimbBody){.x = 5, .y = -1800, .floor = 1};
    CHECK(!pe_re_partner_climb_step(&c, ada, &b, 0, 0, &clip) && b.x == 5 && b.y == -1800 && !clip.start);
    pe_re_partner_climb_start(&c, 0, 0);
    CHECK(!pe_re_partner_climb_step(&c, NULL, &b, 0, 0, &clip) && !c.part);

    /* The run's partner: while she is held she can't be hurt, and setting her anew ends her climb */
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    CHECK(!pe_re_scd_partner_climb(&run, ada, 0, 0));                  /* no partner */
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, 3, 1);                     /* STAT_SUB_PLAYER */
    flags.work[PE_RE_WORK_SPL_LIFE] = 40;
    flags.work[PE_RE_WORK_SPL_STATE] = (int16_t)0x8000;
    run.works[1][0] = 1, run.works[1][PE_RE_MEMBER_ROUTINE0] = 1;
    run.pl_motion[1] = (PeReSceneMotion){.active = 1, .routine = 1};
    CHECK(pe_re_scd_partner_climb(&run, ada, 0, 0));
    CHECK(run.partner_climb.part == PE_RE_PCLIMB_SQUARE && run.partner_climb_rule == ada);
    CHECK(!pe_re_scd_partner_climb(&run, ada, 1, 0));                  /* not twice */
    CHECK(!pe_re_scd_partner_held(&run));
    run.partner_climb.held = 1;
    CHECK(pe_re_scd_partner_held(&run));
    CHECK(pe_re_scd_partner_hurt(&run, &flags, 15, 0, 0) == 0 && pe_re_scd_partner_life(&flags) == 40);
    run.partner_climb.held = 0;                                        /* a blow while she isn't held ends the climb */
    CHECK(pe_re_scd_partner_hurt(&run, &flags, 15, 0, 0) == 1 && !run.partner_climb.part);

    /* Her follow plays the climb: a floor up and 800 ahead once it has played out, standing again after */
    memset(&run, 0, sizeof run);
    flags.work[PE_RE_WORK_SPL_LIFE] = 40;
    run.works[1][0] = 1, run.works[1][PE_RE_MEMBER_ROUTINE0] = 1, run.works[1][PE_RE_MEMBER_POS_X] = 1000;
    run.pl_motion[1] = (PeReSceneMotion){.active = 1, .routine = 1};
    CHECK(pe_re_scd_partner_climb(&run, ada, 0, 0));
    double dx = 0, dz = 0;
    int frames = 0;
    while (run.partner_climb.part && frames++ < 400) {
        pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz);
        pe_re_scd_partner_animate(&run);
    }
    CHECK(!run.partner_climb.part && frames < 400);
    CHECK(run.works[1][PE_RE_MEMBER_NFLOOR] == 1 && run.works[1][PE_RE_MEMBER_POS_Y] == -1800);
    CHECK(run.works[1][PE_RE_MEMBER_POS_X] == 1800);

    if (!s_failed) printf("re-partner-climb: ok\n");
    return s_failed;
}
