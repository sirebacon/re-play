/* Imported STR/MDEC movie playback and title screen attract playback for the PE1 stage.
 * Split from pe_re_stage.c to isolate video/audio decoding from room rendering. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psyz/video.h>
#include <psyz/audio.h>
#include <SDL3/SDL.h>

#include "pe_re_stage.h"
#include "pe_re_stage_internal.h"
#include "pe_imp.h"
#include "pe_imp_mdec.h"
#include "pe_mod_host.h"
#include "pe_game.h"
#include "pe_frame_cost.h"

#define SDL_OpenAudioDeviceStream(device, spec, callback, user) \
    (pe_cost_note(PE_COST_AUDIO_OPEN, 1), SDL_OpenAudioDeviceStream(device, spec, callback, user))

enum { PE_RE_PAL = 1 };
#define VRAM_X PE_STAGE_VRAM_X
#define VRAM_Y PE_STAGE_VRAM_Y
#define PIC_W PE_STAGE_PIC_W
#define PIC_H PE_STAGE_PIC_H
#define FIELD_H PE_STAGE_FIELD_H
#define s_store pe_re_stage_store_path()
#define s_show pe_re_stage_is_shown()
#define s_picture pe_re_stage_room_picture()
#define picture_upload pe_re_stage_picture_upload
#define forget_scroll pe_re_stage_forget_scroll

static struct {
    PeImpMovieStream *stream;
    PeImpMovieStreamInfo info;
    uint8_t *rgb;
    uint16_t *pixels, *native_picture;
    uint32_t start_vblank, frame, hz, sector;
    SDL_AudioStream *audio;
    unsigned audio_rate, audio_channels;
    uint64_t audio_bytes;
    int audio_flushed;
} s_movie;

void pe_re_stage_upload_picture(uint16_t *pixels) {
    RECT rect = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
    DrawSync(0);
    picture_upload(&rect, pixels);
    DrawSync(0);
}
#define upload_movie_picture pe_re_stage_upload_picture

/* The STR header describes the visible rectangle. MDEC decodes complete blocks. */
static unsigned movie_stride(unsigned size) { return (size + 15) & ~15u; }

enum { MOVIE_LOOKAHEAD_SECTORS = 75u };

static void pump_movie_audio(PeImpMovieStream *stream, SDL_AudioStream *audio, unsigned channels,
                             uint64_t *bytes_pushed, int *flushed) {
    if (!stream || !audio || !channels || *flushed) return;
    int16_t buf[4096];
    const uint32_t max_frames = (uint32_t)(sizeof buf / (channels * sizeof buf[0]));
    int eof = 0;
    for (;;) {
        uint32_t got = pe_imp_movie_stream_read_audio(stream, buf, max_frames, &eof);
        if (got) {
            const int bytes = (int)(got * channels * sizeof(int16_t));
            if (SDL_PutAudioStreamData(audio, buf, bytes)) *bytes_pushed += (uint64_t)bytes;
        }
        if (eof) {
            SDL_FlushAudioStream(audio);
            *flushed = 1;
            break;
        }
        if (got < max_frames) break;
    }
}

static int draw_movie_frame(const uint8_t *data, uint32_t size, uint32_t frame) {
    const unsigned mw = s_movie.info.width, mh = s_movie.info.height;
    char why[160] = "";
    if (pe_imp_mdec_decode(data, size, movie_stride(mw), movie_stride(mh), s_movie.rgb, why, sizeof why)) {
        pe_mod_log(NULL, "RE2 movie frame %u: %s", (unsigned)frame, why);
        return 0;
    }
    /* Fit the source in the PE field viewport, with opaque black bars. */
    const unsigned width = mw * FIELD_H > mh * PIC_W ? PIC_W : mw * FIELD_H / mh;
    const unsigned height = mw * FIELD_H > mh * PIC_W ? mh * PIC_W / mw : FIELD_H;
    const unsigned left = (PIC_W - width) / 2, top = (PIC_H - height) / 2;
    for (unsigned i = 0; i < PIC_W * PIC_H; i++) s_movie.pixels[i] = 0x8000;
    for (unsigned y = 0; y < height; y++) {
        for (unsigned x = 0; x < width; x++) {
            const uint8_t *rgb = s_movie.rgb + 3 * ((y * mh / height) * movie_stride(mw) + x * mw / width);
            uint16_t pixel = (uint16_t)((rgb[0] >> 3) | (rgb[1] >> 3) << 5 | (rgb[2] >> 3) << 10);
            s_movie.pixels[(top + y) * PIC_W + left + x] = pixel ? pixel : 0x8000;
        }
    }
    upload_movie_picture(s_movie.pixels);
    s_movie.frame = frame;
    return 1;
}

