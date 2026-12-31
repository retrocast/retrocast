/* pce_cd_test DIR: the CD-ROM² unit by its registers, on a disc written into DIR (audio, data, audio): the table
 * of contents, reads and their time, CD audio, ADPCM by hand and by DMA, the interrupts, and a save state taken
 * in the middle of a read and of a tune. No game or System Card needed; exit 1 on any failure. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "pce.h"

static int failures;
#define CHECK(x) do { if (!(x)) printf("FAIL line %d: %s\n", __LINE__, #x), failures++; } while (0)

enum { SECTOR = 21477272 / 75, AUDIO1 = 30, DATA = 40, AUDIO2 = 60, GAP = 5 };
static Pce m, other;
#define CD (&m.cd)

static uint8_t data_byte(int lba, int i) { return (uint8_t)(lba * 5 + i + (i >> 8)); }
static int16_t tone(int i) { return (int16_t)((i % 100 - 50) * 400); }

static Disc *disc(const char *dir) {
    char path[600], err[600];
    static uint8_t image[(AUDIO1 + DATA + AUDIO2) * 2352];
    memset(image, 0, sizeof image);
    for (int s = 0; s < DATA; s++)
        for (int i = 0; i < 2048; i++) image[(AUDIO1 + s) * 2352 + 16 + i] = data_byte(AUDIO1 + s, i);
    for (int i = 0; i < (AUDIO1 + DATA + AUDIO2) * 588; i++) {
        if (i / 588 >= AUDIO1 && i / 588 < AUDIO1 + DATA) continue;
        const uint16_t left = (uint16_t)tone(i), right = (uint16_t)-tone(i);
        image[i * 4] = (uint8_t)left, image[i * 4 + 1] = (uint8_t)(left >> 8);
        image[i * 4 + 2] = (uint8_t)right, image[i * 4 + 3] = (uint8_t)(right >> 8);
    }
    snprintf(path, sizeof path, "%s/pce_cd_test.bin", dir);
    CHECK(file_save(path, image, sizeof image));
    snprintf(path, sizeof path, "%s/pce_cd_test.cue", dir);
    static const char sheet[] = "FILE pce_cd_test.bin BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\nTRACK 02 MODE1/2352\nINDEX 01 00:00:30\n"
                                "TRACK 03 AUDIO\nINDEX 00 00:00:70\nINDEX 01 00:01:00\n";
    CHECK(file_save(path, sheet, sizeof sheet - 1));
    Disc *d = disc_open(path, err, sizeof err);
    if (!d) puts(err);
    return d;
}

static uint8_t status(void) { return pce_cd_read(CD, 0) & 0xF8; }
static void ack(void) { pce_cd_write(CD, 2, CD->irq_mask | 0x80), pce_cd_write(CD, 2, CD->irq_mask & 0x7F); }

static void command(const uint8_t *q, int n) {
    pce_cd_write(CD, 0, 0x81);
    for (int i = 0; i < n; i++) {
        CHECK(status() == 0xD0);  /* busy, asks, control: a command byte */
        pce_cd_write(CD, 1, q[i]);
        ack();
    }
}
/* The status byte and the message, to the bus's release. */
static int finish(void) {
    CHECK(status() == 0xD8);
    const int ok = pce_cd_read(CD, 1);
    ack();
    CHECK(status() == 0xF8);
    ack();
    CHECK(!(status() & 0x80));
    return ok;
}
static void take(uint8_t *out, int n) {
    for (int i = 0; i < n; i++) {
        CHECK(status() == 0xC8);
        out[i] = pce_cd_read(CD, 8);
        pce_cd_run(CD, 100);
    }
}

