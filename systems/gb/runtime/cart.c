#include "cart.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gb_cart_load(GbCart *c, const uint8_t *d, size_t size, char *err, size_t errlen) {
    memset(c, 0, sizeof *c);
    if (size < 0x8000 || size > 0x800000) return snprintf(err, errlen, "not a Game Boy ROM (%zu bytes)", size), -1;
    static const struct { uint8_t type, mbc, battery, rtc; } TYPES[] = {
        {0x00, MBC_NONE, 0, 0}, {0x08, MBC_NONE, 0, 0}, {0x09, MBC_NONE, 1, 0},
        {0x01, MBC_1, 0, 0}, {0x02, MBC_1, 0, 0}, {0x03, MBC_1, 1, 0},
        {0x05, MBC_2, 0, 0}, {0x06, MBC_2, 1, 0},
        {0x0F, MBC_3, 1, 1}, {0x10, MBC_3, 1, 1}, {0x11, MBC_3, 0, 0}, {0x12, MBC_3, 0, 0}, {0x13, MBC_3, 1, 0},
        {0x19, MBC_5, 0, 0}, {0x1A, MBC_5, 0, 0}, {0x1B, MBC_5, 1, 0},
        {0x1C, MBC_5, 0, 0}, {0x1D, MBC_5, 0, 0}, {0x1E, MBC_5, 1, 0},  /* rumble: the motor is ignored */
        {0x20, MBC_6, 1, 0}, {0x22, MBC_7, 1, 0}, {0xFC, MBC_CAMERA, 1, 0}, {0xFD, MBC_TAMA5, 1, 1}, {0xFE, MBC_HUC3, 1, 1}, {0xFF, MBC_HUC1, 1, 0},
    };
    uint8_t type = d[0x147];
    int k = -1;
    for (size_t i = 0; i < sizeof TYPES / sizeof *TYPES; i++)
        if (TYPES[i].type == type) k = (int)i;
    if (k < 0) return snprintf(err, errlen, "cartridge type $%02X not supported yet", type), -1;
    /* the ROM size from the header, but never more than the file */
    uint32_t rom = d[0x148] <= 8 ? 0x8000u << d[0x148] : 0;
    while (rom > size) rom >>= 1;
    if (!rom) rom = 0x8000;
    static const uint32_t RAM[] = {0, 0x800, 0x2000, 0x8000, 0x20000, 0x10000};
    c->mbc = TYPES[k].mbc;
    c->rom = malloc(rom + (c->mbc == MBC_6 ? GB_MBC6_STATE_SIZE : 0));
    if (!c->rom) return snprintf(err, errlen, "out of memory"), -1;
    memcpy(c->rom, d, rom);
    c->rom_size = rom;
    c->type = type;
    c->battery = TYPES[k].battery, c->has_rtc = TYPES[k].rtc;
    c->ram_size = c->mbc == MBC_2 ? 0x200 : d[0x149] < 6 ? RAM[d[0x149]] : 0;
    /* a type with RAM but size 0 in the header (some test ROMs): 8 KB */
    static const uint8_t WITH_RAM[] = {0x02, 0x03, 0x08, 0x09, 0x10, 0x12, 0x13, 0x1A, 0x1B, 0x1D, 0x1E};
    if (!c->ram_size && memchr(WITH_RAM, type, sizeof WITH_RAM)) c->ram_size = 0x2000;
    if (c->mbc == MBC_6) {
        c->ram_size = 0x8000;
        memset(gb_mbc6_flash(c), 0xFF, GB_MBC6_STATE_SIZE);
        gb_mbc6_flash(c)[GB_MBC6_NV_SIZE - 1] = 0;
    }
    if (c->mbc == MBC_7) {
        c->ram_size = 256;
        eeprom_init(&c->eeprom, 0);
        c->tilt_x = c->tilt_y = 0x8000;
    }
    memset(c->ram, 0xFF, c->ram_size);  /* blank battery RAM reads $FF (as SameBoy; a new cartridge's save check sees no save) */
    if (c->mbc == MBC_HUC1 || c->mbc == MBC_HUC3) c->ram_on = 1;
    if (c->mbc == MBC_TAMA5) c->ram_size = 32, c->tama5.page[1][0xA] = 1;  /* 32 bytes in the MCU; the clock counts 24 hours */
    c->rom_bank = 1;
    /* MBC1 multicart: 8 Mbit, and bank $10 (at $40000) has a header with the logo too */
    c->multicart = c->mbc == MBC_1 && rom == 0x100000 && !memcmp(d + 0x104, d + 0x40104, 0x30);
    memcpy(c->title, d + 0x134, 16);
    for (int i = 0; i < 16; i++)
        if ((unsigned char)c->title[i] < 0x20 || (unsigned char)c->title[i] > 0x7E) c->title[i] = 0;
    return 0;
}

