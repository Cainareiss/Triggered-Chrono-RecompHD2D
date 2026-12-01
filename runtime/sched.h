/* Frame scheduler: runs the system-mode interpreter from reset against the
 * vendored PPU/DMA with an approximate clock (runtime/interp.c cycle
 * counts). NTSC: 262 lines x 1364 master clocks. Per line: render it,
 * run the CPU to HBlank, HDMA, run the CPU to the end of the line. Line 0
 * starts HDMA for the frame; line 225 starts VBlank (RDNMI/HVBJOY flags,
 * NMI if enabled). Events land on instruction boundaries.
 *
 * Owns $4200 NMITIMEN, $4201 WRIO (counter latch only), $4207-$420A
 * H/V timer targets, $4210 RDNMI, $4211 TIMEUP, $4212 HVBJOY, and the PPU
 * counter registers $2137 SLHV, $213C OPHCT, $213D OPVCT, $213F STAT78,
 * and the auto-joypad results $4218-$421F.
 * H/V IRQs set TIMEUP (the IRQ line) until $4211 is read; the CPU takes
 * the IRQ whenever I=0, and an IRQ with I=1 still ends a WAI. */
#ifndef CT_SCHED_H
#define CT_SCHED_H

#include <stdint.h>
#include <stdio.h>

#include "cpu.h"

#define SCHED_CLOCKS_PER_LINE 1364
#define SCHED_LINES           262
#define SCHED_HBLANK_CLOCK    1096   /* dot 274: $4212 H-blank flag */
#define SCHED_HDMA_CLOCK      1104   /* dot 276: HDMA on lines 0-224 */
#define SCHED_VBLANK_LINE     225
#define SCHED_WIDTH           256
#define SCHED_HEIGHT          224

/* Hook the timing registers and attach to cpu (already set up by the
   caller, usually with interp_reset). bus_init must have run. */
void sched_init(CPU *cpu);

/* Native dispatch of recompiled functions (default on); off runs
   everything in the interpreter. */
void sched_set_native(int on);

/* Native coverage since sched_init: instructions run natively and in the
   interpreter, and a report of the functions the interpreted ones ran in
   (top `top` by count, with why each didn't run natively). The report
   consumes the counts it prints. */
uint64_t sched_native_insns(void);
uint64_t sched_interp_insns(void);
void sched_profile_report(FILE *out, int top);
/* Clear the profile's counts (a report from here on covers only what runs
   after; the call context of functions already entered is kept). */
void sched_profile_clear(void);
/* Entries on the profile's call stack (tests: 0 once everything returned). */
int sched_profile_depth(void);
/* The deepest the CPU's C stack has been (bytes), measured at the
   dispatcher and at each line's events (#101). */
size_t sched_max_stack(void);

/* Run until at least one frame has completed; returns how many did. It
   is one unless a native function was still running at the frame edge:
   control returns at the next top-level instruction boundary, so a long
   native call can complete several frames. Frame edges themselves happen
   at the exact clock either way (sched_frame() is copied then). */
long sched_run_frame(void);

/* DSP output rate: the SPC700 at SCHED_SPC_HZ makes one stereo sample
   per 32 cycles. 32040 Hz, as bsnes has it from real consoles (fullsnes
   gives the nominal 24.576 MHz crystal, 32000 Hz; decided for bsnes, #31). */
#define SCHED_SPC_HZ   (32040u * 32)
#define SCHED_MASTER_HZ 21477272u   /* NTSC master clock */
#define SCHED_AUDIO_HZ (SCHED_SPC_HZ / 32)

/* Move up to `max` stereo samples (L R interleaved, SCHED_AUDIO_HZ) of DSP
   output not yet taken into `stereo`, oldest first; returns how many.
   About 532.5 per frame. Up to 8192 are kept; older ones are dropped. */
int sched_audio_take(int16_t *stereo, int max);

/* port: how the DSP interpolates its voices' samples, a host preference
   that save states and hashes don't depend on as long as it is
   SCHED_INTERP_GAUSS (the hardware's filter, the default). Cubic and sinc
   sound less muffled than the console. */
