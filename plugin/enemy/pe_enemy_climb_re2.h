/* RE2's lickers off the floor (EM22.C, EM24.C and EM22_SUB.C, a reference only, no RE2 code copied): hanging from the
 * ceiling until one hears the player and drops, going round the walls and stepping down off them, climbing when nearly
 * dead to come at her along the ceiling, falling when shot, and what a room's script has one do. Which one does what is
 * its placement's own word. Used by the room and by a fight alike.
 *
 * Units are RE2's: y grows downward, 30 frames a second, facings 4096 to a circle (0 faces +x, a quarter turn faces -z). */
#ifndef PE_ENEMY_CLIMB_RE2_H
#define PE_ENEMY_CLIMB_RE2_H

#include <stdint.h>

#include "pe_re_walls.h"

/* A body on a surface: where it stands, how that surface lies (its own axes in the room's, each a quarter turn's), and
 * its facing there. On the floor that is an ordinary place and facing. */
typedef struct {
    int pos[3];
    int facing;
    int8_t up[3][3];
} PeOnSurface;

void pe_on_surface_floor(PeOnSurface *b);
/* PE_RE_ON_*, by which way its feet point (SCA.C Get_axis2) */
int pe_on_surface_which(const PeOnSurface *b);
/* `of`, a step in its own frame (ahead, down, to its left as it faces `turn` off its facing), in the room's */
void pe_on_surface_way(const PeOnSurface *b, int turn, const double of[3], double out[3]);
void pe_on_surface_goes(PeOnSurface *b, int turn, const int16_t spd[3]);       /* EM_SUB.C Add_speedXYZsuper */
/* How far round it must turn to face `to`, signed; or to go along `way`, a facing in the plane of its surface */
int pe_on_surface_bearing(const PeOnSurface *b, const int to[3]);
int pe_on_surface_bearing_way(const PeOnSurface *b, int way);
void pe_on_surface_face_by(PeOnSurface *b, int bearing, int step);              /* a step of at most `step` (Goto00) */
/* The surface itself turned `quarters` about the room's axis 0 to 2 (EM_MAIN's Rot_add_matrix) */
void pe_on_surface_tips(PeOnSurface *b, int axis, int quarters);
void pe_on_surface_matrix(const PeOnSurface *b, double m[3][3]);                /* its axes in the room, facing and all */

enum { PE_RE2_LICKER = 0x22, PE_RE2_LICKER2 = 0x24 };
/* What it does. ON_FLOOR: it is the host's, walking and fighting as any other */
enum { PE_RE2_ON_FLOOR, PE_RE2_HANGS, PE_RE2_PATROLS, PE_RE2_STEPS_DOWN, PE_RE2_CLIMBS, PE_RE2_CREEPS, PE_RE2_FALLS, PE_RE2_SCENE };

typedef struct {
    int kind;
    PeOnSurface on;
    int does, at;                     /* PE_RE2_*, and the step of it */
    int move, frame;                  /* the clip it plays, and the frame that is next */
    int spd[3];
    int side, way, next_side;         /* the side of its wall it is on, the way it goes along it, a corner's new one */
    int wall, to_wall;                /* the wall it is on, and the one it climbs, by their slots; 0 none */
    int dest[3], turn_to;             /* where turning onto the next surface puts it, and faces it meanwhile */
    int up_down, there;               /* it turns by height, not along the ground; it has reached where it turns */
    int left, timer;                  /* what is left of its way down; frames */
    int knows;                        /* it knows where she is */
    int scene, released;              /* what its script has it do (its word's low digit) */
    int unhurt, on_way_up;            /* nothing hurts it (it is getting onto the wall); it is climbing */
    int fall;                         /* which fall */
    int dies;                         /* the hit it falls from was its last */
    int floor;                        /* the one it belongs to */
} PeRe2Climber;

typedef struct {
    const PeRe2RoomCollision *room;
    int her[3], dist;                 /* the player, and how far off she is on the ground plan */
    int alive;                        /* she is */
    int walks, loud;                  /* she took a step this frame; she ran or fired */
    int touched;                      /* she, or another, is against it */
    int *free0;                       /* the script's word to it (Sce_free0), or NULL */
    int (*frames)(void *ctx, int move);
    void (*travel)(void *ctx, int move, int frame, int16_t out[3]);   /* how far the move has gone by that frame */
    void *ctx;
} PeRe2ClimbView;

typedef struct {
    int move, frame;                  /* what it shows */
    int sound;                        /* one of its own, -1 none */
    int landed;                       /* it is on the floor from now on, and the host's */
    int freed;                        /* the script's hold on it is over (its Type's 0x4000 goes) */
    int over;                         /* dead, and down */
} PeRe2ClimbStep;

/* One as its room places it (Em22_Init): `type` its Type word. 1 when it starts off the floor or in a scene, else 0 and
 * it is on the floor. */
int pe_re2_climb_begin(PeRe2Climber *c, int kind, unsigned type, const int pos[3], int facing, int floor);
/* The placement word and facing that would have one begin where it is now (its surface, and how it goes on), for what
 * else knows it by those; `was` is its word so far. It takes that facing itself. */
unsigned pe_re2_climb_word(PeRe2Climber *c, unsigned was);
/* How a surface's code in that word (its third digit) lies: RotMatrix's angles */
void pe_re2_climb_lies(unsigned code, int16_t rot[3]);
/* One on the floor that may climb now (Em22_mv0f: Type 0x10, under 50 life, 1 decision in 4) */
int pe_re2_climb_may(int kind, unsigned type, int life, int rnd);
void pe_re2_climb_starts(PeRe2Climber *c, int kind, const int pos[3], int facing, int floor);
/* One off the floor is hit, and maybe killed: it falls, unless nothing hurts it now. 0 when it doesn't. */
void pe_re2_climb_leap_hit(PeRe2Climber *c, int kind, const int pos[3], int facing, int floor, int dead);
int pe_re2_climb_hit(PeRe2Climber *c, int dead);
/* A frame of one that isn't on the floor */
PeRe2ClimbStep pe_re2_climb_step(PeRe2Climber *c, const PeRe2ClimbView *v);
/* Does it hear her (Em22_search_lv0)? Up close, a step; from any distance, running or a shot */
int pe_re2_licker_hears(const PeRe2ClimbView *v);
/* Em22_search_lv1 (Em24's the same): one that heard her rears and listens again; then a shot or a run anywhere, or her
 * moving within 5000, and it goes for her. */
int pe_re2_licker_listens(const PeRe2ClimbView *v);
/* Em22_Wall_escape: one on the floor `spd` a frame turns away from a wall 1800 ahead of it, the way it began. `state`
 * is kept between frames, 0 to begin with. What it turns by, 0 with none there. */
int pe_re2_licker_turns_away(const PeRe2RoomCollision *room, int floor, const int pos[3], int facing, int spd, int *state);

#endif
