#include "mars_internal.h"

#include <string.h>

static uint32_t be_read(const uint8_t *bytes, unsigned size)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < size; ++i) value = value << 8 | bytes[i];
    return value;
}

static void be_write(uint8_t *bytes, unsigned size, uint32_t value)
{
    for (unsigned i = size; i > 0; --i) {
        bytes[i - 1] = (uint8_t)value;
        value >>= 8;
    }
}

static uint16_t bus_word(MarsSh *sh, uint32_t address, unsigned strobe)
{
    Mars *m = sh->mars;
    if (address < (sh->id ? 1024u : 2048u)) return (uint16_t)be_read(m->boot[sh->id] + address, 2);
    if (address >= 0x4000 && address < 0x4400) return mars_sh_io_read(sh, address - 0x4000, strobe);
    if (address >= 0x02000000 && address < 0x04000000) {
        unsigned offset = address & 0x3fffff;
        /* Sega 32X Hardware Manual §4.4: a two-clock SH-2 bus cycle
         * plus at least six wait states per 16-bit cartridge transfer.
         * Cache fills use the same transfers. Arbitration is not modeled. */
        sh->wait += 2 + 6;
        return offset + 1 < m->md.rom_size ? (uint16_t)be_read(m->md.rom + offset, 2) : 0xffff;
    }
    if (address >= 0x04000000 && address < 0x06000000) {
        sh->wait += 4;
        return m->control & 0x8000 ? m->fb[m->displayed ^ 1][address >> 1 & 0xffff] : 0xffff;
    }
    if (address >= 0x06000000 && address < 0x06040000)
        return (uint16_t)be_read(m->sdram + (address & 0x3ffff), 2);
    return 0xffff;
}

static void write_word(MarsSh *sh, uint32_t address, unsigned strobe, uint16_t value)
{
    Mars *m = sh->mars;
    if (address >= 0x4000 && address < 0x4400) {
        mars_sh_io_write(sh, address - 0x4000, strobe, value);
    } else if (address >= 0x04000000 && address < 0x06000000 && (m->control & 0x8000)) {
        sh->wait += 3;
        mars_frame_write(m, address >> 1 & 0xffff, !!(address & 0x20000), strobe, value);
    } else if (address >= 0x06000000 && address < 0x06040000) {
        uint8_t *dest = m->sdram + (address & 0x3ffff);
        if (strobe & 2) dest[0] = (uint8_t)(value >> 8);
        if (strobe & 1) dest[1] = (uint8_t)value;
    }
}

static uint32_t physical_read(MarsSh *sh, uint32_t address, unsigned size)
{
    if (size == 1) {
        uint16_t word = bus_word(sh, address & ~1u, address & 1 ? 1 : 2);
        return (word >> (address & 1 ? 0 : 8)) & 255;
    }
    uint32_t word = bus_word(sh, address, 3);
    if (size == 2) return word;
    return (word << 16) | bus_word(sh, address + 2, 3);
}

static void physical_write(MarsSh *sh, uint32_t address, unsigned size, uint32_t value)
{
    if (size == 1) {
        unsigned odd = address & 1;
        write_word(sh, address & ~1u, odd ? 1 : 2, (uint16_t)(value << (odd ? 0 : 8)));
        return;
    }
    if (size == 4) {
        write_word(sh, address, 3, (uint16_t)(value >> 16));
        address += 2;
    }
    write_word(sh, address, 3, (uint16_t)value);
}

static MarsCacheLine *cache_find(MarsSh *sh, uint32_t address)
{
    uint32_t tag = address >> 10;
    MarsCacheLine *ways = sh->cache[(address >> 4) & 63];
    for (unsigned i = sh->ccr & 8 ? 2 : 0; i < 4; ++i)
        if (ways[i].valid && ways[i].tag == tag) return &ways[i];
    return NULL;
}

static MarsCacheLine *cache_fill(MarsSh *sh, uint32_t address)
{
    unsigned set = (address >> 4) & 63;
    unsigned way = sh->replacement[set]++ & 3;
    if (sh->ccr & 8) way |= 2;
    MarsCacheLine *line = &sh->cache[set][way];
    uint32_t start = address & ~15u;
    for (unsigned i = 0; i < 16; i += 2)
        be_write(line->data + i, 2, physical_read(sh, start + i, 2));
    line->tag = address >> 10;
    line->valid = 1;
    return line;
}

