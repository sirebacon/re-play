#ifndef PE_RE_PLAY_RUNTIME_H
#define PE_RE_PLAY_RUNTIME_H

#include <stddef.h>
#include <stdint.h>

/* Host UI bindings. Their storage remains valid for the lifetime of the runtime. */
typedef struct PeRePlayControls {
    int *pick;
    unsigned (*game_count)(void);
    const char *(*game_name)(unsigned);
    int *player;
    int *masks;
    int *size;
    void (*start)(void);
    void (*open_title)(void);
    void (*resume)(void);
    void (*stop)(void);
    int *placement_markers;
    int *placement_meshes;
    int *placement_idle;
    void (*to_door)(void);
    void (*throw_now)(void);
    void (*to_pickup)(void);
    void (*to_ramp)(void);
    void (*to_ledge)(void);
    void (*to_message)(void);
    void (*to_item_spot)(void);
    void (*give_use_here)(void);
    void (*to_typewriter)(void);
    void (*give_ribbon)(void);
    int *all_weapons;                  /* cheat: a new game starts with every weapon: 1, or not */
    void (*give_weapons)(void);        /* the same, in the game being played */
    void (*to_item_box)(void);
    void (*to_event)(void);
    int *jump_stage;
    int *jump_room;
    void (*to_room)(void);
    int *door_pick;
    void (*to_that_door)(void);
    void (*next_round)(void);           /* Testing: the carried launcher loads its next kind of rounds */
    void (*refresh)(void);
    void (*text_scene)(char *, unsigned);
    void (*text_status)(char *, unsigned);
    void (*text_pocket)(char *, unsigned);
    void (*text_scripts)(char *, unsigned);
    void (*text_enemies)(char *, unsigned);
    int *enemy_debug_slot;
    void (*text_enemy_movement)(char *, unsigned);
    void (*bug_report)(void);          /* write a tester's bug report (the host's folder) */
    int *door_skip;                    /* doors cut straight to the next room: 1, or play as the game does */
    int *tank;                         /* walk by the source game's tank controls: 1, or the host's own */
    int *items_left;                   /* say when a room still has items, and show it on the map: 1, or not */
    int *story;                        /* story packs (pe_re_story.h) change what they name: 1, or not */
    int *map_keys;                     /* name on the map the keys locked doors were found to need: 1, or not */
    int *confirm_pickups;              /* ask before taking an item: 1, or take it at once */
    int *prompts;                      /* the field prompts (what Cross does here): 1, or none */
    int *melee_look;                   /* show the source game's melee weapon (RE2's knife) in the hand: 1, or keep the host's */
    int *tuning_preset;                /* active combat tuning preset (pe_re_tuning.h) */
    unsigned (*tuning_preset_count)(void);
    const char *(*tuning_preset_name)(unsigned);
    int *assist;                       /* help on top of the preset (pe_re_assist.h) */
    int *quick_turn;                   /* with tank controls, back and run turn her round (pe_re_quick_turn.h): 1, or not */
    int *examine_near;                 /* an examine that finds nothing ahead looks a little to each side: 1, or straight only */
    int *steer_corners;                /* walking by the screen, steer her round edges she clips (pe_re_steer.h): 1, or not */
    int *smooth_turn;                  /* walking by the screen, she turns toward the way she walks over a few frames: 1, or at once */
} PeRePlayControls;

int pe_re_play_init(const char *store);
void pe_re_play_shutdown(void);
const PeRePlayControls *pe_re_play_controls(void);
/* The played game's own name for its item `item` (its imported ItemTable), for a host that names the
 * game's things in its own menus: 0 with the name in out, or -1 when `game` isn't the one playing or
 * its table has no name for the item. */
int pe_re_play_item_name(const char *game, unsigned item, char *out, unsigned n);
/* For a host whose own bag holds the game's items (ReHost.items_in_bag). `say` gets what to tell the player.
 * The carried `part` fitted to the carried `weapon`: 1 when it was, and the part is used up. */
int pe_re_play_fit_part(const char *game, uint16_t part, uint16_t weapon, char *say, size_t n);
/* `item` used where she stands: 1 when the room's script waits for it, and now has it; else 0 and nothing happens. */
int pe_re_play_use_here(const char *game, uint16_t item, char *say, size_t n);
/* What the game says of `item` when it is looked at (pe_re_told.h's text): 0, or -1 for nothing. And that it was. */
int pe_re_play_check_words(const char *game, uint16_t item, char *out, size_t n);
void pe_re_play_check_done(const char *game, uint16_t item);

#endif
