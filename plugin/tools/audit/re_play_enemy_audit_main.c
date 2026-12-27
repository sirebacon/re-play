/* pe-re-enemy-audit: the enemy animation audit (pe_re_enemy_audit.h) from the command line.
 *   pe-re-enemy-audit --audit-catalog <store root> <game>    rebuild each enemy pack from the store
 *   pe-re-enemy-audit --audit-moves <store root> <game>      which source move each role of each enemy plays
 *   pe-re-enemy-audit --audit-pack <pack folder>             an installed pack
 * tools/re_play_animation_audit.py runs it and sorts the rows. */
#include <stdarg.h>
#include <stdio.h>
#include "pe_re_enemy_audit.h"

/* The readers log through the game's mod log; out of the game, their notes go to stderr. */
void pe_mod_log(const char *mod_id, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[%s] ", mod_id ? mod_id : "?");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

int main(int argc, char **argv) { return pe_re_enemy_audit_main(argc, argv); }
