/* Kneeling and dropping (pe_re_player_move.h). RE2's are PLAYER.C pl_mv06 and pl_mv09. */
#include "pe_re_player_move.h"
#include "pe_re_walls.h"
#include <math.h>
#include <string.h>

enum { STANDS, DOWN, TAKES, UP };

int pe_re_kneel_start(PeReKneel *k, int frames) {
    if (k->step != STANDS || frames <= 0) return 0;
    *k = (PeReKneel){.step = DOWN, .frames = (uint16_t)frames};
    return 1;
}

int pe_re_kneel_frame(PeReKneel *k, int waits) {
    switch (k->step) {
    case DOWN:
        if (++k->frame < k->frames) return 0;
        k->step = TAKES, k->frame = (uint16_t)(k->frames - 1);
        return 1;
    case TAKES:
        if (!waits) k->step = UP, k->frame = 0;
        return 0;
    case UP:
        if (++k->frame >= k->frames) *k = (PeReKneel){0};
        return 0;
    default: return 0;
    }
}

int pe_re_kneel_clip(const PeReKneel *k, unsigned *frame, int *reverse) {
    if (k->step == STANDS) return 0;
    *frame = k->frame, *reverse = k->step == UP;
    return 1;
}

int pe_re_drop_at(const PeRePlayerMoveRule *rule, int n) {
    int down = rule->drop_first;
    for (int i = 0; i <= n; i++) down += (rule->drop_from + i) * rule->drop_add;
    return down;
}

int pe_re_drop_frames(const PeRePlayerMoveRule *rule, int down) {
    int n = 0;
    while (n < 600 && pe_re_drop_at(rule, n) <= down - rule->drop_near) n++;
    return n + 1;
}

/* PLAYER.C pl_mv07: multi-floor ladder/stairs climb using room moves pl_mv07_mot[2] = {0, 3}. `floors` 0: the
 * start, then the finish (stairs of two floor levels, Aida_mv07's Timer1 reaching 0 after the start). */
int pe_re_floor_climb_start(PeReFloorClimb *c, int down, int floors) {
    static const uint8_t k_mot[2] = {0, 3};
    if (!c || c->active || floors < 0 || floors > 255) return 0;
    const int d = down != 0;
    *c = (PeReFloorClimb){.active = 1, .down = (uint8_t)d, .floors_left = (uint8_t)floors, .move = k_mot[d]};
    return 1;
}

int pe_re_floor_climb_step(PeReFloorClimb *c, int move_frames, unsigned *out_move, unsigned *out_frame) {
    if (!c || !c->active || move_frames <= 0) return 0;
    if (out_move) *out_move = c->move;
    if (out_frame) *out_frame = c->frame;
    if (++c->frame < (uint16_t)move_frames) return 0;
    c->frame = 0;
    const uint8_t base = c->down ? 3 : 0;
    if (c->active == 1) {
        if (c->floors_left) c->active = 2, c->move = (uint8_t)(base + 1);
        else c->active = 3, c->move = (uint8_t)(base + 2);
        return 0;
    }
    if (c->active == 2) {
        if (--c->floors_left == 0) c->active = 3, c->move = (uint8_t)(base + 2);
        return 1;
    }
    *c = (PeReFloorClimb){0};
    return 2;
}

/* ---- the scripted walk over stairs ---- */

