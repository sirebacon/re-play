/* RE2's partner among enemies (pe_enemy_partner_re2.h), on made-up places. */
#include <assert.h>
#include <stdio.h>

#include "pe_enemy_partner_re2.h"

static int frames(int clip, void *ctx) {
    (void)ctx;
    return clip == 9 ? 10 : clip == 10 ? 16 : clip == 12 || clip == 14 ? 17 : 1;
}
static PeRe2PartnerFoe at(int kind, double x, double z) {
    return (PeRe2PartnerFoe){.kind = kind, .x = x, .z = z, .seen = 1, .open = 1, .width = 450};
}
static const PeRe2PartnerPlace k_her = {0, 0, 0, 0}, k_player = {-1000, 0, 0, 0};

static void looks(PeRe2Partner *p, const PeRe2PartnerFoe *f, int n) {
    pe_re2_partner_begin(p);
    for (int i = 0; i < 16; i++) pe_re2_partner_look(p, &k_her, &k_player, f, n);
}

static void sees(void) {
    PeRe2PartnerFoe f[5] = {at(0x1F, 5000, 0), at(0x1F, 1000, 0), at(0x1F, 2000, 0), at(0x1F, 500, 0), at(0x1F, 100, 0)};
    PeRe2Partner p;
    f[3].seen = 0, f[4].out = 1;
    looks(&p, f, 5);
    assert(p.near[0] == 1 && p.near[1] == 2 && p.near[2] == 0 && p.dist[0] == 1000);
    assert(pe_re2_partner_mark(&p, 1) == 1 && pe_re2_partner_mark(&p, 0) == 3 && !pe_re2_partner_mark(&p, 3));
    /* how they stand: none; one ahead of her near, or behind; more; and by the player when none is near her */
    looks(&p, f, 0);
    assert(!p.type && p.near[0] == -1);
    f[0] = at(0x1F, 1000, 0);
    looks(&p, f, 1);
    assert(p.type == 1 && !pe_re2_partner_hangs_back(p.type, 0) && pe_re2_partner_hangs_back(p.type, 1));
    f[0] = at(0x1F, -1000, 0);
    looks(&p, f, 1);
    assert(p.type == 3 && pe_re2_partner_hangs_back(p.type, 0));
    f[1] = at(0x1F, 1000, 0);
    looks(&p, f, 2);
    assert(p.type == 9);
    f[0] = at(0x1F, 4000, 0);
    looks(&p, f, 1);
    assert(p.type == 2);
}

/* Aida_mv05_w1_t2: her shot's boxes (Attack_r_ck1) and the height it goes at by her aim (Hand_ck) */
static void shoots(void) {
    PeRe2PartnerFoe f[2] = {at(0x1F, 1000, 200), at(0x1F, 2500, 0)};
    PeRe2PartnerPlace her = k_her;
    PeRe2Partner p;
    looks(&p, f, 2);
    p.type = 1;                                    /* one of them on her: she fires by herself */
    assert(pe_re2_partner_aims(&p, &her, f, 2, 0, 0, 0, 1000) && p.target == 0 && p.aim == PE_RE2_AIM_STRAIGHT);
    int shots = 0, over = 0, first = 0, last = 0;
    for (int i = 0; i < 400 && !over; i++) {
        pe_re2_partner_look(&p, &her, &k_player, f, 2);
        const PeRe2PartnerShot s = pe_re2_partner_shoots(&p, &her, f, 2, frames, NULL);
        her.dir = (her.dir + s.turn) & 0xFFF;
        if (s.fires) {
            assert(s.foe == 0 && s.damage == 16 && !s.column && s.clip == 10);
            if (!shots++) first = i;
            else assert(i - last >= 16);
            last = i;
            if (shots == 3) f[0].out = 1;          /* it is dead: she puts the gun away */
        }
        over = s.over;
    }
    assert(shots == 3 && over && first == 11 && p.cool == 30 && her.dir == 0xF7F);
    assert(!pe_re2_partner_aims(&p, &her, f, 2, 0, 0, 0, 1000));   /* not again for a second */
    /* a miss ends it; and a wall takes the shot */
    f[0] = at(0x1F, 1000, 0), f[0].open = 0, f[1].open = 0, her = k_her;
    looks(&p, f, 2), p.type = 1;
    pe_re2_partner_aims(&p, &her, f, 2, 0, 0, 0, 1000);
    for (int i = shots = over = 0; i < 100 && !over; i++) {
        const PeRe2PartnerShot s = pe_re2_partner_shoots(&p, &her, f, 2, frames, NULL);
        shots += s.fires, over = s.over;
        assert(s.foe < 0);
    }
    assert(shots == 1 && over);
}

