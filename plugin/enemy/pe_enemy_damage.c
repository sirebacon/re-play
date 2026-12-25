#include "pe_enemy_damage.h"

#include <string.h>

void pe_enemy_damage_init(PeDamageState *st) {
    if (!st) return;
    memset(st, 0, sizeof *st);
    st->speed_scale_pct = 100;
}

static void refresh_speed(const PeDamageProfile *prof, PeDamageState *st) {
    unsigned pct = 100;
    if (st->crawling) pct = 35;
    else if ((st->limbs & PE_LIMB_LEGS) && prof && prof->legs_slow_pct) pct = prof->legs_slow_pct;
    if (st->elem == PE_ELEM_FIRE && pct > 75) pct = 75;
    st->speed_scale_pct = (uint8_t)pct;
}

static uint32_t sever_limb(const PeDamageProfile *prof, PeDamageState *st, uint32_t limb, uint32_t mask,
                           uint32_t *out_parts) {
    if (!mask || (st->limbs & limb)) return 0;
    st->limbs |= limb;
    const uint32_t added = mask & ~st->hidden_parts;
    st->hidden_parts |= mask;
    if (out_parts) *out_parts |= added;
    if (limb == PE_LIMB_LEGS && prof->legs_crawl) st->crawling = 1;
    if (limb == PE_LIMB_WINGS && prof->wings_ground) st->grounded = 1;
    if ((st->limbs & (PE_LIMB_ARM_R | PE_LIMB_ARM_L)) == (PE_LIMB_ARM_R | PE_LIMB_ARM_L)) {
        if (prof->arms_no_hold) st->no_hold = 1;
        if (prof->arms_retreat) st->retreating = 1;
    }
    refresh_speed(prof, st);
    return limb;
}

uint32_t pe_enemy_damage_hit(const PeDamageProfile *prof, PeDamageState *st, int elem, int heavy, int decap,
                             int hp_after, int hp_max, unsigned roll100, uint32_t *out_new_parts) {
    if (out_new_parts) *out_new_parts = 0;
    if (!prof || !st) return 0;
    if (st->speed_scale_pct == 0) st->speed_scale_pct = 100;

    /* Elemental application / refresh */
    if (elem == PE_ELEM_FIRE && prof->burn_frames) {
        st->elem = PE_ELEM_FIRE, st->elem_frames = prof->burn_frames, st->elem_tick = 0;
    } else if (elem == PE_ELEM_ACID && prof->acid_frames) {
        st->elem = PE_ELEM_ACID, st->elem_frames = prof->acid_frames, st->elem_tick = 0;
    } else if (elem == PE_ELEM_SPARK && prof->spark_frames) {
        st->elem = PE_ELEM_SPARK, st->elem_frames = prof->spark_frames, st->elem_tick = 0;
    }
    refresh_speed(prof, st);

    uint32_t severed = 0;
    if (decap && prof->head_mask) {
        severed |= sever_limb(prof, st, PE_LIMB_HEAD, prof->head_mask, out_new_parts);
        return severed;
    }

    const int pct = (hp_max > 0 && hp_after > 0) ? (int)((long)hp_after * 100L / (long)hp_max) : 0;
    const int elemental_heavy = heavy || elem == PE_ELEM_FIRE || elem == PE_ELEM_ACID;
    if (!elemental_heavy) return severed;

    /* Wings first on flying enemies (fire or heavy hits below threshold) */
    if (prof->wings_mask && prof->wings_hp_pct && pct <= (int)prof->wings_hp_pct &&
        (elem == PE_ELEM_FIRE || (roll100 % 100u) < 55u)) {
        severed |= sever_limb(prof, st, PE_LIMB_WINGS, prof->wings_mask, out_new_parts);
    }
    /* Legs below threshold (shotgun/explosive/acid) */
    if (prof->legs_mask && prof->legs_hp_pct && pct > 0 && pct <= (int)prof->legs_hp_pct &&
        (roll100 % 100u) < 40u) {
        severed |= sever_limb(prof, st, PE_LIMB_LEGS, prof->legs_mask, out_new_parts);
    }
    /* Arms below threshold (one arm per qualifying hit) */
    if (!severed && prof->arm_hp_pct && pct <= (int)prof->arm_hp_pct && (roll100 % 100u) < 45u) {
        if (prof->arm_r_mask && !(st->limbs & PE_LIMB_ARM_R))
            severed |= sever_limb(prof, st, PE_LIMB_ARM_R, prof->arm_r_mask, out_new_parts);
        else if (prof->arm_l_mask && !(st->limbs & PE_LIMB_ARM_L))
            severed |= sever_limb(prof, st, PE_LIMB_ARM_L, prof->arm_l_mask, out_new_parts);
    }
    return severed;
}

