/* Internal bridge between pe_re_play.c (session/room loop) and pe_re_play_battle.c (re_play service API). */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "pe_re_battle.h"
#include "pe_re_clock.h"
#include "pe_re_config.h"
#include "pe_re_run.h"
#include "pe_re_session.h"
#include "re_play_api.h"

/* Core session state & callbacks exported by pe_re_play.c to pe_re_play_battle.c */
PeReSession *pe_re_play_session_ptr(void);
int pe_re_play_is_playing(void);
int pe_re_play_is_room_reported(void);
int pe_re_play_is_battle_paused(void);
PeReEnemyPlacement *pe_re_play_enemies_ptr(void);
int *pe_re_play_nenemies_ptr(void);
unsigned *pe_re_play_session_serial_ptr(void);
PeReClock *pe_re_play_clock_ptr(void);
PeReRunTimer *pe_re_play_run_timer_ptr(void);
const PeReConfigSettings *pe_re_play_settings_ptr(void);
unsigned *pe_re_play_held_room_ptr(void);
int pe_re_play_api_room(PeReRoomEvent *out);
int pe_re_play_api_defeated(uint8_t killed_flag);
int pe_re_play_api_defeated_slot(uint8_t slot);
int pe_re_play_pause_for_battle(void);
void pe_re_play_resume_after_battle(void);
int pe_re_play_encounter_position(double *x, double *z, int *floor);
int pe_re_play_encounter_reachable(double x, double z, double target_x, double target_z);
int pe_re_play_encounter_boss(void);
int pe_re_play_prepare_boss(uint8_t slot);
void pe_re_play_report_effects(void);
void pe_re_play_report_partner(void);
void pe_re_play_report_objects(int off);
void pe_re_play_say(const char *text);          /* a line for the player: the host's message, or a toast */

/* Battle bridge service exported by pe_re_play_battle.c to pe_re_play.c */
const PeRePlayApi *pe_re_play_battle_api(void);
PeReBattle *pe_re_play_battle_state(void);
int pe_re_play_battle_is_ready(void);
int pe_re_play_battle_is_current(void);
void pe_re_play_battle_mark_owned(void);
void pe_re_play_battle_clear_serial(void);
int pe_re_play_battle_reaction_live(void);
void pe_re_play_battle_clear_reaction(void);
int pe_re_play_partner_died(void);             /* the partner lies dead: the run is lost */
void pe_re_play_battle_note_game_started(void);
void pe_re_play_battle_show_clock(int on);
void pe_re_play_battle_session_begins(void);
void pe_re_play_battle_room_left(void);           /* she went through a door: the wounds of those she ran from heal */
/* A battle's dead not yet taken by the room: one taken (owed_paid), and on the player's Stop the rest taken now */
void pe_re_play_battle_owed_paid(uint8_t slot);
void pe_re_play_battle_owed_settle(void);
void pe_re_play_battle_end_reaction(void);
int pe_re_play_death_picture(char *out, size_t size);   /* the YOU DIED picture's asset: 1, or 0 without it */
void pe_re_play_battle_cues_off(void);
/* The ready button in a room, once a room frame of `blanks`: whom it marks, by slot (pe_re_battle_call.h) */
uint32_t pe_re_play_battle_call_step(uint16_t buttons, int free, int blanks);
void pe_re_play_battle_met(void);               /* each field frame she is free */
int pe_re_play_battle_door_out(int *facing);    /* once: 1, she left the fight by the door she faced so */
void pe_re_play_battle_call_drop(void);
void pe_re_play_battle_close_open(void);           /* a fight the host never closed ends, as nobody's escape */
/* 1 while she chooses whom to fight (pe_re_battle_pick.h): the room waits. `ours`: the room had the pad the frame before. */
int pe_re_play_battle_pick_frame(uint16_t buttons, int ours);
int pe_re_play_battle_picking(void);
int pe_re_play_battle_clock_takes(int half_frames, int fight);