static void bus(void) {
    uint8_t b[16];
    static uint8_t sector[2048];
    command((const uint8_t[]){0xDE, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 10);
    take(b, 4);
    CHECK(b[0] == 1 && b[1] == 3 && finish() == 0);
    command((const uint8_t[]){0xDE, 1, 0, 0, 0, 0, 0, 0, 0, 0}, 10);  /* the end: 130 sectors, and the 2 seconds before 0 */
    take(b, 4);
    CHECK(b[0] == 0 && b[1] == 3 && b[2] == 0x55 && finish() == 0);
    command((const uint8_t[]){0xDE, 2, 2, 0, 0, 0, 0, 0, 0, 0}, 10);  /* track 2: data, at 30 */
    take(b, 4);
    CHECK(b[0] == 0 && b[1] == 2 && b[2] == 0x30 && b[3] == 4 && finish() == 0);
    command((const uint8_t[]){0x55}, 1);  /* no such command */
    CHECK(finish() == 1);
    command((const uint8_t[]){0x08, 0, 1, 0, 1, 0}, 6);  /* sector 256: past the end */
    CHECK(finish() == 1);
    command((const uint8_t[]){0x08, 0, 0, 5, 1, 0}, 6);  /* sector 5: audio */
    CHECK(finish() == 1);

    /* two sectors: after the seek, one each 75th of a second, and not before the last is taken */
    pce_cd_write(CD, 2, 0x40);
    command((const uint8_t[]){0x08, 0, 0, 35, 2, 0}, 6);
    CHECK(!(status() & 0x40) && !pce_cd_irq(CD));
    int waited = 0;
    while (!(status() & 0x40) && waited < 100) pce_cd_run(CD, SECTOR), waited++;
    CHECK(waited >= 17 && waited <= 20 && pce_cd_irq(CD));
    pce_cd_run(CD, SECTOR * 3);
    int wrong = 0;
    take(sector, 2048);
    for (int i = 0; i < 2048; i++) wrong += sector[i] != data_byte(35, i);
    CHECK(!wrong && !(status() & 0x40) && !pce_cd_irq(CD));
    pce_cd_run(CD, SECTOR + 10);
    take(sector, 2048);
    for (int i = 0; i < 2048; i++) wrong += sector[i] != data_byte(36, i);
    CHECK(!wrong && (pce_cd_read(CD, 3) & 0x60) == 0x20 && finish() == 0);

    /* a sector into the ADPCM's RAM by DMA */
    pce_cd_write(CD, 0xD, 0x80), pce_cd_write(CD, 8, 0), pce_cd_write(CD, 9, 0x10), pce_cd_write(CD, 0xD, 3), pce_cd_write(CD, 0xD, 0);
    command((const uint8_t[]){0x08, 0, 0, 40, 1, 0}, 6);
    pce_cd_write(CD, 0xB, 2);
    pce_cd_run(CD, SECTOR * 21);
    for (int i = 0; i < 2048; i++) wrong += CD->ram[0x1000 + i] != data_byte(40, i);
    CHECK(!wrong && !pce_cd_read(CD, 0xB) && finish() == 0);
    pce_cd_write(CD, 4, 2), pce_cd_write(CD, 4, 0);  /* reset */
    CHECK(status() == 0);
}

static void audio(void) {
    uint8_t b[10];
    command((const uint8_t[]){0xD8, 0, 3, 0, 0, 0, 0, 0, 0, 0x80}, 10);  /* from track 3, waiting */
    CHECK(finish() == 0);
    pce_cd_run(CD, SECTOR * 25);
    CHECK(!CD->sample[3][0] && CD->lba == AUDIO1 + DATA + GAP);
    command((const uint8_t[]){0xD9, 2, 0, 0, 0, 85, 0, 0, 0, 0}, 10);  /* up to sector 85, then an interrupt */
    CHECK(finish() == 0);
    CHECK(!(pce_cd_read(CD, 3) & 0x20));
    pce_cd_run(CD, SECTOR + SECTOR / 2);
    int good = 0;
    for (int i = 0; i < 100; i++) good += CD->sample[3][0] == tone(i) && CD->sample[3][1] == -tone(i);
    CHECK(good >= 1);
    int16_t out[2] = {0, 0};
    pce_cd_mix(CD, out);
    CHECK(out[0] && abs(out[0] + out[1]) <= 1 && abs(out[0] - CD->sample[2][0] / 2) <= 400);
    command((const uint8_t[]){0xDD, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 10);
    take(b, 10);
    CHECK(b[0] == 0 && b[1] == 1 && b[2] == 3 && b[3] == 1 && b[4] == 0 && b[5] == 0 && b[8] == 3 && finish() == 0);
    pce_cd_write(CD, 0xF, 0x0D);  /* the fade: 2.5 seconds */
    pce_cd_run(CD, SECTOR * 12);
    CHECK(CD->mode != 3 && (pce_cd_read(CD, 3) & 0x20) && CD->fade_left < 2400 && CD->fade_left > 2300);
    pce_cd_write(CD, 0xF, 0);
    CHECK(!CD->fade_length);
}

static void audio_through_leadout(void) {
    pce_cd_write(CD, 4, 2), pce_cd_write(CD, 4, 0);
    command((const uint8_t[]){0xD8, 0, 3, 0, 0, 0, 0, 0, 0, 0x80}, 10);
    CHECK(finish() == 0);
    command((const uint8_t[]){0xD9, 2, 5, 0, 0, 0, 0, 0, 0, 0x80}, 10);
    CHECK(finish() == 1);  /* beyond the lead-out */
    command((const uint8_t[]){0xD9, 2, 4, 0, 0, 0, 0, 0, 0, 0x80}, 10);
    CHECK(finish() == 0);
    CHECK(CD->end == disc_end(CD->disc));
    pce_cd_run(CD, SECTOR + 10);
    CHECK(CD->lba == AUDIO1 + DATA + GAP + 1);
    pce_cd_run(CD, SECTOR * (AUDIO2 - GAP));
    CHECK(CD->lba == disc_end(CD->disc) && (pce_cd_read(CD, 3) & 0x20));
}

static void adpcm(void) {
    pce_cd_write(CD, 0xD, 0x80), pce_cd_write(CD, 0xD, 0);
    pce_cd_write(CD, 0xD, 3), pce_cd_write(CD, 0xD, 0);
    for (int i = 0; i < 100; i++) {
        pce_cd_write(CD, 0xA, i & 8 ? 0xFF : 0x77);
        CHECK(pce_cd_read(CD, 0xC) & 4);
        pce_cd_run(CD, 100);
        CHECK(!(pce_cd_read(CD, 0xC) & 4));
    }
    CHECK(CD->ram[0] == 0x77 && CD->ram[8] == 0xFF && CD->write_at == 100);
    pce_cd_write(CD, 8, 0), pce_cd_write(CD, 0xD, 0x0C), pce_cd_write(CD, 0xD, 0);
    pce_cd_write(CD, 8, 100), pce_cd_write(CD, 0xD, 0x10), pce_cd_write(CD, 0xD, 0);
    pce_cd_write(CD, 2, 8);
    pce_cd_write(CD, 0xE, 14);  /* 16 kHz: 200 samples in 12.5 ms */
    pce_cd_write(CD, 0xD, 0x60);
    pce_cd_run(CD, 21477 * 8);
    CHECK((pce_cd_read(CD, 0xC) & 9) == 8 && CD->level && !pce_cd_irq(CD));
    pce_cd_run(CD, 21477 * 5);
    CHECK((pce_cd_read(CD, 0xC) & 9) == 1 && pce_cd_irq(CD));
    pce_cd_write(CD, 0xD, 0x80);
    CHECK(!pce_cd_irq(CD));
}

/* The same frames from a state taken now, in a machine that was elsewhere. */
static void state(const char *dir, const char *what) {
    static int16_t sound[2][2 * PCE_AUDIO_MAX];
    char path[600], err[256] = "";
    snprintf(path, sizeof path, "%s/pce_cd_test.state.png", dir);
    CHECK(!pce_state_save(&m, path));
    if (pce_state_load(&other, path, err, sizeof err)) printf("FAIL %s: %s\n", what, err), failures++;
    remove(path);
    for (int f = 0; f < 40; f++) {
        pce_frame(&m, 0), pce_frame(&other, 0);
        const unsigned n = pce_take_audio(&m, sound[0], PCE_AUDIO_MAX);
        CHECK(n == pce_take_audio(&other, sound[1], PCE_AUDIO_MAX) && !memcmp(sound[0], sound[1], n * 4));
    }
    Disc *a = m.cd.disc, *b = other.cd.disc;
    m.cd.disc = other.cd.disc = NULL;
    if (memcmp(&m.cd, &other.cd, sizeof m.cd)) printf("FAIL %s: the units differ after 40 frames\n", what), failures++;
    m.cd.disc = a, other.cd.disc = b;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    static uint8_t card[0x2000] = {0x80, 0xFE};  /* BRA * */
    card[0x1FFF] = 0xE0;
    if (pce_load_cd(&m, card, sizeof card, disc(dir)) || pce_load_cd(&other, card, sizeof card, disc(dir))) return 1;
    CHECK(huc6280_read(&m.cpu, 0x1FF8C1) == 0xAA && huc6280_read(&m.cpu, 0x1FF8C2) == 0x55 && huc6280_read(&m.cpu, 0x1FF8C3) == 3);
    CHECK(!(huc6280_read(&m.cpu, 0x1FF000) & 0x80));  /* a CD unit is there */
    m.cpu.write_map[0x68][5] = 0x42;
    CHECK(m.cd.super_ram[5] == 0x42 && m.cpu.read_map[0x68][5] == 0x42 && pce_page_at(&m, 0xE000) == 0);
    bus();
    audio();
    audio_through_leadout();
    adpcm();
    pce_reset(&m), pce_frame(&m, 0), m.audio_count = 0;
    command((const uint8_t[]){0x08, 0, 0, 35, 9, 0}, 6);
    pce_cd_run(CD, SECTOR * 19);
    CHECK(status() & 0x40);
    state(dir, "a read");
    pce_reset(&m), pce_frame(&m, 0), m.audio_count = 0;
    command((const uint8_t[]){0xD8, 1, 1, 0, 0, 0, 0, 0, 0, 0x80}, 10);
    pce_cd_run(CD, SECTOR * 20);
    CHECK(CD->sample[3][0] || CD->sample[2][0]);
    state(dir, "a tune");
    m.cd.reply.writes = 5000;
    CHECK(!pce_cd_sane(CD));
    m.cd.reply.writes = 0;
    pce_free(&m), pce_free(&other);
    char path[600];
    snprintf(path, sizeof path, "%s/pce_cd_test.cue", dir), remove(path);
    snprintf(path, sizeof path, "%s/pce_cd_test.bin", dir), remove(path);
    if (!failures) puts("pce cd: all checks passed");
    return failures != 0;
}
