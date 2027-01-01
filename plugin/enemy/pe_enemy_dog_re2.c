/* EM20.C Em20_Move, Em20_Move_run, Em20_Move_walk, Em20_Move_walk2, Em20_Move_back, Em20_Move_escape,
 * Em20_Move_ikaku, Em20_Move_yori, Em20_Move_floorout, Em20_Mv_rush00, Em20_Mv_rush10,
 * Ck_Floor, Rate_speed_up, Rate_speed_down, Set_head_bomb, Set_run_motion. */
#include "pe_enemy_dog_re2.h"

#include <stdlib.h>
#include <string.h>

#include "pe_enemy_larva_re2.h"   /* pe_re2_goto */

enum { RUN_SPEED = 240, GRAVITY = 40, REACH = 4000, CONE = 0x100, STRESS_MOST = 450, STUCK = 16 };

static const int k_prowl[8] = {0x400, 0, -0x200, 0, -0x400, 0, 0x200, 0};
static const int k_turn[8] = {0x20, 0x40, 0x30, 0x40, 0x20, 0x40, 0x30, 0x40};      /* with another dog about */
static const int k_straight[8] = {7, 31, 15, 15, 15, 15, 7, 31};
static const int k_flee[8] = {10, 20, 30, 20, 30, 20, 10, 20};
static const int k_thrown[8] = {0x80, -0xC0, -0x80, 0xC0, -0x100, 0x100, 0x100, -0x100};

static int upto(int v, int by, int most) { return v >= most ? v : v + by > most ? most : v + by; }
static int downto(int v, int by, int least) { return v <= least ? v : v - by < least ? least : v - by; }

static void play(PeRe2Dog *d, PeRe2DogStep *s, int move, int loop) {
    s->clip = d->clip = move, s->from = 0, s->loop = loop;
}
static void go_to(PeRe2Dog *d, int does) { d->does = does, d->at = 0; }

void pe_re2_dog_begin(PeRe2Dog *d, unsigned type, int (*rnd)(void)) {
    memset(d, 0, sizeof *d);
    d->does = (type & 0x7F) == 2 ? PE_RE2_DOG_RUNS : PE_RE2_DOG_PROWLS;
    d->off_x = k_prowl[rnd() & 7], d->off_z = k_prowl[rnd() & 7];
}

/* The running clip that goes with a turn */
static void run_clip(PeRe2Dog *d, PeRe2DogStep *s, int turn) {
    const int move = turn > 0 ? PE_RE2_DOG_RUN_TO : turn < 0 ? PE_RE2_DOG_RUN_FRO : PE_RE2_DOG_RUN;
    if (d->clip != move) play(d, s, move, 1);
}

static void prowl(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s) {
    if (!d->at) {
        d->at = 1, d->spd = 30, d->timer = 0;
        play(d, s, PE_RE2_DOG_WALK, 1);
    }
    s->turn = pe_re2_goto(v->prowl_bearing, 0x10);
    s->ahead = d->spd;
    const int faces = !pe_re2_goto(v->bearing - s->turn, 0x80);
    if (v->dist < 3000) {
        d->timer += v->runs ? 21 : 1;
        if (faces && v->dist > 600 && (v->can_bite || v->waits)) go_to(d, v->can_bite ? PE_RE2_DOG_LEAPS : PE_RE2_DOG_THREATENS);
    } else {
        if (d->timer) d->timer--;
        if (faces && v->runs) d->timer += 20;
    }
    if (d->does == PE_RE2_DOG_PROWLS && (d->timer > 64 || v->fires || v->alarm)) go_to(d, PE_RE2_DOG_RUNS), d->timer = 0;
}

