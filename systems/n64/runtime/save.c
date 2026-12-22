/* The save chips (EEPROM, SRAM, FlashRAM) and the Controller Pak. How each
 * answers, and which game has which chip, follow ares (docs/sources.md):
 *
 * Copyright (c) 2004-2025 ares team, Near et al
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE. */
#include "save.h"

#include <string.h>

enum { MS = N64_CLOCK / 1000 };
enum { FLASH_ARRAY, FLASH_STATUS, FLASH_ID, FLASH_PAGE };        /* what a read of the chip gives */
enum { FLASH_PROGRAMS = 1, FLASH_ERASES = 2, FLASH_OK = 0x0c, FLASH_READY = 0x80 };  /* its status */

/* -- which chip ------------------------------------------------------- */

/* Games by the three letters of their ID (header 0x3b): a commercial game's
 * header does not say which chip it has. */
static const char EEPROM_4K[] =
    "CLB NAB NAD NAG NB6 NBC NBD NBH NBK NBM NBN NBV NCG NCH NCR NCT NCU NCX NDQ NDR NDU NDY NEA NER NF2 NFG NFH NFW "
    "NFX NFY NGE NGL NGU NGV NHA NHF NHP NIC NIJ NIR NJK NJM NK2 NKA NKI NKT NLB NLL NLR NMG NMI NML NMO NMR NMS NMU "
    "NMW NMZ NN6 NNA NOS NP2 NPG NPT NPW NPY NRA NRC NRS NS3 NS6 NSA NSC NSM NSN NSS NSU NSV NSW NT6 NTB NTC NTJ NTM "
    "NTN NTP NTR NTW NTX NVL NVY NWC NWQ NWR NWU NXO NYK";
static const char EEPROM_16K[] = "N3D NB7 NCW NCZ ND2 ND6 NDO NEP NEV NFU NGC NGT NIM NM8 NMV NMX NNB NPD NPP NR7 NRZ NUB NYS";
static const char SRAM[] = "CFZ CPS CZL NA2 NAL NB5 NFZ NG6 NGP NHY NIB NJ5 NJG NKG NMF NOB NP4 NP6 NPA NPE NPM NPS NRE NRI "
    "NS4 NSI NT3 NTE NUM NUT NVB NVP NW2 NWL NWX NYW NZL";
static const char FLASH[] = "CP2 NCV NDA NDP NKJ NMQ NP3 NPO NRH NSQ NT9 NW4";
static const char FLASH_WORDS[] = "NAF NCC NCK NJF NM6 NPF NPN NZS";  /* the first chip, addressed in 16-bit words */

static void chip(N64 *n, int type, uint32_t size)
{
    n->save_type = type;
    n->save_size = size;
}

void save_detect(N64 *n)
{
    memset(n->save, 0xff, sizeof n->save);
    chip(n, SAVE_NONE, 0);
    char id[4] = {(char)n->rom[0x3b], (char)n->rom[0x3c], (char)n->rom[0x3d], 0};
    bool japan = n->rom[0x3e] == 'J';
    if (id[1] == 'E' && id[2] == 'D') {                          /* homebrew's header says it (libdragon, EverDrive) */
        static const uint32_t size[7] = {0, 512, 2048, 0x8000, 0x18000, N64_SAVE, N64_SAVE};
        unsigned kind = n->rom[0x3f] >> 4;
        if (kind && kind < 7) chip(n, kind < 3 ? SAVE_EEPROM : kind == 5 ? SAVE_FLASH : SAVE_SRAM, size[kind]);
    } else if (strlen(id) != 3 || strchr(id, ' ')) {
        /* no ID */
    } else if (japan && (!strcmp(id, "ND3") || !strcmp(id, "ND4"))) chip(n, SAVE_EEPROM, 2048);  /* Castlevania: elsewhere a pak */
    else if (japan && (!strcmp(id, "NDK") || !strcmp(id, "NWT"))) chip(n, SAVE_EEPROM, 512);     /* Dark Rift, Wetrix */
    else if (japan && !strcmp(id, "N3H")) chip(n, SAVE_SRAM, 0x8000);                            /* Ganbare! Nippon! Olympics */
    else if (!strcmp(id, "NK4") && japan && n->rom[0x3f] < 2) chip(n, SAVE_SRAM, 0x8000);        /* Kirby 64, its first versions */
    else if (!strcmp(id, "NK4") || strstr(EEPROM_16K, id)) chip(n, SAVE_EEPROM, 2048);
    else if (strstr(EEPROM_4K, id)) chip(n, SAVE_EEPROM, 512);
    else if (strstr(SRAM, id)) chip(n, SAVE_SRAM, 0x8000);
    else if (!strcmp(id, "CDZ")) chip(n, SAVE_SRAM, 0x18000);                                    /* Dezaemon 3D: three banks */
    else if (strstr(FLASH, id) || strstr(FLASH_WORDS, id)) chip(n, SAVE_FLASH, N64_SAVE);
    n->flash_words = n->save_type == SAVE_FLASH && strstr(FLASH_WORDS, id) != NULL;

    /* The pak as libultra formats it: page 0 names it (four copies, each with
     * two checksums), pages 1 and 2 say which of the 123 pages are free. */
    uint8_t *pak = n->pak;
    memset(pak, 0, sizeof n->pak);
    static const uint8_t areas[4] = {1, 3, 4, 6};
    for (int i = 0; i < 4; ++i) {
        uint8_t *a = pak + areas[i] * 0x20;
        static const uint8_t label[27] = {[1] = 0x15, [5] = 0x02, 0x5a, 0x31, 0x03, 0x1c, 0x77, 0x52, [25] = 1, [26] = 1};
        memcpy(a, label, sizeof label);                          /* a serial number; a pak; one bank */
        unsigned sum = 0, inverted = 0;
        for (int k = 0; k < 28; k += 2) {
            unsigned half = (unsigned)a[k] << 8 | a[k + 1];
            sum += half;
            inverted += half ^ 0xffff;
        }
        a[28] = (uint8_t)(sum >> 8), a[29] = (uint8_t)sum;
        a[30] = (uint8_t)(inverted >> 8), a[31] = (uint8_t)inverted;
    }
    for (int page = 1; page <= 2; ++page) {
        for (int i = 5; i < 128; ++i) pak[page * 256 + i * 2 + 1] = 3;                           /* free */
        pak[page * 256 + 1] = (uint8_t)(3 * 123);                                                /* its checksum */
    }
}

