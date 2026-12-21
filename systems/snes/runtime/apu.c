#include "apu.h"

#include <string.h>

enum {
    TEST_TIMERS_DISABLE = 0x01, TEST_RAM_WRITE = 0x02, TEST_RAM_DISABLE = 0x04,
    TEST_TIMERS_ENABLE = 0x08, CONTROL_IPL = 0x80
};

typedef struct {
    snes_apu *apu;
    snes_audio_sample emit;
    void *context;
    unsigned clocks;
} apu_bus;

static void timer_line(snes_apu *apu, unsigned index)
{
    snes_apu_timer *timer = &apu->timer[index];
    bool level = timer->stage && (apu->test & TEST_TIMERS_ENABLE) &&
                 !(apu->test & TEST_TIMERS_DISABLE);
    if (timer->line && !level && (apu->control & (1u << index))) {
        if (++timer->count == timer->target) {
            timer->count = 0;
            timer->output = (uint8_t)((timer->output + 1u) & 15u);
        }
    }
    timer->line = level;
}

static void advance(apu_bus *bus, unsigned clocks, unsigned timer_clocks)
{
    static const unsigned divider[3] = {128, 128, 16};
    snes_apu *apu = bus->apu;
    bus->clocks += clocks * 12;
    unsigned ticks = (clocks + apu->dsp_half) / 2;
    bool half = apu->dsp_half != ((clocks & 1) != 0);
    if (ticks) {
        apu->dsp_half = false;
        do {
            snes_sdsp_tick(&apu->dsp, apu->ram, bus->emit, bus->context);
        } while (--ticks);
    }
    apu->dsp_half = half;

    for (unsigned i = 0; i < 3; ++i) {
        snes_apu_timer *timer = &apu->timer[i];
        timer->divider += timer_clocks;
        if (timer->divider >= divider[i]) {
            timer->divider -= divider[i];
            timer->stage = !timer->stage;
            timer_line(apu, i);
        }
    }
}

static void ports_apply(snes_apu_port_queue *q, uint8_t *ports, uint32_t time)
{
    unsigned n = 0;
    while (n < q->count && (int32_t)(time - q->write[n].time) >= 0) {
        ports[q->write[n].port] = q->write[n].value;
        ++n;
    }
    if (!n) return;
    q->count -= n;
    memmove(q->write, q->write + n, q->count * sizeof *q->write);
}

static void ports_queue(snes_apu_port_queue *q, uint8_t *ports, uint32_t time,
                        unsigned port, uint8_t value)
{
    if (q->count == SNES_APU_PORT_WRITES) ports_apply(q, ports, q->write[0].time);
    q->write[q->count].time = time;
    q->write[q->count].port = (uint8_t)port;
    q->write[q->count++].value = value;
}

static bool ipl_visible(const snes_apu *apu, uint16_t address)
{
    return address >= 0xffc0 && apu->has_ipl && (apu->control & CONTROL_IPL);
}

static uint8_t read_io(snes_apu *apu, uint16_t address)
{
    if (address == 0xf2)
        return apu->dsp_address;
    if (address == 0xf3)
        return snes_sdsp_read(&apu->dsp, apu->dsp_address);
    if (address >= 0xf4 && address <= 0xf7)
        return apu->to_apu[address - 0xf4];
    if (address == 0xf8 || address == 0xf9)
        return apu->aux[address - 0xf8];
    if (address >= 0xfd) {
        snes_apu_timer *timer = &apu->timer[address - 0xfd];
        uint8_t value = timer->output;
        timer->output = 0;
        return value;
    }
    return 0;
}

static void write_io(snes_apu *apu, uint16_t address, uint8_t value, uint32_t time)
{
    if (address == 0xf0) {
        if (!(apu->cpu.psw & 0x20)) {
            apu->test = value;
            for (unsigned i = 0; i < 3; ++i)
                timer_line(apu, i);
        }
    } else if (address == 0xf1) {
        unsigned enabled = value & ~apu->control;
        for (unsigned i = 0; i < 3; ++i) {
            if (enabled & (1u << i))
                apu->timer[i].count = apu->timer[i].output = 0;
        }
        ports_apply(&apu->to_queue, apu->to_apu, time);
        if (value & 0x10)
            apu->to_apu[0] = apu->to_apu[1] = 0;
        if (value & 0x20)
            apu->to_apu[2] = apu->to_apu[3] = 0;
        apu->control = value & 0x87;
    } else if (address == 0xf2) {
        apu->dsp_address = value;
    } else if (address == 0xf3) {
        snes_sdsp_write(&apu->dsp, apu->dsp_address, value);
    } else if (address >= 0xf4 && address <= 0xf7) {
        ports_queue(&apu->from_queue, apu->from_apu, time, address - 0xf4u, value);
    } else if (address == 0xf8 || address == 0xf9) {
        apu->aux[address - 0xf8] = value;
    } else if (address >= 0xfa && address <= 0xfc) {
        apu->timer[address - 0xfa].target = value;
    }
}

