#include "apu.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return false; \
    } \
} while (0)

static snes_apu apu;

/* One instruction, with the console's clock at its end. */
static unsigned step(void)
{
    unsigned clocks = snes_apu_step(&apu, NULL, NULL);
    apu.now = apu.time;
    return clocks;
}

/* Runs the SPC700 until port 0 shows value: the CPU side of the boot handshake. */
static bool until_port0(uint8_t value)
{
    for (unsigned i = 0; i < 100000; ++i) {
        if (snes_apu_port_read(&apu, 0) == value) return true;
        step();
    }
    return false;
}

/* Uploads size bytes to address as a game's loader does; the next kick follows. */
static bool upload(uint8_t *kick, unsigned address, const uint8_t *data, unsigned size)
{
    snes_apu_port_write(&apu, 2, (uint8_t)address, false);
    snes_apu_port_write(&apu, 3, (uint8_t)(address >> 8), false);
    snes_apu_port_write(&apu, 1, 1, false);
    snes_apu_port_write(&apu, 0, *kick, false);
    CHECK(until_port0(*kick));
    for (unsigned i = 0; i < size; ++i) {
        snes_apu_port_write(&apu, 1, data[i], false);
        snes_apu_port_write(&apu, 0, (uint8_t)i, false);
        CHECK(until_port0((uint8_t)i));
    }
    *kick = (uint8_t)(size + 2);
    if (!*kick) *kick = 1;
    return true;
}

static bool test_ipl_and_ports(void)
{
    snes_apu_power(&apu, snes_apu_ipl);
    CHECK(apu.cpu.pc == 0xffc0);
    CHECK(until_port0(0xaa));
    for (unsigned i = 0; i < 4; ++i) step(); /* port 1 follows port 0 */
    CHECK(snes_apu_port_read(&apu, 1) == 0xbb);

    /* two blocks (the second over a page) and a jump to the first */
    static const uint8_t program[] = {0xe8, 0x21, 0x2f, 0xfe}; /* MOV A,#$21; BRA -2 */
    uint8_t filler[300], kick = 0xcc;
    for (unsigned i = 0; i < sizeof filler; ++i) filler[i] = (uint8_t)(i * 7);
    CHECK(upload(&kick, 0x0300, program, sizeof program));
    CHECK(upload(&kick, 0x0400, filler, sizeof filler));
    snes_apu_port_write(&apu, 2, 0x00, false);
    snes_apu_port_write(&apu, 3, 0x03, false);
    snes_apu_port_write(&apu, 1, 0, false);
    snes_apu_port_write(&apu, 0, kick, false);
    CHECK(until_port0(kick));
    for (unsigned i = 0; i < 20; ++i) step();
    CHECK(apu.cpu.a == 0x21 && apu.cpu.pc >= 0x0302 && apu.cpu.pc <= 0x0303);
    CHECK(!memcmp(&apu.ram[0x400], filler, sizeof filler));
    for (unsigned i = 0x10; i < 0xf0; ++i) CHECK(apu.ram[i] == 0); /* the boot cleared the direct page */

    const uint8_t code[] = {
        0xe4, 0xf4,       /* MOV A,$F4 */
        0xc4, 0xf6,       /* MOV $F6,A */
        0x8f, 0x80, 0xf2, /* MOV $F2,#$80 */
        0x8f, 0x03, 0xf3, /* Ignored DSP write to the high mirror */
        0xe4, 0xf3,       /* Read the mirrored register */
        0x8f, 0x10, 0xf1, /* Clear input ports 0/1 and disable IPL */
    };
    memcpy(&apu.ram[0x200], code, sizeof(code));
    apu.cpu.pc = 0x200;
    snes_sdsp_write(&apu.dsp, 0, 0x12);
    snes_apu_port_write(&apu, 0, 0x5a, false);
    snes_apu_port_write(&apu, 2, 0x66, false);
    step();
    CHECK(apu.cpu.a == 0x5a);
    step();
    CHECK(snes_apu_port_read(&apu, 2) == 0x5a);
    for (unsigned i = 0; i < 3; ++i)
        step();
    CHECK(apu.cpu.a == 0x12);
    CHECK(apu.ram[0xf3] == 3);
    step();
    CHECK(apu.to_apu[0] == 0 && apu.to_apu[2] == 0x66);
    apu.cpu.pc = 0xffc0;
    apu.ram[0xffc0] = 0xe8;
    apu.ram[0xffc1] = 0x47;
    step();
    CHECK(apu.cpu.a == 0x47);
    return true;
}

