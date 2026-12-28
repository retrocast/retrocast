#include "snes.h"

#include <string.h>

static unsigned read16(const uint8_t *data)
{
    return data[0] | ((unsigned)data[1] << 8);
}

unsigned snes_cart_map_mode(const uint8_t *header)
{
    /* Contra III's 22-character title overwrote the mode byte with 'S'. */
    if (header[21] == 'S' && header[22] == 0 &&
        !memcmp(header, "CONTRA3 THE ALIEN WARS", 22))
        return 0x20;
    return header[21];
}

bool snes_cart_sa1(const uint8_t *header)
{
    return header[21] == 0x23 && header[22] >> 4 == 3;
}

bool snes_cart_sdd1(const uint8_t *header)
{
    return header[21] == 0x32 && (header[22] == 0x43 || header[22] == 0x45);
}

bool snes_cart_superfx(const uint8_t *header)
{
    unsigned type = header[22];
    return (header[21] & 0xef) == 0x20 && ((type >= 0x13 && type <= 0x15) || type == 0x1a);
}

bool snes_cart_cx4(const uint8_t *header)
{
    /* Two Rockman X2 prototypes have the type byte of a DSP. */
    return (header[22] == 0xf3 && header[-1] == 0x10) || (header[22] == 3 && !memcmp(header, "ROCKMAN X2", 10));
}

static int header_score(const uint8_t *rom, size_t size, size_t at, bool hi)
{
    if (at + 64 > size) return -100;
    const uint8_t *h = rom + at;
    unsigned map = snes_cart_map_mode(h) & 15, pc = read16(h + 60);
    if (!hi && (snes_cart_sa1(h) || snes_cart_sdd1(h))) map = 0;  /* their header is where a LoROM cartridge's is */
    if (pc < 0x8000 || map != (hi ? 1u : 0u)) return -100;
    unsigned entry = hi ? pc : pc & 32767;
    if (entry >= size) return -100;
    int score = 2;
    unsigned sum = read16(h + 30);
    if (sum && (sum ^ read16(h + 28)) == 65535) score += 12;
    if (rom[entry] == 0x78 || rom[entry] == 0x18 || rom[entry] == 0x5c ||
        rom[entry] == 0x4c || rom[entry] == 0x9c || rom[entry] == 0xa9) score += 4;
    if (rom[entry] == 0 || rom[entry] == 255) score -= 8;
    for (unsigned i = 0; i < 21; ++i)
        if (h[i] >= 32 && h[i] <= 126) ++score;
    return score;
}

const uint8_t *snes_cart_header(const uint8_t **image, size_t *length, bool *hirom)
{
    const uint8_t *rom = *image;
    size_t size = *length;
    if (size > 512 && size % 32768 == 512) {
        rom += 512;
        size -= 512;
    }
    if (size < 32768 || size > SNES_ROM_LIMIT - 512) return NULL;
    int lo = header_score(rom, size, 0x7fc0, false);
    int hi = header_score(rom, size, 0xffc0, true);
    if (lo <= 0 && hi <= 0) return NULL;
    if (size > 4194304 && (hi > lo || !snes_cart_sdd1(rom + 0x7fc0))) return NULL;
    *image = rom;
    *length = size;
    *hirom = hi > lo;
    return rom + (*hirom ? 0xffc0 : 0x7fc0);
}

size_t snes_mirror(size_t address, size_t size)
{
    if (address < size) return address;
    if (!(size & (size - 1))) return address & (size - 1);
    size_t base = 0;
    while (address >= size) {
        size_t bit = 1;
        while (bit <= address / 2) bit *= 2;
        address -= bit;
        if (size > bit) {
            size -= bit;
            base += bit;
        }
    }
    return base + address;
}

static bool system_bank(unsigned bank)
{
    return !(bank & 0x40);
}

static bool sram_address(const snes_machine *s, unsigned bank, unsigned address, size_t *at)
{
    if (!s->sram_size) return false;
    if (s->hirom) {
        if ((bank & 0x7f) < 0x20 || (bank & 0x7f) >= 0x40 || address < 0x6000 || address >= 0x8000)
            return false;
        *at = (((bank & 31u) << 13) | (address & 8191)) & (s->sram_size - 1);
    } else {
        bool full_bank = s->has_dsp1 && s->rom_size <= 0x100000;
        if ((bank & 0x7f) < 0x70 || (address >= 0x8000 && !full_bank)) return false;
        *at = (((bank & 15u) << (full_bank ? 16 : 15)) | address) & (s->sram_size - 1);
    }
    return true;
}

/* Return the selected register, or -1 outside the cartridge's DSP window. */
static int dsp1_register(const snes_machine *s, unsigned bank, unsigned address)
{
    if (!s->has_dsp1) return -1;
    bank &= 0x7f;
    if (s->hirom)
        return bank < 0x20 && address >= 0x6000 && address < 0x8000 ? address >= 0x7000 : -1;
    if (s->rom_size > 0x100000)
        return bank >= 0x60 && bank < 0x70 && address < 0x8000 ? address >= 0x4000 : -1;
    unsigned first = s->sram_size ? 0x20 : 0x30;
    return bank >= first && bank < 0x40 && address >= 0x8000 ? address >= 0xc000 : -1;
}

static unsigned vblank_line(const snes_machine *s)
{
    return (s->ppu.reg[0x33] & 4) ? 240 : 225;
}

static unsigned total_lines(const snes_machine *s)
{
    return (s->pal ? 312u : 262u) + ((s->ppu.reg[0x33] & 1) && s->ppu.field);
}

