/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "story_movies.h"
#include "bus.h"
#include "cpu.h"
#include "interp.h"

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const movie_story_profile ct_module_story_movies_v1;
static uint8_t wram[0x20000];

static void stage(unsigned room, uint8_t progress, uint8_t cue)
{
    wram[0x0100] = (uint8_t)room;
    wram[0x0101] = (uint8_t)(room >> 8);
    wram[0x10000] = progress;
    wram[room == 0xe2 ? 0x10148 : 0x29ae] = cue;
}

static void witness(unsigned room, unsigned destination, uint8_t before, uint8_t after,
                    uint8_t cue, const char *film)
{
    movie_story_state s = {0};
    stage(room, before, 0);
    assert(!movie_story_step(&s, wram, 20));
    stage(destination, after, cue);
    const char *name = movie_story_step(&s, wram, 21);
    assert(name && !strcmp(name, film));
    assert(!movie_story_step(&s, wram, 21));
    assert(!movie_story_step(&s, wram, 22));
    /* Restoring a state taken in this scene cannot enter it again. */
    movie_story_reset(&s);
    assert(!movie_story_step(&s, wram, 21));
    assert(!movie_story_step(&s, wram, 22));
    /* Loading into the scene from elsewhere, skipping frames, and rewinding. */
    movie_story_reset(&s);
    stage(1, before, 0);
    assert(!movie_story_step(&s, wram, 30));
    stage(destination, after, cue);
    assert(!movie_story_step(&s, wram, 31));
    stage(room, before, 0);
    assert(!movie_story_step(&s, wram, 32));
    stage(destination, after, cue);
    assert(!movie_story_step(&s, wram, 34));
    stage(room, before, 0);
    assert(!movie_story_step(&s, wram, 35));
    stage(destination, after, cue);
    assert(!movie_story_step(&s, wram, 20));
}

/* The ROM-backed test supplies a decoded command from its actual location
   event. Start at its own 65816 handler and observe the store before any
   subsequent sound upload, return to the field loop, or other side effect. */
static int run_rom_command(char **args)
{
    const char *rom = args[1];
    unsigned room = (unsigned)strtoul(args[2], NULL, 16);
    unsigned progress = (unsigned)strtoul(args[3], NULL, 16);
    const char *command = args[4];
    const char *expected = args[5];
    size_t bytes = strlen(command) / 2;
    assert(bytes == 2 || bytes == 3);
    bus_init(rom);
    uint8_t *w = bus_wram();
    w[0x0100] = (uint8_t)room;
    w[0x0101] = (uint8_t)(room >> 8);
    w[0x10000] = (uint8_t)progress;
    for (size_t i = 0; i < bytes; i++) {
        unsigned value;
        assert(sscanf(command + 2*i, "%2x", &value) == 1);
        w[0x12001 + i] = (uint8_t)value;
    }
    movie_story_set_profile(&ct_module_story_movies_v1);
    movie_story_state state = {0};
    assert(!movie_story_step(&state, w, 1));
    unsigned table = 0x5d6e + 2u * w[0x12001];
    CPU cpu;
    cpu_init(&cpu);
    cpu.PB = 0xc0;
    cpu.PC = (uint16_t)(bus_rom()[table] | (unsigned)bus_rom()[table + 1] << 8);
    const unsigned dest = w[0x12001] == 0xea ? 0x29ae :
                          w[0x12001] == 0x65 ? 0x10148 : 0x10000;
    const uint8_t original = w[dest];
    for (int i = 0; i < 40 && original == w[dest]; i++)
        interp_step(&cpu);
    assert(original != w[dest]);
    const char *actual = movie_story_step(&state, w, 2);
    assert(actual && !strcmp(actual, expected));
    assert(!movie_story_step(&state, w, 3));
    return 0;
}

static int unsupported(const char *hash)
{
    (void)hash;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 6)
        return run_rom_command(argv);
    assert(argc == 1);
    movie_story_set_linked_profile(NULL);
    movie_story_set_profile(NULL);
    movie_story_state s = {0};
    assert(!movie_story_supported("unsupported"));
    assert(!movie_story_step(&s, wram, 1));
    movie_story_set_linked_profile(&ct_module_story_movies_v1);
    const movie_story_profile other_module = {.supports = unsupported};
    movie_story_set_profile(&other_module);
    assert(!movie_story_supported("bb470d42f1a228a18b1d59556dd28c979f61818f"));
    /* Loading a legacy module removes the previous dynamic override and keeps
       the built-in game profile available for the two matching ROM hashes. */
    movie_story_set_profile(NULL);
    assert(movie_story_supported("de5822f4f2f7a55acb8926d4c0eaa63d5d989312"));
    assert(movie_story_supported("bb470d42f1a228a18b1d59556dd28c979f61818f"));
    assert(!movie_story_supported(NULL));
    assert(!movie_story_supported("unknown-translation"));

    witness(0xe2, 0xe2, 0x37, 0x37, 1, "m1_ds.mpg");
    witness(0x111, 0x111, 0x6c, 0x6c, 0x0b, "m2_ds.mpg");
    witness(0xa3, 0xa3, 0x84, 0x87, 0, "m3_ds.mpg");
    witness(0xac, 0xac, 0x89, 0x89, 0x28, "m4_ds.mpg");
    witness(0x127, 0x127, 0x90, 0x93, 0, "m5_ds.mpg");
    witness(0x127, 0x1f3, 0x90, 0x93, 0, "m5_ds.mpg");
    witness(0xf3, 0xf3, 0xab, 0xae, 0, "m6_ds.mpg");
    const unsigned palace[] = {0x1a3, 0x1a4, 0x1a5, 0x1a7};
    for (size_t i = 0; i < sizeof palace / sizeof palace[0]; i++)
        witness(palace[i], palace[i], 0xc9, 0xcb, 0, "m7_ds.mpg");

    /* Same song and room on another story branch; room entry with pre-set flag. */
    stage(0xac, 0xd4, 1);
    assert(!movie_story_step(&s, wram, 40));
    stage(0xac, 0xd4, 0x28);
    assert(!movie_story_step(&s, wram, 41));
    stage(0x111, 0x6c, 0x0b);
    assert(!movie_story_step(&s, wram, 42));
    stage(0xe2, 0x37, 1);
    assert(!movie_story_step(&s, wram, 43));
    movie_story_reset(&s);
    stage(0xac, 0x89, 1);
    assert(!movie_story_step(&s, wram, 40));
    stage(0xac, 0x89, 0x28);
    assert(movie_story_step(&s, wram, 41));
    stage(0xac, 0x89, 1);
    assert(!movie_story_step(&s, wram, 42));
    stage(0xac, 0x89, 0x28);
    assert(!movie_story_step(&s, wram, 43));
    /* Low byte matches the summit but the ninth bit of the location differs. */
    stage(0x27, 0x90, 0);
    assert(!movie_story_step(&s, wram, 44));
    stage(0x27, 0x93, 0);
    assert(!movie_story_step(&s, wram, 45));
    return 0;
}
