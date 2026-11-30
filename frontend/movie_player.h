/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CT_MOVIE_PLAYER_H
#define CT_MOVIE_PLAYER_H
#include "movie.h"
#include <SDL.h>
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer; /* NULL for OpenGL */
    SDL_AudioDeviceID audio; /* existing S16 stereo 48kHz device; no new port */
    int volume;
    int (*draw)(const uint8_t *rgba, int w, int h, double aspect, void *user);
    void *user;
} movie_host;
/* Caller must be between game frames. Does not run or load game state.
   Returns 0 EOF, 1 skipped, 2 quit, -1 error. Restores audio pause state,
   clears movie samples on exit; caller resets game audio pacing afterward. */
int movie_play(const movie_host *host, const char *path, char *error, size_t n);
#endif
