#include "mars_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ADEN = 1, RES = 2, FM = 0x8000 };

static uint16_t rom_word(const Mars *m, uint32_t address)
{
    const Md *md = &m->md;
    return address + 1 < md->rom_size ? (uint16_t)(md->rom[address] << 8 | md->rom[address + 1]) : 0xffff;
}

static int external_address(uint32_t address)
{
    return address == 0xa130ec || address == 0xa130ee ||
           (address >= 0xa15100 && address < 0xa15400) ||
           (address >= 0x840000 && address < 0xa00000) || address < 0x100;
}

static void synchronize_external(Mars *m)
{
    uint64_t now = md_expansion_time(&m->md, md_now(&m->md));
    snd_run(&m->md, now);
    mars_run(m, now);
}

static uint16_t external_io_read(Mars *m, unsigned reg)
{
    switch (reg) {
    case 0x00: return m->control | 0x80;
    case 0x02: return (uint16_t)((m->sh[0].pending & MARS_CMD_IRQ ? 1 : 0) |
                                (m->sh[1].pending & MARS_CMD_IRQ ? 2 : 0));
    case 0x04: return m->bank;
    case 0x06: return m->dreq[0] | (m->fifo_count == 8 ? 0x80 : 0);
    case 0x08: case 0x0a: case 0x0c: case 0x0e: case 0x10: return m->dreq[1 + ((reg - 8) >> 1)];
    case 0x1a: return m->tv;
    default:
        if (reg >= 0x20 && reg < 0x30) return m->comm[(reg - 0x20) >> 1];
        if (reg >= 0x30 && reg <= 0x38) return mars_pwm_read(m, reg);
        if (!(m->control & FM)) {
            if (reg >= 0x80 && reg <= 0x8a) return mars_video_read(m, reg - 0x80);
            if (reg >= 0x100 && reg < 0x300) return m->palette[(reg - 0x100) >> 1];
        }
        return 0;
    }
}

static int external_read(void *context, uint32_t address, unsigned strobe, uint16_t *value)
{
    Mars *m = context;
    (void)strobe;
    if (!external_address(address)) return 0;
    if (address == 0xa130ec || address == 0xa130ee) {
        *value = address == 0xa130ec ? 0x4d41 : 0x5253;
        return 1;
    }
    if (!(m->control & ADEN) && address != 0xa15100) return 0;
    synchronize_external(m);
    if (address < 0x100) {
        if (address == 0x70 || address == 0x72) *value = m->irq_vector[(address - 0x70) >> 1];
        else *value = (uint16_t)(m->vectors[address] << 8 | m->vectors[address + 1]);
    } else if (address >= 0xa15100) {
        *value = external_io_read(m, address - 0xa15100);
    } else if (address < 0x880000) {
        *value = m->control & FM ? 0xffff : m->fb[m->displayed ^ 1][address >> 1 & 0xffff];
    } else if (address < 0x900000) {
        *value = rom_word(m, address & 0x7ffff);
    } else {
        *value = rom_word(m, (uint32_t)m->bank * 0x100000 + (address & 0xfffff));
    }
    return 1;
}

static void control_write(Mars *m, unsigned strobe, uint16_t value)
{
    unsigned old = m->control;
    m->control = mars_merge(m->control, value, strobe) & (FM | RES | ADEN);
    if ((old ^ m->control) & RES)
        for (unsigned i = 0; i < 2; ++i) mars_sh_reset(&m->sh[i], m->clock);
}