void pe_re_stage_movie_clear(void) {
    if (s_movie.audio) SDL_DestroyAudioStream(s_movie.audio);
    pe_imp_movie_stream_close(s_movie.stream);
    free(s_movie.rgb);
    free(s_movie.pixels);
    free(s_movie.native_picture);
    memset(&s_movie, 0, sizeof s_movie);
}

static void start_movie_audio(void) {
    const char *clock = SDL_getenv("PSYZ_AUDIO_CLOCK");
    if (clock && !strcmp(clock, "video")) return;    /* deterministic headless playback */
    if (!s_movie.info.audio_rate || !s_movie.info.audio_channels) return;
    s_movie.audio_rate = s_movie.info.audio_rate;
    s_movie.audio_channels = s_movie.info.audio_channels;
    SDL_AudioSpec spec = {SDL_AUDIO_S16, (int)s_movie.audio_channels, (int)s_movie.audio_rate};
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (stream && SDL_SetAudioStreamGain(stream, (float)Psyz_AudioGetOutputVolume() / 100.0f) &&
        SDL_ResumeAudioStreamDevice(stream)) {
        s_movie.audio = stream;
        s_movie.audio_bytes = 0;
        s_movie.audio_flushed = 0;
        pump_movie_audio(s_movie.stream, s_movie.audio, s_movie.audio_channels,
                         &s_movie.audio_bytes, &s_movie.audio_flushed);
    } else if (stream) {
        SDL_DestroyAudioStream(stream);
    }
}

int pe_re_stage_movie_start(const char *asset, unsigned start_sector, unsigned last_frame, int silent) {
    char why[160] = "";
    if (s_movie.stream || pe_re_stage_is_backdrop_on() || (!s_show && !pe_free_field())) return 0;
    /* RE2's movie player sets its CD-XA filter to file 1, channel 1. */
    const unsigned xa_file = silent ? 0u : 1u;
    const unsigned xa_chan = silent ? 0u : 1u;
    if (pe_imp_catalog_movie_open(s_store, asset, start_sector, last_frame, xa_file, xa_chan,
                                  &s_movie.stream, why, sizeof why)) {
        pe_mod_log(NULL, "%s: %s", asset, why);
        return 0;
    }
    pe_imp_movie_stream_info(s_movie.stream, &s_movie.info);
    s_movie.rgb = malloc((size_t)movie_stride(s_movie.info.width) * movie_stride(s_movie.info.height) * 3);
    s_movie.pixels = malloc(PIC_W * PIC_H * sizeof *s_movie.pixels);
    if (!s_show) s_movie.native_picture = malloc(PIC_W * PIC_H * sizeof *s_movie.native_picture);
    if (!s_movie.rgb || !s_movie.pixels || (!s_show && !s_movie.native_picture)) {
        pe_re_stage_movie_clear();
        return 0;
    }
    if (s_movie.native_picture) {
        /* A scenario opening owns only the field texture until it finishes. */
        RECT rect = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
        DrawSync(0);
        StoreImage(&rect, s_movie.native_picture);
        DrawSync(0);
    }
    const uint8_t *fdata = NULL;
    uint32_t fsize = 0, fidx = 0;
    int got_first = s_movie.info.has_sector_timing
        ? pe_imp_movie_stream_frame_at(s_movie.stream,
                                       s_movie.info.first_frame_sector - s_movie.info.start_sector,
                                       &fdata, &fsize, &fidx)
        : pe_imp_movie_stream_next_frame(s_movie.stream, &fdata, &fsize, &fidx);
    if (!got_first || !draw_movie_frame(fdata, fsize, fidx)) {
        pe_re_stage_movie_clear();
        return 0;
    }
    if (s_movie.info.has_sector_timing && s_movie.info.first_frame_sector > s_movie.info.start_sector) {
        for (unsigned i = 0; i < PIC_W * PIC_H; i++) s_movie.pixels[i] = 0x8000;
        upload_movie_picture(s_movie.pixels);
        s_movie.frame = UINT32_MAX;
    }
    if (!silent) start_movie_audio();
    s_movie.hz = GetVideoMode() == PE_RE_PAL ? 50 : 60;
    s_movie.start_vblank = (uint32_t)Psyz_VideoVSync(-1);
    return 1;
}

