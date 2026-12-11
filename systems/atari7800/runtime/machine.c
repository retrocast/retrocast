#include "machine.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int ram_index(uint16_t a) {
    if (a >= 0x1800 && a < 0x2800) return a - 0x1800;
    if (a < 0x200) return a + 0x800;
    return -1;
}

static uint16_t io_address(uint16_t a) {
    uint16_t video = a & ~0x0300;
    if (video < 0x40) return video;
    uint16_t riot = a & ~0x0160;
    if (riot >= 0x280 && riot < 0x2a0) return riot;
    return a;
}

static int riot_ram(uint16_t a) {
    return (a & 0xfe80) == 0x0480;
}

static Pokey *mapped_pokey(A78Machine *m, uint16_t a) {
    unsigned base = a & 0xfff0u;
    if (a >= 0x0800 && a < 0x1000) base = 0x0800;
    if (a >= 0x4000 && a < 0x8000) base = 0x4000;
    if (base && base == m->pokey_config.base[0]) return &m->pokey[0];
    if (base && base == m->pokey_config.base[1]) return &m->pokey[1];
    return NULL;
}

static void update_irq(A78Machine *m) {
    m->cpu.irq = ((m->pokey_config.irq_mask & 1) && pokey_irq(&m->pokey[0])) ||
                 ((m->pokey_config.irq_mask & 2) && pokey_irq(&m->pokey[1]));
}

static uint8_t memory(A78Machine *m, uint16_t a) {
    if (m->bios_size && !(m->control & 4) && (size_t)a >= 0x10000 - m->bios_size)
        return m->bios[a - (0x10000 - m->bios_size)];
    Pokey *pokey = mapped_pokey(m, a);
    if (pokey) return pokey_read(pokey, a);
    int ram = ram_index(a);
    if (ram >= 0) return m->ram[ram];
    if (a >= 0x4000) return a78_cart_read(&m->cart, a);
    return m->cpu.open_bus;
}

static uint8_t dma_read(void *ctx, uint16_t a) {
    const A78Machine *m = ctx;
    const uint8_t *page = m->cpu.read_map[a >> 11];
    return page ? page[a & 0x7ff] : memory(ctx, a);
}

static unsigned vblank_start(const A78Machine *m) {
    return m->pal ? 308 : 258;
}

/* The lazy clock: accesses to plain memory only count their clocks
 * (cpu.bus_pending) up to the next point where something happens
 * (cpu.bus_budget); everything else first runs the machine that far. */

static void devices(A78Machine *m, unsigned clocks) {
    unsigned ticks = m->ri_phase + clocks;
    m->ri_phase = ticks % 4;  /* the RIOT counts the CPU's 1.79 MHz clock, even while a slow access stretches a cycle (MAME's a7800) */
    a26_riot_run(&m->riot, ticks / 4);
    if (!m->pokey_config.base[0] && !m->pokey_config.base[1]) {
        /* the TIA ticks on the even clocks */
        a26_tia_sound(&m->tia, (m->clock + clocks + 1) / 2 - (m->clock + 1) / 2);
        return;
    }
    for (unsigned clock = m->clock; clocks--; ++clock) {
        /* The cartridge clock runs during CPU stalls and slower TIA/RIOT accesses. */
        m->pokey_phase = (m->pokey_phase + 1) & 3;
        if (!m->pokey_phase) {
            if (m->pokey_config.base[0]) pokey_tick(&m->pokey[0]);
            if (m->pokey_config.base[1]) pokey_tick(&m->pokey[1]);
            update_irq(m);
        }
        if (clock & 1) continue;
        unsigned count = m->tia.sample_count;
        a26_tia_sound(&m->tia, 1);
        if (m->tia.sample_count != count) {
            /* Point sampling can alias high POKEY tones at the output rate. */
            unsigned level = pokey_level(&m->pokey[0]) + pokey_level(&m->pokey[1]);
            unsigned chips = m->pokey_config.base[0] && m->pokey_config.base[1] ? 2 : 1;
            /* Average the TIA and installed POKEYs to keep full-scale output in range. */
            m->tia.samples[count] = (m->tia.samples[count] + (float)level / 60.0f) /
                                    (float)(chips + 1);
        }
    }
}

