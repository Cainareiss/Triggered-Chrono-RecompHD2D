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
   Returns 0 on EOF, 1 on skip and 2 on quit. An open failure (-1) leaves
   game audio untouched. On playback failure (-2), the caller must restart
   game audio pacing, as it does after EOF or skip. */
int movie_play(const movie_host *host, const char *path, char *error, size_t n);
#endif