static uint8_t io_byte(MarsSh *sh, unsigned offset)
{
    if (offset == 0x92 || offset == 0x93) return sh->ccr;
    if (offset == 0x14 || offset == 0x15)
        return (uint8_t)(sh->compare[(sh->io[0x17] >> 4) & 1] >> ((0x15 - offset) * 8));
    if (offset == 0x17) return sh->io[offset] | 0xe0;
    if (offset >= 0x118 && offset < 0x120) offset -= 8;
    if (offset >= 0x104 && offset < 0x108) offset += 0x10;
    if (offset == 0x1e2) return sh->io[offset] | (sh->id ? 0x80 : 0);
    return sh->io[offset];
}

static int64_t signed32(uint32_t value)
{
    return (int64_t)value - (value & 0x80000000u ? INT64_C(0x100000000) : 0);
}

static void divide(MarsSh *sh, unsigned offset)
{
    int64_t divisor = signed32(be_read(sh->io + 0x100, 4));
    uint32_t low = be_read(sh->io + (offset & ~3u), 4);
    int64_t dividend = offset == 0x107 ? signed32(low) :
                       signed32(be_read(sh->io + 0x110, 4)) * INT64_C(0x100000000) + low;
    int64_t quotient;
    int64_t remainder = 0;
    if (!divisor || (dividend == INT64_MIN && divisor == -1)) {
        quotient = dividend < 0 && !divisor ? (int64_t)INT32_MIN - 1 : (int64_t)INT32_MAX + 1;
    } else {
        quotient = dividend / divisor;
        remainder = dividend % divisor;
    }
    if (quotient < INT32_MIN || quotient > INT32_MAX) {
        sh->io[0x10b] |= 1;
        quotient = quotient < INT32_MIN ? INT32_MIN : INT32_MAX;
    }
    be_write(sh->io + 0x110, 4, (uint32_t)remainder);
    be_write(sh->io + 0x114, 4, (uint32_t)quotient);
}

static void write_io_byte(MarsSh *sh, unsigned offset, uint8_t value)
{
    if (offset == 0x92 || offset == 0x93) {
        if (value & 0x10)
            for (unsigned set = 0; set < 64; ++set)
                for (unsigned way = 0; way < 4; ++way) sh->cache[set][way].valid = 0;
        sh->ccr = value & 0xcf;
    } else if (offset == 0x14 || offset == 0x15) {
        uint16_t *compare = &sh->compare[(sh->io[0x17] >> 4) & 1];
        *compare = offset == 0x14 ? (uint16_t)((*compare & 255) | value << 8) :
                                  (uint16_t)((*compare & 0xff00) | value);
    } else if (offset == 4) {
        unsigned old = sh->io[4];
        sh->io[4] = (uint8_t)((old & value & 0xf8) | (old & 6) | (value & 1));
        if ((old & 0x80) && !(value & 0x80) && (sh->io[2] & 0x20)) {
            unsigned clocks = (sh->io[1] + 1u) * (sh->io[0] & 0x80 ? 32u : 320u);
            sh->serial_done = sh->next + (uint64_t)(clocks << (2 * (sh->io[0] & 3))) * MARS_SH_TICKS;
            sh->io[4] &= (uint8_t)~4;
        }
    } else {
        if (offset >= 0x118 && offset < 0x120) offset -= 8;
        if (offset == 0x10) value |= 1;
        if (offset == 0x11) value &= (uint8_t)(sh->io[offset] | 1);
        /* DMA completion, NMI and address-error flags may only be cleared. */
        if (offset == 0x18f || offset == 0x19f) value &= (uint8_t)(sh->io[offset] | ~2u);
        if (offset == 0x1b3) value &= (uint8_t)(sh->io[offset] | ~6u);
        sh->io[offset] = value;
        if (offset == 2 && !(value & 0x20)) {
            sh->serial_done = 0;
            sh->io[4] |= 0x84;
        }
        if (offset == 0x107 || offset == 0x117) divide(sh, offset);
    }
}