void gb_cart_free(GbCart *c) {
    free(c->rom);
    c->rom = NULL;
}

/* The ROM bank seen at $0000-$3FFF (zero = 0) and at $4000-$7FFF (high = 1). */
static uint32_t rom_bank(const GbCart *c, int high) {
    uint32_t b;
    switch (c->mbc) {
    case MBC_1: {  /* a 0 in the 5-bit register reads as 1; mode 1 also banks $0000 */
        uint32_t low = c->rom_bank & 0x1F ? c->rom_bank & 0x1F : 1, sh = c->multicart ? 4 : 5;
        if (c->multicart) low &= 0x0F;  /* the 0 -> 1 rule sees all five bits */
        b = high ? (uint32_t)c->bank2 << sh | low : c->mode ? (uint32_t)c->bank2 << sh : 0;
        break;
    }
    case MBC_2: case MBC_3: b = high ? (c->rom_bank ? c->rom_bank : 1) : 0; break;
    case MBC_5: case MBC_7: case MBC_HUC1: case MBC_HUC3: case MBC_CAMERA: case MBC_TAMA5: b = high ? c->rom_bank : 0; break;
    default: b = (uint32_t)high;
    }
    return b & (c->rom_size / 0x4000 - 1);
}

uint32_t gb_cart_bank(const GbCart *c, uint16_t a) { return rom_bank(c, a >= 0x4000); }

/* Hardware readings in CasualPokePlayer's rtc-invalid-banks-test:
 * the MBC3 RTC cartridge only decodes the selector's low nibble. */
static uint8_t mbc3_rtc_bank(const GbCart *c) { return c->bank2 & 0x0F; }

static int ram_offset(const GbCart *c, uint16_t a) {  /* -1: no RAM there */
    if ((!c->ram_on && c->mbc != MBC_CAMERA) || !c->ram_size) return -1;  /* the camera reads RAM disabled */
    if (c->mbc == MBC_6) return (c->mbc6.ram[(a >> 12) & 1] & 7) * 0x1000 + (a & 0xFFF);
    uint32_t bank = c->mbc == MBC_1 ? (c->mode ? c->bank2 : 0) : c->bank2;
    if (c->mbc == MBC_3 && !c->has_rtc && bank >= 8) return -1;
    if (c->mbc == MBC_3 && c->has_rtc) {
        bank = mbc3_rtc_bank(c);
        /* shortcut: unselected banks read $FF until we model cartridge open bus. */
        if (bank >= 4 && c->ram_size <= 0x8000) return -1;
    }
    return (int)((bank * 0x2000 + (a & 0x1FFF)) % c->ram_size);
}

static uint64_t mbc7_us(const GbCart *c) {
    return c->mbc7_cycles * 15625 / 16384;  /* 1,048,576 M-cycles per second */
}

static uint8_t mbc7_read(const GbCart *c, uint16_t a) {
    if (!c->ram_on || !c->bank2 || a >= 0xB000) return 0xFF;
    switch (a >> 4 & 15) {
    case 2: return (uint8_t)c->tilt_x;
    case 3: return (uint8_t)(c->tilt_x >> 8);
    case 4: return (uint8_t)c->tilt_y;
    case 5: return (uint8_t)(c->tilt_y >> 8);
    case 6: return 0;
    case 8:
        return (uint8_t)(c->eeprom.cs << 7 | c->eeprom.clk << 6 | c->eeprom.di << 1 |
                         eeprom_do(&c->eeprom, mbc7_us(c)));
    default: return 0xFF;
    }
}

static void mbc7_write(GbCart *c, uint16_t a, uint8_t v) {
    if (!c->ram_on || !c->bank2 || a >= 0xB000) return;
    switch (a >> 4 & 15) {
    case 0:
        if (v == 0x55) {
            c->tilt_ready = 1;
            c->tilt_x = c->tilt_y = 0x8000;
        }
        break;
    case 1:
        if (v == 0xAA && c->tilt_ready) {
            c->tilt_ready = 0;
            c->tilt_x = (uint16_t)(0x81D0 + 0x70 * c->tilt_dx);
            c->tilt_y = (uint16_t)(0x81D0 + 0x70 * c->tilt_dy);
        }
        break;
    case 8: eeprom93lc56_write(&c->eeprom, c->ram, v, mbc7_us(c)); break;
    }
}

