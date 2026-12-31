/* Skeleton animation retargeting (imported human clips -> live PE1 Aya skeleton).
 * Split from pe_re_stage.c to isolate bone-chain calibration and quaternion/Euler math. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_stage_internal.h"
#include "pe_re_stage_touch.h"
#include "pe_re_aside.h"
#include "pe_re_ahead.h"
#include "pe_re_clips.h"
#include "pe_re_game_pack.h"
#include "pe_imp.h"
#include "pe_imp_pe.h"
#include "pe_mod_host.h"
#include "pe1/player_entity.h"

#define RETARGET_TURN_RADIANS (3.14159265358979323846 / 2048.0)

static void climb_source_tree(const PeImpModel *model, int bone, int8_t *commands, int *count) {
    commands[(*count)++] = -1;
    commands[(*count)++] = (int8_t)bone;
    for (unsigned child = (unsigned)bone + 1; child < model->bones; child++)
        if (model->parent[child] == bone) climb_source_tree(model, (int)child, commands, count);
    commands[(*count)++] = -2;
}

static int wrap_angle12(int d) {
    d &= 0xFFF;
    return d >= 0x800 ? d - 0x1000 : d;
}

/* Scale vertical root translation by Aya's live hip height vs the RE2 source rig's standing height
 * so crouching, stumbling, and floor-grabbed animations keep Aya's feet planted on the floor. */
static double retarget_height_ratio(double idle_y, int src_up, double scale) {
    if (scale <= 0.0 || !src_up || fabs(idle_y) < 1e-3) return 1.0;
    const double src_y = fabs((double)src_up / scale);
    if (src_y < 1e-3) return 1.0;
    double r = fabs(idle_y) / src_y;
    if (r < 0.75) r = 0.75;
    if (r > 1.35) r = 1.35;
    return r;
}

/* When Aya's arm chain has a clavicle bone (skip > 0), blend 25% of the upper arm's angular delta
 * from idle onto the clavicle so shoulders follow arm raises, push-offs, and paired bite poses. */
static void blend_clavicle(int clav_out[3], const int clav_idle[3],
                           const int upper_out[3], const int upper_idle[3]) {
    for (int a = 0; a < 3; a++) {
        const int delta = wrap_angle12(upper_out[a] - upper_idle[a]);
        clav_out[a] = (clav_idle[a] + delta / 4) & 0xFFF;
    }
}

static void climb_source_angles(const int16_t *sample, unsigned bones, int angles[][3]) {
    /* Convert imported XYZ Euler order and align source +X with PE -Z. */
    const PeM3 basis = {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}};
    for (unsigned i = 0; i < bones; i++) {
        PeM3 rotation;
        pe_re_stage_source_rotation(sample + 3 + 3 * i, rotation);
        if (i == 0) pe_imp_mm(basis, rotation, rotation);
        pe_imp_to_yxz(rotation, angles[i]);
    }
}

/* Her idle doesn't let her arms hang as the source's standing pose does, so matching the two turns an arm wrong by all that is
 * between them. A PE bone lies along its own z and the source's along the way to its child: swing `corr` (the source bone's
 * turn to hers) the shortest way that lays the one on the other. What it turns about its own length stays as the poses have it. */
static void lay_along(PeM3 corr, const double hers[3], const double source[3]) {
    double at[3], axis[3];
    pe_imp_mv(corr, hers, at);
    const double c = at[0] * source[0] + at[1] * source[1] + at[2] * source[2];
    for (int i = 0; i < 3; i++) axis[i] = at[(i + 1) % 3] * source[(i + 2) % 3] - at[(i + 2) % 3] * source[(i + 1) % 3];
    if (c < -0.999) return;                     /* straight back: no way is the shortest */
    const double k = 1 / (1 + c);
    const PeM3 swing = {{c + k * axis[0] * axis[0], k * axis[0] * axis[1] - axis[2], k * axis[0] * axis[2] + axis[1]},
                        {k * axis[0] * axis[1] + axis[2], c + k * axis[1] * axis[1], k * axis[1] * axis[2] - axis[0]},
                        {k * axis[0] * axis[2] - axis[1], k * axis[1] * axis[2] + axis[0], c + k * axis[2] * axis[2]}};
    pe_imp_mm(swing, corr, corr);
}
/* Where in a limb's chain the source's three bones start. Hers may begin with a shoulder or a hip that the source's has none of:
 * an arm's hand is its part with the most vertices (fingers come after it), as the importer's own labels have it; a leg ends in its foot. */
