/* SPDX-License-Identifier: GPL-3.0-or-later
 * Real GL: reveal a tile outside the console frame without changing the
 * projected size of central geometry, HUD, HD text or glass panels. */
#include <SDL.h>
#include <SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hd2d.h"
#define OW 640
#define OH 360
static uint8_t pixels[SCHED_WIDTH*SCHED_HEIGHT*4], layers[SCHED_WIDTH*SCHED_HEIGHT];
static uint8_t narrow[OW*OH*4], wide[OW*OH*4];
static uint16_t vram[32768], cgram[256], oam[272];
static uint16_t tiles[CT_SCENE_STRIDE*2*CT_SCENE_MAX_CELLS];
static uint16_t wtiles[CT_SCENE_WORLD_STRIDE*CT_SCENE_WORLD_STRIDE];
static ct_scene_cell cells[CT_SCENE_WORLD_STRIDE*CT_SCENE_WORLD_STRIDE];
static ct_scene s;
static sched_ppu_state st;
static void render(uint8_t *out) {
    hd2d_render(pixels,layers,NULL,NULL,&st,OW,OH,0);
    hd2d_render(pixels,layers,NULL,NULL,&st,OW,OH,1);
    assert(!hd2d_read(out,OW,OH));
}
static void warm(void) { for(int i=0;i<90;i++) hd2d_render(pixels,layers,NULL,NULL,&st,OW,OH,0); }
static void bounds(const uint8_t *b, int color, int *r) {
    r[0]=OW; r[1]=OH; r[2]=r[3]=-1;
    for(int y=0;y<OH;y++) for(int x=0;x<OW;x++) {
        const uint8_t *p=b+4*(y*OW+x);
        int hit=color==0 ? p[0]>210&&p[1]<40&&p[2]>210 :
                color==1 ? p[0]>p[1]*2+30&&p[0]>p[2]*2+30 :
                           p[2]>p[0]*2+30&&p[2]>p[1]*2+30;
        if(hit){if(x<r[0])r[0]=x;if(y<r[1])r[1]=y;if(x>r[2])r[2]=x;if(y>r[3])r[3]=y;}
    }
}
int main(void) {
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_Window *win=SDL_CreateWindow("wide",0,0,OW,OH,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GLContext ctx=win?SDL_GL_CreateContext(win):NULL;
    if(!ctx){SDL_Quit();return 77;}
    assert(!hd2d_init(0));
    /* Green floor, blue landmark LEFT of the console's viewport, red patch
       inside it. Neither a stretched nor a cropped console image can reveal blue. */
    cgram[1]=0x03e0;cgram[2]=0x7c00;cgram[3]=0x001f;
    for(int i=0;i<8;i++){vram[16+i]=0xff;vram[32+i]=0xff00;vram[48+i]=0xffff;}
    for(int y=0;y<128;y++)for(int x=0;x<128;x++)tiles[y*CT_SCENE_STRIDE+x]=1;
    for(int y=60;y<64;y++)for(int x=44;x<46;x++)tiles[y*CT_SCENE_STRIDE+x]=2;
    for(int y=60;y<64;y++)for(int x=60;x<64;x++)tiles[y*CT_SCENE_STRIDE+x]=3;
    for(int i=0;i<CT_SCENE_WORLD_STRIDE*CT_SCENE_WORLD_STRIDE;i++)cells[i].cls=CT_CELL_FLOOR;
    for(int i=0;i<128;i++)oam[i*2]=0xe000;
    s=(ct_scene){.mode=CT_SCENE_FIELD,.cell_px=16,.map_w=64,.map_h=64,.map_id=123,
        .map_generation=1,.camera_x=384,.camera_y=384,.n_objects=1,.player=0,
        .vram=vram,.cgram=cgram,.oam=oam,.obj_size={8,16},.brightness=15,.cells=cells};
    s.object[0].x=512;s.object[0].y=504;
    s.layer[0]=(ct_scene_layer){.present=1,.bpp=4,.tiles=tiles};
    st.mode=1;st.main_enabled=1;st.bg3_priority=1;
    for(int y=0;y<SCHED_HEIGHT;y++)for(int x=0;x<SCHED_WIDTH;x++){
        int k=y*SCHED_WIDTH+x;pixels[4*k+1]=255;layers[k]=0x40;
        if(x>=96&&x<128&&y>=96&&y<128){pixels[4*k+1]=0;pixels[4*k+2]=255;}
        if(x>=100&&x<156&&y>=180&&y<196){pixels[4*k]=255;pixels[4*k+1]=0;pixels[4*k+2]=255;layers[k]=0xf2;}
    }
    hd2d_set_scene(&s);hd2d_set_preset(HD2D_3D);hd2d_set_camera(0,1);
    hd2d_set_dof(0);hd2d_set_ao(0);hd2d_set_3d_shadows(0);hd2d_set_3d_depth(2);
    hd2d_set_aspect(HD2D_ASPECT_4_3);warm();render(narrow);
    hd2d_set_aspect(HD2D_ASPECT_WIDE);render(wide);assert(hd2d_widescreen_active());
    int a[4],b[4];bounds(narrow,0,a);bounds(wide,0,b);
    assert(a[2]>a[0]&&a[3]>a[1]);assert(!memcmp(a,b,sizeof a)); /* HUD unchanged */
    bounds(narrow,2,a);bounds(wide,2,b);
    for(int i=0;i<4;i++)assert(abs(a[i]-b[i])<=1); /* central geometry same scale AND location */
    bounds(wide,1,b);assert(b[2]>=b[0]&&b[2]<80); /* new blue geometry in added margin */
    /* HD text and replacement glass panels also use console coordinates. */
    uint8_t text[16]={0,255,255,255, 0,255,255,255, 0,255,255,255, 0,255,255,255};
    static uint8_t mask[SCHED_WIDTH*SCHED_HEIGHT];
    float rects[1][4]={{100,180,56,16}};
    for(int y=180;y<196;y++)for(int x=100;x<156;x++)mask[y*SCHED_WIDTH+x]=1;
    hd2d_set_text_overlay(text,2,2,170,40,24,16,1);
    hd2d_set_ui_panels(mask,(const float (*)[4])rects,1,1);
    for(int scale=0;scale<2;scale++) {
        hd2d_set_render_scale(scale ? 0.67f : 1.0f);
        hd2d_set_aspect(HD2D_ASPECT_4_3);render(narrow);
        hd2d_set_aspect(HD2D_ASPECT_WIDE);render(wide);assert(hd2d_widescreen_active());
        bounds(narrow,2,a);bounds(wide,2,b);
        for(int i=0;i<4;i++)assert(abs(a[i]-b[i])<=1);
        /* Interior of the HD text rectangle and replacement panel. */
        for(int y=68;y<86;y++)for(int x=405;x<437;x++)
            for(int c=0;c<3;c++)assert(abs(narrow[4*(y*OW+x)+c]-wide[4*(y*OW+x)+c])<=1);
        for(int y=294;y<308;y++)for(int x=278;x<362;x++)
            for(int c=0;c<3;c++)assert(abs(narrow[4*(y*OW+x)+c]-wide[4*(y*OW+x)+c])<=1);
    }
    hd2d_set_text_overlay(NULL,0,0,0,0,0,0,2);hd2d_set_ui_panels(NULL,NULL,0,0);
    hd2d_set_render_scale(1);
    /* Each unsupported condition restores 4:3 immediately, without duplicated edges. */
    s.flags=CT_SCENE_EXACT_2D;render(wide);assert(!hd2d_widescreen_active());
    for(int y=0;y<OH;y++)for(int x=0;x<70;x++)assert(!(wide[4*(y*OW+x)]|wide[4*(y*OW+x)+1]|wide[4*(y*OW+x)+2]));
    s.flags=0;warm();render(wide);assert(hd2d_widescreen_active());
    layers[10]|=8;render(wide);assert(!hd2d_widescreen_active());layers[10]&=~8;
    warm();s.flags=CT_SCENE_SCRIPTED;render(wide);assert(!hd2d_widescreen_active());
    s.flags=0;hd2d_set_preset(HD2D_FULL);render(wide);assert(!hd2d_widescreen_active());
    hd2d_set_preset(HD2D_3D);s.mode=CT_SCENE_BATTLE;warm();render(wide);assert(!hd2d_widescreen_active());
    s.mode=CT_SCENE_FIELD;s.map_w=16;s.map_generation++;s.camera_x=0;s.object[0].x=128;
    for(int y=96;y<128;y++)for(int x=96;x<128;x++) {
        int k=y*SCHED_WIDTH+x;pixels[4*k+1]=255;pixels[4*k+2]=0;
    }
    warm();render(wide);assert(!hd2d_widescreen_active());
    /* The wrapping world scene has a separate shader/mesh path. */
    s.mode=CT_SCENE_WORLD;s.cell_px=8;s.map_w=s.map_h=128;s.map_generation++;
    s.camera_x=s.camera_y=384;s.wrap=1;
    for(int y=0;y<128;y++)for(int x=0;x<128;x++)wtiles[y*CT_SCENE_WORLD_STRIDE+x]=(uint16_t)(1+y%3);
    s.layer[0].tiles=wtiles;
    hd2d_set_world_camera(0,1);
    for(int y=0;y<SCHED_HEIGHT;y++)for(int x=0;x<SCHED_WIDTH;x++) {
        int k=y*SCHED_WIDTH+x,c=((y+384)/8)%3;
        pixels[4*k]=c==1?255:0;pixels[4*k+1]=c==0?255:0;pixels[4*k+2]=c==2?255:0;
        layers[k]=0x40;
    }
    warm();render(wide);assert(hd2d_widescreen_active());
    st.mode=7;render(wide);assert(!hd2d_widescreen_active());
    hd2d_shutdown();SDL_GL_DeleteContext(ctx);SDL_DestroyWindow(win);SDL_Quit();
    puts("wide: new lateral geometry, unchanged central scale/HUD, safe fallbacks OK");return 0;
}