static unsigned line_length(const snes_machine *s)
{
    return !s->pal && !(s->ppu.reg[0x33] & 1) && s->ppu.field && s->line == 240 ? 1360 : 1364;
}

static void update_nmi(snes_machine *s)
{
    cpu65816_set_nmi(&s->cpu, (s->nmitimen & s->nmi_flag & 128) != 0);
}

void snes_update_irq(snes_machine *s)
{
    cpu65816_set_irq(&s->cpu, s->irq_flag || (s->has_sa1 && snes_sa1_cpu_irq(&s->sa1)) ||
                    s->superfx.irq || s->cx4.irq);
}

static void joy_latch(snes_machine *s)
{
    for (unsigned i = 0; i < 2; ++i) s->joy_serial[i] = s->joy[i];
}

static unsigned joy_bit(snes_machine *s, unsigned port)
{
    unsigned bit = s->joy_serial[port] >> 15;
    if (!s->joy_strobe) s->joy_serial[port] = (uint16_t)((s->joy_serial[port] << 1) | 1);
    return bit;
}

/* Every 128 clocks since reset. The automatic pad read starts on a 256-clock boundary in VBlank's
 * first line, latches the pads and shifts one bit in every 256 clocks, off the same lines as a
 * manual read: one after it finds a pad's trailing ones, by which games tell it from a mouse. */
static void joy_edge(snes_machine *s, unsigned clock, bool even)
{
    if (even && s->line == vblank_line(s) && clock >= 130 && clock <= 384)
        s->joy_step = 0;
    else if (s->joy_step >= 33)
        return;
    else
        ++s->joy_step;
    if (s->joy_step == 1) {
        joy_latch(s);
    } else if (!(s->nmitimen & 1)) {
        s->joy_step = 33;
    } else if (s->joy_step == 0) {
        s->joy_auto[0] = s->joy_auto[1] = 0;
    } else if (s->joy_step & 1) {
        for (unsigned i = 0; i < 2; ++i)
            s->joy_auto[i] = (uint16_t)(s->joy_auto[i] << 1 | joy_bit(s, i));
    }
}

enum { HDMA_NONE, HDMA_INIT, HDMA_LINE };

static void hdma_raise(snes_machine *s, unsigned kind, unsigned ago)
{
    s->hdma_pending = (uint8_t)kind;
    s->hdma_raised = s->clocks - ago;
}

/* Only the four communication ports couple the two processors. Accumulate
 * the exact clock numerator between accesses, settling it at least once
 * per scanline and before returning control to the caller. */
static void sync_apu(snes_machine *s)
{
    uint64_t phase = s->apu_phase;
    /* Each region has a fixed divisor, so the compiler can use a reciprocal. */
    unsigned cycles = (unsigned)(s->pal ? phase / 21281370u : phase / 21477272u);
    s->apu_phase = phase - (uint64_t)cycles * (s->pal ? 21281370u : 21477272u);
    snes_apu_run(&s->apu, cycles, s->audio_emit, s->audio_context);
}

/* DSP-1 can idle in a polling loop until the host touches its registers.
 * Keep the accumulated numerator within the existing 32-bit state field. */
static void run_dsp1(snes_machine *s, uint64_t phase)
{
    unsigned ticks = (unsigned)(s->pal ? phase / 21281370u : phase / 21477272u);
    s->dsp1_phase = (unsigned)(phase - (uint64_t)ticks * (s->pal ? 21281370u : 21477272u));
    snes_dsp1_run(&s->dsp1, ticks);
}

static void sync_devices(snes_machine *s)
{
    sync_apu(s);
    if (s->has_dsp1) run_dsp1(s, s->dsp1_phase);
}

/* Where in its line the timer's flag rises, with the mode in $4200 */
static unsigned irq_clock(const snes_machine *s)
{
    return (s->nmitimen & 0x10) && s->htimer ? s->htimer * 4 + 14 : s->line ? 10 : 6;
}

/* The flags rise first and the CPU's lines follow four clocks later. A read of $4210 or $4211
 * between the two does not clear the flag. */
static void interrupts(snes_machine *s, unsigned old, unsigned end)
{
    if (old < 6 && s->line == vblank_line(s)) {
        if (old < 2 && end >= 2) s->nmi_flag = 128;
        if (end >= 6) update_nmi(s);
    }
    unsigned mode = s->nmitimen & 0x30;
    if (!mode || ((mode & 0x20) && s->line != s->vtimer)) return;
    unsigned compare = irq_clock(s);
    if (old < compare && end >= compare) s->irq_flag = 128;
    if (old < compare + 4 && end >= compare + 4) snes_update_irq(s);
}