static int limb_starts(const PeImpMd *to, const PeImpChain *chain, int arm) {
    int end = chain->n - 1;
    if (arm) {
        end = 0;
        for (int i = 1; i < chain->n; i++) if (to->ptab[chain->p[i]].vc > to->ptab[chain->p[end]].vc) end = i;
    }
    return end > 2 ? end - 2 : 0;
}
/* The upper arm, the forearm, and the hand, which goes on the way its forearm does */
static void arms_along(PeImpCorr *correction, const PeImpModel *model, const RenderObjectEntity *aya, const PeImpMd *to,
                       const PeImpChain chains[CH_COUNT]) {
    static const int first[] = {12, 9};
    for (int arm = 0; arm < 2; arm++) {
        const PeImpChain *chain = &chains[arm ? CH_ARMB : CH_ARMA];
        const int skip = limb_starts(to, chain, 1);
        for (int bone = 0; bone < 3 && bone + skip < chain->n; bone++) {
            const int part = chain->p[bone + skip], child = bone < 2 ? bone + 1 : 2;
            if (child + skip >= chain->n || !correction->has[part]) continue;
            const int32_t *rel = model->rel[first[arm] + child];
            const double far = sqrt((double)rel[0] * rel[0] + (double)rel[1] * rel[1] + (double)rel[2] * rel[2]);
            const double hers[3] = {0, 0, aya->parts[chain->p[child + skip]].translation_z < 0 ? -1 : 1};
            if (far > 0) lay_along(correction->m[part], hers, (const double[3]){rel[0] / far, rel[1] / far, rel[2] / far});
        }
    }
}

/* The tip of the nose, in the head's own frame: the point furthest forward of those in the middle of the face */
static int source_nose(const PeImpModel *model, double out[3]) {
    if (model->parts <= 8) return 0;
    const PeImpPart *head = &model->part[8];
    int best = 0;
    for (unsigned i = 0; i < head->tris + head->quads; i++) {
        const PeImpFace *face = i < head->tris ? &head->tri[i] : &head->quad[i - head->tris];
        for (int c = 0; c < (i < head->tris ? 3 : 4); c++) {
            const int16_t *v = face->v[c];
            if (abs(v[2]) <= 16 && v[0] > best) best = v[0], out[0] = v[0], out[1] = v[1], out[2] = v[2];
        }
    }
    return best > 0;
}
/* hers looks along her head's y */
static int aya_nose(const RenderObjectEntity *aya, int head, double out[3]) {
    const RenderObjectPart *part = &aya->parts[head];
    int best = 0;
    if (!aya->vertices || part->vertex_start + part->vertex_count > aya->header->vertex_count) return 0;
    for (int i = 0; i < part->vertex_count; i++) {
        const RenderVec3s *v = &aya->vertices[part->vertex_start + i];
        if (abs(v->x) <= 1 && v->y > best) best = v->y, out[0] = v->x, out[1] = v->y, out[2] = v->z;
    }
    return best > 0;
}
/* The middle of a hand's box, in its own frame. His hands are longer than hers: with only the wrists matched, her
 * fingers end where his palm was */
static void box_middle(const double low[3], const double high[3], double out[3]) {
    for (int k = 0; k < 3; k++) out[k] = (low[k] + high[k]) / 2;
}
static int source_hand(const PeImpModel *model, unsigned bone, double out[3]) {
    double low[3] = {1e9, 1e9, 1e9}, high[3] = {-1e9, -1e9, -1e9};
    if (bone >= model->parts) return 0;
    const PeImpPart *hand = &model->part[bone];
    for (unsigned i = 0; i < hand->tris + hand->quads; i++) {
        const PeImpFace *face = i < hand->tris ? &hand->tri[i] : &hand->quad[i - hand->tris];
        for (int c = 0; c < (i < hand->tris ? 3 : 4); c++)
            for (int k = 0; k < 3; k++) low[k] = fmin(low[k], face->v[c][k]), high[k] = fmax(high[k], face->v[c][k]);
    }
    if (low[0] > high[0]) return 0;
    box_middle(low, high, out);
    return 1;
}
static int aya_hand(const RenderObjectEntity *aya, int part_index, double out[3]) {
    const RenderObjectPart *part = &aya->parts[part_index];
    double low[3] = {1e9, 1e9, 1e9}, high[3] = {-1e9, -1e9, -1e9};
    if (!aya->vertices || !part->vertex_count || part->vertex_start + part->vertex_count > aya->header->vertex_count) return 0;
    for (int i = 0; i < part->vertex_count; i++) {
        const RenderVec3s *v = &aya->vertices[part->vertex_start + i];
        const double at[3] = {v->x, v->y, v->z};
        for (int k = 0; k < 3; k++) low[k] = fmin(low[k], at[k]), high[k] = fmax(high[k], at[k]);
    }
    box_middle(low, high, out);
    return 1;
}
/* Where the source's joints and nose are in a frame, in her model's place: her units, the source's +X her -Z.
 * `mid`, a point of each of its bones in the bone's own frame, is added to that bone's place. */
