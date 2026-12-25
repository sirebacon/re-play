/* Developer/testing warp and item-grant helpers for RE-Play (runtime). */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_play_debug.h"
#include "pe_re_door.h"
#include "pe_re_rules.h"
#include "pe_mod_api.h"
#include "re_host.h"

#define MOD_ID "pe_re_play"

void pe_re_play_debug_to_zone(const PeRePlayDebugCtx *ctx, uint32_t tag, int kind, const char *what, int pick_door) {
    static uint32_t s_next[10];
    static const PeImpRoomLogic *s_room;
    PeReSession *ses = ctx->session;
    uint32_t n = 0, *next = &s_next[tag == PE_IMP_LOGIC_PICK ? 1 : tag != PE_IMP_LOGIC_TRIG ? 0 : 2 + (kind & 7)];
    int front = 0, zone_floor = -1;
    double bx = 0, bz = 0;
    int found = 0;
    if (ctx->battle_paused) return;
    if (!*ctx->playing) {
        snprintf(ctx->status, ctx->status_size, "This room has no %ss.", what);
        return;
    }
    pe_imp_logic_section(ses->logic, tag, &n, NULL);
    const uint32_t stored_zones = n;
    if (tag == PE_IMP_LOGIC_TRIG && kind == PE_RE_ZONE_EVENT) {
        uint32_t doors = 0;
        pe_imp_logic_section(ses->logic, PE_IMP_LOGIC_DOOR, &doors, NULL);
        n += doors;
    }
    if (!n) {
        snprintf(ctx->status, ctx->status_size, "This room has no %ss.", what);
        return;
    }
    if (ctx->climbing || ctx->scene_locked) {
        snprintf(ctx->status, ctx->status_size, "A scene is playing: wait for it to end.");
        return;
    }
    if (s_room != ses->logic) s_room = ses->logic, memset(s_next, 0, sizeof s_next);
    const int picked = tag == PE_IMP_LOGIC_DOOR && pick_door >= 0;
    if (picked) {
        if ((uint32_t)pick_door >= n) {
            snprintf(ctx->status, ctx->status_size, "This room has %u doors (0 to %u).", (unsigned)n, (unsigned)n - 1);
            return;
        }
        *next = (uint32_t)pick_door;
    }
    for (uint32_t k = 0; k < (picked ? 1u : n) && !found; k++) {
        const uint32_t i = (*next + k) % n;
        PeImpDoor d;
        PeImpPickup pk;
        PeImpTrigger t;
        const PeImpZone *zone = &d.zone;
        if (tag == PE_IMP_LOGIC_PICK) {
            if (pe_imp_logic_pickup(ses->logic, i, &pk) || !pe_re_scd_live(&ses->run, pk.at) ||
                pe_re_pickup_gone(ses->logic, &ses->run, &ses->progress, &pk))
                continue;
            zone = &pk.zone;
        } else if (tag == PE_IMP_LOGIC_TRIG && i >= stored_zones) {
            PeReZoneHit hit;
            if (pe_imp_logic_door(ses->logic, i - stored_zones, &d) ||
                !pe_re_scd_live(&ses->run, d.at) ||
                pe_re_zone_by_id(ses->logic, &ses->run, &ses->progress, d.zone.id, &hit) ||
                hit.sce != PE_RE_ZONE_EVENT)
                continue;
            front = (hit.sat & (PE_RE_SAT_UNDER | PE_RE_SAT_FRONT)) == PE_RE_SAT_FRONT;
        } else if (tag == PE_IMP_LOGIC_TRIG) {
            if (pe_imp_logic_trigger(ses->logic, i, &t) || !pe_re_scd_live(&ses->run, t.at) ||
                pe_re_zone_kind(&ses->run, t.zone.id, t.zone.sce, t.data) != kind)
                continue;
            if (kind == PE_RE_ZONE_FLAG && ((t.data[0] | t.data[1] << 8) != PE_RE_FG_USE || !t.data[4])) continue;
            if (kind == PE_RE_ZONE_FLAG) *ctx->use_here = (uint16_t)(t.data[2] | t.data[3] << 8);
            zone = &t.zone;
            front = (t.zone.sat & (PE_RE_SAT_UNDER | PE_RE_SAT_FRONT)) == PE_RE_SAT_FRONT;
        } else if (pe_imp_logic_door(ses->logic, i, &d) || !pe_re_scd_live(&ses->run, d.at) ||
                   pe_re_zone_kind(&ses->run, d.zone.id, d.zone.sce, NULL) != d.zone.sce) {
            continue;
        } else {
            front = (d.zone.sat & (PE_RE_SAT_UNDER | PE_RE_SAT_FRONT)) == PE_RE_SAT_FRONT;
        }
        for (int c = 0; c < 4; c++) bx += zone->x[c] / 4.0, bz += zone->z[c] / 4.0;
        zone_floor = zone->floor & 0x80 ? -1 : zone->floor;
        found = 1, *next = i + 1;
    }
    if (!found && picked) {
        snprintf(ctx->status, ctx->status_size, "Door %u isn't set up by the room's scripts (yet).", (unsigned)*next);
        return;
    }
    if (!found) { snprintf(ctx->status, ctx->status_size, "This room has no %ss.", what); return; }
    int face = 0;
    if (front) {
        double sx, sz;
        for (int k = 0; k < 16; k++) {
            pe_re_front(bx, bz, k * 256 + 2048, &sx, &sz);
            if (!re_host()->position_blocked(sx, sz) || k == 15) { face = k * 256; break; }
        }
        pe_re_front(bx, bz, face + 2048, &bx, &bz);
    }
    if (zone_floor >= 0 && zone_floor != ses->floor) {
        ses->x = bx, ses->z = bz, ses->floor = zone_floor;
        if (front) ses->facing = face;
        ctx->show_room(1);
        if (!*ctx->playing) return;
    } else {
        re_host()->place_player(bx, bz);
        if (front) re_host()->face_player(face), ses->facing = face;
    }
    ses->x = bx, ses->z = bz;
    snprintf(ctx->status, ctx->status_size, "At a %s in room %x-%02X: press Cross.", what, (unsigned)ses->stage + 1,
             (unsigned)ses->room);
}

