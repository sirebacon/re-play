/* Persistent settings, rewards, and checkpoint path helpers for RE-Play (runtime). */
#include <stdint.h>
#include <stdio.h>
#include "pe_re_play_persist.h"
#include "pe_re_music.h"
#include "pe_mod_api.h"

static const char *store_dir(const char *store) { return store && store[0] ? store : "."; }

void pe_re_play_checkpoint_path(const char *store, char *out, size_t n) {
    snprintf(out, n, "%s/../re_play_checkpoint.bin", store_dir(store));
}

static void settings_path(const char *store, char *out, size_t n) {
    snprintf(out, n, "%s/../re_play_config.bin", store_dir(store));
}

void pe_re_play_load_settings(const char *store, PeReConfigSettings *settings) {
    char path[1200];
    uint8_t bytes[PE_RE_CONFIG_BYTES + 1];
    pe_re_config_defaults(settings);
    settings_path(store, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (f) {
        const size_t got = fread(bytes, 1, sizeof bytes, f);
        fclose(f);
        if (got != PE_RE_CONFIG_BYTES || pe_re_config_decode(bytes, (unsigned)got, settings)) {
            pe_mod_log("pe_re_play", "option settings: %s isn't one, using defaults", path);
            pe_re_config_defaults(settings);
        }
    }
    pe_re_music_set_volumes(settings->bgm, settings->se);
    pe_re_music_set_mono(settings->mono);
}

void pe_re_play_save_settings(const char *store, const PeReConfigSettings *settings) {
    char path[1200];
    uint8_t bytes[PE_RE_CONFIG_BYTES];
    pe_re_config_encode(settings, bytes);
    settings_path(store, path, sizeof path);
    FILE *f = fopen(path, "wb");
    if (!f) { pe_mod_log("pe_re_play", "option settings: can't write %s", path); return; }
    const int ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    if (fclose(f) || !ok) pe_mod_log("pe_re_play", "option settings: write failed");
}

static void rewards_path(const char *store, const char *game, char *out, size_t n) {
    snprintf(out, n, "%s/../re_play_rewards_%s.bin", store_dir(store), game);
}

PeReRewards pe_re_play_load_rewards(const char *store, const char *game) {
    char path[1200];
    uint8_t bytes[PE_RE_REWARDS_BYTES + 1];
    PeReRewards kept = {0};
    rewards_path(store, game, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return kept;
    const size_t got = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    if (pe_re_rewards_decode(bytes, (unsigned)got, &kept)) pe_mod_log("pe_re_play", "rewards: %s isn't theirs", path);
    return kept;
}

void pe_re_play_save_rewards(const char *store, const char *game, const PeReRewards *kept) {
    char path[1200];
    uint8_t bytes[PE_RE_REWARDS_BYTES];
    pe_re_rewards_encode(kept, bytes);
    rewards_path(store, game, path, sizeof path);
    FILE *f = fopen(path, "wb");
    if (!f) { pe_mod_log("pe_re_play", "rewards: can't write %s", path); return; }
    const int ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    if (fclose(f) || !ok) pe_mod_log("pe_re_play", "rewards: write failed");
}
