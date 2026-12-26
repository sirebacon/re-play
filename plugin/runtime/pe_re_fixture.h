#ifndef PE_RE_FIXTURE_H
#define PE_RE_FIXTURE_H
/* A room's fixtures that move before they open: an item box's lid, and a drawer looked into from close up.
 * The room stands still meanwhile. The numbers are the pack's (PeReFixtureRule); RE-Play's own code. */
#include <stdint.h>

#include "pe_re_scd.h"

typedef struct PeReFixtureRule {
    int16_t lid_speed, lid_add;      /* the lid's turn in its first frame (4096ths), and what each frame adds */
    int16_t lid_half;                /* past this it slows by as much a frame, and is open once it stops */
    uint8_t lid_rest;                /* frames from open to shut again (the screen is over it by then) */
    uint8_t look_frames;             /* how long the drawer is looked into before its item is taken */
    uint32_t lid_sound;              /* the room's sounds (bank << 24 | sound << 16) */
    uint32_t unlock_sound, open_sound;
    uint16_t pick;                   /* the item a lock is picked with, for its name; 0: none */
} PeReFixtureRule;

typedef struct {
    uint8_t step;                    /* 0: nothing moves */
    uint8_t object;                  /* the lid, or the item shown in the drawer (object works) */
    uint8_t item_zone;               /* the drawer's item */
    uint8_t stop_keep[4];            /* the stops from before */
    int16_t speed, add, frames;
    int camera, camera_was;
} PeReFixture;

typedef enum { PE_RE_FIXTURE_NONE, PE_RE_FIXTURE_LID_OPEN, PE_RE_FIXTURE_LOOKED } PeReFixtureEvent;

/* The lid (object work `object`) starts to open: 1, or 0 when the room has no such object there now. */
int pe_re_fixture_lid(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags, unsigned object);
/* The drawer is looked into through `camera`, its item (object work `object`) shown. 1 when it starts. */
int pe_re_fixture_look(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags, unsigned object,
                       unsigned item_zone, int camera, int camera_now);
/* One frame, after the room's scripts. LID_OPEN and LOOKED come once each, with the room let go again. */
PeReFixtureEvent pe_re_fixture_frame(PeReFixture *f, const PeReFixtureRule *rule, PeReScdRun *run, PeReFlags *flags);
/* It holds the room now */
int pe_re_fixture_busy(const PeReFixture *f);

#endif
