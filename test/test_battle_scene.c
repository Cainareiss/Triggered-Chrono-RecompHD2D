/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "battle_scene.h"
#include "hd2d/scene3d.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Ppu p;
static ct_scene s;
static void setup(void)
{
    memset(&p, 0, sizeof p); memset(&s, 0, sizeof s);
    p.mode = 1; p.screenEnabled[0] = 3;
    p.bgLayer[0].tilemapAdr = 0x1000; p.bgLayer[1].tilemapAdr = 0x2000;
    p.bgLayer[0].hScroll = p.bgLayer[1].hScroll = 259;
    p.bgLayer[0].vScroll = p.bgLayer[1].vScroll = 254;
    for (int l = 0; l < 2; l++) {
        p.bgLayer[l].tilemapWider = p.bgLayer[l].tilemapHigher = 1;
        for (int i = 0; i < 4096; i++) p.vram[p.bgLayer[l].tilemapAdr + i] = (uint16_t)(i & 1023);
    }
    s.mode = CT_SCENE_BATTLE; s.oam = p.oam; s.vram = p.vram; s.cgram = p.cgram;
    s.obj_chr[0] = 0x4000; s.obj_size[0] = 8; s.obj_size[1] = 16;
    for (int e = 0; e < 128; e++) p.oam[2 * e] = 0xe000;
    for (int i = 0; i < 48; i++) p.vram[0x4000 + i] = 0xffff;
    p.oam[0] = 40 | (48 << 8); p.oam[1] = 0;
    p.oam[2] = 40 | (56 << 8); p.oam[3] = 1;
    p.oam[4] = 120 | (80 << 8); p.oam[5] = 2;
}
int main(void)
{
    setup(); assert(ct_battle_scene_capture(&s, &p));
    assert(s.mode == CT_SCENE_BATTLE && s.camera_x == 67 && s.camera_y == 71);
    assert(s.map_w == 24 && s.map_h == 22 && s.player == 255);
    /* Screen origin crosses a horizontal screen page at x=5 and a vertical
       page at y=1. Verify the tilemap snapshot against the SNES address. */
    for (int y = 0; y < 224; y += 7) for (int x = 0; x < 256; x += 11) {
        int px = x + 259, py = y + 255;
        unsigned a = 0x1000 + ((py >> 3) & 31) * 32 + ((px >> 3) & 31);
        if (px & 256) a += 0x400;
        if (py & 256) a += 0x800;
        assert(s.layer[0].tiles[((s.camera_y+y)>>3)*CT_SCENE_STRIDE+((s.camera_x+x)>>3)] == p.vram[a]);
    }
    assert(s.n_objects == 2 && s.object[0].n_pieces == 2 && s.object[1].n_pieces == 1);
    uint32_t gen = s.map_generation;
    assert(ct_battle_scene_capture(&s, &p) && s.map_generation == gen);
    p.vram[0x1000 + 24 + 23*32] ^= 1;
    assert(ct_battle_scene_capture(&s, &p) && s.map_generation != gen);
    s3d_mesh map={0}, spr={0}; s3d_params params={.hmax=3,.stretch=1.0f,.cards=1,.card_shift=0.7f};
    assert(s3d_build_map(&s,&params,&map)>0);
    assert(s3d_build_sprites(&s,&params,&spr)==3);
    assert(s3d_sprite_blobs()==0);
    s3d_mesh_free(&map); s3d_mesh_free(&spr);
    p.bgLayer[1].hScroll++;
    assert(!ct_battle_scene_capture(&s,&p) && !s.map_w && !s.cells);
    setup();
    p.bgLayer[0].tilemapWider = p.bgLayer[1].tilemapWider = 0;
    assert(ct_battle_scene_capture(&s, &p));
    assert(s.flags & CT_SCENE_BATTLE_WIDE);
    /* A 32-tile map wraps at column 32 instead of reading a second page. */
    assert(s.layer[0].tiles[8 * CT_SCENE_STRIDE + 0] ==
           p.vram[0x1000 + ((31 * 32 + 24) & 0x3ff)]);
    setup(); p.mode=7; assert(!ct_battle_scene_capture(&s,&p));
    setup(); p.bgLayer[0].bigTiles=1; assert(!ct_battle_scene_capture(&s,&p));
    setup(); p.screenWindowed[0]=1; assert(!ct_battle_scene_capture(&s,&p));
    setup(); p.mosaicEnabled=1; assert(!ct_battle_scene_capture(&s,&p));
    setup(); p.forcedBlank=1; assert(!ct_battle_scene_capture(&s,&p));
    setup();
    /* More pieces than the ABI can describe disables 3D actors, while the
       background snapshot remains usable for the adaptive 16:9 compositor. */
    for(int i=0;i<17;i++) {p.oam[2*i]=32|(40<<8);p.oam[2*i+1]=0;}
    assert(ct_battle_scene_capture(&s,&p));
    assert(s.map_w == 24 && s.cells && (s.flags & CT_SCENE_BATTLE_WIDE));
    assert(!(s.flags & CT_SCENE_BATTLE_OBJECTS_VALID) && s.n_objects == 0);

    s3d_gate gate={0}; s.mode=CT_SCENE_FIELD; s.map_id=7;
    for(int i=0;i<11;i++) assert(!s3d_gate_step(&gate,&s,1,1));
    assert(s3d_gate_step(&gate,&s,1,1));
    assert(!s3d_gate_step(&gate,&s,0,1)); /* unsafe: immediate fallback */
    s3d_gate saved=gate;
    for(int i=0;i<90;i++) s3d_gate_step(&gate,&s,1,0);
    assert(!memcmp(&saved,&gate,sizeof gate)); /* screenshots do not advance */
    for(int i=0;i<44;i++) assert(!s3d_gate_step(&gate,&s,1,1));
    assert(s3d_gate_step(&gate,&s,1,1));
    for(int i=0;i<300;i++) assert(!s3d_gate_step(&gate,&s,i%8!=0,1));
    s.map_id=8; assert(!s3d_gate_step(&gate,&s,1,1));
    assert(!s3d_gate_step(&gate,NULL,1,1) && !gate.known);
    puts("Battle VRAM snapshot, OAM groups, rejected modes and stable 3D re-entry: passed");
}