static void run(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s, int (*rnd)(void)) {
    if (!d->at) {
        d->at = 1;
        play(d, s, PE_RE2_DOG_RUN, 1);
        d->turn = v->others ? k_turn[rnd() & 7] : 0x60;
        return;
    }
    d->spd = upto(d->spd, 40, RUN_SPEED);
    if (!d->straight) {
        s->turn = pe_re2_goto(v->way_bearing, d->turn);
        if (d->stuck >= STUCK && !s->turn) s->turn = d->turn;
    } else if (!--d->straight || v->walled) {
        d->straight = 0;
    }
    s->ahead = d->spd;
    run_clip(d, s, s->turn);
    /* Atck_range_ck: within reach and cone, leap to bite or flee/spin when stressed */
    if (v->dist < REACH) {
        const int faces = !pe_re2_goto(v->bearing - s->turn, CONE);
        const int behind = ((v->her_facing - s->turn + 0x400) & 0xFFF) < 0x800;
        if (faces && v->can_bite && !(v->life < 21 && behind && d->stress < 600)) {
            go_to(d, PE_RE2_DOG_LEAPS);
            return;
        }
        if (faces && v->waits) {
            d->stress -= 300;         /* (running off adds that much, and this isn't her doing) */
            go_to(d, PE_RE2_DOG_FLEES);
            return;
        }
        d->stress += 10;
        if (faces && v->can_bite) {   /* she is nearly done, and turned from it: it leaves her a while */
            go_to(d, PE_RE2_DOG_FLEES);
            return;
        }
        if (faces) d->spins = 1;
    }
    if (d->stress > STRESS_MOST) {
        if (v->life > 20) d->stress = 0;
        d->spins = 1;
    }
    if (d->spins) d->spins = 0, d->turned = 0, d->slow = 1, go_to(d, PE_RE2_DOG_WHEELS);
}

/* It slides on the way it was going as it comes round to her */
static void wheel(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s) {
    const int turn = pe_re2_goto(v->way_bearing, 0x60);
    s->turn = turn, s->ahead = d->spd, s->along = -d->turned - turn;
    run_clip(d, s, turn);
    if (d->slow) {
        d->spd = downto(d->spd, 6, 10);
        if (d->spd < 11) d->slow = 0;
    } else {
        d->spd = upto(d->spd, 6, RUN_SPEED);
    }
    d->turned += turn;
    if (abs(d->turned) >= 0x800 || !turn) d->does = PE_RE2_DOG_RUNS, d->at = 1;
}

enum { LEAP_STARTS, LEAP_GATHERS, LEAP_RISES, LEAP_FALLS, LEAP_LANDS, LEAP_RECOILS, LEAP_RECOILED };

/* A frame of flight; 1 as it meets the floor */
static int falls(PeRe2Dog *d) {
    d->rise -= d->spd_y;
    d->spd_y += GRAVITY;
    if (d->rise > 0) return 0;
    d->rise = 0, d->airborne = 0;
    return 1;
}

/* Em20_Move_atck, Em20_Move_jumpin, Jump_set, Em20_Mv_jump10, Em20_Mv_jump20, Dog_rot_neck:
 * leap takeoff (0x41, -0x118, timer 8), rising bite check (700/1000), fall and land. */
static void leap(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s, int (*rnd)(void)) {
    switch (d->at) {
    case LEAP_STARTS:
        s->turn = d->clip == PE_RE2_DOG_RUN_TO ? -0x20 : d->clip == PE_RE2_DOG_RUN_FRO ? 0x20 : 0;
        d->at = LEAP_GATHERS, d->spd = 0x41, d->spd_y = -0x118, d->timer = 8, d->bitten = 0;
        s->leaps = 1;
        play(d, s, PE_RE2_DOG_LEAP, 0);
        /* fall through */
    case LEAP_GATHERS:
        s->ahead = d->spd;
        if (!--d->timer) d->at = LEAP_RISES, d->spd = 0x118, d->airborne = 1, s->sound = 3;
        return;
    case LEAP_RISES:
        s->ahead = d->spd;
        falls(d);
        if (!d->bitten && v->can_bite && v->head_dist < (v->life < 21 ? 700 : 1000)) {
            const int behind = ((v->her_facing + 0x400) & 0xFFF) < 0x800;
            d->stress = 0;
            if (v->life <= PE_RE2_DOG_DAMAGE && !behind && !v->partner) {
                d->bitten = -1, d->spd = 0, s->bites = 2;
                return;
            }
            d->bitten = 1, d->at = LEAP_RECOILS, s->bites = 1;
            return;
        }
        if (d->spd_y < 0) return;
        d->at = LEAP_FALLS;
        d->stress += 20;
        play(d, s, PE_RE2_DOG_LAND, 0);
        return;
    case LEAP_FALLS:
        s->ahead = d->spd;
        if (v->count >= 8) s->freeze = 8;
        if (falls(d)) d->at = LEAP_LANDS, s->sound = 10;
        return;
    case LEAP_LANDS:
        s->ahead = d->spd;
        d->spd = downto(d->spd, 0x40, RUN_SPEED);
        if (v->clip_done) d->straight = 0, go_to(d, PE_RE2_DOG_RUNS);
        return;
    case LEAP_RECOILS:                                   /* thrown back off her, coming half round */
        if (d->bitten == 1) d->bitten = 2, d->spd >>= 2, d->turned = 0, play(d, s, PE_RE2_DOG_RECOIL, 0);
        s->ahead = d->spd, s->along = 0x800;
        if (v->count > 16) s->freeze = 16, d->spd = 0;
        if (falls(d)) d->at = LEAP_RECOILED, s->freeze = -1, s->sound = 10;
        break;
    default:
        if (v->clip_done) d->straight = k_straight[rnd() & 7], go_to(d, PE_RE2_DOG_RUNS);
    }
    if (d->turned < 0x800) s->turn = 0x80, s->along -= 0x80, d->turned += 0x80;   /* the turn is after its step */
}