static void source_places(const PeImpModel *model, const int16_t *sample, double scale, const double nose[3],
                          double (*mid)[3], double at[][3], double nose_at[3]) {
    PeM3 turn[PE_IMP_PARTS_MAX];
    double point[3] = {0};
    for (unsigned i = 0; i <= model->bones; i++) {
        const int from = i == model->bones ? 8 : model->parent[i];
        double put[3];
        const double rel[3] = {model->rel[i % model->bones][0], model->rel[i % model->bones][1], model->rel[i % model->bones][2]};
        if (from < 0) for (int k = 0; k < 3; k++) put[k] = sample[k];
        else {
            pe_imp_mv(turn[from], i == model->bones ? nose : rel, put);
            for (int k = 0; k < 3; k++) put[k] += at[from][k];
        }
        if (i == model->bones) {
            memcpy(point, put, sizeof point);
            break;
        }
        memcpy(at[i], put, sizeof put);
        pe_re_stage_source_rotation(sample + 3 + 3 * i, turn[i]);
        if (from >= 0) pe_imp_mm(turn[from], turn[i], turn[i]);
    }
    for (unsigned i = 0; i < model->bones; i++) {
        double off[3];
        pe_imp_mv(turn[i], mid[i], off);
        for (int k = 0; k < 3; k++) at[i][k] += off[k];
        const double x = at[i][0];
        at[i][0] = at[i][2] / scale, at[i][1] /= scale, at[i][2] = -x / scale;
    }
    nose_at[0] = point[2] / scale, nose_at[1] = point[1] / scale, nose_at[2] = -point[0] / scale;
}

/* One of the source's people and Aya, bone for bone */
typedef struct {
    PeImpModel model;
    int8_t commands[3 * PE_IMP_PARTS_MAX];
    PeImpMd from, to;
    PeImpChain chains[CH_COUNT];
    PeImpMap map;                               /* the source's bone for each of her parts, -1 none */
    PeImpFrame idle;                            /* how she stands */
    PeReTouch touch;
    int touch_end[4];
    double source_mid[PE_IMP_PARTS_MAX][3];
    int clav_bone[2], upper_bone[2];
    PeImpCorr correction;                       /* the source bone's turn to hers, as both stand */
    double up, ratio;                           /* the source's root height as its person stands; her height to theirs */
} Rig;
/* The limbs' first bones in the source's human rig: her chains start on her left, the source's limbs on its right */
static const int k_limb_first[] = {12, 9, 5, 2};