void save_power(N64 *n)
{
    memset(&n->flash, 0, sizeof n->flash);
    memset(n->flash.page, 0xff, sizeof n->flash.page);
    n->eeprom_busy = 0;
}

/* -- SRAM and FlashRAM -------------------------------------------------- */

bool save_on_bus(const N64 *n, uint32_t a)
{
    return a >= 0x08000000u && a < 0x10000000u && (n->save_type == SAVE_SRAM || n->save_type == SAVE_FLASH);
}

void save_address(N64 *n, uint32_t a)
{
    n->flash.at = (a & 0x07ffffff) & ~1u;
    n->flash.has_high = false;
    n->flash.count = 0;
}

/* The byte of SRAM the bus is at, or NULL: 32 KB repeats; more is in banks 256 KB apart. */
static uint8_t *sram(N64 *n)
{
    uint32_t at = n->flash.at;
    if (n->save_size == 0x8000) return n->save + (at & 0x7fff);
    return at >> 18 < n->save_size >> 15 && (at & 0x3ffff) < 0x8000 ? n->save + ((at >> 18) << 15) + (at & 0x7fff) : NULL;
}

static uint8_t flash_status(const N64 *n)
{
    const n64_flash *f = &n->flash;
    return FLASH_OK | (n->cpu.cycles < f->busy_until ? f->busy : FLASH_READY);
}

bool save_read(N64 *n, uint16_t *half)
{
    n64_flash *f = &n->flash;
    if (n->save_type == SAVE_SRAM) {
        const uint8_t *p = sram(n);
        f->at += 2;
        if (p) *half = (uint16_t)(p[0] << 8 | p[1]);
        return p != NULL;
    }
    switch (f->mode) {
    case FLASH_STATUS:
        if (f->at & 0x20000) return false;
        if (!f->stale) f->last = flash_status(n);                /* the first read after a command: what was read before it */
        f->stale = false;
        break;
    case FLASH_ID: {
        const uint16_t id[4] = {0x1111, 0x8001, 0x00c2, n->flash_words ? 0x001e : 0x001d};  /* Macronix MX29L1100, MX29L1101 */
        f->last = id[f->count & 3];
        break;
    }
    case FLASH_PAGE:
        f->last = (uint16_t)(f->page[f->at & 0x7e] << 8 | f->page[(f->at & 0x7e) + 1]);
        break;
    default: {
        uint32_t at = n->flash_words ? f->at << 1 : f->at, wrap = n->flash_words ? 0x3fff : 0x7fff;
        f->last = at < N64_SAVE ? (uint16_t)(n->save[at] << 8 | n->save[at + 1]) : 0;
        f->at = (f->at & ~wrap) | ((f->at + (n->flash_words ? 1 : 2)) & wrap);
        *half = f->last;
        return true;
    }
    }
    f->at += 2;
    ++f->count;
    *half = f->last;
    return true;
}

static void flash_starts(N64 *n, uint8_t what, uint64_t cycles)
{
    n->flash.mode = FLASH_STATUS;
    n->flash.stale = true;
    n->flash.busy = what;
    n->flash.busy_until = n->cpu.cycles + cycles;
    n->save_written = true;
}