static unsigned huc3_nibble(const GbCart *c, unsigned addr) {
    return c->huc3.nvram[addr >> 1] >> ((addr & 1) * 4) & 15;
}

static void huc3_put(GbCart *c, unsigned addr, unsigned v) {
    unsigned shift = (addr & 1) * 4;
    uint8_t *byte = &c->huc3.nvram[addr >> 1];
    *byte = (uint8_t)((*byte & ~(15u << shift)) | (v & 15) << shift);
}

static void huc3_exec(GbCart *c) {
    unsigned cmd = c->huc3.command >> 4, arg = c->huc3.command & 15;
    switch (cmd) {
    case 1: c->huc3.command = (uint8_t)(0x10 | huc3_nibble(c, c->huc3.addr++)); break;
    case 3: huc3_put(c, c->huc3.addr++, arg); break;
    case 4: c->huc3.addr = (uint8_t)((c->huc3.addr & 0xF0) | arg); break;
    case 5: c->huc3.addr = (uint8_t)((c->huc3.addr & 0x0F) | arg << 4); break;
    case 6:
        if (arg == 0) {
            unsigned minutes = c->rtc[2] * 60u + c->rtc[1];
            unsigned days = c->rtc[3] | (c->rtc[4] & 15) << 8;
            for (unsigned i = 0; i < 3; i++) {
                huc3_put(c, i, minutes >> (4 * i));
                huc3_put(c, i + 3, days >> (4 * i));
            }
        } else if (arg == 1) {
            unsigned minutes = (huc3_nibble(c, 0) | huc3_nibble(c, 1) << 4 | huc3_nibble(c, 2) << 8) % 1440;
            c->rtc[0] = 0;
            c->rtc[1] = (uint8_t)(minutes % 60);
            c->rtc[2] = (uint8_t)(minutes / 60);
            c->rtc[3] = (uint8_t)(huc3_nibble(c, 3) | huc3_nibble(c, 4) << 4);
            c->rtc[4] = (uint8_t)huc3_nibble(c, 5);
            c->rtc_cycles = 0;
        } else if (arg == 2) {
            c->huc3.command = 0x61;
        }
        break;
    }
}

/* ---- Pocket Camera, after SameBoy Core/camera.c and memory.c (MIT, Lior
 * Halphon): the sensor registers, a shot's length, and the picture made
 * from a stand-in sensor image (camera_sensor) with the gain, exposure, edge enhancement and the
 * 4x4 dithering thresholds. The shot lands in RAM bank 0 at $A100-$AEFF
 * (16 x 14 tiles) when it ends; until then RAM reads 0 and ignores writes. */
/* The stand-in sensor: a diagonal gradient, dark at the top left
 * (tools/reference/gb_sameboy.c gives SameBoy the same one). */
static long camera_sensor(int x, int y) { return (x * 255 / 127 + y * 255 / 111) / 2; }

static long camera_pixel(const GbCart *c, int x, int y) {
    static const double GAIN[32] = {
        0.8809390, 0.9149149, 0.9457498, 0.9739758, 1.0000000, 1.0241412, 1.0466537, 1.0677433,
        1.0875793, 1.1240310, 1.1568911, 1.1868043, 1.2142561, 1.2396208, 1.2743837, 1.3157323,
        1.3525190, 1.3856512, 1.4157897, 1.4434309, 1.4689574, 1.4926697, 1.5148087, 1.5355703,
        1.5551159, 1.5735801, 1.5910762, 1.6077008, 1.6235366, 1.6386550, 1.6531183, 1.6669808};
    x = x == 128 ? 127 : x > 128 || x < 0 ? 0 : x;  /* edges as SameBoy clamps them */
    y = y == 112 ? 111 : y > 112 || y < 0 ? 0 : y;
    long v = camera_sensor(x, y);
    v = (long)(v * GAIN[c->cam_regs[1] & 0x1F]);
    return v * (c->cam_regs[2] << 8 | c->cam_regs[3]) / 0x1000;
}

