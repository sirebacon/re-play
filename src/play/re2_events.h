#ifndef PE_RE2_EVENTS_H
#define PE_RE2_EVENTS_H
/* The high bits of the event words of the dog's own moves (PeImpMove.event), which the shared code leaves alone: blood
 * from its mouth, and at times more; from bit 11 on, 1 + the sound of its own bank it makes on that frame (0 none) */
enum { PE_RE2_EVENT_BLOOD = 0x0200, PE_RE2_EVENT_BLOOD_MORE = 0x0400, PE_RE2_EVENT_SOUND_SHIFT = 11 };
#endif