static uint32_t sh_read(void *context, uint32_t address, unsigned size, bool fetch)
{
    MarsSh *sh = context;
    uint32_t value;
    unsigned area = address >> 29;
    if (address >= 0xfffffe00) {
        value = 0;
        for (unsigned i = 0; i < size; ++i)
            value = value << 8 | io_byte(sh, (address + i) & 511);
    } else if (area == 6) {
        MarsCacheLine *line = &sh->cache[(address >> 4) & 63][(address >> 10) & 3];
        value = be_read(line->data + (address & 15), size);
    } else if (area <= 1) {
        MarsCacheLine *line = NULL;
        if (!area && (sh->ccr & 1) && !(address >= 0x4000 && address < 0x4400)) {
            line = cache_find(sh, address);
            if (!line && !(sh->ccr & (fetch ? 2 : 4))) line = cache_fill(sh, address);
        }
        value = line ? be_read(line->data + (address & 15), size) :
                       physical_read(sh, address & 0x1fffffff, size);
    } else {
        value = 0;
    }
    return value;
}

static void sh_write(void *context, uint32_t address, unsigned size, uint32_t value)
{
    MarsSh *sh = context;
    unsigned area = address >> 29;
    if (address >= 0xfffffe00) {
        for (unsigned i = 0; i < size; ++i)
            write_io_byte(sh, (address + i) & 511, (uint8_t)(value >> (8 * (size - i - 1))));
    } else if (area == 6) {
        MarsCacheLine *line = &sh->cache[(address >> 4) & 63][(address >> 10) & 3];
        be_write(line->data + (address & 15), size, value);
    } else if (area == 2) {
        MarsCacheLine *line = cache_find(sh, address & 0x1fffffff);
        if (line) line->valid = 0;
    } else if (area <= 1) {
        if (!area && (sh->ccr & 1)) {
            MarsCacheLine *line = cache_find(sh, address);
            if (line) be_write(line->data + (address & 15), size, value);
        }
        physical_write(sh, address & 0x1fffffff, size, value);
    }
}

static int dma_step(MarsSh *sh)
{
    Mars *m = sh->mars;
    unsigned dmaor = sh->io[0x1b3];
    if ((dmaor & 7) != 1) return 0;
    for (unsigned channel = 0; channel < 2; ++channel) {
        uint8_t *reg = sh->io + 0x180 + 16 * channel;
        unsigned ch = be_read(reg + 12, 4);
        unsigned request = channel ? m->pwm_dreq & (1u << sh->id) : m->fifo_count;
        if ((ch & 3) != 1 || (!(ch & 0x200) && !request)) continue;
        uint32_t src = be_read(reg, 4), dst = be_read(reg + 4, 4), count = be_read(reg + 9, 3);
        unsigned mode = (ch >> 10) & 3;
        unsigned size = mode == 3 ? 4 : 1u << mode;
        if ((src | dst) & (size - 1)) {
            sh->io[0x1b3] |= 4;
            return 0;
        }
        unsigned units = mode == 3 ? 4 : 1;
        for (unsigned i = 0; i < units; ++i) {
            uint32_t value = physical_read(sh, (src + size * i) & 0x1fffffff, size);
            physical_write(sh, (dst + size * i) & 0x1fffffff, size, value);
        }
        unsigned sm = (ch >> 12) & 3, dm = (ch >> 14) & 3, bytes = units * size;
        if (mode == 3 || sm == 1) src += bytes;
        else if (sm == 2) src -= bytes;
        if (dm == 1) dst += bytes;
        else if (dm == 2) dst -= bytes;
        count = (count - units) & 0xffffff;
        be_write(reg, 4, src);
        be_write(reg + 4, 4, dst);
        be_write(reg + 9, 3, count);
        if (!count) {
            reg[15] |= 2;
            if (reg[15] & 4) sh->dma_irq |= (uint8_t)(1u << channel);
        }
        if (channel) m->pwm_dreq &= (uint8_t)~(1u << sh->id);
        return (int)(2 * units);
    }
    return 0;
}

static void timer_step(MarsSh *sh, unsigned clocks)
{
    static const unsigned divisor[] = {8, 32, 128};
    unsigned source = sh->io[0x16] & 3;
    if (source == 3) return;
    sh->frt_phase += clocks;
    uint16_t count = (uint16_t)be_read(sh->io + 0x12, 2);
    while (sh->frt_phase >= divisor[source]) {
        sh->frt_phase -= divisor[source];
        ++count;
        if (!count) sh->io[0x11] |= 2;
        if (count == sh->compare[1]) sh->io[0x11] |= 4;
        if (count == sh->compare[0]) {
            sh->io[0x11] |= 8;
            if (sh->io[0x11] & 1) count = 0;
        }
    }
    be_write(sh->io + 0x12, 2, count);
}

