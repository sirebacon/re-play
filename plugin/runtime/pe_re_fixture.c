/* The lid of an item box and a drawer looked into (pe_re_fixture.h). */
#include "pe_re_fixture.h"

#include <string.h>

#define OBJECTS 32
#define OBJECT_WORK 18
#define CDIR_Z (PE_RE_MEMBER_CDIR_Y + 1)
#define SHOWN 0x11                   /* the object's Be_flg: on, and drawn wherever the camera is */

enum { IDLE, LID_SPEEDS, LID_SLOWS, LID_RESTS, LOOKS, LOOKED };

static void hold(PeReFixture *f, PeReFlags *flags) {
    memcpy(f->stop_keep, flags->bits[PE_RE_FG_STOP], sizeof f->stop_keep);
    for (unsigned i = 0; i < 8; i++) pe_re_flag_set(flags, PE_RE_FG_STOP, i, 1);
}
static void let_go(const PeReFixture *f, PeReFlags *flags) {
    memcpy(flags->bits[PE_RE_FG_STOP], f->stop_keep, sizeof f->stop_keep);
}

int pe_re_fixture_busy(const PeReFixture *f) { return f->step != IDLE && f->step != LID_RESTS; }

int pe_re_fixture_lid(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags, unsigned object) {
    if (!rule || pe_re_fixture_busy(f) || object >= OBJECTS || !(run->works[OBJECT_WORK + object][0] & 1)) return 0;
    if (f->step == LID_RESTS) run->works[OBJECT_WORK + f->object][CDIR_Z] = 0;
    *f = (PeReFixture){.step = LID_SPEEDS, .object = (uint8_t)object, .speed = rule->lid_speed, .add = rule->lid_add};
    hold(f, flags);
    return 1;
}

int pe_re_fixture_look(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags, unsigned object,
                       unsigned item_zone, int camera, int camera_now) {
    if (!rule || !rule->look_frames || pe_re_fixture_busy(f)) return 0;
    if (f->step == LID_RESTS) run->works[OBJECT_WORK + f->object][CDIR_Z] = 0;
    *f = (PeReFixture){.step = LOOKS, .object = (uint8_t)(object < OBJECTS ? object : 0xFF), .item_zone = (uint8_t)item_zone,
                       .camera = camera, .camera_was = camera_now, .frames = rule->look_frames};
    if (object < OBJECTS) run->works[OBJECT_WORK + object][0] |= SHOWN;
    run->player_hidden = 1;
    hold(f, flags);
    return 1;
}

PeReFixtureEvent pe_re_fixture_frame(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags) {
    if (!rule || f->step == IDLE) return PE_RE_FIXTURE_NONE;
    if (f->step == LOOKS) {
        if (f->frames-- > 0) { run->camera = f->camera; return PE_RE_FIXTURE_NONE; }
        run->camera = f->camera_was;                       /* the picture first, what was in it a frame later */
        f->step = LOOKED;
        return PE_RE_FIXTURE_NONE;
    }
    if (f->step == LOOKED) {
        if (f->object < OBJECTS) run->works[OBJECT_WORK + f->object][0] &= ~SHOWN;
        run->player_hidden = 0;
        let_go(f, flags);
        f->step = IDLE;
        return PE_RE_FIXTURE_LOOKED;
    }
    int16_t *z = &run->works[OBJECT_WORK + f->object][CDIR_Z];
    if (f->step == LID_RESTS) {
        if (++f->frames >= rule->lid_rest) *z = 0, f->step = IDLE;
        return PE_RE_FIXTURE_NONE;
    }
    *z = (int16_t)(*z - f->speed);
    f->speed = (int16_t)(f->speed + f->add);
    if (f->step == LID_SPEEDS) {
        if (*z < -rule->lid_half) f->step = LID_SLOWS, f->add = (int16_t)-f->add;
        return PE_RE_FIXTURE_NONE;
    }
    if (f->speed > 0) return PE_RE_FIXTURE_NONE;
    f->step = LID_RESTS, f->frames = 1;
    let_go(f, flags);
    return PE_RE_FIXTURE_LID_OPEN;
}