enum { LINE_CLOCKS = 454, DMA_CLOCK = 28 };

/* The clocks to the next point of the line: its DMA, or its end. */
static unsigned to_point(const A78Machine *m) {
    return (m->clock < DMA_CLOCK ? DMA_CLOCK : LINE_CLOCKS) - m->clock;
}

static void run(A78Machine *m, unsigned clocks) {
    while (clocks) {
        unsigned step = to_point(m);
        if (step > clocks) step = clocks;
        devices(m, step);
        m->clock += step;
        clocks -= step;
        if (m->clock == LINE_CLOCKS) {
            m->clock = 0;
            m->wsync = 0;
            if (++m->line == (m->pal ? 313u : 263u)) {
                m->line = 0;
                ++m->frames;
            }
        } else if (m->clock == DMA_CLOCK && m->line >= 16 && m->line < vblank_start(m)) {
            int nmi = 0;
            unsigned dma = a78_maria_line(&m->maria, dma_read, m, m->line - 16, &nmi);
            if (nmi) m->cpu.nmi = 1;
            unsigned stall = (dma + 3) & ~3u;
            clocks += stall < 426 ? stall : 426;
        }
    }
}

/* Runs the clocks counted so far, and more. */
static void catch_up(A78Machine *m, unsigned clocks) {
    run(m, (unsigned)m->cpu.bus_pending + clocks);
    m->cpu.bus_pending = 0;
}

/* A POKEY that can interrupt does it between any two cycles; WSYNC holds the next read. */
static void set_budget(A78Machine *m) {
    m->cpu.bus_budget = m->wsync || m->pokey_config.irq_mask ? 0 : (int32_t)to_point(m);
}

/* The 2 KB pages that are plain memory. The first two hold registers. */
static void map(A78Machine *m) {
    Cpu *c = &m->cpu;
    for (unsigned page = 2; page < 32; ++page) {
        uint16_t a = (uint16_t)(page << 11);
        c->write_map[page] = a >= 0x1800 && a < 0x2800 ? m->ram + (a - 0x1800) :  /* the offset first: ram + a alone points past the array */
                             m->cart.ram_mask == A78_RAM_16K && a >= 0x4000 && a < 0x8000 && !mapped_pokey(m, a)
                                 ? m->cart.ram + (a & 0x3fff) : NULL;
        c->read_map[page] = c->write_map[page] ? c->write_map[page] :
                            a >= 0x4000 && !mapped_pokey(m, a) ? a78_cart_page(&m->cart, a) : NULL;
        if (m->bios_size && !(m->control & 4) && a + 0x7ffu >= 0x10000 - m->bios_size)
            c->read_map[page] = NULL;
    }
    c->bus_step = 4;
}

void a78_resume(A78Machine *m) {
    m->cpu.bus = m;
    map(m);
    set_budget(m);
}

/* INPT0-5. A two-button joystick (Proline) puts button 1 on INPT1 and button
 * 2 on INPT0 (INPT3 and INPT2 for the second), high when pressed; both pull
 * INPT4 (INPT5) low, unless the game turns that off by driving the port B
 * line 2 (4) low. */
static uint8_t buttons(const A78Machine *m, unsigned reg, uint8_t open_bus) {
    unsigned pad = reg < 12 ? (reg - 8) / 2 : reg - 12;
    unsigned level;
    if (reg < 12) level = m->pads[pad] & (reg & 1 ? A78_BUTTON1 : A78_BUTTON2);
    else {
        unsigned line = pad ? 16 : 4;
        int separate = (m->riot.ddr_b & line) && !(m->riot.out_b & line);
        level = separate || !(m->pads[pad] & (A78_BUTTON1 | A78_BUTTON2));
    }
    return (uint8_t)((open_bus & 0x7f) | (level ? 0x80 : 0));
}

