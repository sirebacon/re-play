#ifndef PE_RE_SPARE_H
#define PE_RE_SPARE_H
/* Meshes a person's model has past its skeleton's parts: another hand, shown in the usual one's place while they hold
 * something, and things that hang on them (hair, a pendant), some of which swing. Each game's battle rules list its
 * own (PeReBattleRules.spares). */

/* How a hanging part swings: how far below its joint its two lags are taken (`down`), what is added to that in the
 * room's height (`sink`), how hard it is pulled back (`pull`), what its speed keeps (a `drag`th is lost a tick), and
 * the angle it is pulled to (`rest`); [0] is its sway about z, [1] about x. Angles are 4096ths of a turn. */
typedef struct { short down[2], sink[2], pull[2], drag[2], rest[2]; } PeReSwing;
typedef struct {
    unsigned char mesh, on;      /* the part of the model drawn, and the part it hangs from (a skeleton's, or an earlier mesh here) */
    short at[3];                 /* from that part, in the model's units */
    const PeReSwing *swing;      /* NULL: it is stiff */
    unsigned char beside;        /* 1: placed where its root `on` is, but not turned with it (the root's twin, not hung on it) */
} PeReSparePart;
enum { PE_RE_SPARE_PARTS = 4, PE_RE_SPARE_CARRIED = 2 };
typedef struct PeReSpares {
    unsigned kind;
    unsigned char hand, hand_mesh;      /* part `hand` is drawn from mesh `hand_mesh` when the person's behaviour has a bit of hand_type */
    unsigned short hand_type;
    unsigned char parts, needs_flag;    /* the hanging ones show while the game's flag is on, or (needs_flag 0) always, or
                                         * (PE_RE_SPARE_CARRIED) once what they carry begins to come out (pe_re_carrier.h) */
    unsigned char flag_group, flag;
    unsigned char runs;                 /* how far this person goes in a tick at a run, in their own game */
    PeReSparePart part[PE_RE_SPARE_PARTS];
} PeReSpares;

/* What a kind of `game`'s has, or NULL */
const PeReSpares *pe_re_spares_of(const char *game, unsigned kind);
/* The mesh drawn for skeleton part `part` */
unsigned pe_re_spare_mesh(const PeReSpares *s, unsigned behaviour, unsigned part);

typedef struct {
    int on;                      /* 0: it hangs at rest where it is first seen */
    double t[3];                 /* its joint in the room */
    int x, y, z;                 /* its angles */
    int speed[2];                /* of its sway about z and x */
} PeReSwung;
/* One of the game's ticks (30 a second) for a part whose parent is now turned by `r` at `t` in the room, its owner facing `yaw`.
 * fastest: how far along the floor a tick can pull it, 0 for any (the host's player runs faster than who they stand for) */
void pe_re_swing_step(const PeReSparePart *part, PeReSwung *s, double r[3][3], const double t[3], int yaw, int fastest);
/* How the part is turned in the room */
void pe_re_swing_turn(const PeReSwung *s, double out[3][3]);
#endif
