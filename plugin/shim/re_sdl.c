/* SDL in the plugin is the game's own SDL (pe.sdl): one SDL in the process, so one audio device, the
 * same window, the same gamepads. SDL hands its functions to another copy of itself this way (its own
 * dynamic API, src/dynapi): the plugin keeps a jump table laid out by SDL_dynapi_procs.h, the game's
 * SDL_DYNAPI_entry fills it, and each SDL function here calls through it. Built with SDL_DECLSPEC
 * empty, so these stay inside the plugin and never stand in for the game's. */
#include <SDL3/SDL.h>
#define SDL_MAIN_NOIMPL
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include "dynapi/SDL_dynapi_unsupported.h"
#include "core/SDL_core_unsupported.h"
#include "video/SDL_video_unsupported.h"
#include "pe_kit_host.h"
#include "re_plugin.h"

#define SDL_DYNAPI_VERSION 2   /* SDL_dynapi.c: the table's layout, beyond its size */

#define SDL_DYNAPI_PROC(rc, fn, params, args, ret) typedef rc (SDLCALL *RE_SDLFN_##fn) params;
#include "dynapi/SDL_dynapi_procs.h"
#undef SDL_DYNAPI_PROC

static struct {
#define SDL_DYNAPI_PROC(rc, fn, params, args, ret) RE_SDLFN_##fn fn;
#include "dynapi/SDL_dynapi_procs.h"
#undef SDL_DYNAPI_PROC
} s_sdl;

int re_sdl_bind(void) {
    const PeSdlKit *kit = re_pe_host->service_get(PE_SDL_KIT, PE_HOST_KIT_VERSION);
    return kit && kit->struct_size >= sizeof *kit && kit->dynapi_entry(SDL_DYNAPI_VERSION, &s_sdl, sizeof s_sdl) == 0;
}

#define SDL_DYNAPI_PROC(rc, fn, params, args, ret) \
    rc SDLCALL fn params { ret s_sdl.fn args; }
#define SDL_DYNAPI_PROC_NO_VARARGS 1
#include "dynapi/SDL_dynapi_procs.h"
#undef SDL_DYNAPI_PROC
#undef SDL_DYNAPI_PROC_NO_VARARGS

/* The few with a format: through their va_list forms. */
void SDL_Log(SDL_PRINTF_FORMAT_STRING const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    s_sdl.SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, fmt, ap);
    va_end(ap);
}
bool SDL_SetError(SDL_PRINTF_FORMAT_STRING const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const bool r = s_sdl.SDL_SetErrorV(fmt, ap);
    va_end(ap);
    return r;
}
int SDL_snprintf(SDL_OUT_Z_CAP(maxlen) char *text, size_t maxlen, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int r = s_sdl.SDL_vsnprintf(text, maxlen, fmt, ap);
    va_end(ap);
    return r;
}
