/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CT_BATTLE_SCENE_H
#define CT_BATTLE_SCENE_H
#include "module.h"
#include "ppu.h"
/* Read-only, game-independent Mode 1 battle stage. The caller identifies
   battle mode; no field WRAM, actor slots or cached exploration map is used.
   Returns 1 for a representable map snapshot, 0 for composited HD-2D fallback.
   An unsupported OAM grouping only disables battle 3D; the flat map remains usable.
   Horizontal map pages follow the PPU's native 32 or 64 tile wrapping. */
int ct_battle_scene_capture(ct_scene *out, const Ppu *ppu);
#endif
