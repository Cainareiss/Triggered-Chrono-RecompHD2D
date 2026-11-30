/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movie_player.h"
#include "menu.h"
#include "bus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void check_movie_uploads(int w, int h);
static int draws,mode;
static Uint64 start, first_draw;
static SDL_Window *window;
static Uint32 resume_timer(Uint32 ms,void *u)
{
    (void)ms;(void)u;
    SDL_Event e={0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_SPACE;
    SDL_PushEvent(&e);return 0;
}
static int draw(const uint8_t *p,int w,int h,double aspect,void *u)
{
    (void)u;draws++;
    if (draws == 1) first_draw = SDL_GetTicks64();
    if(menu_draw_movie(p,w,h,aspect)) return -1;
    check_movie_uploads(w,h);
    if(draws==2) {
        typedef void (*read_fn)(int,int,int,int,unsigned,unsigned,void*);
        read_fn read=(read_fn)SDL_GL_GetProcAddress("glReadPixels");
        unsigned char center[4],bar[4];
        assert(read);read(320,180,1,1,0x1908,0x1401,center);read(5,180,1,1,0x1908,0x1401,bar);
        assert(center[0]>180 && center[1]<60 && center[2]<60);
        assert(bar[0]<5 && bar[1]<5 && bar[2]<5);
    }
    SDL_GL_SwapWindow(window);
    if(mode==4 && draws==3) return -1;
    if(mode==3 && draws==3) {
        SDL_Event e={0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_SPACE;SDL_PushEvent(&e);
        /* Background/foreground events while manually paused cannot resume us. */
        e.type=SDL_WINDOWEVENT;e.window.windowID=SDL_GetWindowID(window);
        e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;SDL_PushEvent(&e);
        e.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;SDL_PushEvent(&e);
        assert(SDL_AddTimer(250,resume_timer,NULL));
    } else if(mode && mode<3 && draws==3) {
        SDL_Event e={0};e.type=mode==2?SDL_QUIT:SDL_KEYDOWN;
        e.key.keysym.sym=SDLK_ESCAPE;SDL_PushEvent(&e);
    }
    assert(SDL_GetTicks64()-start<7000); /* corrupt movie cannot spin forever */
    return 0;
}
int main(int argc,char **argv)
{
    assert(argc==2);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    window=SDL_CreateWindow("Movie test",0,0,640,360,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window) {SDL_Quit();return 77;}
    SDL_GLContext gl=SDL_GL_CreateContext(window);
    if(!gl) {SDL_DestroyWindow(window);SDL_Quit();return 77;}
    SDL_AudioSpec want={0};want.freq=48000;want.format=AUDIO_S16SYS;want.channels=2;want.samples=1024;
    SDL_AudioDeviceID device=SDL_OpenAudioDevice(NULL,0,&want,NULL,0);assert(device);
    menu_host mh={window,NULL,0,"Test","test"};menu_init(&mh);
    movie_host host={window,NULL,device,50,draw,NULL};
    char file[4096],err[256];snprintf(file,sizeof file,"%s/valid.mpg",argv[1]);
    /* Playback must leave game RAM untouched on EOF, skip and quit. */
    memset(bus_wram(),0xa5,0x20000);
    for(mode=0;mode<4;mode++) {
        draws=0;start=SDL_GetTicks64();
        assert(movie_play(&host,file,err,sizeof err)==(mode==3?0:mode));
        if(mode==3) assert(SDL_GetTicks64()-start>=1400);
        assert(draws>=3 && draws<=37 && !SDL_GetQueuedAudioSize(device));
        assert(SDL_GetAudioDeviceStatus(device)==SDL_AUDIO_PAUSED);
        for(int i=0;i<0x20000;i++) assert(bus_wram()[i]==0xa5);
        menu_movie_release();
    }
    /* A renderer error also returns control and restores a playing audio device. */
    mode=4; draws=0;
    /* 85 ms of already mixed game music must play before the first movie
       frame. Allow a full 1024-sample device buffer and scheduling margin. */
    int16_t game_music[4096 * 2] = {0};
    assert(SDL_QueueAudio(device, game_music, sizeof game_music) == 0);
    start = SDL_GetTicks64();
    SDL_PauseAudioDevice(device,0);
    assert(movie_play(&host,file,err,sizeof err)==-2 && *err && draws==3);
    assert(first_draw - start >= 40);
    assert(SDL_GetAudioDeviceStatus(device)==SDL_AUDIO_PLAYING && !SDL_GetQueuedAudioSize(device));
    menu_movie_release();
    SDL_PauseAudioDevice(device,1);
    int16_t silence[400]={0};SDL_QueueAudio(device,silence,sizeof silence);
    snprintf(file,sizeof file,"%s/fake.mpg",argv[1]);
    assert(movie_play(&host,file,err,sizeof err)==-1);
    assert(SDL_GetQueuedAudioSize(device)==sizeof silence); /* failed open preserves queue */
    menu_shutdown();SDL_CloseAudioDevice(device);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(window);SDL_Quit();
    puts("Movie GL readback, EOF, skip, quit, audio cleanup and unchanged game RAM: passed");
}