static void camera_shoot(GbCart *c) {
    static const double EDGE[8] = {0.5, 0.75, 1, 1.25, 2, 3, 4, 5};
    double edge = EDGE[(c->cam_regs[4] >> 4) & 7];
    int enhance = (c->cam_regs[1] & 0xE0) == 0xE0;
    if (c->ram_size < 0xF00) return;
    for (int y = 0; y < 112; y++)
        for (int x = 0; x < 128; x++) {
            long v = camera_pixel(c, x, y);
            if (enhance)
                v += (long)(v * 4 * edge) - (long)(camera_pixel(c, x - 1, y) * edge) - (long)(camera_pixel(c, x + 1, y) * edge) -
                     (long)(camera_pixel(c, x, y - 1) * edge) - (long)(camera_pixel(c, x, y + 1) * edge);
            const uint8_t *t = &c->cam_regs[6 + ((x & 3) + (y & 3) * 4) * 3];
            int shade = v < t[0] ? 3 : v < t[1] ? 2 : v < t[2] ? 1 : 0;
            uint8_t *row = &c->ram[0x100 + (y >> 3) * 0x100 + (x >> 3) * 0x10 + (y & 7) * 2];
            uint8_t bit = (uint8_t)(0x80 >> (x & 7));
            row[0] = (uint8_t)((row[0] & ~bit) | (shade & 1 ? bit : 0));
            row[1] = (uint8_t)((row[1] & ~bit) | (shade & 2 ? bit : 0));
        }
}

static void camera_write(GbCart *c, unsigned r, uint8_t v) {
    if (r >= 0x36) return;
    if (r) { c->cam_regs[r] = v; return; }
    v &= 7;
    if ((v & 1) && !(c->cam_regs[0] & 1)) {
        unsigned exposure = (unsigned)c->cam_regs[2] << 8 | c->cam_regs[3];
        c->cam_countdown = (int32_t)(129792 + (c->cam_regs[1] & 0x80 ? 0 : 2048) + exposure * 64 + (c->cam_phase & 4));
    }
    if (c->cam_regs[0] & 1) v |= 1;  /* a shot can't be cancelled (as SameBoy) */
    c->cam_regs[0] = v;
}

void gb_cart_camera_tick(GbCart *c) {
    c->cam_phase = (uint8_t)(c->cam_phase + 4);
    if (!c->cam_countdown) return;
    c->cam_countdown -= 4;
    if (c->cam_countdown > 0) return;
    c->cam_countdown = 0;
    camera_shoot(c);
    c->cam_regs[0] &= (uint8_t)~1;
}

/* TAMA5: two ports at $A000 (a nibble of data) and $A001 (which register).
 * Registers 0-1: the ROM bank's low and high nibbles; 4-5 a byte to write;
 * 6-7 an address and what to do with it (bits 1-3 of 6): 0 write RAM, 1 read
 * RAM, 2 a clock command, 4 a clock page access. $A when read: ready ($F1);
 * $C-$D: the result's low and high nibbles. After mGBA's tama5.c (read, not
 * copied); the clock counts emulated seconds, not the host's. */
static uint8_t tama5_at(const GbCart *c) { return (uint8_t)((c->tama5.regs[6] << 4 & 0x10) | (c->tama5.regs[7] & 15)); }

static uint8_t tama5_read(const GbCart *c, uint16_t a) {
    if (a & 1) return 0xFF;
    unsigned reg = c->tama5.reg;
    if (reg != 0xC && reg != 0xD) return 0xF1;
    uint8_t v = 0xF0, at = tama5_at(c);
    const uint8_t *t = c->tama5.page[0];
    switch (c->tama5.regs[6] >> 1) {
    case 1: v = c->ram[at]; break;
    case 2: v = at == 6 ? (uint8_t)(t[3] << 4 | t[2]) : at == 7 ? (uint8_t)(t[5] << 4 | t[4]) : at; break;  /* minutes, hours */
    case 4: {
        if (reg == 0xD) break;
        unsigned i = c->tama5.regs[4];
        v = i <= 0xD ? t[i] : 0;  /* every page reads the time page, as mGBA */
        break;
    }
    }
    return (uint8_t)(0xF0 | (reg == 0xD ? v >> 4 : v));
}

static void tama5_pages_or(GbCart *c, uint8_t keep, uint8_t set) {
    for (int p = 0; p < 4; p++) c->tama5.page[p][0xD] = (uint8_t)((c->tama5.page[p][0xD] & keep) | set);
}

