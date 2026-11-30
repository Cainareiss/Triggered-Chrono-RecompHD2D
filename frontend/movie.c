/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movie.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pl_mpeg.h"

struct ct_movie {
    plm_t *decoder;
    uint8_t *rgba;
    int w, h;
    double aspect;
    unsigned frames;
    movie_audio_fn audio;
    void *user;
};

static void video(plm_t *p, plm_frame_t *f, void *user)
{
    (void)p;
    ct_movie *m = user;
    /* A mid-stream resolution change cannot overrun the allocated buffer. */
    if ((int)f->width != m->w || (int)f->height != m->h) return;
    plm_frame_to_rgba(f, m->rgba, m->w * 4);
    m->frames++;
}

static void audio(plm_t *p, plm_samples_t *s, void *user)
{
    ct_movie *m = user;
    if (m->audio) m->audio(s->interleaved, (int)s->count, plm_get_samplerate(p), m->user);
}

ct_movie *movie_open(const char *path, movie_audio_fn output, void *user, char *err, size_t n)
{
    const char *why = "Nao foi possivel abrir o filme";
    FILE *f = fopen(path, "rb");
    ct_movie *m = NULL;
    if (!f) goto failed;
    /* Identify the stream, not just the extension. No MP4/MPEG-2 masquerading
       as .mpg. Bound the probe and avoid reading a whole movie into memory. */
    unsigned char *probe = malloc(1u << 20);
    if (!probe) goto failed;
    size_t len = fread(probe, 1, 1u << 20, f);
    int seq = 0, invalid = len < 12 || memcmp(probe, "\0\0\1\xba", 4) || (probe[4] & 0xf0) != 0x20;
    for (size_t i = 4; i + 4 < len; i++) {
        if (probe[i] || probe[i+1] || probe[i+2] != 1) continue;
        if (probe[i+3] == 0xb3) seq = 1;
        if (seq && probe[i+3] == 0xb5 && (probe[i+4] >> 4) == 1) invalid = 1;
        if (seq && probe[i+3] == 0) break;
    }
    free(probe);
    why = "Formato invalido: use MPEG-1 (.mpg) com audio MP2; MP4/STR/DS nao suportados";
    if (invalid || !seq || fseek(f, 0, SEEK_SET)) goto failed;
    m = calloc(1, sizeof *m);
    if (!m) goto failed;
    m->decoder = plm_create_with_file(f, 1);
    f = NULL; /* decoder owns the file */
    if (!m->decoder) goto failed;
    plm_probe(m->decoder, 1u << 20);
    if (!plm_has_headers(m->decoder)) goto failed;
    m->w = plm_get_width(m->decoder); m->h = plm_get_height(m->decoder);
    double fps = plm_get_framerate(m->decoder), par = plm_get_pixel_aspect_ratio(m->decoder);
    why = "O filme excede os limites de 1280x720 ou 60 fps";
    if (m->w <= 0 || m->h <= 0 || (m->w & 1) || (m->h & 1) || m->w > 1280 || m->h > 720 || fps <= 0 || fps > 60) goto failed;
    m->aspect = m->w * (par > 0 ? par : 1.0) / m->h;
    m->rgba = malloc((size_t)m->w * m->h * 4);
    why = "Memoria insuficiente para o filme";
    if (!m->rgba) goto failed;
    memset(m->rgba, 0, (size_t)m->w * m->h * 4);
    for (size_t i=3;i<(size_t)m->w*m->h*4;i+=4) m->rgba[i]=255;
    m->audio = output; m->user = user;
    plm_set_loop(m->decoder, 0);
    plm_set_video_decode_callback(m->decoder, video, m);
    plm_set_audio_decode_callback(m->decoder, audio, m);
    plm_set_audio_enabled(m->decoder, output && plm_get_num_audio_streams(m->decoder) > 0);
    /* Keep enough decoded audio for occasional slow 720p frame uploads. */
    plm_set_audio_lead_time(m->decoder, 0.15);
    if (err && n) *err = 0;
    return m;
failed:
    if (f) fclose(f);
    movie_close(m);
    if (err && n) snprintf(err, n, "%s", why);
    return NULL;
}

void movie_close(ct_movie *m)
{
    if (!m) return;
    if (m->decoder) plm_destroy(m->decoder);
    free(m->rgba); free(m);
}
int movie_step(ct_movie *m, double dt)
{
    if (!m || !isfinite(dt) || dt < 0) return 0;
    if (dt > 0.1) dt = 0.1; /* no unbounded decoding catch-up on a stalled host */
    plm_decode(m->decoder, dt);
    return !plm_has_ended(m->decoder);
}
const uint8_t *movie_pixels(const ct_movie *m) { return m->rgba; }
int movie_width(const ct_movie *m) { return m->w; }
int movie_height(const ct_movie *m) { return m->h; }
double movie_aspect(const ct_movie *m) { return m->aspect; }
unsigned movie_frames(const ct_movie *m) { return m->frames; }

const movie_entry movie_catalog[MOVIE_CATALOG_COUNT] = {
    { "Abertura", "abertura.mpg" },
    { "Encontro no futuro", "m1_ds.mpg" },
    { "Encontro na pré-história", "m2_ds.mpg" },
    { "A Caverna Mágica", "m3_ds.mpg" },
    { "Confronto no castelo", "m4_ds.mpg" },
    { "Voo nos dáctilos", "m5_ds.mpg" },
    { "Primeira viagem", "m6_ds.mpg" },
    { "O sacrifício", "m7_ds.mpg" },
    { "Casamento e créditos", "enosp1_ds.mpg" },
    { "Epílogo", "enosp2_ds.mpg" }
};

int movie_find(const char *const *roots, int count, const char *name, char *out, size_t n)
{
    if (!out || !n) return 0;
    *out = 0;
    if (!name || !roots) return 0;
    int known = !strcmp(name, "teste.mpg");
    for (int i = 0; !known && i < MOVIE_CATALOG_COUNT; i++)
        known = !strcmp(name, movie_catalog[i].filename);
    if (!known) return 0;
    for (int i = 0; i < count; i++) {
        if (!roots[i] || !roots[i][0]) continue;
        int written = snprintf(out, n, "%s/CUTSCENES/%s", roots[i], name);
        if (written < 0 || (size_t)written >= n) continue;
        FILE *f = fopen(out, "rb");
        if (f) { fclose(f); return 1; }
    }
    *out = 0; return 0;
}
void movie_fit(int ow, int oh, double aspect, int *x, int *y, int *w, int *h)
{
    *x = *y = *w = *h = 0;
    if (ow <= 0 || oh <= 0 || !isfinite(aspect) || aspect <= 0) return;
    *w = ow; *h = (int)lround(ow / aspect);
    if (*h > oh) { *h = oh; *w = (int)lround(oh * aspect); }
    *x = (ow - *w) / 2; *y = (oh - *h) / 2;
}