/* `player`'s model beside her, standing as frame `frame` of `pose`. 0, or -1 */
static int rig_load(Rig *g, const char *store, const char *game, unsigned player, RenderAnimationDataHeader *pose, int frame) {
    memset(g, 0, sizeof *g);
    if (!g_PlayerEntity || !pose) return -1;
    const RenderObjectEntity *aya = &g_PlayerEntity->render_object;
    if (!aya->header || !aya->matrix_commands || !aya->parts ||
        aya->header->part_count > PE_IMP_PARTS_MAX || pose->last_bone_index >= aya->header->part_count) return -1;
    const int parts = aya->header->part_count;
    /* Live room Aya can use a different mesh and skeleton than the model viewer. */
    const unsigned channels = 3 + 3 * (pose->last_bone_index + 1u);
    const PeImpBuf idle_row = {(uint8_t *)pose, sizeof *pose + channels * 4 * ((pose->frame_count >> 1) + 1u)};
    if (pe_imp_anim_frame(&idle_row, 0, frame, &g->idle)) return -1;

    char model_id[PE_IMP_ID_MAX], why[160];
    const PeReGamePack *pack = pe_re_game_pack(game);
    const PeReSubPlayer *sub = pe_re_sub_player(pack, player);
    const char *player_asset = !pack ? NULL : sub ? sub->model : pack->extra_player_asset && player == pack->extra_player ?
                               pack->extra_player_asset : pack->player_assets[player ? 1 : 0];
    if (!player_asset) return -1;
    snprintf(model_id, sizeof model_id, "%s:%s", game, player_asset);
    if (pe_imp_catalog_model(store, model_id, &g->model, why, sizeof why)) {
        pe_mod_log("pe_re_play", "player model %s: %s", model_id, why);
        return -1;
    }
    const PeImpModel *model = &g->model;
    static const int16_t parent[] = {-1, 0, 1, 2, 3, 1, 5, 6, 0, 0, 9, 10, 0, 12, 13};
    if (model->bones != sizeof parent / sizeof *parent || memcmp(model->parent, parent, sizeof parent)) return -1;
    g->from = (PeImpMd){.parts = model->bones, .cmds = g->commands};
    g->to = (PeImpMd){.parts = parts, .ncmds = aya->header->matrix_command_bytes, .cmds = aya->matrix_commands};
    for (unsigned i = 0; i < model->bones; i++) {
        if (model->parent[i] == -1) climb_source_tree(model, i, g->commands, &g->from.ncmds);
        if (i < model->parts) g->from.ptab[i].vc = model->part[i].tris + model->part[i].quads;
    }
    for (int i = 0; i < parts; i++) g->to.ptab[i].vc = aya->parts[i].vertex_count, g->to.ptab[i].tz = aya->parts[i].translation_z;
    const PeImpChain *chains = g->chains;
    if (pe_imp_chains(&g->to, g->chains)) {
        pe_mod_log("pe_re_play", "retarget target does not have the expected Aya bone chains");
        return -1;
    }
    int *map = g->map.map;
    for (int i = 0; i < PE_IMP_PARTS_MAX; i++) map[i] = -1;
    map[chains[CH_ROOT].p[0]] = 0;
    map[chains[CH_CHEST].p[0]] = 0;
    map[chains[CH_PELVIS].p[0]] = 1;
    map[chains[CH_HEAD].p[chains[CH_HEAD].n - 1]] = 8;
    static const unsigned limbs[] = {CH_ARMA, CH_ARMB, CH_LEGA, CH_LEGB};
    PeReTouch *touch = &g->touch;
    touch->head = chains[CH_HEAD].p[chains[CH_HEAD].n - 1];
    for (int i = 0; i < 2; i++) g->clav_bone[i] = g->upper_bone[i] = -1;
    for (unsigned i = 0; i < 4; i++) {
        const PeImpChain *chain = &chains[limbs[i]];
        const int skip = limb_starts(&g->to, chain, i < 2), first = k_limb_first[i];
        if (i < 2 && skip > 0 && skip < chain->n)
            g->clav_bone[i] = chain->p[skip - 1], g->upper_bone[i] = chain->p[skip];
        for (int bone = 0; bone < 3 && bone + skip < chain->n; bone++) map[chain->p[bone + skip]] = first + bone;
        if (skip + 2 < chain->n) {
            for (int bone = 0; bone < 3; bone++) touch->limb[touch->limbs].part[bone] = chain->p[bone + skip];
            g->touch_end[touch->limbs] = first + 2;
            double his[3], hers[3];
            if (i < 2 && source_hand(model, (unsigned)first + 2, his) && aya_hand(aya, chain->p[skip + 2], hers))
                memcpy(g->source_mid[first + 2], his, sizeof his), memcpy(touch->limb[touch->limbs].mid, hers, sizeof hers);
            touch->limbs++;
        }
    }
    return 0;
}