static void serial_step(MarsSh *sh)
{
    if (!sh->serial_done || sh->next < sh->serial_done) return;
    MarsSh *peer = &sh->mars->sh[sh->id ^ 1];
    if (peer->io[2] & 0x10) {
        if (peer->io[4] & 0x40) peer->io[4] |= 0x20;
        else peer->io[5] = sh->io[3], peer->io[4] |= 0x40;
    }
    sh->io[4] |= 0x84;
    sh->serial_done = 0;
}

void mars_sh_step(MarsSh *sh)
{
    serial_step(sh);
    unsigned level = 0, vector = 0;
    /* VINT, HINT and PWM sample their enable at the source. Once asserted,
     * only their clear register deasserts them. CMD is masked at delivery. */
    unsigned pending = sh->pending & (~MARS_CMD_IRQ | sh->mask);
    for (unsigned i = 0; i < 5; ++i)
        if (pending & (1u << i)) level = 6 + 2 * i, vector = 67 + i;
    unsigned frt = sh->io[0x10] & sh->io[0x11] & 14, frt_level = sh->io[0x60] & 15;
    if (frt && frt_level > level) {
        level = frt_level;
        vector = sh->io[frt & 12 ? 0x67 : 0x68] & 0x7f;
    }
    unsigned serial_level = sh->io[0x60] >> 4;
    if (serial_level > level) {
        unsigned enabled = sh->io[2] & sh->io[4];
        if (enabled & 0x40) level = serial_level, vector = sh->io[0x63] & 0x7f;
        else if (enabled & 0x80) level = serial_level, vector = sh->io[0x64] & 0x7f;
    }
    unsigned div_level = sh->io[0xe2] >> 4;
    if ((sh->io[0x10b] & 3) == 3 && div_level > level)
        level = div_level, vector = sh->io[0x10f] & 0x7f;
    unsigned dma_level = sh->io[0xe2] & 15;
    for (unsigned i = 0; i < 2; ++i) {
        if ((sh->dma_irq & (1u << i)) && (sh->io[0x18f + i * 16] & 6) == 6 && dma_level > level) {
            level = dma_level;
            vector = sh->io[0x1a3 + i * 8] & 0x7f;
        }
    }
    sh2_set_irq(&sh->cpu, level, vector);
    sh->wait = 0;
    sh2_result result = sh2_step(&sh->cpu);
    unsigned clocks = result == SH2_EXCEPTION ? 5 : sh->cpu.step_cycles;
    if (result == SH2_INSTRUCTION && sh->cpu.delay) ++clocks;
    clocks += dma_step(sh);
    clocks += sh->wait;
    timer_step(sh, clocks);
    sh->next += clocks * MARS_SH_TICKS;
}

static void irq_ack(void *context, unsigned vector)
{
    MarsSh *sh = context;
    if (vector == 71) sh->pending &= (uint8_t)~MARS_RESET_IRQ;
    for (unsigned i = 0; i < 2; ++i)
        if (vector == (sh->io[0x1a3 + i * 8] & 0x7f))
            sh->dma_irq &= (uint8_t)~(1u << i);
}

void mars_sh_init(MarsSh *sh, Mars *m, unsigned index)
{
    sh->mars = m;
    sh->id = index;
    sh2_init(&sh->cpu, (sh2_bus){.context = sh, .read = sh_read, .write = sh_write, .irq_ack = irq_ack});
    mars_sh_reset(sh, 0);
}

void mars_sh_reset(MarsSh *sh, uint64_t now)
{
    sh->next = now;
    sh->serial_done = 0;
    sh->mask = sh->pending = sh->ccr = 0;
    sh->dma_irq = 0;
    sh->frt_phase = 0;
    sh->compare[0] = sh->compare[1] = 0xffff;
    memset(sh->io, 0, sizeof sh->io);
    memset(sh->cache, 0, sizeof sh->cache);
    memset(sh->replacement, 0, sizeof sh->replacement);
    sh->io[0x1e2] = 3;
    sh->io[0x1e3] = 0xf0;
    sh->io[0x10] = 1;
    sh->io[1] = 0xff;
    sh->io[3] = 0xff;
    sh->io[4] = 0x84;
    sh2_init(&sh->cpu, sh->cpu.bus);
    sh2_reset(&sh->cpu, false);
}
