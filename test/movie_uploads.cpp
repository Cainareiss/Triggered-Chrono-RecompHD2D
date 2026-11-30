/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "imgui.h"
#include <cassert>

/* A full-frame update supersedes all previous rectangles. Appending one
   on each picture makes the graphics backend upload N full frames at frame N. */
extern "C" void check_movie_uploads(int w, int h)
{
    for (ImTextureData *texture : ImGui::GetPlatformIO().Textures) {
        if (texture->Width == w && texture->Height == h) {
            assert(texture->Updates.Size <= 1);
            return;
        }
    }
    assert(false && "the movie texture must be present");
}
