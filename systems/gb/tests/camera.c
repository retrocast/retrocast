/* The Pocket Camera board (cart.c): banking, RAM readable while disabled,
 * the sensor registers, a shot's length and the picture it leaves in RAM. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

#include "cart.h"

static GbCart cart;
static uint8_t rom[0x10000];

int main(void) {
    char err[80];
    rom[0x147] = 0xFC;
    rom[0x148] = 1;
    rom[0x149] = 4;  /* 128 KB */
    rom[0xC000] = 0x53;
    assert(gb_cart_load(&cart, rom, sizeof rom, err, sizeof err) == 0);
    gb_cart_write(&cart, 0x2000, 3);
    assert(gb_cart_read(&cart, 0x4000) == 0x53);

    /* RAM: written only while enabled, read either way */
    gb_cart_write(&cart, 0x0000, 0x0A);
    gb_cart_write(&cart, 0x4000, 1);
    gb_cart_write(&cart, 0xA000, 0x42);
    gb_cart_write(&cart, 0x0000, 0x00);
    gb_cart_write(&cart, 0xA000, 0x24);
    assert(gb_cart_read(&cart, 0xA000) == 0x42);

    /* registers: gain 0 (x 0.88), exposure $1000 (x 1), thresholds $40/$80/$C0 */
    gb_cart_write(&cart, 0x4000, 0x10);
    gb_cart_write(&cart, 0xA001, 0x80);
    gb_cart_write(&cart, 0xA002, 0x10);
    gb_cart_write(&cart, 0xA003, 0x00);
    for (int i = 0; i < 16; i++) {
        gb_cart_write(&cart, (uint16_t)(0xA006 + i * 3), 0x40);
        gb_cart_write(&cart, (uint16_t)(0xA007 + i * 3), 0x80);
        gb_cart_write(&cart, (uint16_t)(0xA008 + i * 3), 0xC0);
    }
    gb_cart_write(&cart, 0xA000, 1);
    assert(gb_cart_read(&cart, 0xA000) == 1);  /* busy */
    gb_cart_write(&cart, 0x4000, 0);
    assert(gb_cart_read(&cart, 0xA100) == 0);  /* RAM is the sensor's */
    const int ticks = (129792 + 0x1000 * 64) / 4;
    for (int i = 0; i < ticks - 1; i++) gb_cart_camera_tick(&cart);
    gb_cart_write(&cart, 0x4000, 0x10);
    assert(gb_cart_read(&cart, 0xA000) == 1);
    gb_cart_camera_tick(&cart);
    assert(gb_cart_read(&cart, 0xA000) == 0);

    /* the stand-in gradient: black at the top left, white at the bottom right */
    gb_cart_write(&cart, 0x4000, 0);
    assert(gb_cart_read(&cart, 0xA100) == 0xFF && gb_cart_read(&cart, 0xA101) == 0xFF);
    assert(gb_cart_read(&cart, 0xAEFE) == 0x00 && gb_cart_read(&cart, 0xAEFF) == 0x00);
    gb_cart_free(&cart);
    return 0;
}
