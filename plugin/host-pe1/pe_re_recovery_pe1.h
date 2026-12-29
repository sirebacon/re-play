#ifndef PE_RE_RECOVERY_PE1_H
#define PE_RE_RECOVERY_PE1_H
/* Battle recovery as one of PE's own battle menus: its bar, its bevelled list, its letters and its cursor, drawn into
 * the game's frame as PE draws them (src/main/menu/widget.c, src/main/draw/wipe.c) and from its own font in video
 * memory. The fight stands still while it is up, as it does for PE's item menu. */
struct PeReUiFrame;

void pe_re_recovery_init(const char *mod_id);
/* 1 when it is up; 0 when no fight can be stopped now (PE's own menu is open, a turn is being played out). */
int  pe_re_recovery_show(const struct PeReUiFrame *frame);
void pe_re_recovery_hide(void);              /* and the fight goes on */
int  pe_re_recovery_up(void);

/* The fight held still for something of RE-Play's own over it, as this menu holds it: 1 when it is, and then let go */
int  pe_re_fight_hold(void);
void pe_re_fight_let_go(void);

#endif