enum { SCHED_INTERP_GAUSS = 0, SCHED_INTERP_CUBIC = 1, SCHED_INTERP_SINC = 2 };
void sched_set_audio_interp(int mode);
int sched_audio_interp(void);
/* port: leave the DSP voices in `voices` (bit n: voice n) out of the
   output sched_audio_take gives, except those the APU RAM byte at
   keep_aram names right now (-1: no such byte); and while any voice is
   left out, the echo return too. An audio pack replacing the music mutes
   the music's voices this way and keeps the sound effects. The console
   itself (RAM, DSP, hashes) runs as before. 0: everything (default). */
void sched_set_voice_mute(uint8_t voices, int keep_aram);

/* Last rendered frame: SCHED_WIDTH x SCHED_HEIGHT pixels, bytes B G R 0. */
const uint8_t *sched_frame(void);

/* port: the last frame's layer G-buffer, SCHED_WIDTH x
   SCHED_HEIGHT bytes, one per pixel: z level << 4 | math << 3 | layer
   (see Ppu.layerBuffer in third_party/snes/ppu.h). */
const uint8_t *sched_layers(void);

/* port: the behind G-buffer: per pixel, the runner-up, the best layer
   that lost to the one shown there (the backdrop when none did); see
   Ppu.behindColor in third_party/snes/ppu.h. Off by default, as it costs
   CPU time; sched_set_behind takes effect from the next frame.
   sched_behind is SCHED_WIDTH x SCHED_HEIGHT pixels, bytes B G R 0, its
   color with brightness applied but no color math; sched_behind_layers
   one byte per pixel, z level << 4 | layer, as sched_layers. Both are
   copied at VBlank with the frame; NULL when the last frame was drawn
   without them. */
void sched_set_behind(int on);
int sched_behind_on(void);
const uint8_t *sched_behind(void);
const uint8_t *sched_behind_layers(void);

/* port: the provenance G-buffer: per pixel, which character, palette and
   sprite the main screen's winning pixel came from, for texture
   replacement (asset packs). Same layout as PpuProv in
   third_party/snes/ppu.h, which documents the fields. Off by default (it
   costs CPU time in the PPU); sched_set_prov takes effect from the next
   frame. sched_prov is SCHED_WIDTH x SCHED_HEIGHT entries, NULL when the
   last frame was drawn without it; sched_prov_mem the VRAM, CGRAM and OAM
   as they were when that frame was copied (VBlank), which the
   characters and palettes it names are read from. */
typedef struct {
    uint16_t chr;
    uint8_t pal, cidx, flags, u, v, index, name, size, layer, reserved;
} sched_prov_px;
enum { SCHED_PROV_BPP = 3, SCHED_PROV_HFLIP = 4, SCHED_PROV_VFLIP = 8, SCHED_PROV_OBJ = 16 };
typedef struct {
    uint16_t vram[0x8000];
    uint16_t cgram[256];
    uint16_t oam[0x110];
} sched_vmem;
void sched_set_prov(int on);
int sched_prov_on(void);
const sched_prov_px *sched_prov(void);
const sched_vmem *sched_prov_mem(void);

/* Registers at the start of a visible scanline. VBlank itself can be
   forced blank or already configured for the following frame. */
typedef struct {
    uint16_t h[3], v[3], chr[3], map[3], fixed_color;
    /* windowed is separate from valid so the battle compositor can retain
       the centered console UI while extending only the stage background. */
    uint8_t wider, higher, brightness, main, sub, math, subtract, half, add_sub, windowed;
    uint8_t valid;
} sched_flat_line;
void sched_set_flat_capture(int on);

/* port: PPU state latched with the last frame (at VBlank), for
   renderers that treat scenes differently. */
typedef struct {
    uint8_t mode;              /* BG mode 0-7 */
    uint8_t bg3_priority;      /* BGMODE bit 3 */
    uint8_t main_enabled;      /* TM: bit 0-3 BG1-4, bit 4 OBJ */
    uint8_t sub_enabled;       /* TS */
    uint8_t brightness;        /* INIDISP 0-15 */
    uint8_t forced_blank;
    uint8_t math_enabled;      /* CGADSUB layer bits */
    uint8_t add_subscreen, subtract_color, half_color;
    const sched_flat_line *flat_lines; /* SCHED_HEIGHT lines, only when requested */
} sched_ppu_state;
const sched_ppu_state *sched_ppu_state_get(void);