void pe_re_play_debug_give_ribbon(const PeRePlayDebugCtx *ctx) {
    if (!*ctx->playing) return;
    if (!ctx->save_token()) snprintf(ctx->status, ctx->status_size, "This game's saves take nothing.");
    else if (pe_re_give(&ctx->session->progress, ctx->save_token(), 1))
        snprintf(ctx->status, ctx->status_size, "No room for an %s.", ctx->save_token_name());
    else snprintf(ctx->status, ctx->status_size, "Given an %s.", ctx->save_token_name());
}

void pe_re_play_debug_give_weapons(const PeRePlayDebugCtx *ctx) {
    if (!*ctx->playing || ctx->battle_paused) return;
    const int added = pe_re_session_all_weapons(ctx->session);
    if (added < 0) { snprintf(ctx->status, ctx->status_size, "This game has no list of weapons."); return; }
    *ctx->carry_weapons = 1;
    snprintf(ctx->status, ctx->status_size, "Given %d weapons.", added);
}

void pe_re_play_debug_give_use_here(const PeRePlayDebugCtx *ctx) {
    char name[48];
    if (!*ctx->playing || !*ctx->use_here) {
        snprintf(ctx->status, ctx->status_size, "Go to a place to use an item first.");
        return;
    }
    pe_re_item_name(ctx->session->items, *ctx->use_here, name, sizeof name);
    if (pe_re_give(&ctx->session->progress, *ctx->use_here, 1))
        snprintf(ctx->status, ctx->status_size, "No room for the %s.", name);
    else snprintf(ctx->status, ctx->status_size, "Given the %s: press Square to use it.", name);
}