static void tama5_write(GbCart *c, uint16_t a, uint8_t v) {
    if (a & 1) { c->tama5.reg = v; return; }
    unsigned reg = c->tama5.reg;
    if (reg >= 8) return;
    uint8_t *r = c->tama5.regs;
    r[reg] = v & 0x0F;
    if (reg <= 1) { c->rom_bank = (uint16_t)(r[0] | r[1] << 4); return; }
    if (reg != 7) return;
    uint8_t at = tama5_at(c), out = (uint8_t)(r[5] << 4 | r[4]), *t = c->tama5.page[0];
    static const uint8_t MASK[2][16] = {  /* the bits each clock nibble keeps: time page, alarm page */
        {0xF, 0x7, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0xF, 0x1, 0xF, 0xF, 0, 0, 0},
        {0, 0, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0, 0x1, 0x3, 0, 0, 0, 0}};
    switch (r[6] >> 1) {
    case 0: c->ram[at] = out; break;
    case 2:
        switch (at) {
        case 0x00: c->tama5.stopped = 1, tama5_pages_or(c, 0x7, 0); break;
        case 0x01: c->tama5.stopped = 0, t[0] = t[1] = 0, c->rtc_cycles = 0, tama5_pages_or(c, 0xF, 0x8); break;
        case 0x04: t[2] = out & 0xF, t[3] = out >> 4; break;
        case 0x05: t[4] = out & 0xF, t[5] = out >> 4; break;
        case 0x10: tama5_pages_or(c, 0xB, 0); break;
        case 0x11: tama5_pages_or(c, 0xF, 0x4); break;
        }
        break;
    case 4: {
        unsigned i = r[4], page = r[7] >> 1;
        if (i >= 0xD || (r[7] & 1) || page >= 4) break;  /* pages 0, 2, 4, 6 (mGBA); others do nothing */
        c->tama5.page[page][i] = page < 2 ? (uint8_t)(r[5] & MASK[page][i]) : r[5];
        break;
    }
    }
}

/* The MX29F008TC command interface, after Pan Docs. Status reports completion
 * immediately; the cartridge bus does not stall the CPU for erase/program. */
enum { FLASH_ARRAY, FLASH_ID, FLASH_HIDDEN, FLASH_PROGRAM, FLASH_PROGRAM_HIDDEN, FLASH_STATUS };

static unsigned mbc6_offset(const GbCart *c, uint16_t a) {
    return (unsigned)(c->mbc6.rom[(a >> 13) & 1] & 0x7F) * 0x2000 + (a & 0x1FFF);
}

static uint8_t mbc6_read(const GbCart *c, uint16_t a) {
    if (a < 0x4000) return c->rom[a];
    unsigned window = (a >> 13) & 1, offset = mbc6_offset(c, a);
    if (!c->mbc6.flash[window])
        return c->mbc6.rom[window] & 0x80 ? 0xFF : c->rom[offset & (c->rom_size - 1)];
    if (!c->mbc6.enable) return 0xFF;
    const uint8_t *flash = gb_mbc6_flash(c);
    switch (c->mbc6.mode) {
    case FLASH_ID: return offset & 1 ? 0x81 : 0xC2;
    case FLASH_HIDDEN: return flash[GB_MBC6_FLASH_SIZE + (offset & 0xFF)];
    case FLASH_STATUS: return c->mbc6.status | (flash[GB_MBC6_NV_SIZE - 1] & 1) << 1;
    default: return flash[offset];
    }
}

static void mbc6_program(GbCart *c, unsigned offset, uint8_t v) {
    uint8_t *flash = gb_mbc6_flash(c), *buffer = flash + GB_MBC6_NV_SIZE;
    int hidden = c->mbc6.mode == FLASH_PROGRAM_HIDDEN;
    if (hidden) offset = GB_MBC6_FLASH_SIZE + (offset & 0xFF);
    if (!c->mbc6.count) {
        memset(buffer, 0xFF, 128);
        c->mbc6.page = offset & ~127u;
    }
    if (c->mbc6.count < 128 && offset == c->mbc6.page + c->mbc6.count) {
        buffer[offset & 127] = v;
        c->mbc6.count++;
        return;
    }
    int writable = hidden ? c->mbc6.writable : offset >= 0x20000 ||
                   (c->mbc6.writable && !(flash[GB_MBC6_NV_SIZE - 1] & 1));
    if (c->mbc6.count == 128 && offset == c->mbc6.page + 127 && writable) {
        for (unsigned i = 0; i < 128; i++) flash[c->mbc6.page + i] &= buffer[i];
        c->mbc6.status = 0x80;
    } else {
        c->mbc6.status = 0x90;
    }
    c->mbc6.mode = FLASH_STATUS;
}

