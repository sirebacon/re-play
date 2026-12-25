/* After an update: the discs have to be read again before what the new version reads from them is there, and
 * the game reads them only when F1 > Import is opened or asked. This remembers which reader file
 * (mods/resident-evil.pemod) the last scan was made with, in import/re_play_scan.txt, and says so in the
 * field, once each time the game starts, until a scan with the new one has finished. */
#ifndef PE_RE_SCAN_NOTICE_H
#define PE_RE_SCAN_NOTICE_H

void pe_re_scan_notice_start(void);                         /* at the mod's start: what is there now */
void pe_re_scan_notice_published(void);                     /* the importer finished a job, a scan or not */
int pe_re_scan_notice_needed(void);
void pe_re_scan_notice_frame(int free);                     /* each field frame; `free`: the player walks */
void pe_re_scan_notice_text(char *out, unsigned size);      /* the F1 page's line */

#endif
