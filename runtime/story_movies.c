/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "story_movies.h"

#include <stddef.h>
#include <string.h>

static const movie_story_profile *linked_profile;
static const movie_story_profile *source;

void movie_story_set_linked_profile(const movie_story_profile *profile)
{
    linked_profile = profile;
    source = profile;
}

void movie_story_set_profile(const movie_story_profile *profile)
{
    source = profile ? profile : linked_profile;
}

int movie_story_supported(const char *rom_sha1)
{
    return source && rom_sha1 && source->supports(rom_sha1);
}

void movie_story_reset(movie_story_state *state)
{
    *state = (movie_story_state){0};
}

const char *movie_story_step(movie_story_state *state, const uint8_t *wram, long frame)
{
    if (!source || !wram || frame < 0) {
        movie_story_reset(state);
        return NULL;
    }
    if (state->initialized && frame == state->frame)
        return NULL;
    movie_story_sample current = source->sample(wram);
    const char *film = NULL;
    if (state->initialized && frame > 0 && frame - 1 == state->frame) {
        if (current.progress < state->previous.progress)
            state->last_film = NULL;
        film = source->transition(state->previous, current);
        if (film && state->last_film && !strcmp(film, state->last_film))
            film = NULL;
    } else {
        state->last_film = NULL;
    }
    state->previous = current;
    state->frame = frame;
    state->initialized = 1;
    if (film)
        state->last_film = film;
    return film;
}
