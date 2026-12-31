#ifndef PE_RE_STORY_BUILTIN_H
#define PE_RE_STORY_BUILTIN_H
/* The story packs built into the plugin from plugin/story (tools/gen_story_builtin.py): one entry for each file,
 * a pack's files one after another, packs by folder name. Text only. */
#include <stddef.h>

typedef struct {
    const char *folder, *file;                     /* "re_play", "pack.txt" */
    const unsigned char *text;                     /* size bytes, and a 0 after them */
    size_t size;
} PeReStoryBuiltin;

extern const PeReStoryBuiltin pe_re_story_builtin_packs[];
extern const int pe_re_story_builtin_count;

#endif