static void advance_span(snes_machine *s, unsigned span)
{
    unsigned old = s->clock;
    s->clock += span;
    unsigned total = (s->clocks & 255) + span;
    s->clocks += span;
    if (s->joy_step < 33 || s->line == vblank_line(s)) {
        for (unsigned at = (total - span) / 128 + 1; at <= total / 128; ++at)
            joy_edge(s, s->clock - (total - at * 128), !(at & 1));
    }
    s->apu_phase += (uint64_t)span * (SNES_SAMPLE_RATE * 768u);
    if (!s->plain_rom) {
        if (s->has_dsp1) {
            uint64_t phase = s->dsp1_phase + (uint64_t)span * SNES_DSP1_CLOCK;
            if (phase > UINT32_MAX) run_dsp1(s, phase);
            else s->dsp1_phase = (unsigned)phase;
        }
        if (s->has_sa1) snes_sa1_run(s, span);
        if (s->has_superfx) snes_superfx_run(s, span);
        if (s->has_cx4) snes_cx4_run(s, span);
    }
    interrupts(s, old, s->clock);
    if (s->clock < 1104) {
        if (s->line || old >= 20 || s->clock < 12) return;
        unsigned at = 12 + ((s->clocks - s->clock) & 7);
        if (old < at && s->clock >= at) {
            s->hdma_live = 255;  /* a channel enabled later in the frame runs too, from its registers */
            memset(s->hdma_transfer, s->hdma_enable != 0, sizeof s->hdma_transfer);
            if (s->hdma_enable) hdma_raise(s, HDMA_INIT, s->clock - at);
        }
    } else if (old < 1104) {
        if (s->line < vblank_line(s) && (s->hdma_live & s->hdma_enable))
            hdma_raise(s, HDMA_LINE, s->clock - 1104);
    }
}

static void advance(snes_machine *s, unsigned clocks)
{
    unsigned refresh_clock = s->refresh_early ? 534 : 538;
    unsigned end_clock = s->clock + clocks;
    /* A bus access usually stays between scanline events. Use the shortest
     * line length here since $2133 can change the length mid-line. */
    if (end_clock < (s->clock < refresh_clock ? refresh_clock :
                     s->clock < 1096 ? 1096 : 1360)) {
        advance_span(s, clocks);
        return;
    }
    while (clocks) {
        unsigned length = line_length(s);
        unsigned end = length;
        unsigned refresh = s->refresh_early ? 534 : 538;
        bool draw = s->line > 0 && s->line < vblank_line(s);
        if (s->clock < refresh) end = refresh;
        else if (s->clock < 1096 && s->line < vblank_line(s)) end = 1096;
        unsigned span = end > s->clock ? end - s->clock : 0;  /* a $2133 write can shorten the line under it */
        if (span > clocks) span = clocks;
        unsigned old = s->clock;
        clocks -= span;
        advance_span(s, span);
        if (s->clock == refresh && old < refresh)
            clocks += 40;
        if (s->clock == 1096 && old < 1096 && s->line < vblank_line(s)) {
            if (draw) snes_render_line(&s->ppu, s->line - 1);
        }
        if (s->clock >= length) {
            sync_apu(s);
            s->clock = 0;
            /* Refresh stays on the same eight-master-clock phase across lines. */
            if (length & 4) s->refresh_early = !s->refresh_early;
            if (++s->line == vblank_line(s)) {
                if (!(s->ppu.reg[0] & 128))
                    s->ppu.oam_addr = s->ppu.oam_reload;
            }
            if (s->line >= total_lines(s)) {
                s->line = 0;
                ++s->frames;
                s->ppu.field = !s->ppu.field;
                s->ppu.range_over = s->ppu.time_over = false;
                s->nmi_flag = 0;
                update_nmi(s);
            }
        }
    }
}

static uint8_t io_read(snes_machine *s, unsigned address)
{
    if (address >= 0x2100 && address <= 0x213f)
        return snes_ppu_read(s, address & 63);
    if (address >= 0x2140 && address <= 0x217f) {
        sync_apu(s);
        return snes_apu_port_read(&s->apu, address & 3);
    }
    if (address >= 0x4300 && address <= 0x437f)
        return s->dma[(address >> 4) & 7][address & 15];
    switch (address) {
    case 0x2180: return s->wram[s->wram_port++ & 131071];
    case 0x4016: case 0x4017: {
        unsigned port = address & 1;
        return (uint8_t)((s->mdr & 0xfc) | (port ? 0x1c : 0) | joy_bit(s, port));
    }
    case 0x4210: {
        uint8_t data = (uint8_t)((s->mdr & 0x70) | s->nmi_flag | 2);
        if (s->line != vblank_line(s) || s->clock >= 6) {
            s->nmi_flag = 0;
            update_nmi(s);
        }
        return data;
    }
    case 0x4211: {
        uint8_t data = s->irq_flag | (s->mdr & 127);
        if (((s->nmitimen & 0x20) && s->line != s->vtimer) ||
            s->clock - irq_clock(s) >= 4) {  /* unsigned: before it too */
            s->irq_flag = 0;
            snes_update_irq(s);
        }
        return data;
    }
    case 0x4212:
        return (uint8_t)((s->line >= vblank_line(s) ? 128 : 0) |
                        (s->clock >= 1096 || s->clock < 4 ? 64 : 0) |
                        ((s->nmitimen & 1) && s->joy_step < 33 ? 1 : 0) |
                        (s->mdr & 62));
    case 0x4213: return s->wrio;
    case 0x4214: return (uint8_t)s->quotient;
    case 0x4215: return (uint8_t)(s->quotient >> 8);
    case 0x4216: return (uint8_t)s->product;
    case 0x4217: return (uint8_t)(s->product >> 8);
    case 0x4218: case 0x4219: case 0x421a: case 0x421b:
        return (uint8_t)(s->joy_auto[(address - 0x4218) / 2] >> ((address & 1) * 8));
    case 0x421c: case 0x421d: case 0x421e: case 0x421f: return 0;
    default: return s->mdr;
    }
}

