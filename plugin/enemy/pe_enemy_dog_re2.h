/* Resident Evil 2's dog (EM20) in a battle: how it prowls, runs, wheels, leaps at the player's throat and
 * gets up from a hit, frame by frame. RE-Play's own code, written to the behaviour of EM20.C (a reference
 * only). The host gives it what it sees, turns and moves the body, draws it `rise` up, plays its clips and
 * sounds and lands its bite.
 *
 * It bites only by leaping. A bite the player lives through throws it back off her. One that kills her
 * while she isn't facing its own way has it bring her down and tear at her (pe_re2_dog_kill_step); killed
 * from behind she falls as she does to anything. There is no struggle: it never holds a living player.
 *
 * RE2's dog bites whenever it can. One that must wait for its turn (`waits`, a battle's) fills the time with
 * what RE2's does at others: it snarls and barks at her, or runs off across the room and comes back.
 *
 * Once she is dead the one that killed her eats on, and the others walk up to her body and stand about it.
 *
 * Units are RE2's, frames 30 a second, turns 4096 a circle. The host gives the ways round the room (RE2's Root_ck).
 * Dogs that wander, eat or are shut in are the field's (pe_re_dogs_re2.c). RE2's code also has dogs asleep, which none
 * of its rooms place. */
#ifndef PE_ENEMY_DOG_RE2_H
#define PE_ENEMY_DOG_RE2_H

/* its moves (EM20's own set) */
enum { PE_RE2_DOG_STAND = 0, PE_RE2_DOG_WALK = 1, PE_RE2_DOG_RUN = 2, PE_RE2_DOG_SNARL = 3, PE_RE2_DOG_BARK = 4, PE_RE2_DOG_UP = 7,
       PE_RE2_DOG_BACK = 9, PE_RE2_DOG_RUN_TO = 12, PE_RE2_DOG_RUN_FRO = 13, PE_RE2_DOG_EAT = 14, PE_RE2_DOG_HURT = 17, PE_RE2_DOG_LIES = 18,
       PE_RE2_DOG_LEAP = 20, PE_RE2_DOG_LAND = 21, PE_RE2_DOG_RECOIL = 22, PE_RE2_DOG_KILL = 23 };
enum { PE_RE2_DOG_DAMAGE = 20, PE_RE2_DOG_HEAD = 4 };   /* its bite, of her 200; the part it bites with */
/* what it is doing */
enum { PE_RE2_DOG_PROWLS, PE_RE2_DOG_RUNS, PE_RE2_DOG_WHEELS, PE_RE2_DOG_LEAPS, PE_RE2_DOG_THREATENS, PE_RE2_DOG_BACKS_OFF,
       PE_RE2_DOG_FLEES, PE_RE2_DOG_IS_HURT, PE_RE2_DOG_GATHERS, PE_RE2_DOG_EATS };

typedef struct {
    int does, at;               /* PE_RE2_DOG_*, and the step of it */
    int spd, spd_y, rise;       /* its speeds, and how far up it is */
    int stress, stuck, straight, turn, timer, turned;
    int off_x, off_z;           /* where it prowls to, off her */
    int away;                   /* a hit: which way it is thrown, off its facing */
    int downed;                 /* hits since it was last on its feet (RE2's Combo_flg) */
    int airborne, bitten;       /* bitten: this leap has; -1 it killed her from the front */
    int spins, slow;
    int clip;                   /* the move it plays */
} PeRe2Dog;

typedef struct {
    int dist, bearing;          /* her distance, and how far off its facing she is (signed) */
    int prowl_bearing;          /* ... and the point off_x, off_z from her (pe_re2_dog_t's) */
    int way_bearing;            /* ... and the point its way round the room to her goes by */
    int goal_bearing;           /* ... and the part of the room it flees to (both by their ways round the room) */
    int head_dist;              /* from its head to her, on the floor */
    int life;                   /* hers, of 200 */
    int her_facing;             /* hers less its own */
    int partner;                /* she is the player's partner: it has no kill for her */
    int can_bite;               /* she can be hurt now, and the battle lets it attack */
    int waits;                  /* she can be hurt now, but it isn't its turn */
    int runs, fires;            /* she is running; she fired */
    int others, alarm;          /* another dog is about; one has leapt */
    int still;                  /* it didn't get anywhere last frame, or another body stopped it */
    int walled;                 /* a wall stopped it last frame */
    int count, clip_done;       /* its clip's frame, and whether that was its last */
    int hit, weapon;            /* it was hit since its last step, and by which of RE2's weapons */
    int kept_down;              /* once down it lies there */
} PeRe2DogView;

typedef struct {
    int turn, ahead, along;     /* it turns, then moves `ahead` along its new facing plus `along` */
    int clip, from, loop;       /* a move to start and its first frame; -1 none */
    int freeze;                 /* hold this frame of its clip, -1 none */
    int sound;                  /* a sound of its own set, -1 none */
    int leaps;                  /* a leap begins */
    int bites;                  /* 1 it bites; 2 its bite kills her from the front */
    int flees;                  /* it starts to flee: the host picks a part of the room */
    int spurts;                 /* this hit's own blood: how many at parts picked at random */
} PeRe2DogStep;

void pe_re2_dog_begin(PeRe2Dog *d, unsigned type, int (*rnd)(void));
/* A dog whose bite has just landed, `rise` up at those speeds: it is thrown back off her */
void pe_re2_dog_bit(PeRe2Dog *d, int rise, int spd, int spd_y);
/* One frame. `rnd` gives RE2's random byte, 0 to 255. */
PeRe2DogStep pe_re2_dog_step(PeRe2Dog *d, const PeRe2DogView *v, int (*rnd)(void));
/* One frame of a dog that didn't bring her down (Em20_Move_died), once she is dead: it walks to her body, by
 * `way_bearing`, and stands when it faces her nearer than 2500 or `touches` another enemy */
PeRe2DogStep pe_re2_dog_gather_step(PeRe2Dog *d, const PeRe2DogView *v, int touches, int (*rnd)(void));
/* One frame of the one that did, after its kill: it eats (move 14), moved by the clip's own travel */
PeRe2DogStep pe_re2_dog_eat_step(PeRe2Dog *d, int (*rnd)(void));
/* One frame of the kill, once `bites` was 2 and she is down: `age` its frames so far. It falls to the floor
 * and plays its moves 23, 24 and 25 twice; 0 once that is over. */
int pe_re2_dog_kill_step(PeRe2Dog *d, int age, int clip_done, PeRe2DogStep *out);

#endif