void a78_input(A78Machine *m, uint8_t pad0, uint8_t pad1, uint8_t switches) {
    static const uint8_t lines[4] = {0x80, 0x40, 0x20, 0x10}; /* right, left, down, up */
    m->pads[0] = pad0;
    m->pads[1] = pad1;
    m->riot.input_a = 0xff;
    for (unsigned i = 0; i < 4; ++i) {
        if (pad0 & (1u << i)) m->riot.input_a &= (uint8_t)~lines[i];
        if (pad1 & (1u << i)) m->riot.input_a &= (uint8_t)~(lines[i] >> 4);
    }
    /* RESET, SELECT and PAUSE read 0 pressed; a difficulty switch reads 1 in position A. */
    m->riot.input_b = (uint8_t)(0x3f & ~(switches & (A78_RESET | A78_SELECT | A78_PAUSE)));
    m->riot.input_b |= switches & (A78_LEFT_A | A78_RIGHT_A);
}

/* The RAM in the pages of the registers (the zero page and the stack), while nothing is due. */
static uint8_t *plain_ram(A78Machine *m, uint16_t a) {
    int32_t due = m->cpu.bus_pending + 4;
    if (a < 0x40 || a >= 0x200 || due >= m->cpu.bus_budget) return NULL;
    m->cpu.bus_pending = due;
    return &m->ram[a + 0x800];
}

uint8_t cpu_read(Cpu *cpu, uint16_t a) {
    A78Machine *m = cpu->bus;
    a = io_address(a);
    const uint8_t *ram = plain_ram(m, a);
    if (ram) return cpu->open_bus = *ram;
    catch_up(m, 0);
    while (m->wsync) run(m, to_point(m));
    run(m, a < 0x20 || (a >= 0x280 && a < 0x2a0) || riot_ram(a) ? 6 : 4);
    uint8_t value;
    if (a < 0x20 && (a & 15) >= 8 && (a & 15) < 14) value = buttons(m, a & 15, cpu->open_bus);
    else if (a < 0x20) value = a26_tia_read(&m->tia, a, cpu->open_bus);
    else if (a == 0x28) value = (m->line < 16 || m->line >= vblank_start(m)) ? 0x80 : 0;
    else if ((a >= 0x280 && a < 0x2a0) || riot_ram(a)) value = a26_riot_read(&m->riot, a);
    else value = memory(m, a);
    set_budget(m);
    return cpu->open_bus = value;
}

void cpu_write(Cpu *cpu, uint16_t a, uint8_t value) {
    A78Machine *m = cpu->bus;
    a = io_address(a);
    uint8_t *plain = plain_ram(m, a);
    if (plain) {
        cpu->open_bus = *plain = value;
        return;
    }
    catch_up(m, a < 0x20 || (a >= 0x280 && a < 0x2a0) || riot_ram(a) ? 6 : 4);
    cpu->open_bus = value;
    Pokey *pokey = mapped_pokey(m, a);
    if (pokey) {
        pokey_write(pokey, a, value);
        update_irq(m);
    } else if (a < 0x20) {
        if (!m->locked) {
            m->control = value;
            m->locked = value & 1;
            map(m);
        }
        a26_tia_write(&m->tia, a, value);
    } else if (a < 0x40) {
        if (a == 0x24) m->wsync = 1;
        else if (a != 0x28) m->maria.regs[a - 0x20] = value;
    } else if ((a >= 0x280 && a < 0x2a0) || riot_ram(a)) {
        a26_riot_write(&m->riot, a, value);
    } else if (a >= 0x4000) {
        unsigned bank = m->cart.bank;
        a78_cart_write(&m->cart, a, value);
        if (m->cart.bank != bank) map(m);
    } else {
        int ram = ram_index(a);
        if (ram >= 0) m->ram[ram] = value;
    }
    set_budget(m);
}

