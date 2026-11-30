/* SPDX-License-Identifier: GPL-3.0-or-later
 * Cutscene classification from synthetic WRAM: no ROM or generated code. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bus.h"
#include "module.h"
#include "sprites.h"

static uint8_t wram[0x20000];
uint8_t *bus_wram(void) { return wram; }

int ct_world_scene(ct_scene *out)
{
    (void)out;
    return -1;
}

static uint8_t rom[CT_ROM_SIZE];
const uint8_t *bus_rom(void) { return rom; }

int ct_game_scene(ct_scene *out);
int ct_game_pose(int obj, ct_scene_pose *out, uint8_t *rgba, int max);

static void nmi(const uint8_t vector[4])
{
    memset(wram, 0, sizeof wram);
    memcpy(wram + 0x500, vector, 4);
}

int main(void)
{
    static const uint8_t mode7_cutscene[][4] = {
        {0x5C, 0x48, 0x05, 0xC3}, {0x5C, 0x29, 0x05, 0xC3}, {0x5C, 0xC9, 0x08, 0xC3},
    };
    static const uint8_t field[] = {0x5C, 0x63, 0xEA, 0xC0};
    static const uint8_t ui[] = {0x5C, 0x0E, 0x84, 0xC2};
    ct_scene s = {0};

    for (size_t k = 0; k < sizeof mode7_cutscene / sizeof *mode7_cutscene; k++) {
        nmi(mode7_cutscene[k]);
        assert(ct_game_scene(&s) == 0);
        assert(s.mode == CT_SCENE_OTHER);
        assert((s.flags & (CT_SCENE_SCRIPTED | CT_SCENE_EXACT_2D)) ==
               (CT_SCENE_SCRIPTED | CT_SCENE_EXACT_2D));
    }

    static const uint8_t battle[] = {0x5C, 0x7C, 0xE7, 0xD1};
    nmi(battle);
    assert(ct_game_scene(&s) == 0);
    assert(s.mode == CT_SCENE_BATTLE && s.flags == 0);

    nmi(ui);
    s.flags = 0xFF;
    assert(ct_game_scene(&s) == 0);
    assert(s.mode == CT_SCENE_UI && s.flags == 0);

    nmi(field);
    s.wrap = 1;   /* a reused world scene must not leak wrapping into a field */
    wram[0x0BCB] = wram[0x0BCD] = 1;
    wram[0x7080] = 0x80;
    assert(ct_game_scene(&s) == 0);
    assert(s.mode == CT_SCENE_FIELD && !(s.flags & CT_SCENE_SCRIPTED) && !s.wrap);

    /* Slot zero is empty. The renderer addresses the surviving object as
       index zero; draw permission belongs to its actual WRAM slot one. */
    wram[0x12000] = 2;
    wram[0x1100] = 0x80;
    wram[0x1102] = 4;              /* NPC */
    wram[0x1782] = 3;              /* fixed frame zero */
    wram[0x1202] = 0xC0;           /* tiles in ROM */
    wram[0x1302] = 0x7F;           /* four overlapping 16x16 pieces in WRAM */
    rom[0] = 0x80;                 /* first texel is palette entry one */
    rom[0x240000] = 0x1F;          /* red */
    assert(ct_game_scene(&s) == 0 && s.n_objects == 1);
    ct_scene_pose pose;
    assert(ct_game_pose(0, &pose, NULL, 0) == 0);
    assert(ct_game_pose(0, &pose, NULL, -1) < 0);
    wram[0x1A83] = 1;
    assert(ct_game_pose(0, &pose, NULL, -1) == CT_POSE_DRAWABLE);
    assert(pose.w == 16 && pose.h == 16);
    uint8_t rgba[16 * 16 * 4];
    assert(ct_game_pose(0, &pose, rgba, -256) == CT_POSE_DRAWABLE);
    assert(rgba[0] == 255 && !rgba[1] && !rgba[2] && rgba[3] == 255 && !rgba[7]);
    assert(ct_game_pose(0, &pose, rgba, -255) < 0);
    rom[16] = rom[17] = 0x80;      /* first texel now uses slot-specific color 13 */
    assert(ct_game_pose(0, &pose, rgba, -256) < 0);
    wram[0x0F02] = 0x80;           /* when a slot exists, use its real color */
    wram[0x2000 + 2*(128 + 13) + 1] = 0x7C;
    assert(ct_game_pose(0, &pose, rgba, -256) == CT_POSE_DRAWABLE);
    assert(!rgba[0] && !rgba[1] && rgba[2] == 255 && rgba[3] == 255);
    wram[0x1A83] = 0x81;
    assert(ct_game_pose(0, &pose, NULL, -1) < 0);
    assert(ct_game_pose(0, &pose, NULL, 0) == 0);
    wram[0x0138] = 1;
    assert(ct_game_scene(&s) == 0);
    assert(s.mode == CT_SCENE_FIELD && (s.flags & CT_SCENE_SCRIPTED));
    assert(!(s.flags & CT_SCENE_EXACT_2D));

    puts("cutscene scene: ok");
    return 0;
}
