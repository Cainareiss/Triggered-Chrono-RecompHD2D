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
#include "battle_scene.h"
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
                color==2 ? p[2]>p[0]*2+30&&p[2]>p[1]*2+30 :
                           p[1]>160&&p[2]>160&&p[0]<40;
        if(hit){if(x<r[0])r[0]=x;if(y<r[1])r[1]=y;if(x>r[2])r[2]=x;if(y>r[3])r[3]=y;}
    }
}
/* The console frame and tilemap deliberately have different landmarks.
   The overlay comes only from the console. The western blue tile can
   only come from the map. Check actual output pixels for both. */
static void assert_flat_landmarks(void)
{
    int original[4], expanded[4];
    bounds(narrow, 0, original);
    bounds(wide, 0, expanded);
    assert(original[0] >= 80 && original[2] > original[0]);
    assert(!memcmp(original, expanded, sizeof original));

    bounds(narrow, 2, original);
    bounds(wide, 2, expanded);
    assert(original[2] > original[0] && original[3] > original[1]);
    assert(!memcmp(original, expanded, sizeof original));

    bounds(wide, 1, expanded);
    assert(expanded[0] >= 0 && expanded[2] > expanded[0] && expanded[2] < 80);
    bounds(wide, 3, expanded);
    assert(expanded[0] >= 560 && expanded[2] > expanded[0] && expanded[2] < OW);
}

/* Fixed-color math changes halfway down the synthetic field. Both side
   strips must follow the scanline settings, including SNES saturation
   before display and subtract/half precision in the five-bit channels. */
static void test_field_color_math(void)
{
    static sched_flat_line lines[SCHED_HEIGHT];
    static uint8_t original_pixels[sizeof pixels], original_layers[sizeof layers];
    memcpy(original_pixels, pixels, sizeof pixels);
    memcpy(original_layers, layers, sizeof layers);
    for (int y = 0; y < SCHED_HEIGHT; ++y) {
        int bottom = y >= SCHED_HEIGHT / 2;
        lines[y] = (sched_flat_line){.main=1, .math=1, .brightness=15, .valid=1,
            .fixed_color=bottom ? (12 << 5) : (14 | (6 << 5)), .subtract=bottom, .half=bottom};
        lines[y].h[0] = s.camera_x;
        lines[y].v[0] = s.camera_y - 1;
        for (int x = 0; x < SCHED_WIDTH; ++x) {
            int k = y * SCHED_WIDTH + x;
            if ((layers[k] & 7) != 0) continue;
            int red = original_pixels[4 * k + 2] > 0;
            pixels[4 * k + 1] = bottom ? (red ? 0 : 74) : (red ? 49 : 255);
            pixels[4 * k + 2] = bottom ? (red ? 123 : 0) : (red ? 255 : 115);
            layers[k] |= 8;
        }
    }
    st.flat_lines = lines;
    hd2d_set_preset(HD2D_OFF);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    const int side_x[2] = {40, 600};
    for (int i = 0; i < 2; ++i) {
        const uint8_t *upper = &wide[4 * (60 * OW + side_x[i])];
        const uint8_t *lower = &wide[4 * (300 * OW + side_x[i])];
        assert(upper[0] == 0 && upper[1] == 255 && upper[2] == 115);
        assert(lower[0] == 0 && lower[1] == 74 && lower[2] == 0);
    }
    /* Only the eastern edge stops agreeing with the rendered console. */
    for (int y = 0; y < SCHED_HEIGHT; ++y)
        for (int x = 200; x < SCHED_WIDTH; ++x)
            pixels[4 * (y * SCHED_WIDTH + x)] = 255;
    render(wide);
    assert(!hd2d_widescreen_active());
    st.flat_lines = NULL;
    hd2d_set_preset(HD2D_FULL);
    memcpy(pixels, original_pixels, sizeof pixels);
    memcpy(layers, original_layers, sizeof layers);
}

/* The captured viewport begins at SNES tile 8. A 64-tile BG reveals its
   adjacent VRAM page. A 32-tile BG follows the PPU's horizontal wrap. */
