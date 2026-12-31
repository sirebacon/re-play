#ifndef PE_RE_FINESSE_H
#define PE_RE_FINESSE_H

#include <stddef.h>
#include <stdint.h>

/* Finesse: how somebody else who is played (PeReGamePack.sub_players) fights her own way in the host's fights, in
 * place of powers she hasn't got. Three parts, each off when its numbers are 0, and all RE-Play's own (no source
 * game has them):
 *
 *   aimed shot   With her turn ready, she steadies her aim by standing still: her next attack hits harder, up to
 *                `aim_most` percent once she has waited `aim_frames`. Moving starts it again; acting spends it.
 *                With `aim_menu`, the host's menu has an entry of that name in place of her powers: it can be
 *                picked only once she is at her steadiest, and only it takes the aim (her plain attacks don't).
 *   sidestep     A press of the host's dodge button, while she is free, takes her `step_reach` along the way she
 *                faces in `step_frames`; no blow lands on her meanwhile (a hold doesn't start either). Then
 *                `step_rest` frames before the next.
 *   quiet steps  In the field the enemies notice her nearer (`notice_reach` percent of the room's reach) and more
 *                slowly (`notice_slow` percent of its time). The noise of her shots is heard as anyone's.
 *
 * Game-neutral: a game pack gives the numbers, the host feeds the steps below and does what they say. */

typedef struct PeReFinesseRule {
    const char *name;           /* what the host's menus and help call it */
    int aim_frames;             /* battle frames of standing still with her turn ready to the steadiest; 0: no aimed shot */
    int aim_most;               /* her attack's damage then, in percent of its own (more than 100) */
    int step_frames;            /* battle frames a sidestep lasts, while no blow lands; 0: no sidestep */
    int step_rest;              /* battle frames after one before the next can start */
    int step_reach;             /* how far it takes her, in the game's own room units */
    int notice_reach;           /* percent of the room's notice reach the field's enemies notice her at; 0: as anyone */
    int notice_slow;            /* percent of the time they take to; 0: as anyone */
    const char *aim_menu;       /* the menu entry that fires the aimed shot; NULL: her plain attacks take the aim */
    const char *aim_about;      /* the help line the menu shows for it */
} PeReFinesseRule;

/* The rule as it can be played, or NULL when a number is out of what RE-Play can show and test: a wait of up to 10 s
 * (600 frames) to aim, from 101 to 500 percent; a sidestep of up to 60 frames, 600 frames' rest and 5000 units; noticed
 * at up to 200 percent of the reach and 1000 percent of the time. No part may be negative. With NULL, `why` (n bytes)
 * says which number, for the log. */
const PeReFinesseRule *pe_re_finesse_usable(const PeReFinesseRule *r, char *why, size_t n);

/* ---- aimed shot ---- */
typedef struct {
    int steady;                 /* frames she has stood still with her turn ready, up to aim_frames */
    int spent;                  /* the percent her attack under way does, 100 for none: from her last act's start to its end */
} PeReAim;

/* One battle frame: `ready`, her turn is ready to act; `moved`, she moved since the last. The percent her attack
 * would do if she acted now. */
int pe_re_aim_step(PeReAim *a, const PeReFinesseRule *r, int ready, int moved);
/* She starts an act (her turn spent): it takes the steadiness she had, which starts again from none. With the
 * rule's aim_menu, only an act that `aimed` (the menu's entry) takes it; any other does as it would. */
void pe_re_aim_act_as(PeReAim *a, const PeReFinesseRule *r, int aimed);
/* 1 once she is at her steadiest: the menu's entry can be picked. */
int pe_re_aim_ready(const PeReAim *a, const PeReFinesseRule *r);
/* 1 when the rule fires its aimed shot from a menu entry. */
int pe_re_aim_by_menu(const PeReFinesseRule *r);
/* What a hit of the act under way does instead of `damage` (at least 1 for a hit that did any). */
int pe_re_aim_hit(const PeReAim *a, int damage);
/* The act is over, or was given up: its hits do as they would. */
void pe_re_aim_done(PeReAim *a);
/* The percent of `steady` frames (100 with none, aim_most at aim_frames, evenly between). */
int pe_re_aim_percent(const PeReFinesseRule *r, int steady);

/* ---- sidestep ---- */
typedef struct {
    int left;                   /* frames of the sidestep still to come */
    int rest;                   /* frames before the next may start */
    int done;                   /* of step_reach come so far */
} PeReSidestep;

/* One battle frame: `press`, the dodge button was pressed this frame; `free`, she can move herself (not held,
 * struck, down, in a menu). 1 while she is sidestepping, with how far this frame takes her (room units, along her
 * facing) in *move; 0 and *move 0 otherwise. A sidestep under way ends at once when she is no longer free. */
int pe_re_sidestep_step(PeReSidestep *s, const PeReFinesseRule *r, int press, int free, int *move);
/* 1 while a sidestep is under way: blows don't land. */
int pe_re_sidestep_dodging(const PeReSidestep *s);
void pe_re_sidestep_reset(PeReSidestep *s);

/* ---- quiet steps ---- */
/* The field's notice reach and time for her: `reach` and `ticks` as the room's rules have them, scaled by the rule
 * (as they are with none, or with none for this). */
double pe_re_finesse_notice_reach(const PeReFinesseRule *r, double reach);
unsigned pe_re_finesse_notice_ticks(const PeReFinesseRule *r, unsigned ticks);
/* 1 when the rule has quiet steps at all. */
int pe_re_finesse_quiet(const PeReFinesseRule *r);

/* ---- signs ----
 * How she looks while a part is at work, so the player sees it: the host tints her drawing by `rgb` (128ths of
 * each channel, 128 as she is). Steadying: from as she is toward gold as her aim steadies; steady: a brighter
 * gold that breathes on `frame` (any count that goes up one a battle frame), until she acts or moves; sidestep:
 * pale for the whole of it. */
typedef enum { PE_RE_SIGN_NONE, PE_RE_SIGN_STEADYING, PE_RE_SIGN_STEADY, PE_RE_SIGN_SIDESTEP } PeReSign;
/* Which signs the player wants, each a switch in RE-Play's menu, all on at first: the one setting for every host. */
typedef struct { int aim, dodge, quiet; } PeReFinesseSigns;
PeReFinesseSigns *pe_re_finesse_signs(void);
PeReSign pe_re_finesse_sign(const PeReFinesseRule *r, const PeReAim *a, const PeReSidestep *s, unsigned frame,
                            uint8_t rgb[3]);

#endif
