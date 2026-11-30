/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movie_player.h"
#include "resample.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const movie_host *host;
    resampler rs;
    int rate, failed;
    Uint64 submitted;
} sound;

static void samples(const float *in, int count, int rate, void *user)
{
    sound *s = user;
    if (!s->host->audio || s->failed)
        return;
    if (count > 1152 || count < 0 || rate < 32000 || rate > 48000) {
        s->failed = 1;
        return;
    }
    if (s->rate != rate) {
        rs_init(&s->rs, rate, 48000);
        s->rate = rate;
    }
    int16_t src[2304], dst[8192];
    for (int i = 0; i < count * 2; i++) {
        float v = in[i] * (s->host->volume / 100.0f);
        src[i] = (int16_t)(fmaxf(-1.0f, fminf(1.0f, v)) * 32767.0f);
    }
    int frames = rs_process(&s->rs, src, count, dst, 4096);
    if (frames < 0 || SDL_GetQueuedAudioSize(s->host->audio) > 48000u * 4u ||
        (frames && SDL_QueueAudio(s->host->audio, dst, (Uint32)frames * 4))) {
        s->failed = 1;
        return;
    }
    s->submitted += frames;
}

static void add_pad(SDL_GameController **pads, int device)
{
    if (!SDL_IsGameController(device))
        return;
    for (int i = 0; i < 8; i++) {
        if (!pads[i]) {
            pads[i] = SDL_GameControllerOpen(device);
            return;
        }
    }
}