static void threaten(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s) {
    if (!d->at) d->at = 1, play(d, s, PE_RE2_DOG_SNARL, 0);
    else if (v->clip_done) {
        if (d->clip == PE_RE2_DOG_SNARL) play(d, s, PE_RE2_DOG_BARK, 0), s->sound = 4;
        else go_to(d, PE_RE2_DOG_RUNS);
    }
}

static void back_off(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s) {
    const int count = d->at ? v->count : 0;
    if (!d->at) d->at = 1, d->spd = 50, play(d, s, PE_RE2_DOG_BACK, 0);
    if (count < 15) {
        if (count >= 8) d->spd = downto(d->spd, 32, 30);
        s->turn = pe_re2_goto(v->bearing, 0x40);
        s->ahead = d->spd, s->along = 0x800 - s->turn;   /* it steps back first */
    }
    if (count && v->clip_done) go_to(d, PE_RE2_DOG_RUNS);
}

static void flee(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s, int (*rnd)(void)) {
    if (!d->at) d->at = 1, d->timer = k_flee[rnd() & 7] + 30, d->stress += 300, s->flees = 1;
    else s->turn = pe_re2_goto(v->goal_bearing, d->turn);
    s->ahead = d->spd;
    if (!--d->timer) d->straight = 0, go_to(d, PE_RE2_DOG_RUNS);
    run_clip(d, s, s->turn);
}

enum { HURT_FLIES = 1, HURT_SLIDES, HURT_LIES, HURT_RISES, HURT_LANDS };

enum { BOWGUN = 12, SUB_MACHINE_GUN = 15, GATLING_GUN = 18 };   /* RE2's weapons */
static void struck(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s, int (*rnd)(void)) {
    s->sound = 1;
    if (d->does == PE_RE2_DOG_IS_HURT && d->downed) {      /* hit again before it was on its feet (Em20_Dmg_combo) */
        d->away = v->her_facing + k_thrown[rnd() & 7];     /* (Em20_Dmg_nml00: this hit's way, whichever it was) */
        if (v->weapon == SUB_MACHINE_GUN || v->weapon == GATLING_GUN) s->spurts = 3;
        if (d->at == HURT_FLIES) {                         /* Em20_Dmg_combo10: a step more, near that way */
            s->ahead = d->spd, s->along = d->away + (rnd() << 1) - 0x100;
            s->turn = (rnd() & 0xFF) - 0x80, s->along -= s->turn;
            return;
        }
        if (d->at == HURT_SLIDES) { s->turn = (rnd() & 0xFF) - 0x80; return; }
        d->at = HURT_LIES;
        if (v->weapon != BOWGUN) {                         /* Em20_Dmg_combo30: a bolt doesn't move it */
            s->turn = (rnd() & 0xFF) - 0x80;
            s->ahead = 40, s->along = d->away - s->turn;
        }
        if (d->downed < 3) d->downed = 3, play(d, s, PE_RE2_DOG_LIES, 0);
        return;
    }
    d->does = PE_RE2_DOG_IS_HURT, d->downed = 1;
    d->away = v->her_facing + k_thrown[rnd() & 7];
    if (d->airborne) d->at = HURT_FLIES, d->spd >>= 1;
    else d->at = HURT_SLIDES, d->spd = RUN_SPEED;
    play(d, s, PE_RE2_DOG_HURT, 0);
}