/* Both sides see a port change at the cycle that makes it, not at the instruction's start. */
static bool test_port_timing(void)
{
    static const uint8_t code[] = {0xe4, 0xf4, 0xc4, 0xf5, 0x2f, 0xfe};  /* MOV A,$F4; MOV $F5,A; BRA -2 */
    snes_apu_power(&apu, NULL);
    memcpy(apu.ram, code, sizeof code);
    snes_apu_run(&apu, 50, NULL, NULL);        /* in the first instruction, before cycle 3 reads the port */
    snes_apu_port_write(&apu, 0, 0x5a, false);
    snes_apu_run(&apu, 90, NULL, NULL);        /* MOV $F5,A runs from 72 to 168 */
    CHECK(snes_apu_port_read(&apu, 1) == 0);
    snes_apu_run(&apu, 27, NULL, NULL);
    CHECK(snes_apu_port_read(&apu, 1) == 0);
    snes_apu_run(&apu, 1, NULL, NULL);
    CHECK(snes_apu_port_read(&apu, 1) == 0x5a);

    /* The port is read at clock 60. A write at 60 is in time, one a fraction later is not. */
    for (unsigned late = 0; late < 2; ++late) {
        snes_apu_power(&apu, NULL);
        memcpy(apu.ram, code, sizeof code);
        snes_apu_run(&apu, 60, NULL, NULL);
        snes_apu_port_write(&apu, 0, 0x5a, late);
        snes_apu_run(&apu, 400, NULL, NULL);
        CHECK(snes_apu_port_read(&apu, 1) == (late ? 0 : 0x5a));
    }
    return true;
}

/* The table that decides when an instruction may run is the core's own timing. */
static bool test_cycles(void)
{
    for (unsigned opcode = 0; opcode < 256; ++opcode) {
        unsigned least = 99;
        static const uint8_t values[] = {0, 0xff, 1};  /* so that every branch falls through once */
        for (unsigned i = 0; i < 3; ++i) {
            snes_apu_power(&apu, NULL);
            apu.cpu.pc = 0x200;
            apu.cpu.psw = values[i] & 0xdf;  /* P clear: page zero */
            apu.cpu.a = values[i];
            apu.cpu.x = apu.cpu.y = 1;
            memset(apu.ram + 0x10, values[i], 16);
            apu.ram[0x200] = (uint8_t)opcode;
            apu.ram[0x201] = apu.ram[0x202] = 0x10;
            unsigned cycles = step() / 24;
            if (cycles < least) least = cycles;
        }
        if (least != snes_apu_cycles[opcode]) printf("opcode %02x: %u\n", opcode, least);
        CHECK(least == snes_apu_cycles[opcode]);
    }
    return true;
}

static bool test_timers(void)
{
    const uint8_t code[] = {
        0x8f, 1, 0xfa, 0x8f, 1, 0xfb, 0x8f, 1, 0xfc,
        0x8f, 7, 0xf1,
    };
    snes_apu_power(&apu, NULL);
    memcpy(apu.ram, code, sizeof(code));
    for (unsigned i = 0; i < 4; ++i)
        step();
    unsigned clocks = 20 * 24;
    while (clocks < 128 * 24)
        clocks += step();
    CHECK(clocks == 128 * 24);
    CHECK(apu.timer[0].output == 1 && apu.timer[1].output == 1);
    CHECK(apu.timer[2].output == 7);
    apu.ram[apu.cpu.pc] = 0xe4;
    apu.ram[apu.cpu.pc + 1] = 0xff;
    step();
    CHECK(apu.cpu.a == 7 && apu.timer[2].output == 0);
    return true;
}

static uint32_t hash_byte(uint32_t hash, unsigned value)
{
    return (hash ^ (value & 255u)) * UINT32_C(16777619);
}

static uint32_t hash_bytes(const uint8_t *bytes, unsigned size)
{
    uint32_t hash = UINT32_C(2166136261);
    for (unsigned i = 0; i < size; ++i)
        hash = hash_byte(hash, bytes[i]);
    return hash;
}

typedef struct { uint32_t hash; unsigned samples; } audio_trace;

