/* The N64 machine's self-checks: the three ROM byte orders, the refusals
 * a broken file gets, and a pad read through the PIF's joybus. */
#include <stdio.h>
#include <string.h>

#include "n64.h"
#include "pif.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

int main(void)
{
    uint8_t z64[8] = {0x80, 0x37, 0x12, 0x40, 1, 2, 3, 4};
    uint8_t v64[8] = {0x37, 0x80, 0x40, 0x12, 2, 1, 4, 3};
    uint8_t n64[8] = {0x40, 0x12, 0x37, 0x80, 4, 3, 2, 1};
    uint8_t bad[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(n64_byteswap(v64, 8) && !memcmp(v64, z64, 8));
    CHECK(n64_byteswap(n64, 8) && !memcmp(n64, z64, 8));
    CHECK(!n64_byteswap(bad, 8));

    static uint8_t rom[0x2000];
    static N64 n;
    char err[200];
    CHECK(n64_load(&n, rom, 100, err, sizeof err) && strstr(err, "bytes"));
    CHECK(n64_load(&n, rom, sizeof rom, err, sizeof err) && strstr(err, "byte order"));
    memcpy(rom, z64, 4);
    CHECK(n64_load(&n, rom, sizeof rom, err, sizeof err) && strstr(err, "boot chip"));

    /* pad 1 read (command 1: 1 byte out, 4 back), pad 2 absent, the end */
    memset(&n, 0, sizeof n);
    n.pad[0] = 0x9020;  /* A, Start, C-Down... any bits */
    n.stick[0][0] = -5;
    n.stick[0][1] = 7;
    uint8_t cmd[] = {0x01, 0x04, 0x01, 0xff, 0xff, 0xff, 0xff, 0x01, 0x04, 0x01, 0xff, 0xff, 0xff, 0xff, 0xfe};
    memcpy(n.pif_ram, cmd, sizeof cmd);
    n.pif_ram[63] = 0x01;
    pif_written(&n);
    pif_read(&n);
    CHECK(n.pif_ram[3] == 0x90 && n.pif_ram[4] == 0x20 && n.pif_ram[5] == 0xfb && n.pif_ram[6] == 7);
    CHECK(n.pif_ram[8] == 0x84);  /* no pad 2: the error bit */
    CHECK(n.pif_ram[63] == 0);
    puts("n64 machine: checks passed");
    return 0;
}