static void is_hurt(PeRe2Dog *d, const PeRe2DogView *v, PeRe2DogStep *s, int (*rnd)(void)) {
    switch (d->at) {
    case HURT_FLIES:
        s->ahead = d->spd, s->along = d->away;
        if (v->count >= 3) s->freeze = 3;
        if (!falls(d)) return;
        d->spd = 0, s->freeze = -1;
        if (0x404 >> (rnd() & 0xF) & 1 && d->downed < 2) {   /* it lands on its feet */
            d->at = HURT_LANDS, s->sound = 10;
            play(d, s, PE_RE2_DOG_RECOIL, 0), s->from = 15;
        } else {
            d->at = HURT_SLIDES, s->sound = 11;
        }
        return;
    case HURT_SLIDES:
        s->ahead = d->spd, s->along = d->away;
        d->spd = downto(d->spd, 10, 0);
        if (v->clip_done) d->at = HURT_LIES, d->downed = 2, play(d, s, PE_RE2_DOG_LIES, 0);
        return;
    case HURT_LIES:
        if (v->clip_done && !v->kept_down) d->at = HURT_RISES, d->downed = 2, play(d, s, PE_RE2_DOG_UP, 0);
        return;
    case HURT_RISES:
        if (!v->clip_done) return;
        d->downed = 0;
        go_to(d, pe_re2_goto(v->bearing, 0x200) ? PE_RE2_DOG_BACKS_OFF : PE_RE2_DOG_THREATENS);
        return;
    default:
        if (v->clip_done) d->downed = 0, go_to(d, PE_RE2_DOG_RUNS);
    }
}

void pe_re2_dog_bit(PeRe2Dog *d, int rise, int spd, int spd_y) {
    d->does = PE_RE2_DOG_LEAPS, d->at = LEAP_RECOILS, d->bitten = 1, d->airborne = 1, d->clip = PE_RE2_DOG_LEAP;
    d->rise = rise, d->spd = spd, d->spd_y = spd_y;
}

PeRe2DogStep pe_re2_dog_step(PeRe2Dog *d, const PeRe2DogView *v, int (*rnd)(void)) {
    PeRe2DogStep s = {.clip = -1, .freeze = -1, .sound = -1};
    d->stuck = v->still ? d->stuck + 1 : 0;
    if (v->hit) {
        struck(d, v, &s, rnd);
        return s;
    }
    switch (d->does) {
    case PE_RE2_DOG_PROWLS: prowl(d, v, &s); break;
    case PE_RE2_DOG_RUNS: run(d, v, &s, rnd); break;
    case PE_RE2_DOG_WHEELS: wheel(d, v, &s); break;
    case PE_RE2_DOG_LEAPS: leap(d, v, &s, rnd); break;
    case PE_RE2_DOG_THREATENS: threaten(d, v, &s); break;
    case PE_RE2_DOG_BACKS_OFF: back_off(d, v, &s); break;
    case PE_RE2_DOG_FLEES: flee(d, v, &s, rnd); break;
    default: is_hurt(d, v, &s, rnd);
    }
    return s;
}

/* Em20_Mv_critical00 and 10: it hangs at her throat for 12 frames, then drops */
int pe_re2_dog_kill_step(PeRe2Dog *d, int age, int clip_done, PeRe2DogStep *out) {
    *out = (PeRe2DogStep){.clip = -1, .freeze = -1, .sound = -1};
    if (age == 0) {
        d->at = 0, d->spd_y = 0;
        play(d, out, PE_RE2_DOG_KILL, 0);
        return 1;
    }
    if (age >= 12 && d->rise > 0) falls(d);
    if (!clip_done) return 1;
    if (++d->at > 3) return 0;
    play(d, out, PE_RE2_DOG_KILL + (d->at < 2 ? d->at : 2), 0);
    return 1;
}

PeRe2DogStep pe_re2_dog_gather_step(PeRe2Dog *d, const PeRe2DogView *v, int touches, int (*rnd)(void)) {
    PeRe2DogStep s = {.clip = -1, .freeze = -1, .sound = -1};
    if (d->does != PE_RE2_DOG_GATHERS) {
        go_to(d, PE_RE2_DOG_GATHERS);
        play(d, &s, PE_RE2_DOG_WALK, 1);
        s.from = rnd() & 0x3F;
    }
    if (d->at) return s;
    s.turn = pe_re2_goto(v->way_bearing, 0x10), s.ahead = 30;
    if (touches || (v->dist < 2500 && !pe_re2_goto(v->bearing - s.turn, 0x100))) {
        d->at = 1;
        play(d, &s, PE_RE2_DOG_STAND, 1);
    }
    return s;
}

PeRe2DogStep pe_re2_dog_eat_step(PeRe2Dog *d, int (*rnd)(void)) {
    PeRe2DogStep s = {.clip = -1, .freeze = -1, .sound = -1};
    if (d->does != PE_RE2_DOG_EATS) {
        go_to(d, PE_RE2_DOG_EATS);
        play(d, &s, PE_RE2_DOG_EAT, 1);
        s.from = rnd() & 0x3F;
    }
    return s;
}