static void record(void *context, int16_t left, int16_t right)
{
    audio_trace *trace = context;
    unsigned l = (uint16_t)left, r = (uint16_t)right;
    trace->hash = hash_byte(trace->hash, l);
    trace->hash = hash_byte(trace->hash, l >> 8);
    trace->hash = hash_byte(trace->hash, r);
    trace->hash = hash_byte(trace->hash, r >> 8);
    ++trace->samples;
}

static void setup_dsp(snes_sdsp *dsp)
{
    static const uint8_t globals[][2] = {
        {0x0c,0x68}, {0x1c,0x72}, {0x2c,0x35}, {0x3c,0xec}, {0x6c,0x12},
        {0x6d,0x80}, {0x7d,2}, {0x0d,0x42}, {0x2d,0x8e}, {0x3d,0x30},
        {0x4d,0xbb}, {0x5d,2},
    };
    for (unsigned i = 0; i < sizeof(globals) / sizeof(*globals); ++i)
        snes_sdsp_write(dsp, globals[i][0], globals[i][1]);
    for (unsigned i = 0; i < 8; ++i) {
        uint8_t reg = (uint8_t)(i * 16);
        const uint8_t voice[] = {
            (uint8_t)(0x25 + i * 3), (uint8_t)(0x34 - i * 2),
            (uint8_t)(0x99 + i * 5), (uint8_t)(0x0e + i * 2),
            (uint8_t)i, (i & 1u) ? 0x9d : 0, 0xb6, 0x75,
        };
        for (unsigned j = 0; j < sizeof(voice); ++j)
            snes_sdsp_write(dsp, (uint8_t)(reg + j), voice[j]);
        snes_sdsp_write(dsp, reg | 15u, (uint8_t)(3 + i * 7));
    }
    snes_sdsp_write(dsp, 0x4c, 0xff);
}

static bool test_dsp_reference(void)
{
    /* Synthetic fixture compared phase by phase with bsnes's SPC_DSP at
     * 11fa5e7608b6cc887d900541feef38a5947a8c6f in Gaussian mode. */
    snes_apu_power(&apu, NULL);
    for (unsigned v = 0; v < 8; ++v) {
        unsigned entry = 0x200 + v * 4;
        unsigned address = 0x300 + v * 0x40;
        apu.ram[entry] = apu.ram[entry + 2] = (uint8_t)address;
        apu.ram[entry + 1] = apu.ram[entry + 3] = (uint8_t)(address >> 8);
        for (unsigned block = 0; block < 3; ++block) {
            unsigned start = address + 9 * block;
            apu.ram[start] = (uint8_t)(((v + 3) << 4) |
                                      (((block + v) % 4) << 2) | (block == 2 ? 3 : 0));
            for (unsigned i = 1; i < 9; ++i)
                apu.ram[start + i] = (uint8_t)(0x12 * (i + v + block));
        }
    }

    setup_dsp(&apu.dsp);
    audio_trace trace = {.hash = UINT32_C(2166136261)};
    for (unsigned i = 0; i < 96000; ++i) {
        switch (i) {
        case 9019:  snes_sdsp_write(&apu.dsp, 0x5c, 0x71); break;
        case 14910: snes_sdsp_write(&apu.dsp, 0x5c, 0); break;
        case 15005: snes_sdsp_write(&apu.dsp, 0x4c, 0x71); break;
        case 20017: snes_sdsp_write(&apu.dsp, 0x7c, 0x58); break;
        case 26119: snes_sdsp_write(&apu.dsp, 0x68, 0x33); break;
        case 35059: snes_sdsp_write(&apu.dsp, 0x39, 0x78); break;
        case 54559: snes_sdsp_write(&apu.dsp, 0x6c, 0x72); break;
        }
        snes_sdsp_tick(&apu.dsp, apu.ram, record, &trace);
    }
    CHECK(trace.samples == 3000 && trace.hash == UINT32_C(0x1133d379));
    CHECK(hash_bytes(apu.ram, sizeof(apu.ram)) == UINT32_C(0x32b74c7e));
    CHECK(hash_bytes(apu.dsp.registers, sizeof(apu.dsp.registers)) == UINT32_C(0x8f5db42c));
    return true;
}

int main(void)
{
    if (!test_ipl_and_ports() || !test_timers() || !test_port_timing() || !test_cycles() || !test_dsp_reference())
        return 1;
    puts("SNES APU: 5 checks passed");
    return 0;
}
