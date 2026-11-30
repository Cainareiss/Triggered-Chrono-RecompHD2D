/* SPDX-License-Identifier: GPL-3.0-or-later
 * File round trips on a synthetic WRAM program, with native-style metadata
 * probe failure. No ROM or controller data from a game is needed. */
#include "harness.h"
#include "sched.h"
#include "savestate.h"
#include <errno.h>
#include <unistd.h>

#ifdef CT_TEST_NO_ACCESS
int __wrap_access(const char *path, int mode)
{
    (void)path; (void)mode;
    errno = ENOSYS;
    return -1;
}
#endif

/* The r9 SHOW block contains the console frame, its layer labels and ten
   one-byte display registers. Walk the wire format independently of the
   current C structs so a pointer, padding or cache cannot slip into it. */
static uint8_t *find_show(uint8_t *blob, size_t len, size_t *show_size)
{
    size_t pos = 44;  /* magic, version, ABI, SHA-1, frame number */
    while (pos <= len && len - pos >= 8) {
        const uint8_t *n = blob + pos + 4;
        size_t payload = n[0] | (uint32_t)n[1] << 8 |
                         (uint32_t)n[2] << 16 | (uint32_t)n[3] << 24;
        if (payload > len - pos - 8) return NULL;
        if (!memcmp(blob + pos, "SHOW", 4)) {
            *show_size = payload;
            return blob + pos + 8;
        }
        pos += 8 + payload;
    }
    return NULL;
}

static void test_legacy_show(void)
{
    static const uint8_t legacy_registers[] = {1, 1, 0x13, 4, 15, 0, 0x32, 1, 0, 1};
    enum { PICTURE_BYTES = 256 * 224 * 5, LEGACY_SHOW_BYTES = PICTURE_BYTES + 10 };
    size_t len = 0, size = 0;
    const char *why = NULL;
    uint8_t *state = savestate_save(&len, &why);
    uint8_t *show = state ? find_show(state, len, &size) : NULL;
    CHECK(show && size == LEGACY_SHOW_BYTES, "save with active scanline capture has r9 SHOW length");
    if (!show || size != LEGACY_SHOW_BYTES) { free(state); return; }

    /* Keep the other synthetic machine sections. Set the r9 module ABI
       and fill its presentation payload from the documented wire layout. */
    memcpy(state + 12, (uint8_t[]){11, 0, 0, 0}, 4);
    memset(show, 0x58, 256 * 224 * 4);
    memset(show + 256 * 224 * 4, 0x41, 256 * 224);
    memcpy(show + PICTURE_BYTES, legacy_registers, sizeof legacy_registers);
    CHECK(!savestate_load(state, len, &why), "load synthetic r9 state: %s", why ? why : "ok");
    const sched_ppu_state *st = sched_ppu_state_get();
    CHECK(sched_frame()[0] == 0x58 && sched_layers()[0] == 0x41 &&
          st->mode == 1 && st->main_enabled == 0x13 && st->half_color == 1,
          "r9 displayed frame, layer labels and PPU registers restored");
    CHECK(st->flat_lines == NULL, "restore discards the previous frame's scanline pointer");

    size_t new_len = 0, new_size = 0;
    uint8_t *fresh = savestate_save(&new_len, &why);
    uint8_t *new_show = fresh ? find_show(fresh, new_len, &new_size) : NULL;
    CHECK(new_show && new_size == size && !memcmp(new_show, show, size),
          "re-saving the legacy state preserves its entire presentation payload");
    free(fresh);
    free(state);
    sched_run_frame();
    CHECK(sched_ppu_state_get()->flat_lines != NULL, "next frame recreates local scanline capture");
}

int main(void)
{
    char path[] = "/tmp/ct-state-test-XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0, "temporary state file");
    if (fd < 0) return th_report("savestate_file");
    close(fd);
    static CPU cpu;
    th_bus_init(); bus_reset();
    const uint8_t code[] = {0xCB, 0x80, 0xFD}; /* WAI / BRA back to WAI */
    memcpy(bus_wram() + 0x2400, code, sizeof code);
    interp_reset(&cpu);
    cpu.e = 0; cpu.PB = 0x7E; cpu.PC = 0x2400; cpu.S = 0x1FF;
    cpu.m = cpu.x = 1;
    sched_init(&cpu);
    sched_set_flat_capture(1);
    for (int k = 0; k < 3; k++) sched_run_frame();
    bus_wram()[0x1800] = 73;
    const char *why = NULL;
    CHECK(!savestate_write_file(path, &why), "write: %s", why ? why : "ok");
    long saved = sched_frame_count(), peek = -1;
    CHECK(!savestate_peek_file(path, &peek) && peek == saved, "readable state enabled despite metadata failure");
    sched_run_frame();
    long next = sched_frame_count();
    static uint8_t picture[SCHED_WIDTH * SCHED_HEIGHT * 4];
    memcpy(picture, sched_frame(), sizeof picture);
    bus_wram()[0x1800] = 99;
    CHECK(!savestate_read_file(path, &why), "load: %s", why ? why : "ok");
    CHECK(bus_wram()[0x1800] == 73 && sched_frame_count() == saved, "memory and frame restored");
    sched_run_frame();
    CHECK(sched_frame_count() == next && !memcmp(picture, sched_frame(), sizeof picture), "resumed frame matches baseline");
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL, "truncate fixture");
    if (f) { fputs("CT", f); fclose(f); }
    CHECK(savestate_peek_file(path, NULL) != 0, "incomplete header not advertised as loadable");
    CHECK(savestate_read_file(path, &why) != 0 && sched_frame_count() == next, "bad state rejected without changing game");
    unlink(path);
    CHECK(savestate_peek_file(path, NULL) != 0, "missing file");
    CHECK(sched_ppu_state_get()->flat_lines != NULL, "scanline capture is active before the legacy test");
    test_legacy_show();
    return th_report("savestate_file");
}