/* The source's person stands as `still`, a frame of theirs, does: what turns their bones into hers */
static void rig_match(Rig *g, const int16_t *still, double scale) {
    int input[PE_IMP_PARTS_MAX][3];
    PeM3 source_rest[PE_IMP_PARTS_MAX], target_rest[PE_IMP_PARTS_MAX];
    uint8_t source_has[PE_IMP_PARTS_MAX], target_has[PE_IMP_PARTS_MAX];
    climb_source_angles(still, g->model.bones, input);
    pe_imp_world_rotations(&g->from, input, g->model.bones, source_rest, source_has);
    pe_imp_world_rotations(&g->to, g->idle.ang, g->idle.n, target_rest, target_has);
    for (int i = 0; i < g->to.parts; i++) {
        const int source = g->map.map[i];
        if (source < 0 || !source_has[source] || !target_has[i]) continue;
        PeM3 inverse;
        pe_imp_transpose(source_rest[source], inverse);
        pe_imp_mm(inverse, target_rest[i], g->correction.m[i]);
        g->correction.has[i] = 1;
    }
    arms_along(&g->correction, &g->model, &g_PlayerEntity->render_object, &g->to, g->chains);
    g->up = still[1];
    g->ratio = retarget_height_ratio(g->idle.tr[1], still[1], scale);
}

/* The frame in which the person whose moves are in `asset` stands with empty arms, into `out`; 1, 0 when its moves start
 * from standing, -1 when it can't be read */
static int standing(const char *store, const PeReGamePack *pack, const char *asset, unsigned bones,
                    int16_t out[3 + 3 * PE_IMP_MODEL_BONES_MAX]) {
    char id[PE_IMP_ID_MAX], why[160] = "";
    const int move = pack->moves_stand ? pack->moves_stand(asset, id, sizeof id) : -1;
    if (move < 0) return 0;
    PeImpAnimation still = {0};
    const int read = !pe_re_ahead_moves(store, id, &still, why, sizeof why);
    const int usable = read && still.bones == bones && (unsigned)move < still.moves && still.move[move].frames;
    if (usable) memcpy(out, still.move[move].data, (3 + 3 * bones) * sizeof *out);
    else pe_mod_log("pe_re_play", "player clip asset %s: no standing pose in %s", asset, id);
    if (read) pe_imp_animation_free(&still);
    return usable ? 1 : -1;
}