static void test_flat_battle(void)
{
    static Ppu ppu;
    ppu.mode = 1;
    ppu.brightness = 15;
    ppu.screenEnabled[0] = 1;
    ppu.bgLayer[0].tilemapAdr = 0x1000;
    ppu.bgLayer[0].hScroll = 64;
    ppu.bgLayer[0].vScroll = 7;
    ppu.bgLayer[0].tilemapWider = 1;
    for (int i = 0; i < 128; ++i) ppu.oam[2 * i] = 0xe000;
    memcpy(ppu.cgram, cgram, sizeof cgram);
    memcpy(ppu.vram, vram, 80 * sizeof(uint16_t));
    for (int i = 0; i < 2048; ++i) ppu.vram[0x1000 + i] = 1;
    for (int y = 13; y < 17; ++y) {
        for (int x = 4; x < 6; ++x) ppu.vram[0x1000 + y * 32 + x] = 2;
        for (int x = 20; x < 24; ++x) ppu.vram[0x1000 + y * 32 + x] = 3;
        for (int x = 42; x < 44; ++x) ppu.vram[0x1400 + y * 32 + (x - 32)] = 4;
    }
    s = (ct_scene){.mode=CT_SCENE_BATTLE, .brightness=15, .cgram=ppu.cgram,
                   .vram=ppu.vram, .oam=ppu.oam, .obj_size={8,16}};
    assert(ct_battle_scene_capture(&s, &ppu));
    st.mode = 1;
    st.brightness = 15;
    memset(pixels, 0, sizeof pixels);
    for (int y = 0; y < SCHED_HEIGHT; ++y) {
        for (int x = 0; x < SCHED_WIDTH; ++x) {
            int i = y * SCHED_WIDTH + x;
            pixels[4 * i + 1] = 255;
            layers[i] = 0x40;
            if (x >= 96 && x < 128 && y >= 96 && y < 128) {
                pixels[4 * i + 1] = 0;
                pixels[4 * i + 2] = 255;
            }
            if (x >= 100 && x < 156 && y >= 180 && y < 196) {
                pixels[4 * i] = pixels[4 * i + 2] = 255;
                pixels[4 * i + 1] = 0;
                layers[i] = 0xf2;
            }
        }
    }
    hd2d_set_preset(HD2D_FULL);
    hd2d_set_battle_mode(HD2D_BATTLE_HD);
    hd2d_set_aspect(HD2D_ASPECT_4_3);
    warm();
    render(narrow);
    hd2d_set_aspect(HD2D_ASPECT_WIDE);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    assert_flat_landmarks();

    hd2d_set_battle_mode(HD2D_BATTLE_ORIGINAL);
    hd2d_set_aspect(HD2D_ASPECT_4_3);
    render(narrow);
    hd2d_set_aspect(HD2D_ASPECT_WIDE);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    assert_flat_landmarks();
    for (int y = 0; y < OH; ++y)
        assert(!memcmp(&narrow[4 * (y * OW + 80)], &wide[4 * (y * OW + 80)], 480 * 4));

    /* A white 8x8 OAM piece at x=-4 straddles the original left edge.
       Both halves must meet at the seam. In Mode 1, the same object
       at priority zero belongs behind a high-priority BG1 tile. */
    ppu.screenEnabled[0] |= 0x10;
    st.main_enabled |= 0x10;
    ppu.cgram[129] = 0x7fff;
    ppu.oam[0] = (40u << 8) | 252u;
    ppu.oam[1] = 0x3001;
    ppu.oam[256] = 1;
    for (int y = 40; y < 48; ++y) {
        for (int x = 0; x < 4; ++x) {
            int k = y * SCHED_WIDTH + x;
            memset(&pixels[4 * k], 255, 3);
            layers[k] = 0xe4;
        }
    }
    assert(ct_battle_scene_capture(&s, &ppu));
    assert(s.n_objects == 1 && s.object[0].n_pieces == 1);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    for (int x = 75; x < 85; ++x) {
        const uint8_t *p = &wide[4 * (70 * OW + x)];
        assert(p[0] > 240 && p[1] > 240 && p[2] > 240);
    }
    ppu.oam[1] = 1;
    ppu.vram[0x1000 + 6 * 32 + 7] |= 0x2000;
    assert(ct_battle_scene_capture(&s, &ppu));
    render(wide);
    assert(hd2d_widescreen_active());
    const uint8_t *covered = &wide[4 * (70 * OW + 75)];
    assert(covered[0] < 16 && covered[1] > 240 && covered[2] < 16);

    ppu.bgLayer[0].tilemapWider = 0;
    assert(ct_battle_scene_capture(&s, &ppu));
    assert(s.flags & CT_SCENE_BATTLE_WIDE);
    hd2d_set_aspect(HD2D_ASPECT_4_3);
    warm();
    render(narrow);
    hd2d_set_aspect(HD2D_ASPECT_WIDE);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    int left_pixels = 0, right_pixels = 0;
    for (int y = 40; y < 320; y++) {
        for (int x = 0; x < 80; x++) {
            const uint8_t *p = &wide[4 * (y * OW + x)];
            left_pixels += !!(p[0] | p[1] | p[2]);
        }
        for (int x = OW - 80; x < OW; x++) {
            const uint8_t *p = &wide[4 * (y * OW + x)];
            right_pixels += !!(p[0] | p[1] | p[2]);
        }
        assert(!memcmp(&narrow[4 * (y * OW + 80)], &wide[4 * (y * OW + 80)], 480 * 4));
    }
    assert(left_pixels > 100 && right_pixels > 100);

    /* Crowded combat OAM can exceed the actor grouping limit. The map still
       expands, and the raw OAM piece crossing the left seam remains visible. */
    for (int e = 0; e < 128; ++e) ppu.oam[2 * e] = 0xe000;
    memset(&ppu.oam[256], 0, 16);
    for (int i = 0; i < 17; ++i) {
        ppu.oam[2 * i] = (40u << 8) | 252u;
        ppu.oam[2 * i + 1] = 0x3001;
        ppu.oam[256 + i / 8] |= (uint16_t)(1u << (2 * (i % 8)));
    }
    for (int i = 128; i < 144; ++i) ppu.cgram[i] = 0x7fff;
    s.obj_chr[0] = 0x4000;
    for (int i = 16; i < 32; ++i) ppu.vram[0x4000 + i] = 0xffff;
    assert(ct_battle_scene_capture(&s, &ppu));
    assert(s.flags & CT_SCENE_BATTLE_WIDE);
    assert(!(s.flags & CT_SCENE_BATTLE_OBJECTS_VALID) && s.n_objects == 0);
    hd2d_set_battle_mode(HD2D_BATTLE_HD);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());

    /* Windowed battle UI lines remain in the center. They must not cancel
       the background extension into the outer 16:9 strips. */
    static sched_flat_line lines[SCHED_HEIGHT];
    for (int y = 0; y < SCHED_HEIGHT; ++y) {
        lines[y] = (sched_flat_line){.brightness=15, .main=1, .valid=1,
            .windowed=(uint8_t)(y >= 160)};
        lines[y].h[0] = ppu.bgLayer[0].hScroll;
        lines[y].v[0] = ppu.bgLayer[0].vScroll;
        lines[y].chr[0] = ppu.bgLayer[0].tileAdr;
        lines[y].map[0] = ppu.bgLayer[0].tilemapAdr;
        lines[y].wider = ppu.bgLayer[0].tilemapWider;
        lines[y].higher = ppu.bgLayer[0].tilemapHigher;
    }
    st.flat_lines = lines;
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    st.flat_lines = NULL;
}

