#include "pe_enemy_perch.h"
#include <string.h>

enum { SOUND_ALERT_FRAMES = 150 };

void pe_enemy_perch_init(PePerchState *st, const PePerchProfile *prof) {
    if (!st) return;
    memset(st, 0, sizeof *st);
    st->phase = PE_PERCH_GROUND;
    st->surface = PE_SURFACE_FLOOR;
    st->hop_dir = 1;
    if (prof) {
        st->timer = (uint16_t)(prof->rest_frames / 2);
        st->heard_frames = prof->sound_hunter ? SOUND_ALERT_FRAMES / 2 : 0;
    }
}

static void begin_drop(PePerchState *st, PePerchOut *out) {
    st->phase = PE_PERCH_DROP;
    st->vel_y = 0;
    st->timer = 0;
    out->events |= PE_PERCH_EVT_DROPPING;
}

int pe_enemy_perch_step(const PePerchProfile *prof, PePerchState *st, int dist, int base_speed, int loud, int hurt,
                        int ready, unsigned roll100, PePerchOut *out) {
    if (!out) return 0;
    memset(out, 0, sizeof *out);
    out->walk_speed_pct = 100;
    if (!prof || !st) return 0;

    if (prof->sound_hunter) {
        if (loud || hurt || dist <= prof->close_sense) st->heard_frames = SOUND_ALERT_FRAMES;
        else if (st->heard_frames > 0) st->heard_frames--;
        if (!st->heard_frames) {
            out->walk_speed_pct = 50;
            out->suppress_leap = 1;
        }
    }

    switch (st->phase) {
    case PE_PERCH_GROUND:
        if (st->timer > 0) st->timer--;
        if (ready && !st->timer && prof->perch_lift > 0 && (!prof->sound_hunter || st->heard_frames > 0) &&
            (roll100 % 100u) < prof->climb_chance_pct) {
            st->phase = PE_PERCH_CLIMB;
            st->surface = prof->surface;
            st->lift = 0;
            st->vel_y = 0;
            st->hops_left = prof->ledge_hops;
            st->drip_timer = prof->drip_every ? (uint16_t)(prof->drip_every / 2) : 0;
            out->events |= PE_PERCH_EVT_CLIMBED;
            out->lift = st->lift;
            return 1;
        }
        out->lift = 0;
        return 0;

    case PE_PERCH_CLIMB: {
        const int step = prof->climb_speed > 0 ? prof->climb_speed : 80;
        int next = (int)st->lift + step;
        if (next >= prof->perch_lift) {
            st->lift = prof->perch_lift;
            st->phase = PE_PERCH_HOLD;
            st->timer = prof->perch_frames ? prof->perch_frames : 120;
        } else {
            st->lift = (int16_t)next;
        }
        out->lift = st->lift;
        return 1;
    }

    case PE_PERCH_HOLD:
        if (hurt && prof->drop_on_hurt) {
            begin_drop(st, out);
            out->lift = st->lift;
            return 1;
        }
        if (prof->patrol_speed_pct > 0 && base_speed > 0 && dist > 600) {
            int mv = (base_speed * (int)prof->patrol_speed_pct) / 100;
            if (prof->sound_hunter && !st->heard_frames) mv /= 2;
            if (mv > dist - 400) mv = dist - 400;
            if (mv > 0) out->move_fwd = (int16_t)mv;
        }
        if (prof->drip_reach > 0 && prof->drip_every > 0) {
            if (st->drip_timer > 0) st->drip_timer--;
            if (!st->drip_timer && dist <= prof->drip_reach) {
                out->events |= PE_PERCH_EVT_DRIP;
                st->drip_timer = prof->drip_every;
            }
        }
        if (st->timer > 0) st->timer--;
        /* Ledge-to-ledge hop partway through hold, or drop-pounce when in reach / timer expires */
        if (prof->surface == PE_SURFACE_LEDGE && st->hops_left > 0 && st->timer == prof->perch_frames / 2) {
            st->hops_left--;
            st->hop_dir = (int8_t)-st->hop_dir;
            st->phase = PE_PERCH_LEAP_LEDGE;
            st->timer = prof->ledge_hop_frames ? prof->ledge_hop_frames : 20;
            out->events |= PE_PERCH_EVT_HOPPED;
            out->lift = st->lift;
            return 1;
        }
        if (!st->timer || (prof->drop_reach > 0 && dist <= prof->drop_reach &&
                           st->timer <= (uint16_t)(prof->perch_frames * 2 / 3) &&
                           (!prof->sound_hunter || st->heard_frames > 0))) {
            begin_drop(st, out);
        }
        out->lift = st->lift;
        return 1;

    case PE_PERCH_LEAP_LEDGE: {
        const uint16_t dur = prof->ledge_hop_frames ? prof->ledge_hop_frames : 20;
        if (st->timer > 0) st->timer--;
        /* Parabolic arc above the ledge height during the lateral hop */
        const int elapsed = (int)dur - (int)st->timer;
        const int arc = (elapsed * (int)st->timer * 4) / (int)(dur * dur > 0 ? dur * dur : 1);
        out->move_side = (int16_t)(prof->ledge_hop_speed * st->hop_dir);
        out->lift = (int16_t)(prof->perch_lift + arc * 400);
        st->lift = prof->perch_lift;
        if (!st->timer) {
            st->phase = PE_PERCH_HOLD;
            st->timer = (uint16_t)(prof->perch_frames / 2);
        }
        return 1;
    }

    case PE_PERCH_DROP: {
        const int grav = prof->drop_grav > 0 ? prof->drop_grav : 90;
        st->vel_y = (int16_t)(st->vel_y + grav);
        if (prof->drop_reach > 0 && dist > 300) {
            int mv = base_speed > 0 ? base_speed * 2 : 180;
            if (mv > dist) mv = dist;
            out->move_fwd = (int16_t)mv;
        }
        int next = (int)st->lift - (int)st->vel_y;
        if (next <= 0) {
            st->lift = 0;
            st->vel_y = 0;
            st->phase = PE_PERCH_GROUND;
            st->surface = PE_SURFACE_FLOOR;
            st->timer = prof->rest_frames ? prof->rest_frames : 200;
            out->lift = 0;
            out->events |= PE_PERCH_EVT_LANDED;
            if (prof->drop_damage > 0 && dist <= prof->drop_land_reach) {
                out->events |= PE_PERCH_EVT_DROP_HIT;
                out->damage = prof->drop_damage;
            }
            return 0;
        }
        st->lift = (int16_t)next;
        out->lift = st->lift;
        return 1;
    }
    }
    return 0;
}

int pe_enemy_perch_water(const PePerchProfile *prof, PePerchState *st, int water_y, int ground_y) {
    if (!prof || !st || !prof->swims) return 0;
    if (water_y != 0 && water_y + prof->swim_sink < ground_y && st->phase == PE_PERCH_GROUND) {
        st->swimming = 1;
        st->lift = (int16_t)(ground_y - water_y - prof->swim_sink);
        return 1;
    }
    if (st->swimming) {
        st->swimming = 0;
        if (st->phase == PE_PERCH_GROUND) st->lift = 0;
    }
    return 0;
}