/* Buttons held on controller port 0-3, read by the next auto-joypad read
   (VBlank start, NMITIMEN bit 0). Bit 15 B, 14 Y, 13 Select, 12 Start,
   11 Up, 10 Down, 9 Left, 8 Right, 7 A, 6 X, 5 L, 4 R. Default 0. */
void sched_set_joypad(int port, uint16_t buttons);

/* port: local multiplayer. The frontend says how many players are on
   (1 by default; 2 when a second player has a controller on port 2), and
   a game module's patches (funcs.toml `patch`) read it, with each port's
   last auto-read result, to share the game between them. Nothing in the
   engine changes with it. */
void sched_set_players(int n);
int sched_players(void);
/* Which player (0-3) a game gives its party slot 0-7 to, when that many
   players are on (a game reads it; out of range: player 0). Default:
   slot 0 player 0, every other slot player 1. */
void sched_set_slot_player(int slot, int player);
int sched_slot_player(int slot);
/* The player (0-3) whose turn the game is waiting on, for the frontend to
   show; -1 (the default) none. Set by the game's patches. */
void sched_set_turn_player(int player);
int sched_turn_player(void);
/* port: player preferences a game module's patches may honour, each game
   as it can (none have to). Default 0; nothing in the engine changes with
   them. ALWAYS_RUN: the run button inverted (held: walk). */
enum { SCHED_PREF_ALWAYS_RUN, SCHED_PREFS };
void sched_set_pref(int pref, int value);
int sched_pref(int pref);
/* The buttons port 0-3 returned at the last auto-joypad read ($4218-$421F
   as a word, sched_set_joypad's layout), without a bus access. */
uint16_t sched_joypad_read(int port);

/* port: a second view (split screen, experimental). The frontend allows
   it (sched_set_views(2)); a game module that can describe the picture
   around a second camera fills sched_view2() during the frame, refreshing
   `frame` each time, and sched_render_view2 draws it: the PPU as it is at
   the frame edge, run again for one picture, with these BG scrolls, the
   given 64x32 tilemaps written over each BG's own (VRAM's tilemaps only
   hold the area around the game's one camera) and this OAM. Everything
   else (tiles, palettes, modes, windows, color math) is the PPU's own. */
typedef struct {
    long frame;                 /* sched_frame_count() when last filled */
    int on;                     /* the module wants the second view now */
    int dx, dy;                 /* where it is from the first view, px (layout hint) */
    uint16_t hofs[4], vofs[4];  /* BG1-4 scroll */
    uint8_t map_on[4];          /* replace BGn's tilemap with map[n] */
    uint16_t map[4][2048];      /* 64x32 tilemap words, the SNES layout */
    uint8_t oam[544];           /* 512 + 32 bytes, as the PPU's OAM */
} sched_view;
void sched_set_views(int n);
int sched_views(void);
sched_view *sched_view2(void);
/* Nonzero if a second view is wanted at this frame edge: its picture is
   then in bgrx (SCHED_WIDTH x SCHED_HEIGHT, B G R x). */
int sched_render_view2(uint8_t *bgrx);

long sched_frame_count(void);
/* Called at each frame edge (line 261 ends), inside the frame run, with
   the number of frames completed: sched_frame() holds that frame, the
   DSP has its audio, and joypad changes made here are read by the next
   frame's auto-read. Same clock native or interpreted, so per-frame input
   and state capture belong here, not after sched_run_frame. */
void sched_set_frame_hook(void (*fn)(long frame));
/* Asked at the start of each VBlank with the frame about to begin (the one
   whose input that VBlank's auto-joypad read would take): nonzero presses
   the reset button there. The reset ends the frame: sched_run_frame
   returns, and the frame hook is called with the new count. */
void sched_set_reset_hook(int (*fn)(long frame));
/* Master clocks since sched_init, at the last instruction boundary. */
uint64_t sched_clock(void);
/* Master clock of the last frame edge (line 0's start). */
uint64_t sched_frame_clock(void);
/* In the frame hook: the frame edge fell inside a general DMA, whose bytes
   all landed at its start (on hardware, and in a reference emulator, only
   some have by the edge). */
int sched_frame_in_dma(void);
long sched_nmi_count(void);
int sched_line(void);

#endif