static void io_write(snes_machine *s, unsigned address, uint8_t data)
{
    if (address >= 0x2100 && address <= 0x2133) {
        snes_ppu_write(&s->ppu, address & 63, data);
        return;
    }
    if (address >= 0x2140 && address <= 0x217f) {
        sync_apu(s);
        snes_apu_port_write(&s->apu, address & 3, data, s->apu_phase != 0);
        return;
    }
    if (address >= 0x4300 && address <= 0x437f) {
        if (s->has_sdd1) snes_sdd1_dma_write(s, address, data);
        s->dma[(address >> 4) & 7][address & 15] = data;
        return;
    }
    switch (address) {
    case 0x2180: s->wram[s->wram_port++ & 131071] = data; break;
    case 0x2181: s->wram_port = (s->wram_port & 0x1ff00) | data; break;
    case 0x2182: s->wram_port = (s->wram_port & 0x100ff) | ((unsigned)data << 8); break;
    case 0x2183: s->wram_port = (s->wram_port & 0xffff) | ((unsigned)(data & 1) << 16); break;
    case 0x4016:
        if ((data & 1) || s->joy_strobe) joy_latch(s);
        s->joy_strobe = (data & 1) != 0;
        break;
    case 0x4200:
        s->nmitimen = data;
        if (!(data & 1) && s->joy_step >= 2) s->joy_step = 33;  /* off cancels the read */
        update_nmi(s);
        if (!(data & 0x30)) {
            s->irq_flag = 0;
            snes_update_irq(s);
        }
        break;
    case 0x4201:
        if ((s->wrio & 128) && !(data & 128)) io_read(s, 0x2137);
        s->wrio = data;
        break;
    case 0x4202: s->multiplicand = data; break;
    case 0x4203: s->product = (uint16_t)(s->multiplicand * data); break;
    case 0x4204: s->dividend = (uint16_t)((s->dividend & 0xff00) | data); break;
    case 0x4205: s->dividend = (uint16_t)((s->dividend & 255) | (data << 8)); break;
    case 0x4206:
        s->quotient = data ? (uint16_t)(s->dividend / data) : 65535;
        s->product = data ? (uint16_t)(s->dividend % data) : s->dividend;
        break;
    case 0x4207: s->htimer = (uint16_t)((s->htimer & 256) | data); break;
    case 0x4208: s->htimer = (uint16_t)((s->htimer & 255) | ((data & 1) << 8)); break;
    case 0x4209: s->vtimer = (uint16_t)((s->vtimer & 256) | data); break;
    case 0x420a: s->vtimer = (uint16_t)((s->vtimer & 255) | ((data & 1) << 8)); break;
    case 0x420b: s->dma_enable = data; break;
    case 0x420c: s->hdma_enable = data; break;
    case 0x420d: s->memsel = data & 1; break;
    }
}

static uint8_t rom_read(const snes_machine *s, unsigned bank, unsigned address)
{
    size_t at = s->hirom ? ((bank & 63u) << 16) | address : ((bank & 127u) << 15) | (address & 32767);
    return s->rom[snes_mirror(at, s->rom_size)];
}

/* The cartridge's part of the S-CPU's map, where the board's chip decodes it. */
static bool chip_maps(const snes_machine *s, unsigned bank, unsigned address)
{
    if (s->has_sa1) return snes_sa1_maps(bank, address);
    if (s->has_superfx)
        return !system_bank(bank) || address >= 0x6000 || (address >= 0x3000 && address < 0x3500);
    if (s->has_cx4) return !system_bank(bank) || address >= 0x6000;
    if (s->has_sdd1) return !system_bank(bank) || address >= 0x6000 || (address >= 0x4800 && address < 0x4810);
    return false;
}

static uint8_t chip_read(snes_machine *s, unsigned bank, unsigned address)
{
    return s->has_sa1 ? snes_sa1_cpu_read(s, bank, address) :
           s->has_superfx ? snes_superfx_cpu_read(s, bank, address) :
           s->has_cx4 ? snes_cx4_cpu_read(s, bank, address) : snes_sdd1_cpu_read(s, bank, address);
}

static void chip_write(snes_machine *s, unsigned bank, unsigned address, uint8_t data)
{
    if (s->has_sa1) snes_sa1_cpu_write(s, bank, address, data);
    else if (s->has_superfx) snes_superfx_cpu_write(s, bank, address, data);
    else if (s->has_cx4) snes_cx4_cpu_write(s, bank, address, data);
    else snes_sdd1_cpu_write(s, bank, address, data);
}

uint8_t snes_read(snes_machine *s, uint32_t full)
{
    unsigned bank = (full >> 16) & 255, address = full & 65535;
    size_t at;
    int dsp = dsp1_register(s, bank, address);
    if (dsp >= 0) {
        run_dsp1(s, s->dsp1_phase);
        return snes_dsp1_read(&s->dsp1, dsp != 0);
    }
    if (bank == 0x7e || bank == 0x7f)
        return s->wram[((bank & 1) << 16) | address];
    if (system_bank(bank)) {
        if (address < 8192) return s->wram[address];
    }
    if (chip_maps(s, bank, address)) return chip_read(s, bank, address);
    if (system_bank(bank) && address < 0x6000) return io_read(s, address);
    if (sram_address(s, bank, address, &at)) return s->sram[at];
    if (system_bank(bank) && address < 0x8000) return s->mdr;
    return rom_read(s, bank, address);
}