int pe_re_stage_movie_tick(void) {
    if (!s_movie.stream) return 0;
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    const uint32_t elapsed = now - s_movie.start_vblank;
    if (!s_movie.info.has_sector_timing) {
        /* Older MOV1 imports have frame order only. */
        const uint64_t target = (uint64_t)elapsed * 15 / s_movie.hz;
        if (target == s_movie.frame) return 1;
        const uint8_t *fdata = NULL;
        uint32_t fsize = 0, fidx = s_movie.frame;
        while (fidx < target) {
            if (!pe_imp_movie_stream_next_frame(s_movie.stream, &fdata, &fsize, &fidx)) return 0;
        }
        return fdata ? draw_movie_frame(fdata, fsize, fidx) : 1;
    }

    uint32_t sector = (uint32_t)((uint64_t)elapsed * PE_IMP_MOVIE_SECTOR_HZ / s_movie.hz);
    if (s_movie.audio) {
        const int queued = SDL_GetAudioStreamQueued(s_movie.audio);
        if (queued >= 0 && (uint64_t)queued <= s_movie.audio_bytes) {
            /* The stream reports queued source bytes, before device resampling. */
            const uint64_t frames = (s_movie.audio_bytes - (uint64_t)queued) /
                                    (s_movie.audio_channels * sizeof(int16_t));
            sector = (uint32_t)(frames / (s_movie.audio_rate / PE_IMP_MOVIE_SECTOR_HZ));
        } else {
            SDL_DestroyAudioStream(s_movie.audio);
            s_movie.audio = NULL;
            s_movie.start_vblank = now - s_movie.sector * s_movie.hz / PE_IMP_MOVIE_SECTOR_HZ;
            sector = s_movie.sector;
        }
    }
    if (sector < s_movie.sector) sector = s_movie.sector;
    s_movie.sector = sector;
    if (!pe_imp_movie_stream_pump(s_movie.stream, sector, MOVIE_LOOKAHEAD_SECTORS)) return 0;
    pump_movie_audio(s_movie.stream, s_movie.audio, s_movie.audio_channels,
                     &s_movie.audio_bytes, &s_movie.audio_flushed);
    const uint8_t *fdata = NULL;
    uint32_t fsize = 0, fidx = 0;
    if (!pe_imp_movie_stream_frame_at(s_movie.stream, sector, &fdata, &fsize, &fidx)) return 1;
    return fidx == s_movie.frame || draw_movie_frame(fdata, fsize, fidx);
}

void pe_re_stage_movie_stop(void) {
    if (!s_movie.stream) return;
    if (s_movie.native_picture) upload_movie_picture(s_movie.native_picture);
    else if (s_show && s_picture) upload_movie_picture(s_picture);
    forget_scroll();
    pe_re_stage_movie_clear();
}

/* ---- Title screen RGB24 (320x240) movie keyframe & attract playback ---- */
typedef struct {
    PeImpMovieStream *stream;
    PeImpMovieStreamInfo info;
    uint8_t *rgb;
    SDL_AudioStream *audio;
    uint64_t audio_bytes;
    int audio_flushed;
    unsigned audio_rate, audio_channels;
    uint32_t frame, sector;
    unsigned elapsed_ms;
} TitleMovieState;

static TitleMovieState s_title_movie;

