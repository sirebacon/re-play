#ifndef PE_RE_CHOICE_H
#define PE_RE_CHOICE_H
/* A question with every answer in view: the start menu, yes or no, a computer's keyboard. The host opens one for
 * ReHost.choose and draws its frame (PE_RE_SCREEN_CHOICE) in the game's skin. No host code; tested headless. */
#include "pe_re_menu.h"

typedef struct {
    char question[PE_RE_QUESTION_MAX];
    char label[PE_RE_MENU_ROWS_MAX][PE_RE_MENU_LABEL_MAX];
    int count, cursor;                         /* count 0: none */
    int columns;                               /* 1: a list; more: a grid, for many short answers (a keyboard) */
} PeReChoice;

/* 1, or 0 when there is nothing to choose. */
int pe_re_choice_open(PeReChoice *c, const char *question, const char *const labels[], int count, int at);
/* A pad step: -1 nothing chosen, -2 backed out, else the answer. `delta` and `pane` as PeReUiInput's. */
int pe_re_choice_input(PeReChoice *c, PeReUiInput input, int delta, int pane);
void pe_re_choice_frame(const PeReChoice *c, const struct PeReSkin *skin, PeReUiFrame *out);

#endif