int movie_play(const movie_host *h, const char *path, char *err, size_t n)
{
    sound s = {.host = h};
    ct_movie *m = movie_open(path, h->audio ? samples : NULL, &s, err, n);
    if (!m)
        return -1;

    SDL_AudioStatus previous = h->audio ? SDL_GetAudioDeviceStatus(h->audio) : SDL_AUDIO_STOPPED;
    int draining_game = previous == SDL_AUDIO_PLAYING && SDL_GetQueuedAudioSize(h->audio);
    if (h->audio && !draining_game) {
        SDL_PauseAudioDevice(h->audio, 1);
        SDL_ClearQueuedAudio(h->audio);
    }

    SDL_GameController *pads[8] = {0};
    SDL_Event device_events[64];
    int n_device_events = 0;
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        add_pad(pads, i);
    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter(), changed = last;
    /* PS5 normally keeps about 107 ms of mixed game audio in the queue. */
    const Uint64 drain_limit = freq * 140 / 1000;
    Uint64 drain_deadline = last + drain_limit;
    Uint32 window_id = h->window ? SDL_GetWindowID(h->window) : 0;
    unsigned frames = 0;
    int result = 0, active = 1, decoding = 1;
    int manual_pause = 0, focus_pause = 0, minimized = 0, paused = 0, audio_paused = 1;
    double movie_time = 0;
    fprintf(stderr, "cutscenes: playing %s (%dx%d)\n", path, movie_width(m), movie_height(m));
    while (active) {
        SDL_Event e;
        int refresh = 0;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_WINDOWEVENT && window_id && e.window.windowID != window_id)
                continue;
            if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
                result = 2;
                active = 0;
                break;
            }
            SDL_Keycode key = e.type == SDL_KEYDOWN && !e.key.repeat ? e.key.keysym.sym : SDLK_UNKNOWN;
            int button = e.type == SDL_CONTROLLERBUTTONDOWN ? e.cbutton.button : -1;
            if (key == SDLK_ESCAPE || key == SDLK_RETURN ||
                button == SDL_CONTROLLER_BUTTON_B || button == SDL_CONTROLLER_BUTTON_START) {
                result = 1;
                active = 0;
                break;
            }
            if (key == SDLK_SPACE || button == SDL_CONTROLLER_BUTTON_A)
                manual_pause = !manual_pause;
            if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) {
                if (n_device_events < 64)
                    device_events[n_device_events++] = e;
                if (e.type == SDL_CONTROLLERDEVICEADDED) {
                    add_pad(pads, e.cdevice.which);
                } else {
                    for (int i = 0; i < 8; i++) {
                        if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == e.cdevice.which) {
                            SDL_GameControllerClose(pads[i]);
                            pads[i] = NULL;
                        }
                    }
                    manual_pause = 1;
                }
            }
            if (e.type == SDL_WINDOWEVENT) {
                switch (e.window.event) {
                case SDL_WINDOWEVENT_FOCUS_LOST: focus_pause = 1; break;
                case SDL_WINDOWEVENT_FOCUS_GAINED: focus_pause = 0; break;
                case SDL_WINDOWEVENT_MINIMIZED: minimized = 1; break;
                case SDL_WINDOWEVENT_RESTORED: minimized = 0; refresh = 1; break;
                case SDL_WINDOWEVENT_EXPOSED:
                case SDL_WINDOWEVENT_SIZE_CHANGED: refresh = 1; break;
                }
            }
        }
        if (!active)
            break;
        Uint64 now = SDL_GetPerformanceCounter();
        int next_pause = manual_pause || focus_pause || minimized;
        if (draining_game) {
            /* Those samples have already advanced the MSU mixer. Let the active
               device finish them before using its queue for the movie. */
            if (next_pause != paused)
                SDL_PauseAudioDevice(h->audio, next_pause);
            paused = next_pause;
            if (paused) drain_deadline = now + drain_limit;
            if (now < drain_deadline && SDL_GetQueuedAudioSize(h->audio)) {
                SDL_Delay(2);
                continue;
            }
            SDL_PauseAudioDevice(h->audio, 1);
            SDL_ClearQueuedAudio(h->audio);  /* bounded fallback for a stalled device */
            draining_game = 0;
            last = changed = now;
        }
        double dt = next_pause == paused ? (double)(now - last) / freq : 0;
        last = now;
        paused = next_pause;
        if (paused) {
            changed = now;
        } else {
            if (decoding) {
                /* Follow device consumption while audio is buffered. Silent movies
                   and tails continue on wall time after the last sample drains. */
                Uint32 queued = h->audio ? SDL_GetQueuedAudioSize(h->audio) / 4u : 0;
                if (queued && s.submitted >= queued)
                    dt = (double)(s.submitted - queued) / 48000.0 - movie_time;
                dt = fmin(0.1, fmax(0.0, dt));
                decoding = movie_step(m, dt);
                movie_time += dt;
            }
            if (!decoding && (!h->audio || !SDL_GetQueuedAudioSize(h->audio)))
                active = 0;
            if (movie_frames(m) != frames) {
                frames = movie_frames(m);
                changed = now;
                refresh = 1;
            }
            if (s.failed || now - changed > freq * 3) {
                snprintf(err, n, "Filme interrompido: dados incompletos ou falha de áudio");
                result = -2;
                break;
            }
        }
        if (h->audio && paused != audio_paused) {
            SDL_PauseAudioDevice(h->audio, paused);
            audio_paused = paused;
        }
        /* A paused or repeated picture stays on screen until a window
           event requests a redraw or the decoder produces new pixels. */
        if (refresh && frames && h->draw &&
            h->draw(movie_pixels(m), movie_width(m), movie_height(m), movie_aspect(m), h->user)) {
            snprintf(err, n, "Falha ao desenhar o filme");
            result = -2;
            break;
        }
        SDL_Delay(5);
    }
    for (int i = 0; i < 8; i++)
        if (pads[i])
            SDL_GameControllerClose(pads[i]);
    for (int i = 0; i < n_device_events; i++)
        SDL_PushEvent(&device_events[i]);
    if (h->audio) {
        SDL_PauseAudioDevice(h->audio, 1);
        SDL_ClearQueuedAudio(h->audio);
        SDL_PauseAudioDevice(h->audio, previous != SDL_AUDIO_PLAYING);
    }
    if (!frames && result == 0) {
        snprintf(err, n, "Filme sem quadros de vídeo válidos");
        result = -2;
    }
    movie_close(m);
    fprintf(stderr, "cutscenes: finished result=%d frames=%u\n", result, frames);
    return result;
}
