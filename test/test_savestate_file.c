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
    return th_report("savestate_file");
}