static void when(void) {
    PeRe2PartnerFoe f[2] = {at(0x1F, 2400, 0), at(0x1F, 2900, 0)};
    PeRe2Partner p;
    looks(&p, f, 2), p.type = 2;                   /* with the player's gun */
    assert(!pe_re2_partner_aims(&p, &k_her, f, 2, 0, 0, 0, 1000) && pe_re2_partner_aims(&p, &k_her, f, 2, 0, 0, 1, 1000));
    /* walking: hurt, or it is on her and nearer than the player */
    assert(!pe_re2_partner_aims(&p, &k_her, f, 2, 1, 0, 0, 3000) && pe_re2_partner_aims(&p, &k_her, f, 2, 1, 1, 0, 3000));
    f[0].x = 1500, looks(&p, f, 2), p.type = 2;
    assert(pe_re2_partner_aims(&p, &k_her, f, 2, 1, 0, 0, 3000) && !pe_re2_partner_aims(&p, &k_her, f, 2, 1, 0, 0, 1000));
    /* one on the floor she shoots low, if it lives there, and only with no other standing near */
    f[0].lies = 1, looks(&p, f, 2), p.type = 1;
    assert(pe_re2_partner_aims(&p, &k_her, f, 2, 0, 0, 0, 0) && p.target == 1);
    f[1].x = 3000, looks(&p, f, 2), p.type = 1;
    assert(!pe_re2_partner_aims(&p, &k_her, f, 2, 0, 0, 0, 0));
    f[0].floored = 1;
    assert(pe_re2_partner_aims(&p, &k_her, f, 2, 0, 0, 0, 0) && p.target == 0 && p.aim == PE_RE2_AIM_LOW);
    /* the spider by its height, and never a small one */
    f[0] = at(0x25, 1000, 0), looks(&p, f, 1), p.type = 1;
    assert(pe_re2_partner_aims(&p, &k_her, f, 1, 0, 0, 0, 0) && p.aim == PE_RE2_AIM_LOW);
    f[0].y = -1500;
    assert(pe_re2_partner_aims(&p, &k_her, f, 1, 0, 0, 0, 0) && p.aim == PE_RE2_AIM_STRAIGHT);
    f[0].y = -3000;
    assert(pe_re2_partner_aims(&p, &k_her, f, 1, 0, 0, 0, 0) && p.aim == PE_RE2_AIM_UP);
    f[0].y = -6000;
    assert(!pe_re2_partner_aims(&p, &k_her, f, 1, 0, 0, 0, 0));
    f[0] = at(0x26, 1000, 0), looks(&p, f, 1), p.type = 1;
    assert(!pe_re2_partner_aims(&p, &k_her, f, 1, 0, 0, 1, 0));
}

static void prey(void) {
    assert(pe_re2_partner_damage(0x20, 0) == 18 && pe_re2_partner_damage(0x25, 2) == 15 && pe_re2_partner_damage(0x2E, 1) == 5);
    assert(pe_re2_partner_safe(0x1F) == 5 && pe_re2_partner_safe(0x25) == 15);
    const PeRe2PreyView near = {1, 1000, 2000, 100}, far = {1, 3000, 2000, 100}, second = {2, 1000, 2000, 100}, worn = {2, 1000, 2000, 20};
    assert(pe_re2_partner_prey(0x20, &far) && pe_re2_partner_prey(0x20, &second) && !pe_re2_partner_prey(0x20, &worn));
    assert(pe_re2_partner_prey(0x25, &near) && !pe_re2_partner_prey(0x25, &far) && !pe_re2_partner_prey(0x25, &second));
    assert(!pe_re2_partner_prey(0x2E, &near) && !pe_re2_partner_prey(0x1F, &near) && !pe_re2_partner_prey(0x22, &near));
}

int main(void) {
    sees(), shoots(), when(), prey();
    puts("ok: the partner sees the nearest, shoots by RE2's rules, and is gone for by its dogs and spiders");
    return 0;
}
