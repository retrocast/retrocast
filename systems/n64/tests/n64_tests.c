/* The N64 machine's self-checks: the three ROM byte orders, the refusals
 * a broken file gets, a pad read through the PIF's joybus, and a small RSP
 * program. */
#include <stdio.h>
#include <string.h>

#include "n64.h"
#include "pif.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static uint32_t word(const N64 *n, unsigned a)
{
    return (uint32_t)n->sp_mem[a] << 24 | (uint32_t)n->sp_mem[a + 1] << 16 | (uint32_t)n->sp_mem[a + 2] << 8 | n->sp_mem[a + 3];
}

/* The vector unit, a delay slot, an unaligned load across DMEM's end and BREAK. */
static int rsp_program(N64 *n)
{
    static const uint32_t code[] = {
        0xc8012000,  /* lqv v1[0], 0(r0) */
        0xc8022001,  /* lqv v2[0], 16(r0) */
        0x4a0208d0,  /* vadd v3, v1, v2 */
        0x4b020900,  /* vmulf v4, v1, v2[0] */
        0xe8032002,  /* sqv v3[0], 32(r0) */
        0xe8042003,  /* sqv v4[0], 48(r0) */
        0x4b010170,  /* vrcp v5[0], v1[0] */
        0x4b0109b2,  /* vrcph v6[1], v1[0] */
        0x48042800,  /* mfc2 r4, v5[0] */
        0x48053100,  /* mfc2 r5, v6[2] */
        0x10000002,  /* b over the next but one */
        0x24060055,  /* addiu r6, r0, 0x55 (the delay slot) */
        0x24060066,  /* addiu r6, r0, 0x66 (skipped) */
        0x8c070ffe,  /* lw r7, 0xffe(r0) */
        0x0000000d,  /* break */
    };
    for (unsigned i = 0; i < sizeof code / 4; ++i)
        for (unsigned b = 0; b < 4; ++b) n->sp_mem[0x1000 + 4 * i + b] = (uint8_t)(code[i] >> (24 - 8 * b));
    static const uint8_t in[32] = {0, 1, 0x7f, 0xff, 0x80, 0, 0x40, 0, [16] = 0x40, 0, 0, 1, 0xff, 0xff, 0x40, 0};
    memcpy(n->sp_mem, in, sizeof in);
    n->sp_mem[0xffe] = 0xab;
    n->sp_mem[0xfff] = 0xcd;
    rsp_init();
    rsp_set_pc(&n->rsp, 0);
    n->sp_status = 64;                                           /* running, an interrupt on BREAK */
    rsp_run(n, 1000);
    CHECK((n->sp_status & 3) == 3 && (n->mi_intr & MI_SP) && n->rsp.pc == sizeof code);
    CHECK(word(n, 32) == 0x40017fff && word(n, 36) == 0x80007fff);  /* clamped both ways */
    CHECK(word(n, 48) == 0x00014000 && word(n, 52) == 0xc0002000);  /* x 0.5, rounded */
    CHECK(n->rsp.r[4] == 0xffffc000 && n->rsp.r[5] == 0x7fff);      /* 1 / 1 */
    CHECK(n->rsp.r[6] == 0x55 && n->rsp.r[7] == 0xabcd0001);
    return 0;
}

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

    memset(&n, 0, sizeof n);
    if (rsp_program(&n)) return 1;
    puts("n64 machine: checks passed");
    return 0;
}