/* SCA.C Sca_hit_stairs: stairs run along x, or along z (Type bit 5); bit 4 says which end is their top */
int pe_re_stairs_meet(const PeRePlayerMoveRule *rule, const PeRe2Collider *c, int x, int z, PeReStairs *out) {
    if (!rule || !c || !out || !rule->stairs_shape || c->shape != rule->stairs_shape || rule->stairs_level <= 0) return 0;
    const unsigned flags = c->type >> 4;
    const int along_z = (flags & 2) != 0, top_near = (flags & 1) == 0;
    const int across = along_z ? x : z, along = along_z ? z : x;
    const int a0 = along_z ? c->x0 : c->z0, a_len = along_z ? c->x1 - c->x0 : c->z1 - c->z0;   /* across them */
    const int l0 = along_z ? c->z0 : c->x0, l_len = along_z ? c->z1 - c->z0 : c->x1 - c->x0;   /* along them */
    /* the game's unsigned compares: inside the sides, and not too far beyond either end */
    if ((uint32_t)(across - rule->stairs_side - a0) > (uint32_t)(a_len - 2 * rule->stairs_side)) return 0;
    if ((uint32_t)(along + rule->stairs_reach - l0) > (uint32_t)(l_len + 2 * rule->stairs_reach)) return 0;
    int low, high;
    pe_re_walls_heights(c, &low, &high);
    const int rise = (high - low) / -rule->stairs_level;
    if (rise <= 0) return 0;
    const int near = along - l0 < l_len / 2;               /* she met their near end (the lower x or z) */
    const int start = near ? l0 - rule->stairs_r : l0 + l_len + rule->stairs_r;
    const int end = near ? l0 + l_len + rule->stairs_r : l0 - rule->stairs_r;
    const int down = near ? !top_near : top_near;          /* the far end is the top: she goes up */
    const int top = low - rise * rule->stairs_level;
    *out = (PeReStairs){.step = 1, .down = (uint8_t)down, .rise = rise,
                        .facing = (int16_t)(along_z ? (near ? 0xC00 : 0x400) : (near ? 0 : 0x800)),
                        .from_x = along_z ? x : start, .from_z = along_z ? start : z, .from_y = down ? top : low,
                        .to_x = along_z ? x : end, .to_z = along_z ? end : z, .to_y = down ? low : top};
    out->x = out->from_x, out->y = out->from_y, out->z = out->from_z;
    return 1;
}

/* A step in the model's frame, turned by a facing into the room (0 faces +x, 0x400 -z) */
static void stairs_turned(int facing, int dx, int dz, int *ox, int *oz) {
    const double a = facing * (acos(-1.0) / 2048.0), c = cos(a), s = sin(a);
    *ox = (int)lround(c * dx + s * dz), *oz = (int)lround(c * dz - s * dx);
}

int pe_re_stairs_frame(const PeRePlayerMoveRule *rule, PeReStairs *st, int *facing, int frames, const int16_t travel[3],
                       unsigned *move, unsigned *frame) {
    if (!rule || !st || !st->step || !facing) return 0;
    if (st->step == 1) {                                   /* Aida_mv07 1: round to face along them (Goto01) */
        const int d = ((st->facing - *facing) % 4096 + 4096 + 2048) % 4096 - 2048;
        const int by = d > rule->stairs_turn ? rule->stairs_turn : d < -rule->stairs_turn ? -rule->stairs_turn : d;
        *facing += by;
        const int left = d - by;
        if (left > rule->stairs_near || left < -rule->stairs_near) return 1;
        *facing += left;                                   /* near enough: she faces them, and climbs */
        st->step = 2;
        pe_re_floor_climb_start(&st->climb, st->down, st->rise > 2 ? st->rise - 2 : 0);
        return 1;
    }
    if (frames <= 0) frames = 1;
    const unsigned at_frame = st->climb.frame, was_move = st->climb.move;
    const int parts = 2 + (st->rise > 2 ? st->rise - 2 : 0);
    if (at_frame == 0) st->travel_was[0] = st->travel_was[1] = st->travel_was[2] = 0;
    unsigned m = 0, f = 0;
    const int r = pe_re_floor_climb_step(&st->climb, frames, &m, &f);
    st->shown_move = (uint8_t)m, st->shown_frame = (uint16_t)f;
    if (move) *move = m;
    if (frame) *frame = f;
    if (travel) {                                          /* Spd_get, Add_speedXYZ */
        int dx, dz;
        stairs_turned(*facing, travel[0] - st->travel_was[0], travel[2] - st->travel_was[2], &dx, &dz);
        st->x += dx, st->z += dz, st->y += travel[1] - st->travel_was[1];
        memcpy(st->travel_was, travel, sizeof st->travel_was);
        st->travelled = 1;
    } else {                                               /* no travel known: evenly over the climb's moves */
        const double done = (st->part + (double)(at_frame + 1) / frames) / parts;
        st->x = st->from_x + (int)lround((st->to_x - st->from_x) * done);
        st->z = st->from_z + (int)lround((st->to_z - st->from_z) * done);
        st->y = st->from_y + (int)lround((st->to_y - st->from_y) * done);
    }
    if (st->climb.move != was_move || r == 1) st->part++;
    if (r != 2) return 2;
    st->y = st->to_y;                                      /* she stands at the other end's floor */
    if (!st->travelled) st->x = st->to_x, st->z = st->to_z;
    st->step = 0;
    return 3;
}
