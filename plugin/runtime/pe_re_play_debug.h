/* Developer/testing warp and item-grant helpers for RE-Play (runtime).
 * Split from pe_re_play.c to keep F1 > Testing helpers out of the core session loop. */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "pe_re_session.h"

typedef struct {
    PeReSession *session;
    const char *store;
    int *playing;
    int battle_paused;
    int movie_playing;
    int climbing;
    int scene_locked;
    int *room_reported;
    int *carry_weapons;
    uint16_t *use_here;
    int jump_stage;
    int jump_room;
    int door_pick;
    char *status;
    size_t status_size;
    void (*show_room)(int place_at_session);
    void (*room_shown)(void);
    uint16_t (*save_token)(void);
    const char *(*save_token_name)(void);
} PeRePlayDebugCtx;

void pe_re_play_debug_to_zone(const PeRePlayDebugCtx *ctx, uint32_t tag, int kind, const char *what, int pick_door);
void pe_re_play_debug_give_ribbon(const PeRePlayDebugCtx *ctx);
void pe_re_play_debug_give_weapons(const PeRePlayDebugCtx *ctx);
void pe_re_play_debug_give_use_here(const PeRePlayDebugCtx *ctx);
void pe_re_play_debug_to_ledge(const PeRePlayDebugCtx *ctx);
void pe_re_play_debug_to_ramp(const PeRePlayDebugCtx *ctx);
void pe_re_play_debug_to_room(const PeRePlayDebugCtx *ctx);
