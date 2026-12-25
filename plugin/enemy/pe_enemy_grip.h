/* An enemy that gets onto the player and holds on, for any host's battle: one that flies to her or climbs
 * up her, bites, and is shaken off, against one that takes her and holds her in front of it (the habit's
 * plain hold). Each game brings its own routine (PeGrip); the routine keeps its numbers in PeGripState,
 * frame by frame, and the host puts the body where they say, plays the clip asked for, takes the bite's
 * life and shows the player held while `held`.
 *
 * Units are the source game's: distances in its units, heights up from her floor, turns 4096 around,
 * frames at its rate, life out of its player's own full life. */
#ifndef PE_ENEMY_GRIP_H
#define PE_ENEMY_GRIP_H

#include <stdint.h>

/* How the body is placed this frame */
enum {
    PE_GRIP_FREE,            /* where it is, moved `ahead` along its facing plus `drift_turn` */
    PE_GRIP_ON_HER           /* `out` from her (her head with `at_head`), `around` from her facing */
};
/* What a frame did (pe_grip_step's answer, or'd) */
enum {
    PE_GRIP_CLIP = 1,        /* play `clip` from its start (over and over with `loop`) */
    PE_GRIP_BITES = 2,       /* a bite lands: `damage`, with `spares` leaving her alive */
    PE_GRIP_LETS_GO = 4,     /* she is let go, whether or not she was held yet */
    PE_GRIP_OVER = 8,        /* done: the enemy goes on as before */
    PE_GRIP_DIES = 16        /* ... or it dies of it */
};

/* What the routine starts by itself, as the source's code does; any may be NULL */
typedef struct {
    void *ctx;
    int (*rnd)(void *ctx);                                             /* 0..255 */
    void (*sound)(void *ctx, int se);                                  /* the enemy's own sound */
    void (*shake)(void *ctx, int motor, int frames, int from, int to, int delay);   /* motor 0 small, 1 large */
    /* a source effect at its body part (-1: its middle), turned from its facing, up to `spread` off each way */
    void (*blood)(void *ctx, uint32_t effect, int part, int turn, int spread);
} PeGripHost;

typedef struct {
    int press;               /* she pressed a struggle key this frame */
    int shot;                /* ... the one that counts for more */
    int clip_done;           /* its clip ended */
    int life;                /* hers */
    int type;                /* its placement's type */
    double dist;             /* how far it is from her */
    int bearing;             /* her bearing off its facing */
    int behind;              /* it is behind her */
    int round;               /* where it is about her: its bearing off her facing */
    double up;               /* how high its origin is now (read at the start) */
    int player;              /* the source's number for the player */
    int taken;               /* she is being hurt, or another has her */
    int survived;            /* its last bite was spared (she is on her last life) */
    int killed;              /* its last bite killed her */
} PeGripIn;

typedef struct {
    int phase, frame;                       /* the routine's own */
    int t0, t1, t2, t3, shake;
    int place, out, around, at_head;
    double up, ahead, speed, speed_y;
    int drift_turn;                         /* PE_GRIP_FREE: the way it moves, off its facing */
    int spin;                               /* it turns by this this frame */
    int turn;                               /* it turns toward her by up to this */
    int held;                               /* she is held */
    int safe;                               /* it can't be hit now */
    int damage, spares;
    int size;                               /* it is drawn at this of its size, 4096 its own, 0 not at all */
    int clip, loop;                         /* index into PeGrip.clip */
    int fatal;
    int born, life;                         /* kept from one grip to the next */
    int rest;                               /* frames before it may take hold again (the host counts) */
} PeGripState;

typedef struct PeGrip {
    const char *name;
    const char *const *clip;                /* its clips, by the names the host's pack has them under */
    void (*start)(PeGripState *s, const PeGripIn *in, const PeGripHost *h);
    int (*step)(PeGripState *s, const PeGripIn *in, const PeGripHost *h);
    int together;                           /* several may be on her at once */
    int devour_frames;                      /* frames its kill lasts (0: it has none of its own) */
} PeGrip;

/* Starts a grip: what it keeps between grips stays. The answer is a frame's (PE_GRIP_CLIP). */
int pe_grip_start(const PeGrip *g, PeGripState *s, const PeGripIn *in, const PeGripHost *h);
int pe_grip_step(const PeGrip *g, PeGripState *s, const PeGripIn *in, const PeGripHost *h);
/* A clip of the grip by name, NULL past the last */
const char *pe_grip_clip(const PeGrip *g, int clip);

#endif
