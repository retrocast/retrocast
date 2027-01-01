#include "mars_internal.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static uint32_t sh_read(MarsSh *sh, uint32_t address, unsigned size)
{
    return sh->cpu.bus.read(sh, address, size, false);
}

static void sh_write(MarsSh *sh, uint32_t address, unsigned size, uint32_t value)
{
    sh->cpu.bus.write(sh, address, size, value);
}

static void md_write(Md *md, uint32_t address, uint16_t value)
{
    m68k_write(&md->cpu, address, value, 5, 3);
}

int main(void)
{
    uint8_t cart[1024] = {0, 0xff, 0, 0, 0, 0, 2, 0};
    /* Enable and release the adapter, then stay in cartridge space. */
    const uint8_t program[] = {0x33, 0xfc, 0, 3, 0, 0xa1, 0x51, 0, 0x60, 0xfe};
    memcpy(cart + 0x200, program, sizeof program);
    uint8_t vectors[256] = {0}, master[2048] = {0}, slave[1024] = {0};
    const uint8_t boot[] = {
        0, 0, 0, 8, 6, 3, 0xff, 0xfc, /* reset vectors */
        0xd1, 2, 0xe0, 0x12, 0x21, 1, 0xaf, 0xfe, 0, 9,
        0, 0, 0, 0, 0x40, 0x20
    };
    memcpy(master, boot, sizeof boot);
    memcpy(slave, boot, sizeof boot);
    slave[11] = 0x34;
    slave[23] = 0x22;
    MarsImage firmware[] = {{vectors, sizeof vectors}, {master, sizeof master}, {slave, sizeof slave}};
    char err[128];
    Mars *m = mars_open((MarsImage){cart, sizeof cart}, firmware, err, sizeof err);
    if (!m) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    Md *md = mars_genesis(m);
    MarsSh *a = &m->sh[0], *b = &m->sh[1];
    CHECK(md_read16(md, 0xa130ec) == 0x4d41 && md_read16(md, 0xa130ee) == 0x5253);
    md_run_line(md);
    CHECK((md_read16(md, 0xa15100) & 3) == 3);
    CHECK(md_read16(md, 0xa15120) == 0x12);
    CHECK(md_read16(md, 0xa15122) == 0x34);
    CHECK(m->sh[0].cpu.pc >= 0x0e && m->sh[1].cpu.pc >= 0x0e);

    /* A Genesis VDP DMA can skip several lines of 68000 execution. */
    uint64_t sh_before = a->next;
    md->cpu.cycles += 3 * MD_LINE_CLOCKS / 7;
    md_run_line(md);
    CHECK(m->clock == 2 * MD_LINE_CLOCKS * MARS_MD_TICKS);
    CHECK(a->next > sh_before);

    /* The 16-bit cartridge bus pays the same cost on either byte lane. */
    unsigned rom_cycles = a->wait;
    CHECK(sh_read(a, 0x22000201, 1) == 0xfc);
    CHECK(a->wait - rom_cycles == 8);
    CHECK(sh_read(a, 0x22000200, 2) == 0x33fc);
    CHECK(a->wait - rom_cycles == 16);
    CHECK(sh_read(a, 0x22000200, 4) == 0x33fc0003);
    CHECK(a->wait - rom_cycles == 32);

    sh_write(a, 0xfffffe92, 1, 1);
    rom_cycles = a->wait;
    CHECK(sh_read(a, 0x02000200, 2) == 0x33fc);
    CHECK(a->wait - rom_cycles == 8 * 8);
    CHECK(sh_read(a, 0x02000202, 2) == 3);
    CHECK(a->wait - rom_cycles == 8 * 8);

    sh_write(a, 0x26000100, 4, 0x12345678);
    sh_write(a, 0xfffffe92, 1, 1);
    sh_write(b, 0xfffffe92, 1, 1);
    CHECK(sh_read(a, 0x06000100, 4) == 0x12345678);
    CHECK(sh_read(b, 0x06000100, 4) == 0x12345678);
    sh_write(a, 0x06000100, 4, 0xabcdefff);
    CHECK(sh_read(a, 0x06000100, 4) == 0xabcdefff);
    CHECK(sh_read(b, 0x06000100, 4) == 0x12345678);
    CHECK(sh_read(b, 0x26000100, 4) == 0xabcdefff);
    sh_write(b, 0x46000100, 4, 0);
    CHECK(sh_read(b, 0x06000100, 4) == 0xabcdefff);
    sh_write(b, 0xc0000000, 4, 0x00090009);
    sh_write(b, 0xfffffe92, 1, 0x19);
    CHECK(sh_read(b, 0xc0000000, 4) == 0x00090009);

    sh_write(a, 0x26000300, 2, 0x8b01);  /* bf PC+6 */
    sh2_cpu boot_cpu = a->cpu;
    a->cpu.pc = 0x26000300;
    a->cpu.delay = false;
    a->cpu.sr &= ~1u;
    uint64_t branch_start = a->next;
    mars_sh_step(a);
    CHECK(a->cpu.pc == 0x26000306 && a->next - branch_start == 3 * MARS_SH_TICKS);
    a->cpu.pc = 0x26000300;
    a->cpu.sr |= 1u;
    branch_start = a->next;
    mars_sh_step(a);
    CHECK(a->cpu.pc == 0x26000302 && a->next - branch_start == MARS_SH_TICKS);
    a->cpu = boot_cpu;

    md_write(md, 0xa15110, 4);
    md_write(md, 0xa15106, 4);
    for (unsigned i = 0; i < 4; ++i) md_write(md, 0xa15112, (uint16_t)(0x100 + i));
    for (unsigned i = 0; i < 4; ++i) CHECK(sh_read(a, 0x20004012, 2) == 0x100 + i);
    CHECK(sh_read(a, 0x20004006, 2) == 0x4000);
    sh_write(a, 0xffffff80, 4, 0x20004012);
    sh_write(a, 0xffffff84, 4, 0x26000220);
    sh_write(a, 0xffffff88, 4, 4);
    sh_write(a, 0xffffff8c, 4, 0x4401);
    sh_write(a, 0xffffffb0, 4, 1);
    md_write(md, 0xa15110, 4);
    md_write(md, 0xa15106, 4);
    for (unsigned i = 0; i < 4; ++i) md_write(md, 0xa15112, (uint16_t)(0x200 + i));
    for (unsigned i = 0; i < 4; ++i) mars_sh_step(a);
    CHECK(sh_read(a, 0x26000220, 4) == 0x02000201);
    CHECK(sh_read(a, 0x26000224, 4) == 0x02020203);
    CHECK(sh_read(a, 0xffffff8c, 4) & 2);

    md_write(md, 0xa15180, 3);
    md_write(md, 0xa15202, 0x001f);
    md_write(md, 0x840000, 0x0100);
    md_write(md, 0x840200, 0xff01);
    md_write(md, 0xa1518a, 1);
    CHECK(m->displayed == 0);
    CHECK((md_read16(md, 0xa1518a) & 3) == 0);
    /* A pending swap leaves the draw bank mapped until vertical blank. */
    md_write(md, 0x840202, 0x3f01);
    CHECK(md_read16(md, 0x840202) == 0x3f01);
    sh_write(a, 0x20004001, 1, MARS_V_IRQ);
    mars_raster(m, 224, 0, md_now(md));
    CHECK(m->displayed == 1);
    CHECK((a->pending & MARS_V_IRQ) && !(b->pending & MARS_V_IRQ));
    sh_write(a, 0x20004001, 1, 0);
    sh_write(b, 0x20004001, 1, MARS_V_IRQ);
    CHECK((a->pending & MARS_V_IRQ) && !(b->pending & MARS_V_IRQ));
    mars_sh_step(a);
    CHECK(a->cpu.irq_level == 12);
    sh_write(a, 0x20004016, 2, 0);
    CHECK(!(a->pending & MARS_V_IRQ));
    mars_raster(m, 0, 0, md_now(md));
    CHECK(mars_pixel(m, 0, 320, 0, 1) == 0xff0000);
    CHECK(mars_pixel(m, 319, 320, 0, 1) == 0xff0000);
    CHECK(mars_pixel(m, 0, 320, 0x123456, 0) == 0x123456);
    /* Finish an H40 line after the 68000 has changed the mode to H32. */
    md->scan.width = md->scan.fetched = 320;
    md->scan.x = 319;
    md->vdp.reg[12] &= (uint8_t)~1u;
    vdp_finish_line(md, (uint64_t)(md->line + 1) * MD_LINE_CLOCKS);
    CHECK(md->vdp.fb[md->line * 320 + 319] == 0xff0000);
    md_write(md, 0xa15184, 1);
    md_write(md, 0xa15186, 0x00ff);
    md_write(md, 0xa15188, 0xfedc);
    CHECK((md_read16(md, 0xa1518a) & 3) == 3);
    mars_run(m, md_now(md) + 32);
    CHECK((mars_video_read(m, 10) & 3) == 1);
    CHECK(m->fb[0][0xff] == 0xfedc && m->fb[0][0] == 0xfedc);

    sh_write(a, 0x20004001, 1, MARS_PWM_IRQ);
    sh_write(b, 0x20004001, 1, MARS_PWM_IRQ);
    sh_write(a, 0x20004032, 2, 17);
    sh_write(a, 0x20004030, 2, 0x0105);
    sh_write(a, 0x20004038, 2, 12);
    unsigned periods = 16 * MARS_SH_TICKS / MARS_MD_TICKS;
    mars_run(m, m->clock / MARS_MD_TICKS + periods + 2);
    CHECK(m->pwm[0].sample == 12 && m->pwm[1].sample == 12);
    CHECK((m->sh[0].pending & MARS_PWM_IRQ) && (m->sh[1].pending & MARS_PWM_IRQ));

    /* The next ready SH-2 cannot observe the byte between TAS's read and write. */
    sh_write(a, 0x26000200, 4, 0x401b001b);
    for (unsigned i = 0; i < 2; ++i) {
        MarsSh *sh = &m->sh[i];
        sh->cpu.pc = 0x26000200;
        sh->cpu.r[0] = 0x26000210;
        sh->cpu.delay = false;
        sh->next = m->clock;
    }
    mars_run(m, m->clock / MARS_MD_TICKS + 10);
    CHECK(sh_read(a, 0x26000210, 1) == 0x80);
    CHECK((a->cpu.sr & 1) && !(b->cpu.sr & 1));

    sh_write(a, 0xffffff00, 4, 3);
    sh_write(a, 0xffffff04, 4, (uint32_t)-10);
    CHECK(sh_read(a, 0xffffff1c, 4) == (uint32_t)-3);
    CHECK(sh_read(a, 0xffffff18, 4) == (uint32_t)-1);
    sh_write(a, 0xfffffe01, 1, 0);
    sh_write(a, 0xfffffe02, 1, 0x20);
    sh_write(b, 0xfffffe02, 1, 0x10);
    sh_write(a, 0xfffffe03, 1, 0xab);
    sh_write(a, 0xfffffe04, 1, 0);
    CHECK(!(sh_read(a, 0xfffffe04, 1) & 0x80));
    mars_run(m, m->clock / MARS_MD_TICKS + 800);
    CHECK(sh_read(a, 0xfffffe04, 1) & 0x80);
    CHECK(sh_read(b, 0xfffffe04, 1) & 0x40);
    CHECK(sh_read(b, 0xfffffe05, 1) == 0xab);
    mars_close(m);
    if (!failures) puts("32X machine: ok");
    return failures != 0;
}