static void fit_mdec_to_rgb24(unsigned mw, unsigned mh, const uint8_t *src_rgb, uint8_t *dst_320x240) {
    const unsigned stride = movie_stride(mw);
    const unsigned out_w = 320, out_h = 240;
    const unsigned width = mw * out_h > mh * out_w ? out_w : mw * out_h / mh;
    const unsigned height = mw * out_h > mh * out_w ? mh * out_w / mw : out_h;
    const unsigned left = (out_w - width) / 2, top = (out_h - height) / 2;
    memset(dst_320x240, 0, out_w * out_h * 3);
    for (unsigned y = 0; y < height; ++y) {
        const unsigned sy = y * mh / height;
        uint8_t *dst_row = dst_320x240 + ((top + y) * out_w + left) * 3;
        const uint8_t *src_row = src_rgb + sy * stride * 3;
        for (unsigned x = 0; x < width; ++x) {
            const uint8_t *sp = src_row + (x * mw / width) * 3;
            dst_row[x * 3 + 0] = sp[0];
            dst_row[x * 3 + 1] = sp[1];
            dst_row[x * 3 + 2] = sp[2];
        }
    }
}

int pe_re_stage_title_movie_frame(const char *asset, unsigned frame_index, uint8_t *rgb24_320x240) {
    if (!asset || !rgb24_320x240 || !s_store[0]) return 0;
    PeImpMovieStream *stream = NULL;
    char why[160] = "";
    if (pe_imp_catalog_movie_open(s_store, asset, 0, 0, 0, 0, &stream, why, sizeof why) || !stream) {
        pe_imp_movie_stream_close(stream);
        return 0;
    }
    PeImpMovieStreamInfo info;
    pe_imp_movie_stream_info(stream, &info);
    const uint8_t *fdata = NULL, *last_data = NULL;
    uint32_t fsize = 0, last_size = 0, fidx = 0;
    while (pe_imp_movie_stream_next_frame(stream, &fdata, &fsize, &fidx)) {
        last_data = fdata;
        last_size = fsize;
        if (fidx >= frame_index) break;
    }
    int ok = 0;
    if (last_data && last_size) {
        const unsigned sw = movie_stride(info.width), sh = movie_stride(info.height);
        uint8_t *tmp = malloc((size_t)sw * sh * 3);
        if (tmp && !pe_imp_mdec_decode(last_data, last_size, sw, sh, tmp, why, sizeof why)) {
            fit_mdec_to_rgb24(info.width, info.height, tmp, rgb24_320x240);
            ok = 1;
        }
        free(tmp);
    }
    pe_imp_movie_stream_close(stream);
    return ok;
}

void pe_re_stage_title_movie_stop(void) {
    if (s_title_movie.audio) SDL_DestroyAudioStream(s_title_movie.audio);
    pe_imp_movie_stream_close(s_title_movie.stream);
    free(s_title_movie.rgb);
    memset(&s_title_movie, 0, sizeof s_title_movie);
}

int pe_re_stage_title_movie_start(const char *asset) {
    pe_re_stage_title_movie_stop();
    if (!asset || !s_store[0]) return 0;
    char why[160] = "";
    if (pe_imp_catalog_movie_open(s_store, asset, 0, 0, 1, 1, &s_title_movie.stream, why, sizeof why) ||
        !s_title_movie.stream) {
        pe_re_stage_title_movie_stop();
        return 0;
    }
    pe_imp_movie_stream_info(s_title_movie.stream, &s_title_movie.info);
    s_title_movie.rgb = malloc((size_t)movie_stride(s_title_movie.info.width) *
                               movie_stride(s_title_movie.info.height) * 3);
    if (!s_title_movie.rgb) {
        pe_re_stage_title_movie_stop();
        return 0;
    }
    s_title_movie.frame = UINT32_MAX;
    s_title_movie.sector = 0;
    s_title_movie.elapsed_ms = 0;

    const char *clock = SDL_getenv("PSYZ_AUDIO_CLOCK");
    if ((!clock || strcmp(clock, "video") != 0) &&
        s_title_movie.info.audio_rate && s_title_movie.info.audio_channels) {
        s_title_movie.audio_rate = s_title_movie.info.audio_rate;
        s_title_movie.audio_channels = s_title_movie.info.audio_channels;
        SDL_AudioSpec spec = {SDL_AUDIO_S16, (int)s_title_movie.audio_channels, (int)s_title_movie.audio_rate};
        SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (stream && SDL_SetAudioStreamGain(stream, (float)Psyz_AudioGetOutputVolume() / 100.0f) &&
            SDL_ResumeAudioStreamDevice(stream)) {
            s_title_movie.audio = stream;
            pump_movie_audio(s_title_movie.stream, s_title_movie.audio, s_title_movie.audio_channels,
                             &s_title_movie.audio_bytes, &s_title_movie.audio_flushed);
        } else if (stream) {
            SDL_DestroyAudioStream(stream);
        }
    }
    return 1;
}

