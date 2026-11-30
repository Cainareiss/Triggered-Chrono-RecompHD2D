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
} sound;
static void samples(const float *in, int count, int rate, void *user)
{
    sound *s = user;
    if (!s->host->audio || s->failed) return;
    if (count > 1152 || count < 0 || rate < 32000 || rate > 48000) { s->failed=1; return; }
    if (s->rate != rate) { rs_init(&s->rs, rate, 48000); s->rate=rate; }
    int16_t src[2304], dst[8192];
    for (int i=0;i<count*2;i++) {
        float v = in[i] * (s->host->volume / 100.0f);
        src[i] = (int16_t)(fmaxf(-1.0f, fminf(1.0f, v)) * 32767.0f);
    }
    int frames = rs_process(&s->rs, src, count, dst, 4096);
    if (frames < 0) { s->failed=1; return; }
    if (SDL_GetQueuedAudioSize(s->host->audio) > 48000u*4u ||
        (frames && SDL_QueueAudio(s->host->audio,dst,(Uint32)frames*4))) s->failed=1;
}

static void add_pad(SDL_GameController **pads, int device)
{
    if (!SDL_IsGameController(device)) return;
    for (int i=0;i<8;i++) if (!pads[i]) { pads[i]=SDL_GameControllerOpen(device); return; }
}

int movie_play(const movie_host *h, const char *path, char *err, size_t n)
{
    sound s={.host=h};
    ct_movie *m=movie_open(path,h->audio?samples:NULL,&s,err,n);
    if (!m) return -1; /* unsuccessful opens must not disturb game audio */
    SDL_AudioStatus previous=h->audio?SDL_GetAudioDeviceStatus(h->audio):SDL_AUDIO_STOPPED;
    if (h->audio) { SDL_PauseAudioDevice(h->audio,1); SDL_ClearQueuedAudio(h->audio); }
    SDL_GameController *pads[8]={0};
    SDL_Event device_events[64];
    int n_device_events=0;
    for (int i=0;i<SDL_NumJoysticks();i++) add_pad(pads,i);
    Uint64 freq=SDL_GetPerformanceFrequency(), last=SDL_GetPerformanceCounter(), changed=last;
    unsigned frames=0;
    int result=0, active=1, paused=0, decoding=1;
    fprintf(stderr,"cutscenes: playing %s (%dx%d)\n",path,movie_width(m),movie_height(m));
    while (active) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if ((e.type==SDL_CONTROLLERDEVICEADDED || e.type==SDL_CONTROLLERDEVICEREMOVED) && n_device_events<64)
                device_events[n_device_events++]=e;
            if (e.type==SDL_QUIT || (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_CLOSE)) {result=2;active=0;}
            if ((e.type==SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym==SDLK_ESCAPE || e.key.keysym.sym==SDLK_RETURN)) ||
                (e.type==SDL_CONTROLLERBUTTONDOWN && (e.cbutton.button==SDL_CONTROLLER_BUTTON_B || e.cbutton.button==SDL_CONTROLLER_BUTTON_START))) {result=1;active=0;}
            if (e.type==SDL_CONTROLLERDEVICEADDED) add_pad(pads,e.cdevice.which);
            if (e.type==SDL_CONTROLLERDEVICEREMOVED) {
                for (int i=0;i<8;i++) if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i]))==e.cdevice.which) {
                    SDL_GameControllerClose(pads[i]);pads[i]=NULL;
                }
                paused=1;
            }
            if (e.type==SDL_WINDOWEVENT) {
                if (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST || e.window.event==SDL_WINDOWEVENT_MINIMIZED) paused=1;
                if (e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED || e.window.event==SDL_WINDOWEVENT_RESTORED) paused=0;
            }
            if ((e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_SPACE) ||
                (e.type==SDL_CONTROLLERBUTTONDOWN && e.cbutton.button==SDL_CONTROLLER_BUTTON_A)) paused=!paused;
        }
        if (!active) break;
        Uint64 now=SDL_GetPerformanceCounter();
        double dt=(double)(now-last)/freq; last=now;
        if (h->audio) SDL_PauseAudioDevice(h->audio,paused);
        if (!paused) {
            if (decoding) decoding=movie_step(m,dt);
            /* Drain the final MP2 samples before returning to the game. */
            if (!decoding && (!h->audio || !SDL_GetQueuedAudioSize(h->audio))) active=0;
            if (movie_frames(m)!=frames) {frames=movie_frames(m);changed=now;}
            if (s.failed || (now-changed)>freq*3) {
                snprintf(err,n,"Filme interrompido: dados incompletos ou falha de audio"); result=-1;break;
            }
        } else changed=now;
        if (frames && h->draw && h->draw(movie_pixels(m),movie_width(m),movie_height(m),movie_aspect(m),h->user)) {
            snprintf(err,n,"Falha ao desenhar o filme");result=-1;break;
        }
        SDL_Delay(5);
    }
    for (int i=0;i<8;i++) if (pads[i]) SDL_GameControllerClose(pads[i]);
    /* Let the game's input layer reconcile controller handles after playback. */
    for (int i=0;i<n_device_events;i++) SDL_PushEvent(&device_events[i]);
    if (h->audio) {
        SDL_PauseAudioDevice(h->audio,1);SDL_ClearQueuedAudio(h->audio);
        SDL_PauseAudioDevice(h->audio,previous!=SDL_AUDIO_PLAYING);
    }
    if (!frames && result==0) { snprintf(err,n,"Filme sem quadros de video validos"); result=-1; }
    movie_close(m);
    fprintf(stderr,"cutscenes: finished result=%d frames=%u\n",result,frames);
    return result;
}
