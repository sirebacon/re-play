/* The move sets the room's people play, each read from the store once and kept while it's in use. A scene
 * asks for several every frame (each zombie on a move of its own, and the drawing after them), and a read
 * takes a store that lives on the disc longer than a frame. Main thread only. */
#ifndef PE_RE_CLIPS_H
#define PE_RE_CLIPS_H
#include <stddef.h>
#include "pe_imp.h"

enum { PE_RE_CLIPS_KEPT = 32 };

/* `asset`'s moves, or NULL (with the reason) when it can't be read: asked of the store once either way.
 * The caller's until it has asked for PE_RE_CLIPS_KEPT others; never to free. */
const PeImpAnimation *pe_re_clips(const char *store, const char *asset, char *why, size_t n);
/* 1 while it's kept (read or not): asking for it reads nothing. */
int pe_re_clips_kept(const char *store, const char *asset);
/* How a set is read: the host's reader, that may have it ready; NULL: pe_imp_catalog_animation. */
typedef int (*PeReClipsRead)(const char *store, const char *asset, PeImpAnimation *moves, char *why, size_t n);
void pe_re_clips_reader(PeReClipsRead read);
/* Lets go of every set: play ended, or the store changed. */
void pe_re_clips_clear(void);
/* A copy to change. 0, and the caller's to free, or -1. */
int pe_re_clips_copy(const PeImpAnimation *from, PeImpAnimation *to);

#endif
