/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "battle_scene.h"
#include <string.h>

/* A small live viewport, with a real tilemap margin for the tilted stage.
   Rebuilt from VRAM, never from the exploration engine's WRAM tables. */
enum { MARGIN = 64, MW = 24, MH = 22 };
static uint16_t tiles[2][CT_SCENE_STRIDE * MH * 2];
static ct_scene_cell cells[CT_SCENE_MAX_CELLS * MH];
static uint32_t last_hash, generation;

static int root(int *parent, int i)
{
    while (parent[i] != i) i = parent[i];
    return i;
}

static int has_pixels(const ct_scene *s, int e, int size)
{
    unsigned t = s->oam[2 * e + 1] & 511u;
    for (int y = 0; y < size / 8; y++)
        for (int x = 0; x < size / 8; x++) {
            unsigned a = (s->obj_chr[t >> 8] +
                (((t & 0xf0u) + (unsigned)y * 16u) & 0xf0u) * 16u +
                ((t + (unsigned)x) & 15u) * 16u) & 0x7fffu;
            for (int k = 0; k < 16; k++)
                if (s->vram[(a + (unsigned)k) & 0x7fffu]) return 1;
        }
    return 0;
}

/* Touching OAM pieces move as one card. This also keeps multi-piece bosses
   together without pretending that field actor slots describe a battle.
   Ambiguous/oversized groups reject 3D rather than truncate an actor. */
static int objects(ct_scene *s)
{
    int parent[128], box[128][4], count = 0, entries[128];
    s->n_objects = 0;
    for (int e = 0; e < 128; e++) {
        unsigned hi = (s->oam[256 + e / 8] >> (2 * (e % 8))) & 3u;
        int x = (s->oam[2 * e] & 255) - ((hi & 1) ? 256 : 0);
        int y = s->oam[2 * e] >> 8, size = s->obj_size[hi >> 1];
        if (y >= 224 && y + size > 256) y -= 256;
        if (!size || x >= 256 || x + size <= 0 || y >= 224 || y + size <= 0 ||
            !has_pixels(s, e, size)) continue;
        parent[count] = count;
        entries[count] = e;
        box[count][0] = x; box[count][1] = y;
        box[count][2] = x + size; box[count][3] = y + size;
        count++;
    }
    for (int i = 0; i < count; i++)
        for (int j = 0; j < i; j++)
            if (box[i][0] <= box[j][2] && box[j][0] <= box[i][2] &&
                box[i][1] <= box[j][3] && box[j][1] <= box[i][3])
                parent[root(parent, i)] = root(parent, j);
    for (int i = 0; i < count; i++) {
        if (root(parent, i) != i) continue;
        if (s->n_objects >= CT_SCENE_MAX_OBJECTS) return 0;
        ct_scene_object *o = &s->object[s->n_objects++];
        memset(o, 0, sizeof *o);
        int x0 = 256, x1 = -64, bottom = -64;
        for (int j = 0; j < count; j++) {
            if (root(parent, j) != i) continue;
            if (o->n_pieces == CT_SCENE_MAX_PIECES) return 0;
            o->piece[o->n_pieces++] = (uint8_t)entries[j];
            if (box[j][0] < x0) x0 = box[j][0];
            if (box[j][2] > x1) x1 = box[j][2];
            if (box[j][3] > bottom) bottom = box[j][3];
        }
        o->x = s->camera_x + (x0 + x1) / 2;
        o->y = s->camera_y + bottom;
        o->facing = 0xff;
    }
    return 1;
}

int ct_battle_scene_capture(ct_scene *s, const Ppu *p)
{
    /* Clear stale exploration data even when the snapshot is rejected. */
    s->map_w = s->map_h = 0; s->n_objects = 0; s->player = 0xff;
    s->cells = NULL;
    s->flags &= (uint8_t)~(CT_SCENE_BATTLE_WIDE | CT_SCENE_BATTLE_OBJECTS_VALID);
    memset(s->layer, 0, sizeof s->layer);
    if (!p || s->mode != CT_SCENE_BATTLE || !s->oam || !s->vram ||
        p->mode != 1 || p->forcedBlank || !(p->screenEnabled[0] & 3) ||
        (p->mosaicEnabled & 3) || (p->screenWindowed[0] & 3)) return 0;
    int first = (p->screenEnabled[0] & 1) ? 0 : 1;
    unsigned hx = p->bgLayer[first].hScroll & 7u;
    unsigned vy = (p->bgLayer[first].vScroll + 1u) & 7u;
    uint32_t hash = 2166136261u;
    for (int l = 0; l < 2; l++) {
        const BgLayer *b = &p->bgLayer[l];
        if (!(p->screenEnabled[0] & (1 << l))) continue;
        /* A shared fine scroll is required by ct_scene's single camera. */
        if (b->bigTiles || (b->hScroll & 7u) != hx ||
            ((b->vScroll + 1u) & 7u) != vy) return 0;
        for (int y = 0; y < MH * 2; y++)
            for (int x = 0; x < MW * 2; x++) {
                unsigned tx = ((b->hScroll >> 3) + x - MARGIN / 8) & 63u;
                unsigned ty = (((b->vScroll + 1u) >> 3) + y - MARGIN / 8) & 63u;
                unsigned a = b->tilemapAdr + (ty & 31u) * 32u + (tx & 31u);
                if ((tx & 32u) && b->tilemapWider) a += 0x400u;
                if ((ty & 32u) && b->tilemapHigher) a += b->tilemapWider ? 0x800u : 0x400u;
                uint16_t e = p->vram[a & 0x7fffu];
                tiles[l][y * CT_SCENE_STRIDE + x] = e;
                hash = (hash ^ e) * 16777619u;
            }
        s->layer[l] = (ct_scene_layer){.present = 1, .bpp = 4,
            .chr_base = b->tileAdr, .tiles = tiles[l]};
        hash = (hash ^ b->tileAdr ^ (unsigned)(l + 1)) * 16777619u;
    }
    s->camera_x = MARGIN + (int)hx; s->camera_y = MARGIN + (int)vy;
    s->cell_px = 16; s->wrap = 0;
    /* OAM can contain more independent pieces than the 3D actor ABI supports.
       Keep the readable background snapshot for adaptive 16:9, while leaving
       actor reconstruction disabled for this battle frame. */
    int have_objects = objects(s);
    if (!have_objects) s->n_objects = 0;
    if (hash != last_hash || !generation) { last_hash = hash; generation++; }
    memset(cells, 0, sizeof cells);
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) cells[y * CT_SCENE_MAX_CELLS + x].cls = CT_CELL_FLOOR;
    /* The captured viewport has enough tilemap context for the 16:9 strips.
       A 32-tile BG repeats horizontally by SNES design. A 64-tile BG reads
       its second VRAM page above, so both map layouts can be extended safely. */
    s->flags |= CT_SCENE_BATTLE_WIDE;
    if (have_objects) s->flags |= CT_SCENE_BATTLE_OBJECTS_VALID;
    s->map_w = MW; s->map_h = MH; s->cells = cells; s->map_generation = generation;
    return 1;
}
