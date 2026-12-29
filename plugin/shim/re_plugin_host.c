/* PE's host functions, as RE-Play's code calls them, forwarded to the game: through the plugin table
 * (pe_plugin.h) and the host kit (pe_kit_host.h). The plugin has none of the game's code, only these. */
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include "pe_mod_api.h"
#include "pe_mod_menu.h"
#include "pe_game.h"
#include "pe_extension_store.h"
#include "ui/pe_ui.h"
#include "pe_ui_extra.h"
#include "re_plugin.h"
#include "pe_re_words_pe1.h"

/* pe_mod_api.h */
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod_id) {
    return re_pe_host->hook_add(id, fn, user, priority, mod_id);
}
int pe_event_id(const char *name) { return re_pe_host->event_id(name); }
int pe_event_emit(int id, void *ctx) { return re_pe_host->event_emit(id, ctx); }
int pe_service_publish(const char *name, int version, const void *api, const char *mod_id) {
    return re_pe_host->service_publish(name, version, api, mod_id);
}
const void *pe_service_get(const char *name, int version) { return re_pe_host->service_get(name, version); }
int pe_mod_path(char *out, size_t size, const char *file) { return re_pe_host->mod_path(out, size, file); }
void pe_mod_log(const char *mod_id, const char *fmt, ...) {
    char text[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    re_pe_host->mod_log(mod_id, "%s", text);
}
void pe_mod_crash_note(const char *mod_id, const char *text) { re_pe_host->mod_crash_note(mod_id, text); }
/* In the game's own letters while one of its rooms is up, else as the host's */
void pe_toast(const char *text) {
    if (!pe_re_words_notice(text)) re_pe_host->toast(text);
}

/* pe_mod_menu.h */
void pe_menu_begin(const char *page) { re_pe_host->menu_begin(page); }
int pe_menu_top_page(const char *page, const char *description, int order) {
    return re_pe_host->menu_top_page(page, description, order);
}
int pe_menu_page(const char *sub, const char *description, int order) { return re_pe_host->menu_page(sub, description, order); }
int pe_menu_register_toggle(const char *sub, const char *label, const char *description, int *flag, PeMenuPerFrame per_frame) {
    return re_pe_host->menu_register_toggle(sub, label, description, flag, per_frame);
}
int pe_menu_register_action(const char *sub, const char *label, const char *description, PeMenuAction action) {
    return re_pe_host->menu_register_action(sub, label, description, action);
}
int pe_menu_register_choice(const char *sub, const char *label, const char *description, int *index,
                            const char *const *names, unsigned count) {
    return re_pe_host->menu_register_choice(sub, label, description, index, names, count);
}
int pe_menu_register_int(const char *sub, const char *label, const char *description, int *value, int minimum, int maximum,
                         int step) {
    return re_pe_host->menu_register_int(sub, label, description, value, minimum, maximum, step);
}
int pe_menu_register_info(const char *sub, const char *label, const char *description, PeMenuText text) {
    return re_pe_host->menu_register_info(sub, label, description, text);
}
int pe_menu_register_live_choice(const char *sub, const char *label, const char *description, const char *const *names,
                                 unsigned count, PeMenuGet get, PeMenuSet set) {
    return re_menu->register_live_choice(sub, label, description, names, count, get, set);
}
int pe_menu_register_dynamic_choice(const char *sub, const char *label, const char *description, int *index,
                                    unsigned max_count, PeMenuChoiceCount count_fn, PeMenuChoiceName name_fn) {
    return re_menu->register_dynamic_choice(sub, label, description, index, max_count, count_fn, name_fn);
}
void pe_mod_panel_close(void) { re_menu->panel_close(); }

/* pe_game.h */
BattleEntity *pe_player(void) { return re_game->player(); }
Combatant *pe_aya_core(void) { return re_game->aya_core(); }
int pe_game_loaded(void) { return re_game->game_loaded(); }
int pe_save_loaded(void) { return re_game->save_loaded(); }
int pe_in_battle(void) { return re_game->in_battle(); }
int pe_free_field(void) { return re_game->free_field(); }
ItemDataRecord *pe_base_item(unsigned id) { return re_game->base_item(id); }

/* pe_model.h, pe_model_view.h */
const PeModel *pe_model_load(const PeModelSource *src) { return re_model->load(src); }
int pe_model_fit(const PeModel *m, PeViewFit *fit) { return re_model->fit(m, fit); }

/* pe_extension_store.h */
int pe_extension_register(const PeExtensionSection *section) { return re_extension->register_section(section); }
PeRegResult pe_extension_enable(const PeExtensionSection *section) { return re_extension->enable(section); }

/* ui/pe_ui.h */
PeColor pe_ui_alpha(PeColor c, float a) { return re_draw->alpha(c, a); }
int pe_ui_font_ready(void) { return re_draw->font_ready(); }
int pe_ui_surface_begin(PeSurface *s, int w, int h) { return re_draw->surface_begin(s, w, h); }
void pe_ui_surface_finish(PeSurface *s) { re_draw->surface_finish(s); }
void pe_ui_surface_free(PeSurface *s) { re_draw->surface_free(s); }
void pe_ui_fill_rect(PeSurface *s, int x, int y, int w, int h, PeColor c) { re_draw->fill_rect(s, x, y, w, h, c); }
void pe_ui_fill_round_rect(PeSurface *s, float x, float y, float w, float h, float r, PeColor c) {
    re_draw->fill_round_rect(s, x, y, w, h, r, c);
}
float pe_ui_text_width(const char *text, float em) { return re_draw->text_width(text, em); }
void pe_ui_draw_text(PeSurface *s, float x, float baseline, float em, const char *text, PeColor c, PeAlign align) {
    re_draw->draw_text(s, x, baseline, em, text, c, align);
}
int pe_ui_gpu_ready(void) { return re_draw->gpu_ready(); }
int pe_ui_gpu_window_size(int *w, int *h) { return re_draw->gpu_window_size(w, h); }
int pe_ui_gpu_show(const PeSurface *s, int x, int y, float dim) { return re_draw->gpu_show(s, x, y, dim); }
void pe_ui_gpu_hide(void) { re_draw->gpu_hide(); }
int pe_ui_gpu_show_hud(const uint8_t *rgba, int w, int h, float aspect) { return re_draw->gpu_show_hud(rgba, w, h, aspect); }
void pe_ui_gpu_hide_hud(void) { re_draw->gpu_hide_hud(); }

/* The caption came to the table after the rest: a game without it shows none, and all else works. */
static int has_caption(void) {
    return re_draw->struct_size >= offsetof(PeDrawKit, gpu_hide_caption) + sizeof re_draw->gpu_hide_caption;
}
int pe_ui_gpu_show_caption(const uint8_t *rgba, int w, int h, int up) {
    return has_caption() ? re_draw->gpu_show_caption(rgba, w, h, up) : 0;
}
void pe_ui_gpu_hide_caption(void) { if (has_caption()) re_draw->gpu_hide_caption(); }