void snes_write(snes_machine *s, uint32_t full, uint8_t data)
{
    unsigned bank = (full >> 16) & 255, address = full & 65535;
    size_t at;
    int dsp = dsp1_register(s, bank, address);
    if (dsp >= 0) {
        run_dsp1(s, s->dsp1_phase);
        snes_dsp1_write(&s->dsp1, dsp != 0, data);
    } else if (bank == 0x7e || bank == 0x7f)
        s->wram[((bank & 1) << 16) | address] = data;
    else if (system_bank(bank) && address < 8192)
        s->wram[address] = data;
    else if (chip_maps(s, bank, address))
        chip_write(s, bank, address, data);
    else if (system_bank(bank) && address < 0x6000)
        io_write(s, address, data);
    else if (sram_address(s, bank, address, &at))
        s->sram[at] = data;
}

static void set16(uint8_t *data, unsigned value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

static const uint8_t dma_offsets[8][4] = {
    {0,0,0,0},{0,1,0,1},{0,0,0,0},{0,0,1,1},
    {0,1,2,3},{0,1,0,1},{0,0,0,0},{0,0,1,1}
};

static void transfer(snes_machine *s, const uint8_t *d, uint32_t a, unsigned step)
{
    unsigned b = (uint8_t)(d[1] + dma_offsets[d[0] & 7][step & 3]);
    uint32_t bus = 0x2100 | b;
    unsigned addr = a & 65535, bank = a >> 16;
    bool system = system_bank(bank);
    bool ram = bank == 0x7e || bank == 0x7f || (system && addr < 8192);
    bool invalid_a = system && ((addr & 0xff00) == 0x2100 || addr == 0x420b ||
                                addr == 0x420c || (addr & 0xff80) == 0x4300);
    s->bus_address = a;
    if (ram && b == 0x80) return;
    if (d[0] & 128) {
        s->mdr = snes_read(s, bus);
        if (!invalid_a) snes_write(s, a, s->mdr);
    } else {
        s->mdr = invalid_a ? 0 : snes_read(s, a);
        snes_write(s, bus, s->mdr);
    }
}

static unsigned access_time(const snes_machine *s, uint32_t address)
{
    if (address & 0x408000)
        return (address & 0x800000) && s->memsel ? 6 : 8;
    unsigned low = address & 65535;
    if (low < 0x2000 || low >= 0x6000) return 8;
    if (low >= 0x4000 && low < 0x4200) return 12;
    return 6;
}

/* DMA runs on an eight-clock grid from power-on. dma_count is what the CPU waited, which
 * ends on a whole number of the CPU cycle it interrupted. */
static void dma_clocks(snes_machine *s, unsigned clocks)
{
    s->dma_count += clocks;
    advance(s, clocks);
}

static void dma_resume(snes_machine *s, unsigned cycle)
{
    dma_clocks(s, cycle - s->dma_count % cycle);
}

static unsigned hdma_read(snes_machine *s, uint8_t *d)
{
    unsigned addr = read16(d + 8);
    s->bus_address = ((unsigned)d[4] << 16) | addr;
    dma_clocks(s, 8);
    s->mdr = snes_read(s, s->bus_address);
    set16(d + 8, addr + 1);
    return s->mdr;
}

static void hdma_reload(snes_machine *s, unsigned ch)
{
    uint8_t *d = s->dma[ch];
    d[10] = (uint8_t)hdma_read(s, d);
    s->hdma_transfer[ch] = d[10] != 0;
    if (!d[10]) s->hdma_live &= (uint8_t)~(1u << ch);
    if (d[0] & 64) {
        unsigned value = hdma_read(s, d) << 8;
        /* the last channel to finish skips the second byte */
        if (d[10] || ((s->hdma_live & s->hdma_enable) >> ch))
            value = value >> 8 | hdma_read(s, d) << 8;
        set16(d + 5, value);
    }
}

static void hdma_init(snes_machine *s)
{
    dma_clocks(s, 8);
    for (unsigned ch = 0; ch < 8; ++ch) {
        if (!(s->hdma_enable & (1u << ch))) continue;
        set16(s->dma[ch] + 8, read16(s->dma[ch] + 2));
        hdma_reload(s, ch);
    }
}

static void hdma_line(snes_machine *s)
{
    static const unsigned lengths[8] = {1,2,2,4,4,4,2,4};
    dma_clocks(s, 8);
    for (unsigned ch = 0; ch < 8; ++ch) {
        if (!(s->hdma_live & s->hdma_enable & (1u << ch))) continue;
        uint8_t *d = s->dma[ch];
        if (s->hdma_transfer[ch]) {
            uint8_t *pointer = d + (d[0] & 64 ? 5 : 8);
            unsigned bank = (unsigned)d[d[0] & 64 ? 7 : 4] << 16;
            for (unsigned i = 0; i < lengths[d[0] & 7]; ++i) {
                unsigned addr = read16(pointer);
                dma_clocks(s, 8);
                transfer(s, d, bank | addr, i);
                set16(pointer, addr + 1);
            }
        }
    }
    for (unsigned ch = 0; ch < 8; ++ch) {
        if (!(s->hdma_live & s->hdma_enable & (1u << ch))) continue;
        uint8_t *d = s->dma[ch];
        --d[10];
        s->hdma_transfer[ch] = (d[10] & 128) != 0;
        if (!(d[10] & 127)) {
            hdma_reload(s, ch);
        } else {  /* the next count is read, and dropped */
            s->bus_address = ((unsigned)d[4] << 16) | read16(d + 8);
            dma_clocks(s, 8);
            s->mdr = snes_read(s, s->bus_address);
        }
    }
}

static bool hdma_due(const snes_machine *s, unsigned age)
{
    return s->hdma_pending && s->clocks - s->hdma_raised >= age;
}

static void hdma_run(snes_machine *s)
{
    unsigned kind = s->hdma_pending;
    s->hdma_pending = HDMA_NONE;
    if (!s->hdma_enable) return;
    dma_clocks(s, 8 - (s->clocks & 7));
    /* HDMA stops a DMA on its channel, for good */
    unsigned stopped = s->dma_enable & s->hdma_enable & (kind == HDMA_INIT ? 255 : s->hdma_live);
    if (stopped & (0u - s->dma_enable)) s->dma_remaining = 0;  /* the lowest channel is the one running */
    s->dma_enable &= (uint8_t)~stopped;
    if (kind == HDMA_INIT) hdma_init(s);
    else hdma_line(s);
}

/* Before a CPU cycle. The CPU finishes one more cycle after it sees the request. */
static void hdma_poll(snes_machine *s, unsigned cycle)
{
    if (!hdma_due(s, 1)) return;
    if (!s->hdma_seen) {
        s->hdma_seen = true;
        return;
    }
    s->hdma_seen = false;
    s->dma_count = 0;
    hdma_run(s);
    if (s->dma_count) dma_resume(s, cycle);
}

/* One byte, so that a frame can end inside a long DMA.
 * shortcut: the console runs one more CPU cycle before a DMA starts; here it follows the DMA,
 * whose clocks are the same. Exact order needs a 65816 core that can pause in an instruction. */
static void dma_step(snes_machine *s)
{
    unsigned cycle = s->cpu.waiting || s->cpu.stopped ? 6 :
        access_time(s, (uint32_t)s->cpu.pbr << 16 | s->cpu.pc);
    if (!s->dma_active) {
        s->dma_active = true;
        if (hdma_due(s, 1)) hdma_run(s);
        s->dma_count = 0;
        dma_clocks(s, 8 - ((s->clocks + (s->dma_seen ? 0 : cycle)) & 7) + 8);
        if (hdma_due(s, 1)) hdma_run(s);
    }
    if (s->dma_enable) {
        unsigned ch = 0;
        while (!(s->dma_enable & (1u << ch))) ++ch;
        uint8_t *d = s->dma[ch];
        if (!s->dma_remaining) {
            s->dma_remaining = read16(d + 5);
            if (!s->dma_remaining) s->dma_remaining = 65536;
            s->dma_index = 0;
            dma_clocks(s, 8);
        }
        if (hdma_due(s, 16)) hdma_run(s);
        if (s->dma_enable & (1u << ch)) {
            unsigned address = read16(d + 2);
            dma_clocks(s, 8);
            transfer(s, d, ((unsigned)d[4] << 16) | address, s->dma_index++);
            unsigned adjust = d[0] & 8 ? 0 : d[0] & 16 ? 65535u : 1u;
            set16(d + 2, address + adjust);
            set16(d + 5, --s->dma_remaining);
            if (!s->dma_remaining) s->dma_enable &= (uint8_t)~(1u << ch);
        }
    }
    if (!s->dma_enable) {
        /* The CPU goes on with its next instruction, or that one's second cycle: idle at an
         * interrupt or without an operand. */
        unsigned address, mode;
        uint8_t opcode;
        if (!s->dma_seen && (s->cpu.irq_latched || s->cpu.nmi_latched ||
                (snes_trace_opcode(s, &address, &mode, &opcode) &&
                 ((opcode & 15) == 8 || (opcode & 15) == 10 || (opcode & 15) == 11 ||
                  opcode == 0x40 || opcode == 0x60))))
            cycle = 6;
        dma_resume(s, cycle);
        s->dma_active = false;
    }
}

static uint8_t cpu_cycle(void *context, cpu65816_cycle kind, uint32_t address, uint8_t data)
{
    snes_machine *s = context;
    bool idle = kind == CPU65816_IDLE || kind == CPU65816_LOCK_IDLE ||
                kind == CPU65816_DUMMY_WRITE || kind == CPU65816_HALT;
    s->dma_seen = s->dma_enable != 0;  /* a 16-bit write to $420B: its second cycle */
    if (s->hdma_pending) hdma_poll(s, idle ? 6 : access_time(s, address));
    switch (kind) {
    case CPU65816_IDLE: case CPU65816_LOCK_IDLE: case CPU65816_DUMMY_WRITE: case CPU65816_HALT:
        advance(s, 6);
        break;
    case CPU65816_WRITE: case CPU65816_LOCK_WRITE:
        s->bus_address = address;
        advance(s, access_time(s, address));
        snes_write(s, address, data);
        s->mdr = data;
        break;
    default: {
        /* The CPU takes the data four clocks before the cycle ends; only a register can tell. */
        unsigned low = address & 65535;
        unsigned hold = !(address & 0x400000) && low >= 0x2000 && low < 0x6000 ? 4 : 0;
        s->bus_address = address;
        advance(s, access_time(s, address) - hold);
        /* Ordinary cartridge instruction fetches bypass the I/O and SRAM decoders. */
        unsigned bank = address >> 16;
        uint8_t value;
        if (low >= 0x8000 && s->plain_rom && bank != 0x7e && bank != 0x7f)
            value = rom_read(s, bank, low);
        else value = snes_read(s, address);
        if (hold) advance(s, hold);
        s->mdr = value;
        break;
    }
    }
    return s->mdr;
}

snes_cart_result snes_power_cart(snes_machine *s, const uint8_t *rom, size_t size,
                                 const uint8_t *dsp1, const uint8_t *dsp1b)
{
    bool high;
    const uint8_t *h = snes_cart_header(&rom, &size, &high);
    if (!h) return SNES_CART_UNSUPPORTED;
    const uint8_t *firmware = NULL;
    bool sa1 = !high && snes_cart_sa1(h), superfx = !high && snes_cart_superfx(h);
    bool cx4 = !high && snes_cart_cx4(h), sdd1 = !high && snes_cart_sdd1(h);
    if (h[22] > 2 && !sa1 && !superfx && !cx4 && !sdd1) {
        /* NEC boards share the type byte. Use the internal title to distinguish these cartridges. */
        if ((h[22] != 3 && h[22] != 5) || !memcmp(h, "DUNGEON MASTER", 14) ||
            !memcmp(h, "SD\xb6\xde\xdd\xc0\xde\xd1GX", 10) ||
            !memcmp(h, "TOP GEAR 3000", 13) || !memcmp(h, "PLANETS CHAMP TG3000", 20))
            return SNES_CART_UNSUPPORTED;
        bool original = !memcmp(h, "PILOTWINGS", 10);
        firmware = original ? dsp1 : dsp1b;
        if (!firmware) return original ? SNES_CART_NEEDS_DSP1 : SNES_CART_NEEDS_DSP1B;
    }

    memset(s, 0, sizeof(*s));
    s->rom = rom;
    s->rom_size = size;
    s->hirom = high;
    s->pal = h[25] >= 2 && h[25] <= 12;
    unsigned parts = h[22] & 15;
    s->battery = parts == 2 || parts == 5 || h[22] == 0x1a;
    s->has_sa1 = sa1;
    if (sa1) snes_sa1_power(s);
    s->has_dsp1 = firmware != NULL;
    if (firmware) snes_dsp1_power(&s->dsp1, firmware);
    if (h[24] && h[24] <= 7) s->sram_size = (size_t)1024 << h[24];
    s->has_superfx = superfx;
    if (superfx) {
        /* Its RAM's size is in the longer header. Cartridges without one have the first chip and 32 KB. */
        bool longer = h[26] == 0x33;
        unsigned size_code = longer ? h[-3] & 15 : 0;
        s->sram_size = (size_t)1024 << (size_code < 5 ? 5 : size_code > 7 ? 7 : size_code);
        s->superfx_oscillator = longer;
        snes_superfx_power(s);
    }
    s->has_cx4 = cx4;
    if (cx4) snes_cx4_power(s);
    s->has_sdd1 = sdd1;
    if (sdd1) snes_sdd1_power(s);
    s->plain_rom = !firmware && !sa1 && !superfx && !cx4 && !sdd1;
    memset(s->sram, 255, sizeof s->sram);  /* unsaved RAM: zeros pass for a save in some games */
    /* This game reads RAM it never set, and freezes on some values, on a console too. */
    if (superfx && !memcmp(h, "DIRT RACER ", 11)) memset(s->wram, 255, sizeof s->wram);
    s->ppu.reg[0] = 128;
    s->ppu.width = 256;
    s->ppu.height = 224;
    s->wrio = 255;
    s->hdma_live = 255;
    s->joy_step = 33;
    s->htimer = s->vtimer = 511;
    memset(s->dma, 255, sizeof(s->dma));
    snes_apu_power(&s->apu, snes_apu_ipl);
    s->cpu.wrap_indirect_x = true;
    advance(s, 140);  /* the reset sequence, before the cycles cpu65816_reset runs */
    cpu65816_reset(&s->cpu, cpu_cycle, s);
    sync_devices(s);
    return SNES_CART_OK;
}

bool snes_power(snes_machine *s, const uint8_t *rom, size_t size)
{
    return snes_power_cart(s, rom, size, NULL, NULL) == SNES_CART_OK;
}

/* WAI repeats six-clock idle cycles. Stop at the first cycle that can
 * see an interrupt, HDMA, refresh or a line boundary. SA-1, Super FX and
 * Cx4 can signal the CPU at any point, so keep its normal bus polling. */
static bool wait_cycles(snes_machine *s)
{
    if (s->cpu.nmi_edge || s->cpu.irq || s->cpu.irq_latched || s->hdma_pending ||
        s->has_sa1 || s->has_superfx || s->has_cx4)
        return false;
    unsigned refresh = s->refresh_early ? 534 : 538;
    unsigned end = s->clock < refresh ? refresh : s->clock < 1104 ? 1104 : line_length(s);
    if (s->clock < 20 && !s->line) return false;  /* HDMA initialization */
    if (s->clock < 6 && s->line == vblank_line(s)) return false;
    if (s->nmitimen & 0x30) {
        unsigned irq = irq_clock(s) + 4;
        if (s->clock < irq && irq < end) end = irq;
    }
    if (end <= s->clock + 6) return false;
    s->dma_seen = false;
    advance(s, (end - s->clock) / 6 * 6);
    return true;
}

static void step(snes_machine *s)
{
    if (s->dma_enable) dma_step(s);
    else cpu65816_step(&s->cpu, cpu_cycle, s);
}

void snes_step(snes_machine *s)
{
    step(s);
    sync_devices(s);
}

void snes_frame(snes_machine *s)
{
    unsigned frame = s->frames;
    while (s->frames == frame) {
        if (s->cpu.waiting && !s->dma_enable && wait_cycles(s)) continue;
        step(s);
    }
    sync_devices(s);
}

void snes_frame_audio(snes_machine *s, snes_audio_sample emit, void *context)
{
    s->audio_emit = emit;
    s->audio_context = context;
    snes_frame(s);
    s->audio_emit = NULL;
    s->audio_context = NULL;
}

uint64_t snes_rom_hash(const snes_machine *s)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < s->rom_size; ++i)
        hash = (hash ^ s->rom[i]) * UINT64_C(1099511628211);
    return hash;
}

