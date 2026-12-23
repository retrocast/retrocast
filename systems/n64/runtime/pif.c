/* The PIF: its 64 bytes of RAM, the joybus commands it runs for the
 * controllers, and the CIC-6105's challenge. The boot itself (IPL1 and
 * IPL2) is not run: n64_load leaves the console as IPL2 does (n64.c). */
#include "pif.h"
#include "save.h"

#include <string.h>

/* The CIC-6105 answers a challenge of 30 nibbles (PIF RAM 0x30-0x3E) with
 * 30 nibbles; its algorithm as documented by the N64 community (n64brew). */
static void cic6105(const uint8_t *challenge, uint8_t *response, int length)
{
    static const uint8_t lut0[16] = {4, 7, 10, 7, 14, 5, 14, 1, 12, 15, 8, 15, 6, 3, 6, 9};
    static const uint8_t lut1[16] = {4, 1, 10, 7, 14, 5, 14, 1, 12, 9, 8, 5, 6, 3, 12, 9};
    const uint8_t *lut = lut0;
    uint8_t key = 11;
    for (int i = 0; i < length; ++i) {
        response[i] = (uint8_t)((key + 5 * challenge[i]) & 15);
        key = lut[response[i]];
        int sign = (response[i] >> 3) & 1;
        int magnitude = (sign ? ~response[i] : response[i]) & 7;
        int mod = magnitude % 3 == 1 ? sign : 1 - sign;
        if (lut == lut1 && (response[i] == 1 || response[i] == 9)) mod = 1;
        if (lut == lut1 && (response[i] == 11 || response[i] == 14)) mod = 0;
        lut = mod ? lut1 : lut0;
    }
}

/* One controller command: tx bytes in, rx bytes out. False: no device.
 * Four pads, the first with a Controller Pak in it. */
static bool controller(N64 *n, unsigned port, const uint8_t *tx, unsigned txn, uint8_t *rx, unsigned rxn)
{
    if (!txn) return false;
    uint8_t out[36] = {0};
    switch (tx[0]) {
    case 0x00: case 0xff:                 /* info: a standard pad; a pak in it, or none */
        out[0] = 0x05; out[1] = 0x00; out[2] = port == 0 ? 0x01 : 0x02;
        break;
    case 0x01:                            /* buttons and stick */
        out[0] = (uint8_t)(n->pad[port] >> 8);
        out[1] = (uint8_t)n->pad[port];
        out[2] = (uint8_t)n->stick[port][0];
        out[3] = (uint8_t)n->stick[port][1];
        break;
    case 0x02: case 0x03:                 /* the pak's */
        if (port == 0) pak_command(n, tx, txn, out, rxn);
        break;
    default:
        break;
    }
    memcpy(rx, out, rxn < sizeof out ? rxn : sizeof out);
    return true;
}

/* The joybus: each channel's command in turn, as libultra lays them out. */
static void joybus(N64 *n)
{
    uint8_t *ram = n->pif_ram;
    unsigned at = 0, channel = 0;
    while (at < 63 && channel < 5) {
        uint8_t tx = ram[at];
        if (tx == 0xfe) break;                          /* the end */
        if (tx == 0xff || tx == 0xfd) { ++at; if (tx == 0xfd) ++channel; continue; }  /* padding; a reset */
        if (tx == 0x00) { ++at; ++channel; continue; }  /* this channel skipped */
        unsigned txn = tx & 0x3f, rxat = at + 1;
        if (rxat >= 63) break;
        unsigned rxn = ram[rxat] & 0x3f;
        unsigned data = rxat + 1;
        if (data + txn + rxn > 63) break;
        if (!(tx & 0x80)) {                             /* bit 7: skip this one */
            uint8_t *rx = ram + data + txn;
            bool present = channel < 4 ? controller(n, channel, ram + data, txn, rx, rxn)
                                       : eeprom_command(n, ram + data, txn, rx, rxn);
            if (!present) ram[rxat] |= 0x80;            /* no device */
        }
        at = data + txn + rxn;
        ++channel;
    }
}

void pif_written(N64 *n)
{
    uint8_t *command = &n->pif_ram[63];
    if (*command & 0x02) {                              /* the CIC-6105's challenge */
        uint8_t challenge[30], response[30];
        for (int i = 0; i < 15; ++i) {
            challenge[i * 2] = n->pif_ram[0x30 + i] >> 4;
            challenge[i * 2 + 1] = n->pif_ram[0x30 + i] & 15;
        }
        cic6105(challenge, response, 30);
        n->pif_ram[0x2e] = n->pif_ram[0x2f] = 0;
        for (int i = 0; i < 15; ++i) n->pif_ram[0x30 + i] = (uint8_t)(response[i * 2] << 4 | response[i * 2 + 1]);
        *command &= (uint8_t)~0x02;
    }
    if (*command & 0x01) {                              /* run the joybus at the next read */
        n->pif_joybus = true;
        *command &= (uint8_t)~0x01;
    }
    if (*command & 0x08) *command &= (uint8_t)~0x08;    /* the boot's end */
    *command &= (uint8_t)~0x30;                         /* the lockout and checksum steps of IPL2 */
}

void pif_read(N64 *n)
{
    if (n->pif_joybus) joybus(n);
}
