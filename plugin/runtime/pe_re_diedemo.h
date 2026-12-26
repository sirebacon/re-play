#ifndef PE_RE_DIEDEMO_H
#define PE_RE_DIEDEMO_H
/* Game-neutral death-demo sequence controller (delay -> fade-to-black ramp -> clear effects ->
 * orbit/hold -> done). Per-game wait and camera tables live in *_re2.{h,c}. */
#include <stdint.h>

enum {
    PE_DIEDEMO_IDLE = 0,
    PE_DIEDEMO_DELAY,      /* wait for enemy kill animation before fading */
    PE_DIEDEMO_FADE,       /* fade-to-black ramp (0x400..0x7FFF) */
    PE_DIEDEMO_HOLD,       /* camera orbit / "YOU DIED" hold */
    PE_DIEDEMO_DONE
};

typedef struct {
    int16_t radius, p_radius, add_pos;
    int16_t p_rad, p_theta, m_rad, m_theta;
    int16_t view_y;
    uint16_t hold_frames;
    uint8_t r_obj, r_ptr;
    uint16_t delay_frames;
    uint16_t extra_frames;
} PeReDieCut;

typedef struct {
    int state;             /* PE_DIEDEMO_* */
    int blood;             /* 1: blood/enemy kill ramp (+24 accel), 0: timer/plain ramp (+2 accel) */
    int wait_left;         /* frames remaining in PE_DIEDEMO_DELAY or PE_DIEDEMO_HOLD */
    int fade_pos;          /* 0x400..0x7FFF */
    int fade_spd;          /* current fade step */
    int fade_acc;          /* fade acceleration */
    int phase;             /* 0..2 three-frame phase counter */
    int esp_cleared;       /* 1 once the caller has been signalled to clear transient ESP effects */
    PeReDieCut cut;
} PeReDieDemo;

typedef struct {
    int state;             /* PE_DIEDEMO_* after this tick */
    int fade_alpha;        /* 0..255 screen fade darkness */
    int clear_esp;         /* 1 on the exact frame transient ESP effects should be cleared (Esp_die) */
    int done;              /* 1 when sequence finished */
} PeReDieStep;

typedef struct {
    int32_t eye[3];        /* camera position (View_p) */
    int32_t look[3];       /* camera look-at target (View_r) */
    int32_t radius;        /* current orbit radius */
    int32_t theta;         /* orbit angle in 4096ths (0..4095) */
    int32_t add_pos;       /* current vertical camera rise step */
    int32_t p_radius;      /* radius shrink per frame */
    int32_t p_rad;         /* angle decrement per frame */
    int32_t d_add_pos;     /* vertical rise acceleration per frame */
} PeReDieCamera;

void pe_re_diedemo_init(PeReDieDemo *d);
void pe_re_diedemo_start(PeReDieDemo *d, const PeReDieCut *cut, int blood, int alt_fx);
void pe_re_diedemo_tick(PeReDieDemo *d, PeReDieStep *out);
void pe_re_diedemo_spiral_init(PeReDieCamera *c, const PeReDieCut *cut, const int32_t target[3], int mirror);
void pe_re_diedemo_spiral_step(PeReDieCamera *c, const int32_t target[3]);

#endif