bool snes_recompiled_matches(const snes_machine *s, const snes_recompiled *code)
{
    return code && code->rom_size == s->rom_size && code->hirom == s->hirom &&
        code->rom_hash == snes_rom_hash(s);
}

bool snes_trace_opcode(const snes_machine *s, unsigned *address, unsigned *mode, uint8_t *opcode)
{
    const cpu65816_state *cpu = &s->cpu;
    if (s->dma_enable || cpu->waiting || cpu->stopped || cpu->irq_latched || cpu->nmi_latched)
        return false;
    unsigned bank = cpu->pbr, pc = cpu->pc;
    if (dsp1_register(s, bank, pc) >= 0) return false;
    if (chip_maps(s, bank, pc) && system_bank(bank) && pc < 0x6000 && !(s->has_sa1 && pc >= 0x3000))
        return false;  /* the chip's registers */
    size_t at;
    /* RAM code too (routines a game copies there): a compiled entry checks the opcode it
     * fetches and reads its operands live, so code changed since the trace stays correct. */
    if (bank == 0x7e || bank == 0x7f)
        *opcode = s->wram[((bank & 1u) << 16) | pc];
    else if (system_bank(bank) && pc < 0x2000)
        *opcode = s->wram[pc];
    else if (chip_maps(s, bank, pc))
        *opcode = snes_read((snes_machine *)s, (bank << 16) | pc);
    else if (sram_address(s, bank, pc, &at))
        *opcode = s->sram[at];
    else if (system_bank(bank) && pc < 0x8000)
        return false;  /* I/O registers and open bus: reading them has effects */
    else {
        at = s->hirom ? ((bank & 63u) << 16) | pc : ((bank & 127u) << 15) | (pc & 32767);
        *opcode = s->rom[snes_mirror(at, s->rom_size)];
    }
    *address = (bank << 16) | pc;
    *mode = snes_cpu_mode(cpu);
    return true;
}

