#ifndef PE_RE_LOOK_PE1_H
#define PE_RE_LOOK_PE1_H
/* An item looked at over PE's own menu, in the played game's look (pe_re_skin.h look_at, tell). */
#include <stdint.h>

void pe_re_look_init(const char *mod_id);
/* `item`, called `name`, with what is said of it. 1 when it is up: the pad is to be kept from the menu until
 * pe_re_look_up says 0. 0: this look has no such picture or letters. */
int pe_re_look_open(uint16_t item, const char *name, const char *text);
int pe_re_look_up(void);
/* 1 while a button is down, or the menu has yet to hear of one: what closes the picture isn't for the menu under it. */
int pe_re_look_held(void);      /* asked once a frame */
void pe_re_look_heard(void);    /* the menu has just been told of one */
void pe_re_look_close(void);

#endif
