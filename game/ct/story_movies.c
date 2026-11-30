/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Story cues in the field scripts, detailed in docs/STORY-MOVIE-CUES.md. */
#include "story_movies.h"

#include <stddef.h>
#include <string.h>

enum {
    LOCATION = 0x0100,
    EVENT_SONG = 0x29AE,       /* written by event opcode EA before audio upload */
    STORYLINE = 0x10000,      /* bank 7F, offset 0000 */
    REPAIR_FLAGS = 0x10148
};

static int supports(const char *sha1)
{
    return !strcmp(sha1, "de5822f4f2f7a55acb8926d4c0eaa63d5d989312") ||
           !strcmp(sha1, "bb470d42f1a228a18b1d59556dd28c979f61818f");
}

static movie_story_sample sample(const uint8_t *w)
{
    unsigned room = (w[LOCATION] | (unsigned)w[LOCATION + 1] << 8) & 0x1ff;
    unsigned cue = room == 0xe2 ? w[REPAIR_FLAGS] & 1 : w[EVENT_SONG];
    return (movie_story_sample){room, w[STORYLINE], cue};
}

static const char *transition(movie_story_sample old, movie_story_sample now)
{
    /* The nest writes the departure point immediately before changing rooms.
       A frame may end on either side of that second instruction. */
    if (old.room == 0x127 && (now.room == 0x127 || now.room == 0x1f3) &&
        old.progress == 0x90 && now.progress == 0x93)
        return "m5_ds.mpg";

    if (old.room != now.room)
        return NULL;
    switch (now.room) {
    case 0xe2:  /* the first phase of Robo's repair, before the room reloads */
        if (old.progress == now.progress && now.progress >= 0x33 && now.progress <= 0x37 &&
            !old.cue && now.cue)
            return "m1_ds.mpg";
        break;
    case 0x111:  /* Ayla enters the ambush; her event starts this song */
        if (old.progress == 0x6c && now.progress == 0x6c && old.cue != 0x0b && now.cue == 0x0b)
            return "m2_ds.mpg";
        break;
    case 0xa3:
        if (old.progress == 0x84 && now.progress == 0x87)
            return "m3_ds.mpg";
        break;
    case 0xac:   /* the pre-battle dialogue requests this song in the sanctum */
        if (old.progress == 0x89 && now.progress == 0x89 && old.cue != 0x28 && now.cue == 0x28)
            return "m4_ds.mpg";
        break;
    case 0xf3:
        if (old.progress == 0xab && now.progress == 0xae)
            return "m6_ds.mpg";
        break;
    case 0x1a3: case 0x1a4: case 0x1a5: case 0x1a7:  /* share the palace event script */
        if (old.progress == 0xc9 && now.progress == 0xcb)
            return "m7_ds.mpg";
        break;
    }
    return NULL;
}

/* Optional symbol for both loadable modules and the statically linked PS5 profile. */
__attribute__((visibility("default")))
const movie_story_profile ct_module_story_movies_v1 = {supports, sample, transition};
