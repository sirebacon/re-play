/* RE2's partner among the room's enemies (SPL_AUTO.C): what she knows of them each frame of hers, Ada's shots and which
 * enemies go for her. RE-Play's own code; the rules are pe_enemy_partner_re2.h's. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_enemy_partner_re2.h"
#include "pe_re_game_re2.h"
#include "pe_re_scd.h"
#include "pe_re_walls.h"

enum { ADA = 0x41, SHERRY = 0x45, SHERRY_LIES = 0x4F, SPL_SHOOTING_CLIPS = PE_RE_CLIP_SUB0, MUZZLE = 11, HER_SHOT = 15 };

static struct {
    const PeReSession *of;
    unsigned loads;
    int id;
    PeRe2Partner p;
    int moved_on;
} s_her;                                       /* not saved: begun again in each room */

typedef struct { PeReSession *s; char asset[PE_IMP_ID_MAX]; } Clips;
static int frames(int clip, void *ctx) {
    const Clips *c = ctx;
    const int n = pe_re_session_asset_frames(c->s, c->asset, (unsigned)clip);
    return n > 0 ? n : 1;
}

static int clear(const PeRe2RoomCollision *room, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *f, unsigned walls) {
    enum { NECK = 1500 };
    const int a[3] = {(int)her->x, (int)her->y - NECK, (int)her->z}, b[3] = {(int)f->x, (int)f->y - NECK, (int)f->z};
    return !room || !pe_re_walls_between(room, a, b, walls, 1);
}

/* The enemies as she has them: the room's, and in a fight those in it where it has them (its place is the slot's) */
static int foes(PeReSession *s, const PeRe2RoomCollision *room, const PeRe2PartnerPlace *her, PeRe2PartnerFoe *out) {
    const int fight = s->partner.fight;
    for (int i = 0; i < 16; i++) {
        const int16_t *w = s->run.works[2 + i];
        const PeRePartnerFoe *in = &s->partner.foe[i];
        const unsigned type = (uint16_t)w[PE_RE_MEMBER_TYPE];
        PeRe2PartnerFoe *f = &out[i];
        *f = (PeRe2PartnerFoe){.kind = w[PE_RE_MEMBER_ID], .x = w[PE_RE_MEMBER_POS_X], .y = w[PE_RE_MEMBER_POS_Y], .z = w[PE_RE_MEMBER_POS_Z],
                               .out = !((uint16_t)w[0] & 1u) || type & 0xC000 || s->run.em_dead[i], .lies = (type & 0x2000) != 0, .width = 450};
        if (fight && s->partner.in >> i & 1) {
            f->out = in->dead, f->x = in->x, f->z = in->z, f->y = in->y;
            f->lies = in->lies, f->floored = in->floored, f->width = in->width, f->players = in->players;
            if (in->safe && !s_her.p.safe[i]) s_her.p.safe[i] = 1;
        }
        if (f->out) continue;
        f->seen = clear(room, her, f, PE_RE2_PARTNER_SIGHT_WALLS), f->open = clear(room, her, f, PE_RE2_PARTNER_SHOT_WALLS);
    }
    return 16;
}

static void shoots(PeReSession *s, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *f, int n, Clips *clips) {
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[1];
    const PeRe2PartnerShot shot = pe_re2_partner_shoots(&s_her.p, her, f, n, frames, clips);
    w[PE_RE_MEMBER_CDIR_Y] = (int16_t)((w[PE_RE_MEMBER_CDIR_Y] + shot.turn) & 4095);
    pe_re_scd_partner_shows(run, SPL_SHOOTING_CLIPS, (unsigned)shot.clip, (unsigned)shot.frame, shot.back);
    if (shot.fires) {
        static const int k_at[3] = {0x8A, 0x267, 8};
        pe_re_scd_partner_flash(run, MUZZLE, k_at, 0x30A0E00), pe_re_scd_partner_flash(run, MUZZLE, k_at, 0x1000E00);
        pe_re_scd_partner_cries(run, HER_SHOT);        /* (Esp_07, with its Padd0 set: sound 0x1F) */
        if (shot.foe >= 0 && s->partner.in >> shot.foe & 1)
            s->partner.hit[shot.foe].damage = (int16_t)shot.damage, s->partner.hit[shot.foe].column = (uint8_t)shot.column;
    }
    if (shot.over) pe_re_scd_partner_rests(run);
}

void pe_re2_partner_frame(PeReSession *s, const PeRe2RoomCollision *room) {
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[1];
    const int16_t *me = run->works[0];
    const int id = w[PE_RE_MEMBER_ID], sherry = id == SHERRY || id == SHERRY_LIES;
    if (s_her.of != s || s_her.loads != s->room_loads || s_her.id != id) {
        s_her.of = s, s_her.loads = s->room_loads, s_her.id = id, s_her.moved_on = 0;
        pe_re2_partner_begin(&s_her.p);
    }
    Clips clips = {s, ""};
    snprintf(clips.asset, sizeof clips.asset, "re2:enemy/em%02x/sub0", (unsigned)id & 0xFF);
    const PeRe2PartnerPlace her = {w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Y], w[PE_RE_MEMBER_POS_Z], w[PE_RE_MEMBER_CDIR_Y] & 4095};
    const PeRe2PartnerPlace player = {me[PE_RE_MEMBER_POS_X], me[PE_RE_MEMBER_POS_Y], me[PE_RE_MEMBER_POS_Z], me[PE_RE_MEMBER_CDIR_Y] & 4095};
    PeRe2PartnerFoe f[16];
    const int n = foes(s, room, &her, f), looked = !s_her.p.clock;
    if (pe_re2_partner_look(&s_her.p, &her, &player, f, n)) s_her.moved_on = 1;
    else if (looked) s_her.moved_on = 0;
    __typeof__(run->partner_mind) *m = &run->partner_mind;
    const int near = s_her.p.near[0];
    m->type = (uint8_t)s_her.p.type, m->moved_on = (uint8_t)s_her.moved_on;
    m->hangs_back = (uint8_t)pe_re2_partner_hangs_back(s_her.p.type, sherry);
    m->sees = near >= 0;
    if (near >= 0) m->x = (int16_t)lround(f[near].x), m->z = (int16_t)lround(f[near].z), m->dist = s_her.p.dist[0];
    m->player_moves = (uint8_t)s->partner.player_moves;
    m->aims = 0;
    /* their lives are a fight's: in the room she holds her fire */
    if (id != ADA || !s->partner.fight) {
        if (pe_re_scd_partner_shoots(run)) pe_re_scd_partner_rests(run);
        return;
    }
    if (pe_re_scd_partner_shoots(run)) shoots(s, &her, f, n, &clips);
    else if (run->partner_routine < 2)
        m->aims = (uint8_t)pe_re2_partner_aims(&s_her.p, &her, f, n, run->partner_routine == 1, run->partner_life_u != 0, s->partner.fires,
                                               (int)hypot(player.x - her.x, player.z - her.z));
}

int pe_re2_partner_wanted(const PeReSession *s, unsigned slot, unsigned kind, double her_dist, double player_dist) {
    const int here = s_her.of == s && s_her.loads == s->room_loads;
    const PeRe2PreyView v = {here ? pe_re2_partner_mark(&s_her.p, (int)slot) : 0, (int)her_dist, (int)player_dist,
                             pe_re_scd_partner_life(&s->progress.flags)};
    return pe_re2_partner_prey((int)kind, &v);
}

int pe_re2_partner_blow(unsigned kind) { return kind == 0x26 ? PE_RE_PARTNER_SPARED : PE_RE_PARTNER_PUSHED; }