static void external_io_write(Mars *m, unsigned reg, unsigned strobe, uint16_t value)
{
    switch (reg) {
    case 0x00: control_write(m, strobe, value); return;
    case 0x02:
        if (strobe & 1)
            for (unsigned i = 0; i < 2; ++i) {
                m->sh[i].pending &= (uint8_t)~MARS_CMD_IRQ;
                if (value & (1u << i)) m->sh[i].pending |= MARS_CMD_IRQ;
            }
        return;
    case 0x04: if (strobe & 1) m->bank = value & 3; return;
    case 0x06:
        if (strobe & 1) {
            if (!(value & 4)) m->fifo_head = m->fifo_count = 0;
            m->dreq[0] = value & 7;
        }
        return;
    case 0x08: case 0x0a: case 0x0c: case 0x0e: case 0x10: {
        unsigned index = 1 + ((reg - 8) >> 1);
        unsigned mask = reg == 8 || reg == 12 ? 0xff : reg == 16 ? 0xfffc : 0xffff;
        m->dreq[index] = mars_merge(m->dreq[index], value, strobe) & mask;
        return;
    }
    case 0x12:
        if ((strobe & 1) && (m->dreq[0] & 4) && m->fifo_count < 8) {
            m->fifo[(m->fifo_head + m->fifo_count++) & 7] = value;
            if (!--m->dreq[5]) m->dreq[0] &= (uint16_t)~4;
        }
        return;
    case 0x1a: if (strobe & 1) m->tv = value & 1; return;
    default:
        if (reg >= 0x20 && reg < 0x30) {
            uint16_t *port = &m->comm[(reg - 0x20) >> 1];
            *port = mars_merge(*port, value, strobe);
        } else if (reg >= 0x30 && reg <= 0x38) {
            mars_pwm_write(m, reg, strobe, value, 0);
        } else if (!(m->control & FM)) {
            if (reg >= 0x80 && reg <= 0x8a) mars_video_write(m, reg - 0x80, strobe, value);
            if (reg >= 0x100 && reg < 0x300) {
                uint16_t *color = &m->palette[(reg - 0x100) >> 1];
                *color = mars_merge(*color, value, strobe);
            }
        }
    }
}

static int external_write(void *context, uint32_t address, unsigned strobe, uint16_t value)
{
    Mars *m = context;
    if (!external_address(address) || (!(m->control & ADEN) && address != 0xa15100)) return 0;
    synchronize_external(m);
    if (address == 0x70 || address == 0x72) {
        uint16_t *vector = &m->irq_vector[(address - 0x70) >> 1];
        *vector = mars_merge(*vector, value, strobe);
    } else if (address >= 0xa15100) {
        external_io_write(m, address - 0xa15100, strobe, value);
    } else if (address >= 0x840000 && address < 0x880000 && !(m->control & FM)) {
        mars_frame_write(m, address >> 1 & 0xffff, address >= 0x860000, strobe, value);
    }
    return 1;
}

uint16_t mars_sh_io_read(MarsSh *sh, unsigned reg, unsigned strobe)
{
    Mars *m = sh->mars;
    (void)strobe;
    switch (reg) {
    case 0x00: return (uint16_t)((m->control & FM) | (m->control & ADEN ? 0x200 : 0) |
                                 m->h_vblank | sh->mask);
    case 0x04: return m->h_period;
    case 0x06: return m->dreq[0] | (m->fifo_count == 8 ? 0x8000 : 0) | (!m->fifo_count ? 0x4000 : 0);
    case 0x08: case 0x0a: case 0x0c: case 0x0e: case 0x10: return m->dreq[1 + ((reg - 8) >> 1)];
    case 0x12:
        if (m->fifo_count) {
            uint16_t value = m->fifo[m->fifo_head];
            m->fifo_head = (m->fifo_head + 1) & 7;
            --m->fifo_count;
            return value;
        }
        return 0xffff;
    default:
        if (reg >= 0x20 && reg < 0x30) return m->comm[(reg - 0x20) >> 1];
        if (reg >= 0x30 && reg <= 0x38) return mars_pwm_read(m, reg);
        if (m->control & FM) {
            if (reg >= 0x100 && reg <= 0x10a) return mars_video_read(m, reg - 0x100);
            if (reg >= 0x200 && reg < 0x400) return m->palette[(reg - 0x200) >> 1];
        }
        return 0;
    }
}