static void mbc6_flash_write(GbCart *c, unsigned a, uint8_t v) {
    uint8_t *flash = gb_mbc6_flash(c), *protected = flash + GB_MBC6_NV_SIZE - 1;
    unsigned command_address = a & 0x7FFF;
    if ((c->mbc6.mode == FLASH_PROGRAM || c->mbc6.mode == FLASH_PROGRAM_HIDDEN) &&
        (c->mbc6.count < 128 || v != 0xF0)) {
        mbc6_program(c, a, v);
        return;
    }
    if (v == 0xF0) {
        c->mbc6.mode = FLASH_ARRAY;
        c->mbc6.phase = 0;
        return;
    }
    switch (c->mbc6.phase) {
    case 0: case 3: case 6: case 9:
        c->mbc6.phase = command_address == 0x5555 && v == 0xAA ? c->mbc6.phase + 1 : 0;
        break;
    case 1: case 4: case 7: case 10:
        c->mbc6.phase = command_address == 0x2AAA && v == 0x55 ? c->mbc6.phase + 1 : 0;
        break;
    case 2:
        c->mbc6.phase = 0;
        if (command_address != 0x5555) break;
        switch (v) {
        case 0x90: c->mbc6.mode = FLASH_ID; break;
        case 0xA0: c->mbc6.mode = FLASH_PROGRAM; c->mbc6.count = 0; break;
        case 0x80: c->mbc6.phase = 3; break;
        case 0x60: c->mbc6.phase = 6; break;
        case 0x77: c->mbc6.phase = 9; break;
        default: break;
        }
        break;
    case 5: {
        c->mbc6.phase = 0;
        unsigned first = c->mbc6.writable && !(*protected & 1) ? 0 : 0x20000;
        c->mbc6.mode = FLASH_STATUS;
        c->mbc6.status = 0x80;
        if (v == 0x10 && command_address == 0x5555)
            memset(flash + first, 0xFF, GB_MBC6_FLASH_SIZE - first);
        else if (v == 0x30 && a >= first)
            memset(flash + (a & ~0x1FFFFu), 0xFF, 0x20000);
        else c->mbc6.status = 0x90;
        break;
    }
    case 8:
        c->mbc6.phase = 0;
        if (command_address != 0x5555 || !c->mbc6.writable) break;
        c->mbc6.mode = FLASH_STATUS;
        c->mbc6.status = 0x80;
        switch (v) {
        case 0x04: memset(flash + GB_MBC6_FLASH_SIZE, 0xFF, 256); break;
        case 0x20: *protected = 1; break;
        case 0x40: *protected = 0; break;
        case 0xE0: c->mbc6.mode = FLASH_PROGRAM_HIDDEN; c->mbc6.count = 0; break;
        default: c->mbc6.status = 0x90; break;
        }
        break;
    case 11:
        c->mbc6.phase = 0;
        if (command_address == 0x5555 && v == 0x77) c->mbc6.mode = FLASH_HIDDEN;
        break;
    default: c->mbc6.phase = 0; break;
    }
}

static void mbc6_write(GbCart *c, uint16_t a, uint8_t v) {
    if (a < 0x1000) {
        switch (a >> 10) {
        case 0: c->ram_on = (v & 15) == 10; break;
        case 1: case 2: c->mbc6.ram[(a >> 10) - 1] = v & 7; break;
        case 3: c->mbc6.enable = v & 1; break;
        }
    } else if (a == 0x1000) {
        c->mbc6.writable = v & 1;
    } else if (a >= 0x2000 && a < 0x4000) {
        unsigned window = (a >> 12) & 1;
        if (a & 0x0800) c->mbc6.flash[window] = (v >> 3) & 1;
        else c->mbc6.rom[window] = v;
    } else if (a >= 0x4000 && a < 0x8000 &&
               c->mbc6.enable && c->mbc6.flash[(a >> 13) & 1]) {
        mbc6_flash_write(c, mbc6_offset(c, a), v);
    }
}

uint8_t gb_cart_read(const GbCart *c, uint16_t a) {
    if (a < 0x8000 && c->mbc == MBC_6) return mbc6_read(c, a);
    if (a < 0x8000) return c->rom[rom_bank(c, a >= 0x4000) * 0x4000 + (a & 0x3FFF)];
    if (c->mbc == MBC_CAMERA && c->cam_mapped) return (a & 0x7F) ? 0 : c->cam_regs[0];
    if (c->mbc == MBC_CAMERA && (c->cam_regs[0] & 1)) return 0;  /* RAM is the sensor's during a shot */
    if (c->mbc == MBC_7) return mbc7_read(c, a);
    if (c->mbc == MBC_2) return c->ram_on ? (uint8_t)(0xF0 | c->ram[a & 0x1FF]) : 0xFF;
    if (c->mbc == MBC_3 && c->has_rtc && mbc3_rtc_bank(c) >= 0x08) {
        uint8_t bank = mbc3_rtc_bank(c);
        static const uint8_t MASK[5] = {0x3F, 0x3F, 0x1F, 0xFF, 0xC1};
        return c->ram_on && bank <= 0x0C ? (uint8_t)(c->rtc_latched[bank - 8] & MASK[bank - 8]) : 0xFF;
    }
    if (c->mbc == MBC_TAMA5) return tama5_read(c, a);
    if (c->mbc == MBC_HUC1 && c->mode == 0x0E) return 0xC0;  /* no incoming IR */
    if (c->mbc == MBC_HUC3 && !c->ram_on) {
        switch (c->mode) {
        case 0x0C: return 0x80 | c->huc3.command;
        case 0x0D: return 0xFF;  /* MCU is ready */
        case 0x0E: return 0xFE;  /* no incoming IR */
        default: return 0xFF;
        }
    }
    int o = ram_offset(c, a);
    return o < 0 ? 0xFF : c->ram[o];
}