static void flash_command(N64 *n, uint32_t v)
{
    n64_flash *f = &n->flash;
    uint8_t command = (uint8_t)(v >> 24);
    if (n->cpu.cycles < f->busy_until) return;
    if (command == 0xd2 && !f->status_asked) {                   /* the status: asked for twice */
        f->status_asked = true;
        return;
    }
    f->status_asked = false;
    switch (command) {
    case 0x3c: f->erase = 1; break;                              /* erase it all; a 16 KB sector: set up */
    case 0x4b: f->erase = 2; f->sector = (uint8_t)((v & 0x3ff) >> 7); break;
    case 0x78:                                                   /* erase */
        if (!f->erase) break;
        if (f->erase == 1) memset(n->save, 0xff, N64_SAVE);
        else memset(n->save + f->sector * 0x4000, 0xff, 0x4000);
        f->erase = 0;
        flash_starts(n, FLASH_ERASES, 85 * MS);
        break;
    case 0xa5:                                                   /* the page buffer into a page: bits only go to 0 */
        for (unsigned i = 0; i < 128; ++i) n->save[(v & 0x3ff) * 128 + i] &= f->page[i];
        memset(f->page, 0xff, sizeof f->page);
        flash_starts(n, FLASH_PROGRAMS, 7 * MS / 2);
        break;
    case 0xb4: f->mode = FLASH_PAGE; break;
    case 0xd2: f->mode = FLASH_STATUS; f->stale = true; break;
    case 0xe1: f->mode = FLASH_ID; break;
    case 0xf0: f->mode = FLASH_ARRAY; break;
    }
}

void save_write(N64 *n, uint16_t half)
{
    n64_flash *f = &n->flash;
    uint32_t at = f->at;
    if (n->save_type == SAVE_SRAM) {
        uint8_t *p = sram(n);
        f->at += 2;
        if (!p) return;
        p[0] = (uint8_t)(half >> 8);
        p[1] = (uint8_t)half;
        n->save_written = true;
        return;
    }
    f->at += 2;
    if (at == 0x10000 || at == 0x10002) {                        /* a command, in two halves */
        if (f->has_high) flash_command(n, (uint32_t)f->high << 16 | half);
        f->has_high = !f->has_high;
        f->high = half;
    } else if (f->mode == FLASH_PAGE) {
        f->page[at & 0x7e] = (uint8_t)(half >> 8);
        f->page[(at & 0x7e) + 1] = (uint8_t)half;
    }
}

/* -- the joybus --------------------------------------------------------- */

bool eeprom_command(N64 *n, const uint8_t *tx, unsigned txn, uint8_t *rx, unsigned rxn)
{
    if (n->save_type != SAVE_EEPROM || !txn) return false;
    uint8_t busy = n->cpu.cycles < n->eeprom_busy ? 0x80 : 0;
    uint32_t at = txn > 1 ? tx[1] * 8u : 0;
    switch (tx[0]) {
    case 0x00: case 0xff:                                        /* what it is: 4 or 16 Kbit */
        for (unsigned i = 0; i < rxn; ++i) rx[i] = i == 1 ? (n->save_size == 512 ? 0x80 : 0xc0) : i == 2 ? busy : 0;
        return true;
    case 0x04:                                                   /* read 8 bytes */
        if (txn < 2) return false;
        for (unsigned i = 0; i < rxn; ++i) rx[i] = busy ? 0xff : n->save[(at + i) % n->save_size];
        return true;
    case 0x05:                                                   /* write 8 bytes */
        if (txn < 2 || !rxn) return false;
        rx[0] = busy;
        if (busy) return true;
        for (unsigned i = 2; i < txn; ++i) n->save[(at + i - 2) % n->save_size] = tx[i];
        n->eeprom_busy = n->cpu.cycles + 6 * MS;
        n->save_written = true;
        return true;
    }
    return false;
}

/* The five bits below a pak address: a CRC of the eleven above. */
static unsigned address_crc(unsigned address)
{
    unsigned crc = 0;
    for (int bit = 15; bit >= 0; --bit) {
        crc = crc << 1 | (address >> bit & 1);
        if (crc & 0x20) crc ^= 0x35;
    }
    return crc;
}

static uint8_t data_crc(const uint8_t data[32])
{
    unsigned crc = 0;
    for (int bit = 0; bit < 33 * 8; ++bit) {
        crc = crc << 1 | (bit < 256 ? data[bit / 8] >> (7 - bit % 8) & 1 : 0);
        if (crc & 0x100) crc ^= 0x185;
    }
    return (uint8_t)crc;
}

bool pak_command(N64 *n, const uint8_t *tx, unsigned txn, uint8_t *rx, unsigned rxn)
{
    if (txn < 3 || !rxn) return false;
    unsigned address = ((unsigned)tx[1] << 8 | tx[2]) & 0xffe0;
    uint8_t data[32] = {0}, wrong = address_crc(address) == (tx[2] & 31u) ? 0 : 0xff;  /* a wrong address: a wrong CRC back */
    if (tx[0] == 0x02) {
        if (!wrong && address < 0x8000) memcpy(data, n->pak + address, 32);
        memcpy(rx, data, rxn < 32 ? rxn : 32);
        if (rxn > 32) rx[32] = data_crc(data) ^ wrong;
        return true;
    }
    if (tx[0] != 0x03 || txn < 35) return false;
    if (!wrong && address < 0x8000 && memcmp(n->pak + address, tx + 3, 32)) {  /* most games write a page back to test the pak */
        memcpy(n->pak + address, tx + 3, 32);
        n->pak_written = true;
    }
    rx[0] = data_crc(tx + 3) ^ wrong;
    return true;
}