static uint8_t cycle(void *context, spc700_cycle kind, uint16_t address, uint8_t data)
{
    static const unsigned waits[4] = {2, 4, 10, 20};
    apu_bus *bus = context;
    snes_apu *apu = bus->apu;
    bool io = (address & 0xfff0) == 0x00f0;
    bool internal = kind == SPC700_IDLE || io || ipl_visible(apu, address);
    unsigned speed = ((unsigned)apu->test >> (internal ? 6 : 4)) & 3u;
    unsigned clocks = waits[speed], timer_clocks = 2u << speed;

    if (kind == SPC700_READ && (address & 0xfffcu) == 0x00f4u) {
        advance(bus, clocks / 2, timer_clocks / 2);
        ports_apply(&apu->to_queue, apu->to_apu, apu->time + bus->clocks);
        data = read_io(apu, address);
        advance(bus, clocks / 2, timer_clocks / 2);
        return data;
    }

    advance(bus, clocks, timer_clocks);
    if (kind == SPC700_WRITE) {
        if ((apu->test & (TEST_RAM_WRITE | TEST_RAM_DISABLE)) == TEST_RAM_WRITE)
            apu->ram[address] = data;
        if (io)
            write_io(apu, address, data, apu->time + bus->clocks);
    } else if (kind == SPC700_READ) {
        if (io)
            return read_io(apu, address);
        if (ipl_visible(apu, address))
            return apu->ipl[address - 0xffc0];
        return apu->test & TEST_RAM_DISABLE ? 0x5a : apu->ram[address];
    }
    return 0;
}

/* The SPC700's boot program at $FFC0 (IPL), Nintendo's 64 bytes, built in as
 * bsnes, ares and snes9x carry it, so no dump is needed: its timing is the
 * console's, and every game's sound upload runs through it. */
const uint8_t snes_apu_ipl[SNES_APU_IPL_SIZE] = {
    0xcd, 0xef, 0xbd, 0xe8, 0x00, 0xc6, 0x1d, 0xd0,
    0xfc, 0x8f, 0xaa, 0xf4, 0x8f, 0xbb, 0xf5, 0x78,
    0xcc, 0xf4, 0xd0, 0xfb, 0x2f, 0x19, 0xeb, 0xf4,
    0xd0, 0xfc, 0x7e, 0xf4, 0xd0, 0x0b, 0xe4, 0xf5,
    0xcb, 0xf4, 0xd7, 0x00, 0xfc, 0xd0, 0xf3, 0xab,
    0x01, 0x10, 0xef, 0x7e, 0xf4, 0x10, 0xeb, 0xba,
    0xf6, 0xda, 0x00, 0xba, 0xf4, 0xc4, 0xf4, 0xdd,
    0x5d, 0xd0, 0xdb, 0x1f, 0x00, 0x00, 0xc0, 0xff,
};

void snes_apu_power(snes_apu *apu, const uint8_t *ipl)
{
    memset(apu, 0, sizeof(*apu));
    apu->test = TEST_RAM_WRITE | TEST_TIMERS_ENABLE;
    uint16_t entry = 0;
    if (ipl) {
        memcpy(apu->ipl, ipl, SNES_APU_IPL_SIZE);
        apu->has_ipl = true;
        apu->control = CONTROL_IPL;
        entry = (uint16_t)(ipl[62] | ((unsigned)ipl[63] << 8));
    }
    spc700_reset(&apu->cpu, entry);
    snes_sdsp_reset(&apu->dsp);
}

unsigned snes_apu_step(snes_apu *apu, snes_audio_sample emit, void *context)
{
    apu_bus bus = {.apu = apu, .emit = emit, .context = context};
    spc700_step(&apu->cpu, cycle, &bus);
    apu->time += bus.clocks;
    return bus.clocks;
}

/* Each instruction's cycles, a branch not taken */
const uint8_t snes_apu_cycles[256] = {
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 6, 8,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 4, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 5, 4,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 3, 8,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 6, 6,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 4, 5, 2, 2, 4, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 5, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 2, 4, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 12, 5,
    3, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 2, 4, 4,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 4,
    3, 8, 4, 5, 4, 5, 4, 7, 2, 5, 6, 4, 5, 2, 4, 9,
    2, 8, 4, 5, 5, 6, 6, 7, 4, 5, 5, 5, 2, 2, 6, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 4, 5, 3, 4, 3, 4, 3,
    2, 8, 4, 5, 4, 5, 5, 6, 3, 4, 5, 4, 2, 2, 4, 3,
};

/* The clocks from the next instruction's start to where both sides may see all it does with the
 * ports: its end, or for the ones that write before their last cycle, the cycle before. */
static unsigned next_clocks(const snes_apu *apu)
{
    uint16_t pc = apu->cpu.pc;
    uint8_t opcode = ipl_visible(apu, pc) ? apu->ipl[pc - 0xffc0] : apu->ram[pc];
    bool early = opcode == 0x6e || opcode == 0xaf || opcode == 0xda;  /* DBNZ d; MOV (X)+,A; MOVW d,YA */
    return (snes_apu_cycles[opcode] - early) * 24u;
}

void snes_apu_run(snes_apu *apu, unsigned clocks, snes_audio_sample emit, void *context)
{
    apu->now += clocks;
    int32_t behind;
    /* DIV is the longest entry in snes_apu_cycles. Only peek at the
     * opcode when the remaining budget might end inside an instruction. */
    while ((behind = (int32_t)(apu->now - apu->time)) >= 48 &&
           (behind >= 12 * 24 || (unsigned)behind >= next_clocks(apu)))
        snes_apu_step(apu, emit, context);
    if (apu->to_queue.count) ports_apply(&apu->to_queue, apu->to_apu, apu->time);
}

uint8_t snes_apu_port_read(snes_apu *apu, unsigned port)
{
    ports_apply(&apu->from_queue, apu->from_apu, apu->now);
    return apu->from_apu[port & 3u];
}

void snes_apu_port_write(snes_apu *apu, unsigned port, uint8_t value, bool fraction)
{
    ports_queue(&apu->to_queue, apu->to_apu, apu->now + fraction, port & 3u, value);
}
