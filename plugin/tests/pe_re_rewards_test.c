/* RE2's rewards (pe_re_rewards_re2.c) against ENDING.C's Ending_score_set, Ending_item_ck and Ending_next_set, and
 * the file they are kept in. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_re2.h"
#include "pe_re_rewards.h"

enum { B = 1, SMG = PE_RE2_WON_SMG, ROCKET = PE_RE2_WON_ROCKET, GATLING = PE_RE2_WON_GATLING };
enum { HOURS = 216000 };
static PeReProgress p;
static PeReRewards kept, won;

static void run(int b, uint32_t time, int saves, int sprays) {
    memset(&p, 0, sizeof p);
    p.run.known = 1, p.run.time = time, p.save_count = (uint16_t)saves, p.run.recoveries = (uint16_t)sprays;
    if (b) pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, B, 1);
}
static void finish(int counted) {
    PeReRunScore score;
    pe_re2_score_run(&p, &score);
    pe_re_rewards_re2.finish(&p, &score, counted, &kept, &won);
}
static void fresh(void) { kept = won = (PeReRewards){0}; }

int main(void) {
    /* scenario A, 2:30:00 to the tick: the rocket launcher alone; a tick more: nothing */
    run(0, 5 * HOURS / 2, 0, 0), fresh(), finish(1);
    assert(won.items == ROCKET && kept.items == ROCKET && !won.unlocked);
    run(0, 5 * HOURS / 2 + 1, 0, 0), fresh(), finish(1);
    assert(!won.items && !kept.items);
    /* scenario B, without saves and sprays: all three, and rank A opens the 4th Survivor once */
    run(B, HOURS, 0, 0), fresh(), finish(1);
    assert(won.items == (SMG | ROCKET | GATLING) && won.unlocked == PE_RE2_OPEN_4TH && kept.unlocked == PE_RE2_OPEN_4TH);
    finish(1);
    assert(!won.unlocked && kept.unlocked == PE_RE2_OPEN_4TH);
    run(0, HOURS, 0, 0), fresh(), finish(1);                      /* not after scenario A */
    assert(!won.unlocked);
    /* each by its own points: a save loses the gatling, a spray the sub-machine gun */
    run(B, HOURS, 1, 0), fresh(), finish(1);
    assert(won.items == (SMG | ROCKET));
    run(B, HOURS, 0, 1), fresh(), finish(1);
    assert(won.items == (ROCKET | GATLING));
    /* rank B (269 to 199 points) wins, rank C doesn't; B opens nothing */
    run(B, HOURS, 7, 0), fresh(), finish(1);
    assert(won.items == (SMG | ROCKET) && !won.unlocked);         /* 265 */
    run(B, HOURS, 20, 1), fresh(), finish(1);
    assert(!won.items);                                           /* 185 */
    /* an endless weapon fired takes 50 points, and with them rank A */
    run(B, HOURS, 0, 0), fresh();
    pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO, 1), finish(1);
    assert(won.items && !won.unlocked);
    /* Easy, a run not counted from its start, and HUNK's win nothing */
    run(B, HOURS, 0, 0), fresh();
    pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_EASY_MODE, 1), finish(1);
    assert(!kept.items && !kept.unlocked && !won.items);
    run(B, HOURS, 0, 0), fresh(), finish(0);
    assert(!kept.items && !kept.unlocked && !won.items);
    run(0, HOURS, 0, 0), fresh();
    pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, 6, 1), finish(1);
    assert(!kept.items && !won.items && !won.unlocked);

    /* what the run had already isn't new but carries on: from the pocket, the box and the weapons */
    run(0, 20 * HOURS, 0, 0), fresh();
    p.pocket[p.held++] = (PeReHeld){0x0F, 0xFF};
    p.weapons[3] = (PeReOwnedWeapon){0x11, 0xFF, 0x1D, 1};
    pe_re_box_add(&p, 0x12, 1);
    finish(1);
    assert(kept.items == (SMG | ROCKET | GATLING) && !won.items);
    run(B, HOURS, 0, 0), fresh();
    pe_re_box_add(&p, 0x11, 0xFF), finish(1);
    assert(won.items == (SMG | GATLING) && kept.items == (SMG | ROCKET | GATLING));
    /* the story's own, which run dry, don't count */
    run(0, 20 * HOURS, 0, 0), fresh();
    pe_re_box_add(&p, 0x0F, 100), pe_re_box_add(&p, 0x11, 5), finish(1);
    assert(!kept.items);
    /* a run without them doesn't lose what is kept */
    kept.items = ROCKET, finish(1);
    assert(kept.items == ROCKET);

    /* the next game's box, in Ending_next_set's order, after what the kit put there */
    kept.items = SMG | ROCKET | GATLING;
    run(B, 0, 0, 0);
    pe_re_box_add(&p, 0x02, 18);
    pe_re_rewards_re2.new_game(&p, &kept);
    assert(p.boxed == 4 && p.box[1].item == 0x0F && p.box[1].count == 0xFF && p.box[2].item == 0x11 &&
           p.box[2].count == 0xFF && p.box[3].item == 0x12 && p.box[3].count == 1);
    pe_re_rewards_re2.new_game(&p, &kept);                        /* no second ones (the arrange game has them) */
    assert(p.boxed == 4);
    run(0, 0, 0, 0);
    kept.items = 0, pe_re_rewards_re2.new_game(&p, &kept);
    assert(!p.boxed);

    uint8_t bytes[PE_RE_REWARDS_BYTES + 1] = {0};
    PeReRewards back;
    kept = (PeReRewards){0x80000005u, 0x01020304u};
    pe_re_rewards_encode(&kept, bytes);
    assert(!pe_re_rewards_decode(bytes, PE_RE_REWARDS_BYTES, &back) && !memcmp(&back, &kept, sizeof back));
    assert(pe_re_rewards_decode(bytes, PE_RE_REWARDS_BYTES + 1, &back) && !back.items);
    assert(pe_re_rewards_decode(bytes, 3, &back) && !back.unlocked);
    bytes[4]++;
    assert(pe_re_rewards_decode(bytes, PE_RE_REWARDS_BYTES, &back) && !back.items);
    puts("pe_re_rewards_test: passed");
    return 0;
}
