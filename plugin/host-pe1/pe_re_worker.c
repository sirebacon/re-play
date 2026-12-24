/* See pe_re_worker.h. */
#include "pe_imp.h"
#include "pe_re_worker.h"

static int SDLCALL work(void *arg) {
    PeReWorker *w = arg;
    SDL_LockMutex(w->lock);
    for (;;) {
        while (!w->count && !w->stop) SDL_WaitCondition(w->more, w->lock);
        if (!w->count) break;                              /* stopped, and nothing left */
        void (*run)(void *) = w->job[w->first].run;
        void *job = w->job[w->first].arg;
        w->first = (w->first + 1) % PE_RE_WORKER_JOBS, w->count--;
        SDL_UnlockMutex(w->lock);
        run(job);
        SDL_LockMutex(w->lock);
    }
    SDL_UnlockMutex(w->lock);
    pe_imp_catalog_release();   /* the catalog, files and open discs it kept for this thread */
    return 0;
}

int pe_re_worker_add(PeReWorker *w, void (*run)(void *arg), void *arg) {
    if (!w->lock && !(w->lock = SDL_CreateMutex())) return -1;
    if (!w->more && !(w->more = SDL_CreateCondition())) return -1;
    if (!w->thread) {
        w->stop = 0;
        if (!(w->thread = SDL_CreateThread(work, w->name, w))) return -1;
    }
    SDL_LockMutex(w->lock);
    const int full = w->count == PE_RE_WORKER_JOBS;
    if (!full) {
        const unsigned at = (w->first + w->count++) % PE_RE_WORKER_JOBS;
        w->job[at].run = run, w->job[at].arg = arg;
        SDL_SignalCondition(w->more);
    }
    SDL_UnlockMutex(w->lock);
    return full ? -1 : 0;
}

void pe_re_worker_stop(PeReWorker *w) {
    if (w->thread) {
        SDL_LockMutex(w->lock);
        w->stop = 1;
        SDL_SignalCondition(w->more);
        SDL_UnlockMutex(w->lock);
        SDL_WaitThread(w->thread, NULL);
        w->thread = NULL;
    }
    w->first = w->count = 0;
    SDL_DestroyCondition(w->more), w->more = NULL;
    SDL_DestroyMutex(w->lock), w->lock = NULL;
}
