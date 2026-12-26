#ifndef cJSON__h
#define cJSON__h
/* Not cJSON: what the game's pe_enemy_pack.c needs of it, over the import library's own reader
 * (pe_imp_json.h). The plugin takes the pack type and its poses from that file, builds packs, and reads
 * them back to add moves (host-pe1/pe_re_enemy_clips.c). */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_json.h"

typedef struct cJSON {
    struct cJSON *next, *child;
    char *string, *valuestring;
    double valuedouble;
    int kind;                     /* PJ_... */
    PjNode *owner;                /* the root's: what the strings are in */
} cJSON;
#define cJSON_ArrayForEach(e, a) for ((e) = (a) ? (a)->child : NULL; (e); (e) = (e)->next)

static inline void cJSON_free_nodes(cJSON *j) {
    while (j) {
        cJSON *next = j->next;
        cJSON_free_nodes(j->child);
        free(j);
        j = next;
    }
}
static inline cJSON *cJSON_from(const PjNode *n) {        /* `n` and its siblings; NULL: no memory */
    cJSON *first = NULL, **at = &first;
    for (; n; n = n->next, at = &(*at)->next) {
        cJSON *j = *at = (cJSON *)calloc(1, sizeof *j);
        if (!j || (j->kind = n->kind, j->string = n->key, j->valuestring = n->kind == PJ_STRING ? n->s : NULL,
                   j->valuedouble = pj_real(n, 0), n->child && !(j->child = cJSON_from(n->child)))) {
            cJSON_free_nodes(first);
            return NULL;
        }
    }
    return first;
}
static inline void cJSON_Delete(cJSON *j) {
    if (!j) return;
    pj_free(j->owner);
    cJSON_free_nodes(j);
}
static inline cJSON *cJSON_ParseWithLength(const char *text, size_t n) {
    char why[96];
    PjNode *root = pj_parse_real(text, n, why, sizeof why);
    cJSON *j = root ? cJSON_from(root) : NULL;
    if (j) j->owner = root;
    else pj_free(root);
    return j;
}
static inline cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *j, const char *key) {
    cJSON *e = NULL;
    if (j && j->kind == PJ_OBJECT)
        for (e = j->child; e; e = e->next) if (e->string && !strcmp(e->string, key)) break;
    return e;
}
static inline int cJSON_IsNumber(const cJSON *j) { return j && (j->kind == PJ_INT || j->kind == PJ_REAL); }
static inline int cJSON_IsString(const cJSON *j) { return j && j->kind == PJ_STRING; }
static inline int cJSON_IsObject(const cJSON *j) { return j && j->kind == PJ_OBJECT; }
#endif