/* This object has no OAM entries. The only source of its cyan silhouette
   is the module's current draw-checked pose. */
static int actor_drawn, actor_draw_calls;
static int actor_pose(int obj, ct_scene_pose *out, uint8_t *rgba, int max)
{
    if (obj != 1 || !actor_drawn || max >= 0)
        return -1;
    *out = (ct_scene_pose){.key=2, .w=16, .h=24, .origin_x=8, .origin_y=24};
    if (rgba) {
        assert(max <= -(16 * 24));
        actor_draw_calls++;
        for (int y = 0; y < 24; y++)
            for (int x = 0; x < 16; x++) {
                uint8_t *p = rgba + 4 * (y * 16 + x);
                p[0] = 0;
                p[1] = p[2] = 255;
                p[3] = (x > 3 || y > 10) ? 255 : 0;
            }
    }
    return CT_POSE_DRAWABLE;
}

static int cyan_count(const uint8_t *img, int x0, int x1)
{
    int count = 0;
    for (int y = 0; y < OH; y++) {
        for (int x = x0; x < x1; x++) {
            const uint8_t *p = img + 4 * (y * OW + x);
            count += p[0] > 170 && p[1] > 170 && p[2] < 50;  /* readback is BGRA */
        }
    }
    return count;
}

static void test_side_actor(void)
{
    ct_pose_set_source(actor_pose);
    st.main_enabled |= 0x10;
    s.n_objects = 2;
    s.object[1] = (ct_scene_object){.x=s.camera_x + 270, .y=s.camera_y + 120};
    actor_drawn = 1;
    actor_draw_calls = 0;
    render(wide);
    assert(actor_draw_calls > 0);
    assert(cyan_count(wide, 560, OW) > 100);
    assert(!cyan_count(wide, 0, 560));
    s.object[1].x = s.camera_x + 128;
    render(wide);
    assert(!cyan_count(wide, 0, OW));
    s.object[1].x = s.camera_x + 270;
    actor_drawn = 0;
    render(wide);
    assert(!cyan_count(wide, 0, OW));
    actor_drawn = 1;
    st.main_enabled &= ~0x10;
    render(wide);
    assert(!cyan_count(wide, 0, OW));
    s.n_objects = 1;
    ct_pose_set_source(NULL);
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
    cgram[1]=0x03e0;cgram[2]=0x7c00;cgram[3]=0x001f;cgram[4]=0x03ff;
    for(int i=0;i<8;i++){vram[16+i]=0xff;vram[32+i]=0xff00;vram[48+i]=0xffff;vram[72+i]=0xff;}
    for(int y=0;y<128;y++)for(int x=0;x<128;x++)tiles[y*CT_SCENE_STRIDE+x]=1;
    for(int y=60;y<64;y++)for(int x=44;x<46;x++)tiles[y*CT_SCENE_STRIDE+x]=2;
    for(int y=60;y<64;y++)for(int x=60;x<64;x++)tiles[y*CT_SCENE_STRIDE+x]=3;
    for(int y=60;y<64;y++)for(int x=82;x<84;x++)tiles[y*CT_SCENE_STRIDE+x]=4;
    for(int i=0;i<CT_SCENE_WORLD_STRIDE*CT_SCENE_WORLD_STRIDE;i++)cells[i].cls=CT_CELL_FLOOR;
    for(int i=0;i<128;i++)oam[i*2]=0xe000;
    s=(ct_scene){.mode=CT_SCENE_FIELD,.cell_px=16,.map_w=64,.map_h=64,.map_id=123,
        .map_generation=1,.camera_x=384,.camera_y=384,.n_objects=1,.player=0,
        .vram=vram,.cgram=cgram,.oam=oam,.obj_size={8,16},.brightness=15,.cells=cells};
    s.object[0].x=512;s.object[0].y=504;
    s.layer[0]=(ct_scene_layer){.present=1,.bpp=4,.tiles=tiles};
    st.mode=1;st.main_enabled=1;st.bg3_priority=1;st.brightness=15;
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
    test_side_actor();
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
    s.flags=0;
    hd2d_set_preset(HD2D_FULL);
    hd2d_set_aspect(HD2D_ASPECT_4_3);
    warm();
    render(narrow);
    hd2d_set_aspect(HD2D_ASPECT_WIDE);
    warm();
    render(wide);
    assert(hd2d_widescreen_active());
    assert_flat_landmarks();
    test_side_actor();
    /* Change only the colour of a tile beyond the console. A cached
       strip with no palette invalidation would keep showing blue. */
    cgram[2] = 0x03e0;
    render(wide);
    assert(hd2d_widescreen_active());
    bounds(wide, 1, b);
    assert(b[2] < b[0]);
    cgram[2] = 0x7c00;
    layers[10] |= 8;
    render(wide);
    assert(!hd2d_widescreen_active());
    layers[10] &= ~8;
    test_field_color_math();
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
    test_flat_battle();
    hd2d_shutdown();SDL_GL_DeleteContext(ctx);SDL_DestroyWindow(win);SDL_Quit();
    puts("wide: new lateral geometry, unchanged central scale/HUD, safe fallbacks OK");return 0;
}
