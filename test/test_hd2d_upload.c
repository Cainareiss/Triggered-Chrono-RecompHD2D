/* SPDX-License-Identifier: GPL-3.0-or-later
 * Real GL readback: hostile unpack state must not corrupt the next frame;
 * composited battles retain HD grading while their HUD stays unchanged. */
#include <SDL.h>
#include <SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hd2d.h"
#include "module.h"
#include "battle_scene.h"
#define W SCHED_WIDTH
#define H SCHED_HEIGHT
static uint8_t pixels[(W+32)*(H+32)*4], layers[(W+32)*(H+32)];
static uint8_t before[W*H*4], after[W*H*4];
static sched_ppu_state st;
static void render(uint8_t *out)
{
    hd2d_render(pixels,layers,NULL,NULL,&st,W,H,1);
    assert(!hd2d_read(out,W,H));
}
int main(void)
{
    if (SDL_Init(SDL_INIT_VIDEO)) { puts(SDL_GetError()); return 77; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_Window *win=SDL_CreateWindow("test",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GLContext ctx=win ? SDL_GL_CreateContext(win) : NULL;
    if (!ctx) { puts(SDL_GetError()); SDL_Quit(); return 77; }
    assert(!hd2d_init(0));
    hd2d_set_aspect(HD2D_ASPECT_STRETCH);
    hd2d_set_preset(HD2D_OFF);
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        int k=y*W+x;
        pixels[4*k]=30+x/4; pixels[4*k+1]=40+y/3; pixels[4*k+2]=80;
        layers[k]=0x40;
    }
    render(before);
    void (*store)(GLenum,GLint)=(void (*)(GLenum,GLint))SDL_GL_GetProcAddress("glPixelStorei");
    void (*bind)(GLenum,GLuint)=(void (*)(GLenum,GLuint))SDL_GL_GetProcAddress("glBindBuffer");
    void (*gen)(GLsizei,GLuint*)=(void (*)(GLsizei,GLuint*))SDL_GL_GetProcAddress("glGenBuffers");
    void (*del)(GLsizei,const GLuint*)=(void (*)(GLsizei,const GLuint*))SDL_GL_GetProcAddress("glDeleteBuffers");
    assert(store&&bind&&gen&&del);
    GLuint pbo; gen(1,&pbo);
    store(GL_UNPACK_ROW_LENGTH,W+8); store(GL_UNPACK_SKIP_ROWS,2);
    store(GL_UNPACK_SKIP_PIXELS,3); store(GL_UNPACK_ALIGNMENT,8);
    store(GL_UNPACK_SWAP_BYTES,1); bind(GL_PIXEL_UNPACK_BUFFER,pbo);
    render(after);
    assert(!memcmp(before,after,sizeof before));
    del(1,&pbo);
    /* Color math and a HUD covering >30% used to disable the 3D preset's
       effects everywhere, even when the fallback was a valid 2D battle. */
    ct_scene scene={0}; scene.mode=CT_SCENE_BATTLE;
    hd2d_set_scene(&scene);
    st.mode=1; st.bg3_priority=1;
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) layers[y*W+x]=y>H/2 ? 0xF2 : 0x48;
    hd2d_set_preset(HD2D_OFF); render(before);
    hd2d_set_preset(HD2D_3D); render(after);
    int changed=0;
    for(int y=8;y<H/2-8;y++) for(int x=8;x<W-8;x++)
        changed |= memcmp(before+4*(y*W+x),after+4*(y*W+x),3)!=0;
    assert(changed);
    for(int y=H/2+10;y<H-8;y++) for(int x=8;x<W-8;x++)
        assert(!memcmp(before+4*(y*W+x),after+4*(y*W+x),3));
    /* A real live-VRAM stage must enter the 3D path, then drop it on the
       first unsafe frame, and not oscillate when the mismatch repeats. */
    static Ppu p;
    memset(&p,0,sizeof p);
    p.mode=1; p.brightness=15; p.screenEnabled[0]=1;
    p.bgLayer[0].tilemapAdr=0x1000;
    p.bgLayer[0].tileAdr=0;
    p.cgram[1]=0x0208;
    for(int i=0;i<8;i++) p.vram[16+i]=0xff;
    for(int i=0;i<1024;i++) p.vram[0x1000+i]=1;
    for(int i=0;i<128;i++) p.oam[2*i]=0xe000;
    scene=(ct_scene){.mode=CT_SCENE_BATTLE,.brightness=15,.vram=p.vram,
        .cgram=p.cgram,.oam=p.oam,.obj_size={8,16}};
    assert(ct_battle_scene_capture(&scene,&p));
    st.main_enabled=1;
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
        int k=y*W+x;
        pixels[4*k]=0; pixels[4*k+1]=132; pixels[4*k+2]=66;
        layers[k]=0x40;
        if(y>=176) {pixels[4*k]=70;pixels[4*k+1]=80;pixels[4*k+2]=120;layers[k]=0xf2;}
    }
    hd2d_set_preset(HD2D_3D); hd2d_set_battle_mode(HD2D_BATTLE_3D);
    for(int i=0;i<90;i++) hd2d_render(pixels,layers,NULL,NULL,&st,W,H,0);
    assert(hd2d_battle_status()==3);
    render(after);
    for(int y=186;y<H-8;y++) for(int x=8;x<W-8;x++)
        assert(!memcmp(pixels+4*(y*W+x),after+4*(y*W+x),3));
    layers[10*W+10]|=8;
    hd2d_render(pixels,layers,NULL,NULL,&st,W,H,0);
    assert(hd2d_battle_status()==2);
    layers[10*W+10]&=~8;
    for(int i=0;i<44;i++) {hd2d_render(pixels,layers,NULL,NULL,&st,W,H,0);assert(hd2d_battle_status()==2);}
    hd2d_render(pixels,layers,NULL,NULL,&st,W,H,0); assert(hd2d_battle_status()==3);
    /* A stale/mismatched tile image falls back immediately, also outside combat. */
    pixels[4*(16*W+16)]=255; /* other grid samples below are changed too */
    for(int y=0;y<176;y++) for(int x=0;x<W;x++) pixels[4*(y*W+x)]=255;
    hd2d_render(pixels,layers,NULL,NULL,&st,W,H,0); assert(hd2d_battle_status()==2);
    hd2d_set_battle_mode(HD2D_BATTLE_ORIGINAL); render(after);
    for(int y=8;y<H-8;y++) for(int x=8;x<W-8;x++)
        assert(!memcmp(pixels+4*(y*W+x),after+4*(y*W+x),3));
    hd2d_shutdown(); SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit();
    puts("GL upload isolation and battle HD effects with sharp HUD: passed");
    return 0;
}