int a78_init(A78Machine *m, const uint8_t *rom, size_t size, A78CartType type,
             const uint8_t *bios, size_t bios_size, int pal) {
    return a78_init_with_pokey(m, rom, size, type, bios, bios_size, pal, (A78PokeyConfig){0}, 0);
}

int a78_init_with_pokey(A78Machine *m, const uint8_t *rom, size_t size, A78CartType type,
                        const uint8_t *bios, size_t bios_size, int pal, A78PokeyConfig pokey,
                        unsigned ram_mask) {
    if ((bios_size && !bios) || bios_size > 0x4000) return -1;
    memset(m, 0, sizeof *m);
    if (a78_cart_init(&m->cart, rom, size, type, ram_mask)) return -1;
    m->pokey_config = pokey;
    m->bios = bios;
    m->bios_size = bios_size;
    m->pal = pal;
    m->control = bios_size ? 0 : 4;
    m->cpu.bus = m;
    m->cpu.decimal_enabled = 1;
    a26_riot_init(&m->riot);
    a26_tia_init(&m->tia);
    a78_input(m, 0, 0, 0);
    if (pal) m->tia.color_rate = 3546894;
    a78_resume(m);
    cpu_reset(&m->cpu);
    return 0;
}

int a78_block_ready(A78Machine *m, uint16_t pc) {
    return pc >= 0x4000 && a78_cart_visible(m, pc) && !mapped_pokey(m, pc) &&
           !(m->cart.ram_mask && pc < 0x8000);
}

static unsigned step(A78Machine *m) {
    Cpu *cpu = &m->cpu;
    if (cpu->jammed) {
        catch_up(m, 4);
        set_budget(m);
        return 1;
    }
    if ((m->recomp.program || m->recomp.trace) && !cpu->poll_prev &&
        a78_block_ready(m, cpu->pc)) {
        unsigned bank = a78_code_bank(&m->cart, cpu->pc);
        Cpu6502Block fn = m->recomp.program ? m->recomp.program->lookup(bank, cpu->pc) : NULL;
        if (!fn && m->recomp.trace) cpu6502_trace_mark(m->recomp.trace, bank, cpu->pc); /* interpreted */
        if (fn) {
            uint64_t before = cpu->cycles;
            unsigned count = fn(cpu);
            m->recomp.cycles += cpu->cycles - before;
            m->recomp.instructions += count;
            ++m->recomp.blocks;
            return count;
        }
    }
    cpu_step(cpu);
    return 1;
}

int a78_diff_frame(A78Machine *m, A78Machine *reference) {
    unsigned frame = m->frames;
    m->tia.sample_count = 0;
    if (reference) reference->tia.sample_count = 0;
    while (m->frames == frame) {
        unsigned pc = m->cpu.pc;
        unsigned count = step(m);
        if (!reference) continue;
        while (count--) step(reference);
        if (memcmp(&m->cpu, &reference->cpu, offsetof(Cpu, bus)) || m->cpu.open_bus != reference->cpu.open_bus ||
            m->cpu.bus_pending != reference->cpu.bus_pending ||
            m->frames != reference->frames) {
            fprintf(stderr, "Atari diff: CPU or frame timing diverged at $%04x, cycle %llu\n",
                    pc, (unsigned long long)m->cpu.cycles);
            return -1;
        }
    }
    catch_up(m, 0);
    set_budget(m);
    if (reference) {
        catch_up(reference, 0);
        set_budget(reference);
    }
    if (reference && memcmp((const unsigned char *)m + offsetof(A78Machine, cart),
                            (const unsigned char *)reference + offsetof(A78Machine, cart),
                            offsetof(A78Machine, recomp) - offsetof(A78Machine, cart))) {
        fprintf(stderr, "Atari diff: machine state diverged at frame %u\n", m->frames);
        return -1;
    }
    return 0;
}

void a78_frame(A78Machine *m) {
    (void)a78_diff_frame(m, NULL);
}