int pe_re_stage_title_movie_tick(uint8_t *rgb24_320x240, unsigned dt_ms) {
    if (!s_title_movie.stream || !rgb24_320x240) return 0;
    s_title_movie.elapsed_ms += dt_ms;

    if (!s_title_movie.info.has_sector_timing) {
        uint32_t target = (uint32_t)((uint64_t)s_title_movie.elapsed_ms * 15u / 1000u);
        if (target == s_title_movie.frame) return 1;
        const uint8_t *fdata = NULL;
        uint32_t fsize = 0, fidx = s_title_movie.frame == UINT32_MAX ? 0 : s_title_movie.frame;
        while (s_title_movie.frame == UINT32_MAX || fidx < target) {
            if (!pe_imp_movie_stream_next_frame(s_title_movie.stream, &fdata, &fsize, &fidx)) return 0;
            if (s_title_movie.frame == UINT32_MAX && fidx == target) break;
        }
        if (fdata) {
            char why[160] = "";
            if (pe_imp_mdec_decode(fdata, fsize, movie_stride(s_title_movie.info.width),
                                   movie_stride(s_title_movie.info.height), s_title_movie.rgb, why, sizeof why))
                return 0;
            fit_mdec_to_rgb24(s_title_movie.info.width, s_title_movie.info.height,
                              s_title_movie.rgb, rgb24_320x240);
            s_title_movie.frame = fidx;
        }
        return 1;
    }

    uint32_t sector = (uint32_t)((uint64_t)s_title_movie.elapsed_ms * PE_IMP_MOVIE_SECTOR_HZ / 1000u);
    if (s_title_movie.audio && s_title_movie.audio_rate > 0) {
        const int queued = SDL_GetAudioStreamQueued(s_title_movie.audio);
        if (queued >= 0 && (uint64_t)queued <= s_title_movie.audio_bytes) {
            const uint64_t played_frames = (s_title_movie.audio_bytes - (uint64_t)queued) /
                                           (s_title_movie.audio_channels * sizeof(int16_t));
            sector = (uint32_t)(played_frames / (s_title_movie.audio_rate / PE_IMP_MOVIE_SECTOR_HZ));
        }
    }
    if (sector < s_title_movie.sector) sector = s_title_movie.sector;
    s_title_movie.sector = sector;
    if (!pe_imp_movie_stream_pump(s_title_movie.stream, sector, MOVIE_LOOKAHEAD_SECTORS)) return 0;
    pump_movie_audio(s_title_movie.stream, s_title_movie.audio, s_title_movie.audio_channels,
                     &s_title_movie.audio_bytes, &s_title_movie.audio_flushed);
    const uint8_t *fdata = NULL;
    uint32_t fsize = 0, fidx = 0;
    if (pe_imp_movie_stream_frame_at(s_title_movie.stream, sector, &fdata, &fsize, &fidx) &&
        fidx != s_title_movie.frame) {
        char why[160] = "";
        if (pe_imp_mdec_decode(fdata, fsize, movie_stride(s_title_movie.info.width),
                               movie_stride(s_title_movie.info.height), s_title_movie.rgb, why, sizeof why))
            return 0;
        fit_mdec_to_rgb24(s_title_movie.info.width, s_title_movie.info.height,
                          s_title_movie.rgb, rgb24_320x240);
        s_title_movie.frame = fidx;
    }
    return 1;
}

int pe_re_stage_movie_active(void) { return s_movie.stream != NULL; }