int pe_re_stage_retarget_row(const char *store, const char *game, double scale,
                             const char *asset, unsigned move_index, unsigned player,
                             unsigned expected_frames, const char *stands_as, PeImpBuf *out_row, unsigned *out_frames,
                             int16_t (**out_look)[6]) {
    if (!g_PlayerEntity || !g_PlayerEntity->action_data) return 0;
    RenderAnimationDataHeader *pose = g_PlayerEntity->action_data;
    const PeReGamePack *pack = pe_re_game_pack(game);
    char why[160];
    static Rig rig;                             /* (large; freed below) */
    const PeImpAnimation *animation = NULL;
    int (*packed)[3] = NULL;
    double (*root)[3] = NULL;
    int ok = 0;
    if (rig_load(&rig, store, game, player, pose, (s16)g_PlayerEntity->anim.parts.integer)) goto done;
    if (!(animation = pe_re_clips(store, asset, why, sizeof why))) {
        pe_mod_log("pe_re_play", "player clip asset %s: %s", asset, why);
        goto done;
    }
    const RenderObjectEntity *aya = &g_PlayerEntity->render_object;
    const PeImpModel *model = &rig.model;
    const int parts = rig.to.parts;
    const PeImpFrame *idle = &rig.idle;
    PeReTouch *touch = &rig.touch;
    if (animation->bones != model->bones || move_index >= animation->moves) goto done;
    const PeImpMove *move = &animation->move[move_index];
    if (!move->frames || (expected_frames && move->frames != expected_frames)) goto done;
    const unsigned nframes = move->frames;
    packed = calloc((size_t)nframes * (size_t)parts, sizeof *packed);
    root = calloc(nframes, sizeof *root);
    if (!packed || !root) goto done;
    int input[PE_IMP_PARTS_MAX][3];
    int16_t still[3 + 3 * PE_IMP_MODEL_BONES_MAX];
    const int stand = standing(store, pack, stands_as ? stands_as : asset, model->bones, still);
    if (stand < 0) goto done;
    rig_match(&rig, stand ? still : move->data, scale);
    const double up = rig.up, height_ratio = rig.ratio;
    double nose[3];
    PeReSceneHold hold = {0};
    const int touching = pack->scene_touch && pack->scene_touch(asset, move_index, &hold) && source_nose(model, nose) &&
                         aya_nose(aya, touch->head, touch->face);
    for (int i = 0; i < touch->limbs; i++) if (touch->limb[i].mid[2] != 0) touch->limb[i].mid[2] += copysign(hold.back, touch->limb[i].mid[2]);
    const int left_hand = touch->limbs && rig.touch_end[0] == k_limb_first[0] + 2;
    if (left_hand) for (int k = 0; k < 3; k++) touch->limb[0].bend[k] = hold.elbow[k];
    if (left_hand) touch->limb[0].turned = pe_re_touch_left_hand(hold.fingers, hold.palm, touch->limb[0].turn);
    for (unsigned f = 0; f < nframes; f++) {
        const int16_t *sample = move->data + f * (3 + 3 * model->bones);
        climb_source_angles(sample, model->bones, input);
        pe_imp_retarget_world(&rig.from, input, model->bones, &rig.to, &rig.map, idle->ang, idle->n,
                              &rig.correction, NULL, packed + f * parts);
        for (int side = 0; side < 2; side++) {
            const int cb = rig.clav_bone[side], ub = rig.upper_bone[side];
            if (cb >= 0 && ub >= 0 && cb < idle->n && ub < idle->n)
                blend_clavicle(packed[f * parts + cb], idle->ang[cb], packed[f * parts + ub], idle->ang[ub]);
        }
        for (int k = 0; k < 3; k++) root[f][k] = idle->tr[k];
        root[f][0] += (sample[2] - move->data[2]) / scale;
        root[f][1] += ((sample[1] - up) / scale) * height_ratio;
        root[f][2] -= (sample[0] - move->data[0]) / scale;
        if (touching) {
            double at[PE_IMP_PARTS_MAX][3];
            source_places(model, sample, scale, nose, rig.source_mid, at, touch->face_to);
            for (int i = 0; i < touch->limbs; i++) memcpy(touch->limb[i].to, at[rig.touch_end[i]], sizeof touch->limb[i].to);
            for (int k = 0; k < 3; k++) touch->face_to[k] += hold.lean[k];
            if (left_hand)
                for (int k = 0; k < 3; k++) touch->limb[0].to[k] += hold.left[k];
            pe_re_touch(touch, &rig.to, parts, root[f], packed + f * parts);
        }
    }
    const uint16_t hit[] = {pose->object_value74, pose->object_value76, pose->object_value78, pose->object_value7c};
    ok = !pe_imp_encode_row(nframes, root, packed, parts, hit, out_row);
    if (ok && out_frames) *out_frames = nframes;
    if (ok && out_look && (*out_look = calloc(nframes, sizeof **out_look)))
        for (unsigned f = 0; f < nframes; f++) {
            const int16_t *sample = move->data + f * (3 + 3 * model->bones) + 3;
            memcpy((*out_look)[f], sample, 3 * sizeof *sample);
            memcpy((*out_look)[f] + 3, sample + 3 * 8, 3 * sizeof *sample);    /* bone 8: the head (map above) */
        }
done:
    free(packed);
    free(root);
    pe_imp_model_free(&rig.model);
    memset(&rig.model, 0, sizeof rig.model);
    return ok;
}

int pe_re_stage_stand_in(const char *store, const char *game, double scale, unsigned player,
                         struct RenderAnimationDataHeader *stands, PeReStandIn *out) {
    const PeReGamePack *pack = pe_re_game_pack(game);
    static Rig rig;
    char own[PE_IMP_ID_MAX];
    int16_t still[3 + 3 * PE_IMP_MODEL_BONES_MAX];
    memset(out, 0, sizeof *out);
    int ok = pack && pack->player_moves && !pack->player_moves(player, own, sizeof own) &&
             !rig_load(&rig, store, game, player, stands, 0) && standing(store, pack, own, rig.model.bones, still) == 1;
    if (ok) {
        rig_match(&rig, still, scale);
        out->bones = (int)rig.model.bones;
        for (int b = 0; b < out->bones; b++) out->part[b] = -1;
        for (int i = 0; i < rig.to.parts; i++) {
            const int b = rig.map.map[i];
            if (b < 0 || !rig.correction.has[i] || (!b && i != rig.chains[CH_CHEST].p[0])) continue;   /* the chest bears the arms */
            out->part[b] = i;
            pe_imp_transpose(rig.correction.m[i], out->back[b]);
        }
        out->root = rig.chains[CH_ROOT].p[0];
        out->up = rig.up, out->idle_up = rig.idle.tr[1];
        ok = out->part[0] >= 0 && out->idle_up != 0;
    }
    pe_imp_model_free(&rig.model);
    memset(&rig.model, 0, sizeof rig.model);
    return ok;
}
