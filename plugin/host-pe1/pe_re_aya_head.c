/* Aya's head taken off: every point of that part is drawn in to its joint, on her neck, so the faces that join it to
 * her neck close over it. (The part hidden by its `visible` flag instead, those faces are still drawn, from whatever
 * was last where its points should be.) */
#include <stdlib.h>
#include "pe_imp_pe.h"
#include "pe1/player_entity.h"
#include "pe_re_aya_head.h"

static struct {
    RenderVec3s *at, *was;             /* her head's points in her model, and what they were; NULL: it is on */
    int n;
} s_off;

void pe_re_aya_head_back(void) {
    if (!s_off.was) return;
    /* her model may have been let go of or read again since: only points still as this left them are put back */
    const RenderObjectEntity *o = g_PlayerEntity ? &g_PlayerEntity->render_object : NULL;
    int ours = o && o->header && o->vertices && s_off.at >= o->vertices && s_off.at + s_off.n <= o->vertices + o->header->vertex_count;
    for (int i = 0; ours && i < s_off.n; i++) ours = !s_off.at[i].x && !s_off.at[i].y && !s_off.at[i].z && s_off.at[i].pad == s_off.was[i].pad;
    for (int i = 0; ours && i < s_off.n; i++) s_off.at[i] = s_off.was[i];
    free(s_off.was);
    s_off.was = NULL, s_off.at = NULL, s_off.n = 0;
}

void pe_re_aya_head_off(void) {
    const RenderObjectEntity *o = g_PlayerEntity ? &g_PlayerEntity->render_object : NULL;
    const int bone = g_pe1_skeleton.bone[PE_JOINT_HEAD];
    if (s_off.was || !o || !o->header || !o->parts || !o->vertices || bone < 0 || bone >= o->header->part_count) return;
    const RenderObjectPart *part = &o->parts[bone];
    if (!part->vertex_count || part->vertex_start + part->vertex_count > o->header->vertex_count) return;
    s_off.was = malloc(part->vertex_count * sizeof *s_off.was);
    if (!s_off.was) return;
    s_off.at = o->vertices + part->vertex_start, s_off.n = part->vertex_count;
    for (int i = 0; i < s_off.n; i++) s_off.was[i] = s_off.at[i], s_off.at[i].x = s_off.at[i].y = s_off.at[i].z = 0;
}