void gb_cart_write(GbCart *c, uint16_t a, uint8_t v) {
    if (a >= 0xA000) {
        if (c->mbc == MBC_CAMERA && c->cam_mapped) {
            camera_write(c, a & 0x7F, v);
        } else if (c->mbc == MBC_CAMERA && (!c->ram_on || (c->cam_regs[0] & 1))) {  /* RAM off or a shot running: ignored */
        } else if (c->mbc == MBC_7) {
            mbc7_write(c, a, v);
        } else if (c->mbc == MBC_2) {
            if (c->ram_on) c->ram[a & 0x1FF] = v & 0x0F;
        } else if (c->mbc == MBC_3 && c->has_rtc && mbc3_rtc_bank(c) >= 0x08) {
            uint8_t bank = mbc3_rtc_bank(c);
            if (c->ram_on && bank <= 0x0C) {
                c->rtc[bank - 8] = v;
                if (bank == 0x08) c->rtc_cycles = 0;  /* writing the seconds restarts the second */
            }
        } else if (c->mbc == MBC_TAMA5) {
            if (a < 0xC000) tama5_write(c, a, v);
        } else if (c->mbc == MBC_HUC3 && c->mode != 0x0A) {
            if (c->mode == 0x0B) c->huc3.command = v & 0x7F;
            else if (c->mode == 0x0D && !(v & 1)) huc3_exec(c);
        } else if (c->mbc != MBC_HUC1 || c->mode != 0x0E) {
            int o = ram_offset(c, a);
            if (o >= 0) c->ram[o] = v;
        }
        return;
    }
    switch (c->mbc) {
    case MBC_6: mbc6_write(c, a, v); break;
    case MBC_1:
        if (a < 0x2000) c->ram_on = (v & 0x0F) == 0x0A;
        else if (a < 0x4000) c->rom_bank = v & 0x1F;
        else if (a < 0x6000) c->bank2 = v & 3;
        else c->mode = v & 1;
        break;
    case MBC_2:  /* address bit 8 picks the register */
        if (a < 0x4000) {
            if (a & 0x100) c->rom_bank = v & 0x0F;
            else c->ram_on = (v & 0x0F) == 0x0A;
        }
        break;
    case MBC_3:
        if (a < 0x2000) c->ram_on = (v & 0x0F) == 0x0A;
        else if (a < 0x4000) c->rom_bank = v & 0x7F;
        else if (a < 0x6000) c->bank2 = v;
        else if (c->has_rtc) {
            /* SameBoy Core/memory.c (MIT): any write in this range latches the RTC. */
            memcpy(c->rtc_latched, c->rtc, sizeof c->rtc_latched);
        }
        break;
    case MBC_HUC1:
    case MBC_HUC3:
        if (a < 0x2000) {
            c->mode = v & 15;
            if (c->mbc == MBC_HUC3) c->ram_on = c->mode == 0 || c->mode == 0x0A;
        } else if (a < 0x4000) c->rom_bank = v & 0x7F;
        else if (a < 0x6000) c->bank2 = v & 3;
        break;
    case MBC_CAMERA:
        if (a < 0x2000) c->ram_on = (v & 0x0F) == 0x0A;
        else if (a < 0x4000) c->rom_bank = v & 0x3F;
        else if (a < 0x6000) c->bank2 = v & 0x0F, c->cam_mapped = (v & 0x10) != 0;
        break;
    case MBC_7:
        if (a < 0x2000) c->ram_on = (v & 0x0F) == 0x0A;
        else if (a < 0x4000) c->rom_bank = v & 0x7F;
        else if (a < 0x6000) c->bank2 = v == 0x40;
        break;
    case MBC_5:
        if (a < 0x2000) c->ram_on = (v & 0x0F) == 0x0A;
        else if (a < 0x3000) c->rom_bank = (uint16_t)((c->rom_bank & 0x100) | v);
        else if (a < 0x4000) c->rom_bank = (uint16_t)((c->rom_bank & 0xFF) | (v & 1) << 8);
        else if (a < 0x6000) c->bank2 = v & 0x0F;
        break;
    }
}

