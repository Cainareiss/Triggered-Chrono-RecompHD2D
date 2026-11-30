/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CT_MOVIE_H
#define CT_MOVIE_H
#include <stddef.h>
#include <stdint.h>

typedef struct ct_movie ct_movie;
typedef void (*movie_audio_fn)(const float *stereo, int frames, int rate, void *user);
/* Streaming MPEG-1 video / MP2 audio, maximum 1280x720 at 60 fps. */
ct_movie *movie_open(const char *path, movie_audio_fn audio, void *user,
                     char *error, size_t size);
void movie_close(ct_movie *m);
int movie_step(ct_movie *m, double seconds); /* 1 running, 0 EOF */
const uint8_t *movie_pixels(const ct_movie *m);
int movie_width(const ct_movie *m);
int movie_height(const ct_movie *m);
double movie_aspect(const ct_movie *m);
unsigned movie_frames(const ct_movie *m);
enum { MOVIE_CATALOG_COUNT = 10 };
typedef struct {
    const char *title;
    const char *filename;
} movie_entry;
extern const movie_entry movie_catalog[MOVIE_CATALOG_COUNT];
/* Fixed filenames keep discovery working on PS5 without opendir. */
int movie_find(const char *const *roots, int count, const char *name, char *out, size_t size);
void movie_fit(int ow, int oh, double aspect, int *x, int *y, int *w, int *h);
#endif
