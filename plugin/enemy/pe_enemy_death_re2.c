/* RE2's zombie deaths (pe_enemy_death_re2.h) */
#include "pe_enemy_death_re2.h"
#include <string.h>

int pe_re2_zombie_dies(int weapon, int column, int (*rnd)(void *ctx), void *ctx) {
    switch (weapon) {
    case PE_RE2_KILL_MAGNUM: return PE_RE2_DIES_HEAD;
    case PE_RE2_KILL_BOWGUN: return PE_RE2_DIES_THROWN;
    case PE_RE2_KILL_SHOTGUN: return column ? PE_RE2_DIES_DROPS : PE_RE2_DIES_THROWN;   /* (Em10_dm02's other three in four) */
    case PE_RE2_KILL_CUSTOM_SHOTGUN:
        if (!column) return rnd(ctx) & 3 ? PE_RE2_DIES_THROWN : PE_RE2_DIES_BLOWN;
        return column == 1 ? PE_RE2_DIES_THROWN : PE_RE2_DIES_DROPS;
    case PE_RE2_KILL_GRENADE: {
        if (column) return PE_RE2_DIES_DROPS;
        const int v = rnd(ctx);
        return v >> (rnd(ctx) & 7) & 3 ? PE_RE2_DIES_THROWN : PE_RE2_DIES_BLOWN;
    }
    case PE_RE2_KILL_ROCKET: return !column ? PE_RE2_DIES_BLOWN : column == 1 ? PE_RE2_DIES_THROWN : PE_RE2_DIES_DROPS;
    default: return PE_RE2_DIES_DROPS;
    }
}

enum { BEGINS, FALLS, STAGGERS_ON, WALKS, REELS, ENDED };

void pe_re2_death_begin(PeRe2Death *d, int how, int weapon, int front, int facing_her, int (*rnd)(void *ctx), void *ctx) {
    memset(d, 0, sizeof *d);
    d->how = how, d->front = front != 0;
    switch (how) {
    case PE_RE2_DIES_DROPS:
        d->back = rnd(ctx) & 1;
        if (weapon == PE_RE2_KILL_BURNS) d->back = 0;
        d->count = d->back * 10;
        d->head_melts = weapon == PE_RE2_KILL_ACID && rnd(ctx) & 1;
        d->alive_after = !d->back && !d->head_melts;
        break;
    case PE_RE2_DIES_THROWN: d->back = facing_her != 0, d->count = 15, d->push = 400; break;
    case PE_RE2_DIES_HEAD: d->back = rnd(ctx) & 1, d->count = d->back * 10; break;
    default: d->arm = 1, d->other_arm = !(rnd(ctx) & 1), d->timer = 10; break;
    }
}

int pe_re2_death_step(PeRe2Death *d, PeRe2DeathPose *out, int (*frames)(int move, void *ctx), int (*rnd)(void *ctx), void *ctx) {
    int news = 0;
    memset(out, 0, sizeof *out);
    if (d->stage == BEGINS) {
        news |= PE_RE2_DEATH_BEGINS, d->stage = FALLS;
        if (d->how == PE_RE2_DIES_BLOWN) d->stage = REELS;
        if (d->how == PE_RE2_DIES_HEAD && rnd(ctx) & 1) d->stage = STAGGERS_ON, d->timer = (rnd(ctx) & 0x3F) + 30;
    }
    if (d->stage == STAGGERS_ON) d->stage = WALKS, d->count = 0;
    if (d->stage == WALKS) {
        const int long_ = frames(PE_RE2_DEATH_WALKS, ctx);
        out->move = PE_RE2_DEATH_WALKS, out->frame = d->count, out->travels = 1, out->turns = 8;
        if (++d->count >= long_) d->count = 0;
        if (d->timer-- == 0) d->stage = FALLS, d->back = 0, d->count = 0;
        return news;
    }
    if (d->stage == REELS) {
        out->move = d->front ? PE_RE2_DEATH_HIT_FRONT : PE_RE2_DEATH_HIT_BACK, out->frame = d->count, out->travels = 1;
        if (!d->count) out->push = d->front ? 250 : -450;
        if (d->timer) { if (!(d->timer & 1)) news |= PE_RE2_DEATH_SPURTS; d->timer--; }
        if (++d->count < frames(out->move, ctx)) return news;
        if (rnd(ctx) & 1) d->stage = STAGGERS_ON, d->timer = (rnd(ctx) & 0x1F) + 15;
        else d->stage = FALLS, d->back = !d->front, d->count = d->front * 15 + 10;
        return news;
    }
    if (d->stage == ENDED) return PE_RE2_DEATH_OVER;
    out->move = d->back ? PE_RE2_DEATH_BACK : PE_RE2_DEATH_FORWARD, out->frame = d->count;
    if ((d->how == PE_RE2_DIES_DROPS || d->how == PE_RE2_DIES_THROWN) && d->count & 1 && d->count >= d->back * 10 + 4 &&
        d->count <= d->back * 10 + 16) news |= PE_RE2_DEATH_SPURTS;
    if (d->push) out->push = d->back ? -d->push : d->push, d->push = d->push > 50 ? d->push - 50 : 0;
    if (++d->count < frames(out->move, ctx)) return news;
    d->stage = ENDED;
    return news | (d->alive_after && !(rnd(ctx) & 3) ? PE_RE2_DEATH_RISES : PE_RE2_DEATH_OVER);
}

int pe_re2_sink_step(PeRe2Sink *s) {
    s->lift -= 30;
    s->turn = (s->turn + 0x20) & 0xFFF, s->roll = (s->roll + 0x40) & 0xFFF;
    return s->lift > 0;
}
