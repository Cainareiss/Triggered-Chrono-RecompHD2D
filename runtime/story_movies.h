/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CT_STORY_MOVIES_H
#define CT_STORY_MOVIES_H

#include <stdint.h>

typedef struct {
    unsigned room, progress, cue;
} movie_story_sample;

typedef struct {
    movie_story_sample previous;
    long frame;
    const char *last_film;
    int initialized;
} movie_story_state;

/* Optional game export, separate from the save-state and module ABIs. */
typedef struct {
    int (*supports)(const char *rom_sha1);
    movie_story_sample (*sample)(const uint8_t *wram);
    const char *(*transition)(movie_story_sample previous, movie_story_sample current);
} movie_story_profile;

/* Modules without this optional export inherit the linked game's profile.
   Each profile checks the loaded ROM independently. */
void movie_story_set_linked_profile(const movie_story_profile *profile);
void movie_story_set_profile(const movie_story_profile *profile);
int movie_story_supported(const char *rom_sha1);
void movie_story_reset(movie_story_state *state);
const char *movie_story_step(movie_story_state *state, const uint8_t *wram, long frame);

#endif
