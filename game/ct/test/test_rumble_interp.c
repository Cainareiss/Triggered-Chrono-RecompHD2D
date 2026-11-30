/* SPDX-License-Identifier: GPL-3.0-or-later
 * Battle feedback without executing recompiled function patches. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "rumble.h"
#include "cpu.h"
static uint8_t ram[0x20000];
static int events;
static char tag[32];
uint8_t *bus_wram(void) { return ram; }
int sched_slot_player(int s) { return s; }
int rumble_enabled(void) { return 1; }
void rumble_event_for(int player, uint16_t lo, uint16_t hi, uint32_t ms, const char *name)
{
    (void)player; assert(lo || hi); assert(ms > 0);
    events++; snprintf(tag, sizeof tag, "%s", name);
}
int ct_game_rumble(long frame);
int ct_patch_rumble_results(CPU *cpu);
static void hp(int slot, int value, int max)
{
    unsigned r = 0x5E30 + slot * 0x80;
    ram[r] = value; ram[r+1] = value >> 8;
    ram[r+2] = max; ram[r+3] = max >> 8;
}
int main(void)
{
    const uint8_t battle[] = {0x5C,0x7C,0xE7,0xD1};
    memcpy(ram+0x500,battle,4); ram[0x2980]=0; ram[0x2981]=1; ram[0x2982]=2;
    ram[0xB18C]=0x75;
    hp(0,100,100); hp(3,100,100);
    ct_game_rumble(1); assert(events==0);
    hp(0,80,100); ct_game_rumble(2); assert(events==1 && !strcmp(tag,"hurt"));
    ct_game_rumble(3); assert(events==1);
    hp(0,90,100); ct_game_rumble(4); assert(events==1); /* healing */
    hp(3,90,100); ct_game_rumble(5); assert(events==2 && !strcmp(tag,"hit"));
    hp(0,50,100); ct_game_rumble(100); assert(events==2); /* state load */
    hp(0,20,200); ct_game_rumble(101); assert(events==2); /* changed battler */
    memset(ram+0x500,0,4); ct_game_rumble(102);
    memcpy(ram+0x500,battle,4); hp(0,10,200); ct_game_rumble(103); assert(events==2);
    ct_patch_rumble_results(NULL); hp(0,5,200); ct_game_rumble(104);
    assert(events==3); /* precise patch wins, no duplicate fallback */
    ct_game_rumble(105); assert(events==3);
    puts("rumble interpreter: damage, healing, load/transition reset and no duplicate pulses passed");
    return 0;
}