void mars_sh_io_write(MarsSh *sh, unsigned reg, unsigned strobe, uint16_t value)
{
    Mars *m = sh->mars;
    if (reg == 0) {
        if (strobe & 2) m->control = (uint16_t)((m->control & ~FM) | (value & FM));
        if (strobe & 1) sh->mask = value & 15, m->h_vblank = value & 0x80;
    } else if (reg == 4 && (strobe & 1)) {
        m->h_period = (uint8_t)value;
    } else if (reg >= 0x14 && reg <= 0x1c) {
        sh->pending &= (uint8_t)~(MARS_RESET_IRQ >> ((reg - 0x14) >> 1));
    } else if (reg >= 0x20 && reg < 0x30) {
        uint16_t *port = &m->comm[(reg - 0x20) >> 1];
        *port = mars_merge(*port, value, strobe);
    } else if (reg >= 0x30 && reg <= 0x38) {
        mars_pwm_write(m, reg, strobe, value, 1);
    } else if (m->control & FM) {
        if (reg >= 0x100 && reg <= 0x10a) mars_video_write(m, reg - 0x100, strobe, value);
        if (reg >= 0x200 && reg < 0x400) {
            uint16_t *color = &m->palette[(reg - 0x200) >> 1];
            *color = mars_merge(*color, value, strobe);
        }
    }
}

void mars_run(void *context, uint64_t now)
{
    Mars *m = context;
    uint64_t until = now * MARS_MD_TICKS;
    if (until <= m->clock) return;
    for (;;) {
        MarsSh *sh = m->sh[0].next <= m->sh[1].next ? &m->sh[0] : &m->sh[1];
        uint64_t sh_next = m->control & RES ? sh->next : UINT64_MAX;
        if (m->pwm_next <= sh_next && m->pwm_next < until) {
            m->clock = m->pwm_next;
            mars_pwm_tick(m);
        } else if (sh_next < until) {
            m->clock = sh_next;
            mars_sh_step(sh);
        } else {
            break;
        }
    }
    m->clock = until;
}

static void reset(void *context, uint64_t now)
{
    Mars *m = context;
    mars_run(m, now);
    if (m->control & RES)
        for (unsigned i = 0; i < 2; ++i) m->sh[i].pending |= MARS_RESET_IRQ;
}

Mars *mars_open(MarsImage cart, const MarsImage firmware[3], char *err, size_t errlen)
{
    static const size_t sizes[3] = {256, 2048, 1024};
    static const char *names[3] = {"68000", "master SH-2", "slave SH-2"};
    for (unsigned i = 0; i < 3; ++i)
        if (!firmware || !firmware[i].data || firmware[i].size != sizes[i]) {
            snprintf(err, errlen, "32X %s firmware must be %zu bytes", names[i], sizes[i]);
            return NULL;
        }
    if (!cart.data || cart.size < 0x200 || cart.size > 0x400000) {
        snprintf(err, errlen, "invalid 32X cartridge size");
        return NULL;
    }
    Mars *m = calloc(1, sizeof *m);
    if (!m) {
        snprintf(err, errlen, "out of memory");
        return NULL;
    }
    if (md_load(&m->md, cart.data, cart.size, err, errlen)) {
        free(m);
        return NULL;
    }
    memcpy(m->vectors, firmware[0].data, sizes[0]);
    memcpy(m->boot[0], firmware[1].data, sizes[1]);
    memcpy(m->boot[1], firmware[2].data, sizes[2]);
    m->irq_vector[0] = (uint16_t)(m->vectors[0x70] << 8 | m->vectors[0x71]);
    m->irq_vector[1] = (uint16_t)(m->vectors[0x72] << 8 | m->vectors[0x73]);
    m->vblank = 1;
    m->pwm_next = UINT64_MAX;
    for (unsigned i = 0; i < 2; ++i) mars_sh_init(&m->sh[i], m, i);
    m->expansion = (MdExpansion){
        m, external_read, external_write, mars_run, mars_raster, mars_pixel, mars_mix, reset
    };
    m->md.expansion = &m->expansion;
    m->md.recomp_on = 0;
    return m;
}

Md *mars_genesis(Mars *mars) { return &mars->md; }

void mars_close(Mars *m)
{
    if (!m) return;
    md_free(&m->md);
    free(m);
}
