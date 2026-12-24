/* One background thread that does jobs in the order they were added. It starts with the first job and
 * stays, so what the import library keeps for a thread (the parsed catalog, the open disc) is read once
 * and not for every job. A job must not log, draw or touch the game: it leaves its result for the main
 * thread. */
#ifndef PE_RE_WORKER_H
#define PE_RE_WORKER_H
#include <SDL3/SDL.h>

#define PE_RE_WORKER_JOBS 64

typedef struct PeReWorker {
    const char *name;
    SDL_Thread *thread;
    SDL_Mutex *lock;
    SDL_Condition *more;
    struct { void (*run)(void *arg); void *arg; } job[PE_RE_WORKER_JOBS];
    unsigned first, count;
    int stop;
} PeReWorker;

/* 0, or -1 when it can't be done here (no thread, too many jobs): the caller does without. Main thread only. */
int pe_re_worker_add(PeReWorker *w, void (*run)(void *arg), void *arg);
/* Does what is left and ends. Main thread only; it can be used again. */
void pe_re_worker_stop(PeReWorker *w);

#endif