typedef struct {
    snes_machine *machine;
    unsigned frame;
} frame_execution;

static uint8_t frame_bus(void *context, cpu65816_cycle kind, uint32_t address, uint8_t data)
{
    frame_execution *run = context;
    return cpu_cycle(run->machine, kind, address, data);
}

static bool frame_proceeds(void *context)
{
    const frame_execution *run = context;
    return run->machine->frames == run->frame && !run->machine->dma_enable;
}

void snes_frame_recompiled(snes_machine *s, const snes_recompiled *code)
{
    frame_execution run = {s, s->frames};
    while (s->frames == run.frame) {
        if (s->cpu.waiting && !s->dma_enable && wait_cycles(s)) continue;
        if (s->dma_enable || !code->run(&s->cpu, frame_bus, &run, frame_proceeds))
            step(s);
    }
    sync_devices(s);
}

typedef struct {
    uint32_t address;
    cpu65816_cycle kind;
    uint8_t data, result;
} bus_event;

typedef struct {
    snes_machine *machine;
    bus_event events[32];
    unsigned count;
} bus_trace;

static uint8_t trace_bus(void *context, cpu65816_cycle kind, uint32_t address, uint8_t data)
{
    bus_trace *trace = context;
    uint8_t result = cpu_cycle(trace->machine, kind, address, data);
    if (trace->count < sizeof(trace->events) / sizeof(*trace->events))
        trace->events[trace->count] = (bus_event){address, kind, data, result};
    ++trace->count;
    return result;
}

