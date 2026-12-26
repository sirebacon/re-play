#ifndef PE_RE_DIEDEMO_H
#define PE_RE_DIEDEMO_H
/* A death, from the blow to the title: the picture turns white while the world runs at a third of its speed, the
 * room's picture is gone and a camera circles the body over black, then the words come, and it all goes dark.
 * Game-neutral: the numbers, the words and which death gets which camera are the game's (PeReDeathRules, from its
 * pack; RE2's are pe_re_diedemo_re2.c, from its DIEDEMO.C). The caller says where things stand and draws a frame. */
#include <stddef.h>
#include <stdint.h>

#include "pe_re_scd.h"          /* PeReRoomLight */

enum {
    PE_DIEDEMO_IDLE = 0,
    PE_DIEDEMO_DELAY,           /* the killing blow still plays: nothing shows yet */
    PE_DIEDEMO_FADE,            /* the picture turns white (0x400..0x7FFF) */
    PE_DIEDEMO_CUT,             /* all white: the room is taken away and the camera put in its place */
    PE_DIEDEMO_PAUSE,           /* the camera circles the body */
    PE_DIEDEMO_MAIN,            /* the words come */
    PE_DIEDEMO_OUT,             /* the camera lifts away, and the picture goes dark */
    PE_DIEDEMO_DONE
};

/* A camera round the body: how far and how fast it closes in (a frame), how it climbs, which way it circles and from
 * which angle, by whether the killer faces her front (m_) or her back (p_); its height over the part it looks at; how
 * long before the words; and the part, the player's (r_obj 0) or the killer's (1). */
typedef struct PeReDieCut {
    int16_t radius, p_radius, add_pos;
    int16_t p_rad, p_theta, m_rad, m_theta;
    int16_t view_y;
    uint16_t hold_frames;
    uint8_t r_obj, r_ptr;
    int16_t d_add_pos;
} PeReDieCut;

/* One piece of the words' picture on the game's 320 x 240 screen, its corners top left, top right, bottom left, bottom
 * right; blend: the machine's four ways to mix (0 half and half, 1 added), -1 solid */
typedef struct PeReDieQuad {
    int16_t x[4], y[4];
    uint8_t u[4], v[4];
    uint8_t rgb[4][3];
    int8_t blend;
} PeReDieQuad;
#define PE_RE_DIE_QUADS 640
typedef struct PeReDieCard {
    int count;                  /* drawn in this order */
    PeReDieQuad quad[PE_RE_DIE_QUADS];
} PeReDieCard;

/* Who died and how: the state (PE_RE_PLAYER_DIED or _DIED_HELD), the killer's kind (-1: none), type word and blow, and
 * the player */
typedef struct PeReDeath {
    int state, kind;
    unsigned type;
    int blow;
    unsigned player;
} PeReDeath;

typedef struct PeReDeathRules {
    /* The camera of a death: 1 when it is one of the killer's own (*cut its camera, and the scene has its blood),
     * 0 for any other (*cut the plain camera). *delay: the frames of the killing blow before the scene begins. */
    int (*cut)(const PeReDeath *death, PeReDieCut *cut, int *delay);
    /* The words, one frame on (frame 0 starts them) */
    void *(*card_new)(int blood);
    void (*card_step)(void *card, PeReDieCard *out);
    /* The words' picture (a Pictures asset without its game, "died/00") and sound table for a player */
    const char *(*picture)(unsigned player);
    int main_frames, out_frames, dark_from;     /* how long the words stand, the way out takes, and where in it the dark begins */
    /* what the killer's kind and type word keep hidden from the scene, `dist` from the body */
    int (*hides)(int kind, unsigned type, double dist);
} PeReDeathRules;

typedef struct PeReDieCamera {
    int32_t eye[3];             /* camera position (View_p) */
    int32_t look[3];            /* camera look-at target (View_r) */
    int32_t radius;             /* current orbit radius */
    int32_t theta;              /* orbit angle in 4096ths */
    int32_t add_pos;            /* current vertical camera rise step */
    int32_t p_radius;           /* radius shrink per frame */
    int32_t p_rad;              /* angle decrement per frame */
    int32_t d_add_pos;          /* vertical rise acceleration per frame */
} PeReDieCamera;
/* The projection distance of the scene (SetGeomScreen 0xD0) */
#define PE_RE_DIE_DISTANCE 0xD0

typedef struct PeReDieDemo {
    int state;                  /* PE_DIEDEMO_* */
    int blood;                  /* the killer's own death: the fast white, its camera, blood and sound */
    int hidden;                 /* nobody is shown, only the words (the escape clock ran out) */
    int delay;
    int ctr;                    /* the state's frames */
    int fade_pos, fade_spd, fade_acc;
    int phase;                  /* 0..2: the world runs one frame of three while it turns white */
    int kido, kido_add;         /* the fade after it: what it takes or gives, and by how much a frame (< 0: none) */
    int kido_dark;              /* it is the dark's, not the white's */
    PeReDieCut cut;
    PeReDieCamera camera;
    PeReRoomLight light;
    const PeReDeathRules *rules;
    void *card;
    PeReDieCard drawn;
} PeReDieDemo;

/* Where things are this frame, in room units: the part the camera looks at, the player's root part, the way she faces
 * (4096ths, 0 along +x), whether the killer looks the same way, and the lights of the room's camera */
typedef struct PeReDieWorld {
    int32_t target[3], root[3];
    int facing, same_way;
    PeReRoomLight room;
} PeReDieWorld;

typedef struct PeReDieStep {
    int state;                  /* PE_DIEDEMO_* after this tick */
    int white, dark;            /* 0..255 added to the picture, taken from it */
    int stands;                 /* 1: the world stands still this frame */
    int scene;                  /* 1: the room's picture is gone, and the camera and lights below are used */
    int clear_esp;              /* 1 on the exact frame transient effects are cleared (Esp_die) */
    int sound;                  /* 1 on the frame the words' sound plays */
    int32_t eye[3], look[3];
    PeReRoomLight light;
    const PeReDieCard *card;    /* NULL: no words */
    int done;
} PeReDieStep;

/* Begin: `blood` as rules->cut answered. Without rules only the white is played, and it is done. */
void pe_re_diedemo_start(PeReDieDemo *d, const PeReDeathRules *rules, const PeReDieCut *cut, int blood, int delay);
void pe_re_diedemo_tick(PeReDieDemo *d, const PeReDieWorld *world, PeReDieStep *out);
void pe_re_diedemo_end(PeReDieDemo *d);

void pe_re_diedemo_spiral_init(PeReDieCamera *c, const PeReDieCut *cut, const int32_t target[3], int facing, int same_way);
void pe_re_diedemo_spiral_step(PeReDieCamera *c, const int32_t target[3]);

/* The console's sine and cosine, 4096 to a turn and to one */
int pe_re_die_sin(int angle);
int pe_re_die_cos(int angle);

#endif
