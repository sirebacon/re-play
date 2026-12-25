/* Persistent settings, rewards, and checkpoint path helpers for RE-Play (runtime).
 * Split from pe_re_play.c to isolate file I/O from the session loop. */
#pragma once

#include <stddef.h>
#include "pe_re_config.h"
#include "pe_re_rewards.h"

void pe_re_play_checkpoint_path(const char *store, char *out, size_t n);
void pe_re_play_load_settings(const char *store, PeReConfigSettings *settings);
void pe_re_play_save_settings(const char *store, const PeReConfigSettings *settings);
PeReRewards pe_re_play_load_rewards(const char *store, const char *game);
void pe_re_play_save_rewards(const char *store, const char *game, const PeReRewards *kept);