static bool same_trace(const bus_trace *a, const bus_trace *b)
{
    if (a->count != b->count || a->count > sizeof(a->events) / sizeof(*a->events))
        return false;
    for (unsigned i = 0; i < a->count; ++i) {
        bus_event x = a->events[i], y = b->events[i];
        if (x.address != y.address || x.kind != y.kind || x.data != y.data || x.result != y.result)
            return false;
    }
    return true;
}

bool snes_diff_frame(snes_machine *reference, snes_machine *candidate,
                     const snes_recompiled *code, uint32_t *failure_pc, uint64_t *compiled,
                     uint64_t *interpreted)
{
    unsigned frame = reference->frames;
    bus_trace a = {.machine = reference}, b = {.machine = candidate};
    while (reference->frames == frame) {
        *failure_pc = ((uint32_t)reference->cpu.pbr << 16) | reference->cpu.pc;
        if (reference->dma_enable != candidate->dma_enable) return false;
        if (reference->dma_enable) {
            dma_step(reference);
            dma_step(candidate);
        } else {
            a.count = b.count = 0;
            cpu65816_step(&reference->cpu, trace_bus, &a);
            if (code->run(&candidate->cpu, trace_bus, &b, NULL)) ++*compiled;
            else {
                /* WAI/STP cycles and interrupt entries are not instructions */
                const cpu65816_state *c = &candidate->cpu;
                if (!c->waiting && !c->stopped && !c->irq_latched && !c->nmi_latched) ++*interpreted;
                cpu65816_step(&candidate->cpu, trace_bus, &b);
            }
            if (!same_trace(&a, &b) || memcmp(&reference->cpu, &candidate->cpu, sizeof(reference->cpu)))
                return false;
        }
        if (reference->frames != candidate->frames) return false;
    }
    sync_devices(reference);
    sync_devices(candidate);
    return memcmp(reference, candidate, sizeof(*reference)) == 0;
}
