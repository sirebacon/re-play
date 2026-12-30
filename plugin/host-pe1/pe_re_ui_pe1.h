#ifndef PE_RE_UI_PE1_H
#define PE_RE_UI_PE1_H
/* PE1 GPU overlay renderer for RE-Play Phase C: renders PeReUiFrame (Two-Column Item Box,
 * Status, Submenus, Key Picker, Map, Pause) and the Field Context Prompt Pill via pe_ui.h. */
#include <stdint.h>

struct PeReUiFrame;
struct PeReFieldPrompt;

void pe_re_ui_pe1_init(const char *mod_id);
void pe_re_ui_pe1_shutdown(void);

int  pe_re_ui_pe1_present(const struct PeReUiFrame *frame);
int  pe_re_ui_pe1_poll(int *out_delta, int *out_pane);
void pe_re_ui_pe1_hide(void);
/* A question with all its answers in view (pe_re_choice.h), as ReHost.choose: 1 when it is up, 0 when the overlay
 * can't show it. The answer is read once: its number, -2 backed out, -1 none yet. */
int pe_re_ui_pe1_ask(const char *question, const char *const labels[], int count, int at);
int pe_re_ui_pe1_asking(void);
int pe_re_ui_pe1_answer(void);
void pe_re_ui_pe1_ask_forget(void);
/* 1 while a menu hides what is under it (a question leaves the room in sight). */
int pe_re_ui_pe1_covers(void);
/* The game's look: the one whose room is up, else the one the title opens; the plain one under Menu style Plain. */
const struct PeReSkin *pe_re_ui_pe1_skin(void);
void pe_re_ui_pe1_prompt_show(const struct PeReFieldPrompt *prompt);
void pe_re_ui_pe1_item_preview(const char *game, uint16_t item, const char *label);
/* The same card while two things are being combined: `a` and `b`, and what they make */
void pe_re_ui_pe1_recipe_preview(const char *game, uint16_t a, uint16_t b, uint16_t made);
void pe_re_ui_pe1_caption_show(const char *text);
/* Whom to fight (ReHost.pick_show), in the subtitle's place */
struct PeRePickView;
int pe_re_ui_pe1_pick_show(const struct PeRePickView *view);
/* ReHost window_size and show_window: a picture over the whole window. A menu takes its place. */
int pe_re_ui_pe1_window_size(unsigned *w, unsigned *h);
int pe_re_ui_pe1_show_window(const uint8_t *rgba, unsigned w, unsigned h);

#endif