/* One second of the TAMA6 clock's time page: BCD nibbles, the hours in 24 or 12 (bit 1 of the
 * tens: PM) by the alarm page's $A, the year's leap phase in its $B (0: a leap year). */
static void tama5_second(GbCart *c) {
    uint8_t *t = c->tama5.page[0], *mode = c->tama5.page[1];
    if (++t[0] < 10) return;
    t[0] = 0;
    if (++t[1] < 6) return;
    t[1] = 0;
    if (++t[2] < 10) return;
    t[2] = 0;
    if (++t[3] < 6) return;
    t[3] = 0;
    int h24 = mode[0xA] & 1, pm = !h24 && (t[5] & 2);
    unsigned hour = t[4] + (h24 ? t[5] : t[5] & 1) * 10 + 1;
    if (h24 ? hour < 24 : hour < 12) {
        t[4] = (uint8_t)(hour % 10), t[5] = (uint8_t)(hour / 10 | (pm ? 2 : 0));
        return;
    }
    t[4] = t[5] = 0;
    if (!h24 && !pm) { t[5] = 2; return; }  /* noon */
    t[6] = (uint8_t)((t[6] + 1) % 7);
    static const uint8_t DAYS[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    unsigned day = t[7] + t[8] * 10 + 1, month = t[9] + t[10] * 10, year = t[11] + t[12] * 10;
    unsigned last = month >= 1 && month <= 12 ? DAYS[month] + (month == 2 && !(mode[0xB] & 3)) : 31;
    if (day > last) {
        day = 1;
        if (++month > 12) month = 1, year = (year + 1) % 100, mode[0xB] = (uint8_t)((mode[0xB] + 1) & 3);
    }
    t[7] = (uint8_t)(day % 10), t[8] = (uint8_t)(day / 10);
    t[9] = (uint8_t)(month % 10), t[10] = (uint8_t)(month / 10);
    t[11] = (uint8_t)(year % 10), t[12] = (uint8_t)(year / 10);
}

static void rtc_second(GbCart *c) {
    if (c->mbc == MBC_TAMA5) { tama5_second(c); return; }
    if (++c->rtc[0] != 60) return;
    c->rtc[0] = 0;
    if (++c->rtc[1] != 60) return;
    c->rtc[1] = 0;
    if (++c->rtc[2] != 24) return;
    c->rtc[2] = 0;
    if (c->mbc == MBC_HUC3) {
        if (++c->rtc[3] == 0) c->rtc[4] = (c->rtc[4] + 1) & 15;
        return;
    }
    unsigned day = (c->rtc[3] | (c->rtc[4] & 1) << 8) + 1;
    if (day == 512) day = 0, c->rtc[4] |= 0x80;  /* day counter carry */
    c->rtc[3] = (uint8_t)day;
    c->rtc[4] = (uint8_t)((c->rtc[4] & 0xFE) | (day >> 8));
}

void gb_cart_tick(GbCart *c) {
    if (c->mbc == MBC_7) c->mbc7_cycles++;
    if (!c->has_rtc || (c->mbc == MBC_TAMA5 ? c->tama5.stopped : c->rtc[4] & 0x40)) return;  /* no clock, or halted */
    if (++c->rtc_cycles < 1048576) return;          /* M-cycles per second */
    c->rtc_cycles = 0;
    rtc_second(c);
}

void gb_cart_rtc_advance(GbCart *c, uint64_t seconds) {
    if (c->mbc == MBC_TAMA5) {
        if (c->tama5.stopped) return;
        if (seconds > 366ull * 86400) seconds = 366ull * 86400;  /* shortcut: a year at most; past it the date is off */
        while (seconds--) tama5_second(c);
        return;
    }
    if (!c->has_rtc || (c->rtc[4] & 0x40)) return;
    if (c->mbc == MBC_HUC3) {
        seconds %= 4096ull * 86400;
        seconds += ((c->rtc[3] | (c->rtc[4] & 15) << 8) * 24ull + c->rtc[2]) * 3600 +
                   c->rtc[1] * 60ull + c->rtc[0];
        unsigned day = (unsigned)(seconds / 86400) & 4095;
        c->rtc[0] = (uint8_t)(seconds % 60);
        c->rtc[1] = (uint8_t)(seconds / 60 % 60);
        c->rtc[2] = (uint8_t)(seconds / 3600 % 24);
        c->rtc[3] = (uint8_t)day;
        c->rtc[4] = (uint8_t)(day >> 8);
        return;
    }
    if (seconds > 512ull * 86400) seconds = 512ull * 86400 + 1;  /* past the day counter: it carried */
    while (seconds--) rtc_second(c);
}