uint32_t pe_enemy_damage_break_free(const PeDamageProfile *prof, PeDamageState *st, unsigned roll100,
                                    uint32_t *out_new_parts) {
    if (out_new_parts) *out_new_parts = 0;
    if (!prof || !st || !prof->break_free_arm_pct) return 0;
    if ((roll100 % 100u) >= prof->break_free_arm_pct) return 0;
    if (prof->arm_r_mask && !(st->limbs & PE_LIMB_ARM_R))
        return sever_limb(prof, st, PE_LIMB_ARM_R, prof->arm_r_mask, out_new_parts);
    if (prof->arm_l_mask && !(st->limbs & PE_LIMB_ARM_L))
        return sever_limb(prof, st, PE_LIMB_ARM_L, prof->arm_l_mask, out_new_parts);
    return 0;
}

int pe_enemy_damage_tick(const PeDamageProfile *prof, PeDamageState *st, int hp_max, int *out_dot, int *out_jitter) {
    if (out_dot) *out_dot = 0;
    if (out_jitter) *out_jitter = 0;
    if (!prof || !st || st->elem == PE_ELEM_NONE || !st->elem_frames) {
        if (st && st->elem != PE_ELEM_NONE) {
            st->elem = PE_ELEM_NONE;
            refresh_speed(prof, st);
        }
        return PE_ELEM_NONE;
    }
    const int active = st->elem;
    st->elem_frames--;
    st->elem_tick++;
    if (active == PE_ELEM_FIRE && prof->burn_dot_pct && st->elem_tick >= 15) {
        st->elem_tick = 0;
        const int dmg = (int)((long)hp_max * (long)prof->burn_dot_pct / 100L);
        if (out_dot) *out_dot = dmg > 0 ? dmg : 1;
    } else if (active == PE_ELEM_ACID && prof->acid_dot_pct && st->elem_tick >= 15) {
        st->elem_tick = 0;
        const int dmg = (int)((long)hp_max * (long)prof->acid_dot_pct / 100L);
        if (out_dot) *out_dot = dmg > 0 ? dmg : 1;
    } else if (active == PE_ELEM_SPARK) {
        if (out_jitter) *out_jitter = (st->elem_frames & 1u) ? 14 : -14;
    }
    if (!st->elem_frames) {
        st->elem = PE_ELEM_NONE;
        refresh_speed(prof, st);
    }
    return active;
}

int pe_enemy_severed_spawn(PeDamageState *st, uint32_t limb, int32_t x, int32_t y, int32_t z,
                           int16_t vx, int16_t vy, int16_t vz) {
    if (!st || !limb) return -1;
    int slot = -1;
    for (int i = 0; i < PE_SEVERED_MAX; i++) {
        if (!st->severed[i].active) { slot = i; break; }
    }
    if (slot < 0) slot = 0;
    PeSeveredPart *p = &st->severed[slot];
    memset(p, 0, sizeof *p);
    p->active = 1;
    p->limb = limb;
    p->x = x, p->y = y, p->z = z;
    p->vx = vx, p->vy = vy, p->vz = vz;
    p->spin_x = (limb == PE_LIMB_HEAD) ? 180 : 120;
    p->spin_z = (limb == PE_LIMB_HEAD) ? 90 : 160;
    return slot;
}

int pe_enemy_severed_step(PeDamageState *st, int32_t floor_y) {
    if (!st) return 0;
    int active = 0;
    for (int i = 0; i < PE_SEVERED_MAX; i++) {
        PeSeveredPart *p = &st->severed[i];
        if (!p->active) continue;
        active++;
        p->age++;
        p->x += p->vx;
        p->y += p->vy;
        p->z += p->vz;
        p->rot_x = (int16_t)((p->rot_x + p->spin_x) & 0xFFF);
        p->rot_z = (int16_t)((p->rot_z + p->spin_z) & 0xFFF);
        if (p->y >= floor_y) {
            p->y = floor_y;
            if (p->vy > 40 && p->bounces < 3) {
                p->vy = (int16_t)(-p->vy / 2);
                p->bounces++;
            } else {
                p->vy = 0;
            }
            const int damp = (p->limb == PE_LIMB_HEAD) ? 85 : 65;
            p->vx = (int16_t)((p->vx * damp) / 100);
            p->vz = (int16_t)((p->vz * damp) / 100);
            p->spin_x = (int16_t)((p->spin_x * damp) / 100);
            p->spin_z = (int16_t)((p->spin_z * damp) / 100);
        } else {
            p->vy = (int16_t)(p->vy + 35);
        }
    }
    return active;
}