void pe_re_play_debug_to_ledge(const PeRePlayDebugCtx *ctx) {
    const ReHost *host = re_host();
    PeReSession *ses = ctx->session;
    if (!*ctx->playing || ctx->battle_paused || ctx->climbing || ctx->scene_locked ||
        host->struct_size < offsetof(ReHost, place_at_ledge) + sizeof host->place_at_ledge ||
        !host->place_at_ledge) return;
    char asset[PE_IMP_ID_MAX];
    int camera;
    if (pe_re_session_player_room_move(ses, asset, sizeof asset) || !host->place_at_ledge(&camera)) {
        snprintf(ctx->status, ctx->status_size, "No reachable one-level ledge on this floor.");
        return;
    }
    double x, z;
    int facing;
    host->player_pose(&x, &z, &facing);
    pe_re_session_place(ses, x, z, facing);
    if (ses->camera != camera) {
        ses->camera = camera;
        ctx->show_room(1);
        if (!*ctx->playing) return;
    }
    snprintf(ctx->status, ctx->status_size, "Facing a climbable ledge: press Cross.");
}

void pe_re_play_debug_to_ramp(const PeRePlayDebugCtx *ctx) {
    if (!*ctx->playing || ctx->battle_paused) return;
    if (!re_host()->place_at_ramp || !re_host()->place_at_ramp()) {
        snprintf(ctx->status, ctx->status_size, "This room has no slopes or stairs.");
        return;
    }
    re_host()->player_pose(&ctx->session->x, &ctx->session->z, &ctx->session->facing);
    ctx->session->floor = re_host()->player_floor();
    snprintf(ctx->status, ctx->status_size, "At the foot of a slope or stairs: walk onto it.");
}

void pe_re_play_debug_to_room(const PeRePlayDebugCtx *ctx) {
    char why[200] = "";
    PeReSession *ses = ctx->session;
    if (ctx->battle_paused || ctx->movie_playing) return;
    if (!*ctx->playing) { snprintf(ctx->status, ctx->status_size, "Start a game first."); return; }
    PeImpDoor in;
    const int entrance = !pe_re_session_entrance(ses, ctx->store, (uint32_t)(ctx->jump_stage - 1), (uint32_t)ctx->jump_room, &in);
    if (!entrance) memset(&in, 0, sizeof in);
    if (pe_re_session_enter(ses, ctx->store, (uint32_t)(ctx->jump_stage - 1), (uint32_t)ctx->jump_room, in.camera, in.next_x,
                            in.next_z, entrance ? pe_re_facing_of(in.next_dir) : 0, why, sizeof why)) {
        snprintf(ctx->status, ctx->status_size, "Can't go there: %s.", why);
        return;
    }
    ses->floor = pe_re_floor_of(in.next_y);
    pe_re_door_cancel();
    *ctx->room_reported = 0;
    re_host()->set_placements(NULL, 0);
    char room[PE_IMP_ID_MAX], why2[200] = "";
    pe_re_room_id(ses->game->game, ses->stage, ses->room, room, sizeof room);
    if (!re_host()->show_room(room, ses->logic, pe_re_session_picture_camera(ses), ses->floor, entrance,
                              ses->x, ses->z, ses->facing, why2, sizeof why2)) {
        ctx->room_shown();
        return;
    }
    uint32_t doors = 0;
    pe_imp_logic_section(ses->logic, PE_IMP_LOGIC_DOOR, &doors, NULL);
    for (uint32_t i = 0; i < doors; i++) {
        PeImpDoor d;
        if (pe_imp_logic_door(ses->logic, i, &d) || !pe_re_scd_live(&ses->run, d.at) ||
            pe_re_zone_kind(&ses->run, d.zone.id, d.zone.sce, NULL) != d.zone.sce) continue;
        double x = 0, z = 0;
        for (int c = 0; c < 4; c++) x += d.zone.x[c] / 4.0, z += d.zone.z[c] / 4.0;
        if (!(d.zone.floor & 0x80)) ses->floor = d.zone.floor;
        ses->x = x, ses->z = z;
        ses->camera = pe_re_camera_at_run(ses->logic, &ses->run, ses->camera, ses->floor, x, z);
        pe_mod_log(MOD_ID, "go to room %x-%02X: %s; at door %u, camera %d", (unsigned)ses->stage + 1,
                   (unsigned)ses->room, why2, (unsigned)i, ses->camera);
        ctx->show_room(1);
        return;
    }
    ctx->show_room(0);
}
