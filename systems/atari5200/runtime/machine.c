#include "machine.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static uint8_t memory(void *bus, uint16_t address) {
    A52Machine *m = bus;
    const uint8_t *page = m->cpu.read_map[address >> 11];
    if (page) return page[address & 0x7ff];
    if (address < 0x4000) return m->ram[address];
    if (address < 0xc000) return a52_cart_read(&m->cart, address);
    if (address >= 0xf800) return m->bios[address - 0xf800];
    return 0xff;
}

/* POKEY's keyboard scan: one code a line, its state machine as the Altirra
 * Hardware Reference Manual (5, Scan algorithm) gives it. GTIA's CONSOL picks
 * the controller. A keypad key drives KBCODE bits 1-4; the K0 and K5 lines are
 * not wired (13, Keypad), so it is down at four codes (Start: $18, $19, $38,
 * $39). With debounce off (SKCTL bit 0), as the 5200 needs, the compare always
 * passes: $18 starts a press, $19 is reported (KBCODE, the interrupt, SKSTAT
 * bit 2 down), $1A and $1B release it; the same at $38-$3B. So a held key
 * reads $19 and $39 by turns and is down for two lines of 32 (Pitfall! waits
 * for $19 with SKSTAT up). The upper button is Shift/Control (KBCODE bits 6-7,
 * SKSTAT bit 3) and Break (its interrupt). Scan off (SKCTL bit 1): state 0. */
static void scan_keys(A52Machine *m) {
    const A52Pad *pad = &m->pads[m->gtia.reg[0x1f] & 3];
    const uint8_t code = m->scan;
    m->pokey.skstat = (uint8_t)((m->pokey.skstat & ~8) | (pad->fire2 ? 8 : 0));
    if (pad->fire2 && !m->scanned_fire2) pokey_raise(&m->pokey, POKEY_IRQ_BREAK);
    m->scanned_fire2 = pad->fire2;
    /* shortcut: the pot counter steps at a line's end, not at 81+114N cycles from the SKCTL write; fast scan (SKCTL bit 2) is not modelled */
    if ((m->pokey.skctl & 3) && m->pot_count < 228) ++m->pot_count; /* frozen in initialization mode */
    if (!(m->pokey.skctl & 2)) {
        m->scan = 0, m->key_state = 0;
        m->pokey.skstat &= (uint8_t)~4;
        return;
    }
    m->scan = (uint8_t)((code + 1) & 63);
    const int down = pad->key && !((code ^ pad->key) & 0x1e);
    const int match = !(m->pokey.skctl & 1) || code == m->key_compare;
    switch (m->key_state) {
    case 0:
        if (down) m->key_compare = code, m->key_state = 1;
        break;
    case 1:
        if (match && down) {
            m->pokey.key = (uint8_t)~(code | (pad->fire2 ? 0xc0 : 0));
            m->pokey.skstat |= 4;
            pokey_raise(&m->pokey, POKEY_IRQ_KEY);
            m->key_state = 3;
        } else if (match || down) {
            m->key_state = 0;
        }
        break;
    case 3:
        if (match && !down) m->key_state = 2;
        break;
    default:
        if (match && !down) m->pokey.skstat &= (uint8_t)~4, m->key_state = 0;
        break;
    }
}

/* The lazy clock: accesses to plain memory only count their cycles
 * (cpu.bus_pending) up to the next point where something happens
 * (cpu.bus_budget); everything else first runs the machine that far. */

static void sound(A52Machine *m, unsigned cycles) {
    while (cycles) {
        unsigned step = pokey_quiet(&m->pokey);
        unsigned left = (A52_CLOCK - m->sample_phase + A52_RATE - 1) / A52_RATE; /* to the next sample */
        if (step > cycles) step = cycles;
        if (step > left) step = left;
        if (step) pokey_skip(&m->pokey, step);
        else {
            pokey_tick(&m->pokey);
            m->cpu.irq = pokey_irq(&m->pokey) != 0;
            step = 1;
        }
        m->sample_sum += pokey_level(&m->pokey) * step;
        m->sample_clocks += step;
        m->sample_phase += A52_RATE * step;
        cycles -= step;
        if (m->sample_phase < A52_CLOCK) continue;
        m->sample_phase -= A52_CLOCK;
        if (m->sample_count < A52_AUDIO_MAX)
            m->samples[m->sample_count++] = (float)m->sample_sum / (float)(m->sample_clocks * 60);
        m->sample_sum = m->sample_clocks = 0;
    }
    m->cpu.irq = pokey_irq(&m->pokey) != 0;
}

enum { VSCROL_DLI_CYCLE = 6, NMIST_CYCLE = 8, NMI_CYCLE = 9, WSYNC_CYCLE = 105, VCOUNT_CYCLE = 111 };
enum { WSYNC_HELD = 1, WSYNC_PENDING };

/* ANTIC's look ahead at the display list: no bank switching. */
static uint8_t peek(void *bus, uint16_t address) {
    const A52Machine *m = bus;
    if (address < 0x4000) return m->ram[address];
    if (address < 0xc000) return a52_cart_peek(&m->cart, address);
    if (address >= 0xf800) return m->bios[address - 0xf800];
    return 0xff;
}

/* The line's DMA cycles, at its start. */
static void plan_line(A52Machine *m) {
    a52_antic_dma(&m->video, m->line, peek, m, m->steal);
    int first_instruction = m->line == A52_FIRST_LINE || (!m->video.remaining && !m->video.waiting);
    int display_fetch = (m->video.reg[0] & 32) && first_instruction && m->steal[1];
    if (m->video.reg[0] & 8) m->phantom_pm = 0;
    else if (m->steal[0]) m->phantom_pm = 3;
    else m->phantom_pm = display_fetch ? 4 : 0;
}

/* Bound the lazy clock at DMA samples, interrupts and line boundaries. */
static unsigned to_point(const A52Machine *m) {
    if (m->phantom_pm && (m->gtia.reg[0x1d] & 3) && m->cycle < NMIST_CYCLE) return 1;
    const A52Antic *v = &m->video;
    if (m->cycle >= WSYNC_CYCLE && v->row_on == 1 && v->row_mode >= 2 && v->row_mode <= 7 && v->row_count &&
        v->row_fetch + (v->row_count - 1) * v->row_rate >= m->cycle)
        return 1;
    return (m->cycle < NMIST_CYCLE ? NMIST_CYCLE : m->cycle < m->nmi_cycle ? m->nmi_cycle :
            m->cycle < WSYNC_CYCLE ? WSYNC_CYCLE : A52_CYCLES) - m->cycle;
}

/* The 2 KB pages that are plain memory. */
static void map(A52Machine *m) {
    Cpu *c = &m->cpu;
    for (unsigned page = 0; page < 32; ++page) {
        uint16_t a = (uint16_t)(page << 11);
        c->write_map[page] = a < 0x4000 ? m->ram + a : NULL;
        c->read_map[page] = a < 0x4000 ? m->ram + a : a >= 0xf800 ? m->bios : a52_cart_page(&m->cart, a);
    }
    c->bus_step = 1;
    m->mapped[0] = m->cart.bank[0];
    m->mapped[1] = m->cart.bank[1];
}

static void remap(A52Machine *m) {
    if (m->mapped[0] != m->cart.bank[0] || m->mapped[1] != m->cart.bank[1]) map(m);
}

/* GTIA still samples its graphics inputs when display-list or missile DMA
 * starts the P/M sequence with ANTIC's player fetches disabled. */
static void phantom_graphics(A52Machine *m) {
    unsigned cycle = m->cycle;
    unsigned first_player = m->phantom_pm;
    uint8_t bytes[5] = {0};
    unsigned mask = 0;
    if (cycle == 1 && first_player == 4 && (m->gtia.reg[0x1d] & 1)) {
        bytes[4] = peek(m, m->video.list);
        mask = 16;
    } else if (cycle >= first_player && cycle < first_player + 4 && (m->gtia.reg[0x1d] & 2)) {
        unsigned player = cycle - first_player;
        uint8_t bus = m->cpu.open_bus;
        if (cycle == 7 && m->steal[6]) {
            uint16_t list = m->video.list;
            list = (uint16_t)((list & 0xfc00) | ((list + 1) & 0x3ff));
            bus = peek(m, list);
        }
        bytes[player] = bus;
        mask = 1u << player;
    }
    if (mask) a52_gtia_latch(&m->gtia, bytes, mask, !(m->line & 1), 15);
}

static void run(A52Machine *m, unsigned cycles) {
    while (cycles) {
        if (m->phantom_pm && (m->gtia.reg[0x1d] & 3) && m->cycle < NMIST_CYCLE) phantom_graphics(m);
        unsigned step = to_point(m);
        if (step > cycles) step = cycles;
        sound(m, step);
        m->cycle += step;
        cycles -= step;
        if (m->cycle == A52_CYCLES) {
            a52_antic_draw(&m->video, &m->gtia, memory, m, A52_WIDTH); /* the rest of the line */
            a52_antic_end_line(&m->video, m->line);
            m->cycle = 0;
            scan_keys(m);
            if (++m->line == A52_LINES) {
                m->line = 0;
                ++m->frames;
            }
            plan_line(m);
        }
        if (m->cycle == WSYNC_CYCLE && m->wsync == WSYNC_HELD) m->wsync = 0;
        /* The line's fetches and picture; its DMA cycles were planned at its start. */
        if (m->cycle == NMIST_CYCLE) {
            m->nmi_event = 0;
            (void)a52_antic_line(&m->video, &m->gtia, m->line, memory, m, m->triggers, &m->nmi_event);
            if (m->late_vscroll) {
                a52_antic_vscroll(&m->video, m->late_vscroll, 1);
                m->late_vscroll = 0;
            }
            m->nmi_cycle = (m->video.reg[14] & m->nmi_event) ? NMI_CYCLE : 0;
            remap(m);
        }
        if (m->nmi_cycle && m->cycle == m->nmi_cycle) {
            /* The ANTIC edge is lost if it lands on the IRQ/BRK status push. */
            if (!m->cpu.irq_vector_latched) {
                m->cpu.nmi = 1;
                /* RDY stretches the read, but the CPU can still see the NMI edge. */
                if (m->wsync == WSYNC_HELD) m->cpu.poll = 1;
            }
            m->nmi_cycle = 0;
        }
    }
}

static void catch_up(A52Machine *m) {
    run(m, (unsigned)m->cpu.bus_pending);
    m->cpu.bus_pending = 0;
}

/* DMA holds the CPU, WSYNC its reads, and a timer can interrupt between any
 * two cycles (the keyboard only at a line's end). */
static void set_budget(A52Machine *m) {
    int held = m->steal[m->cycle] || m->wsync || (m->pokey.irq_enable & 0x1f);
    if (m->cpu.irq != (pokey_irq(&m->pokey) != 0)) held = 1; /* just raised: the CPU sees it on the next cycle */
    unsigned free = 0, point = to_point(m); /* the cycles before the next point or taken cycle */
    while (free < point && !m->steal[m->cycle + free]) ++free;
    m->cpu.bus_budget = held ? 0 : (int32_t)free;
}

void a52_resume(A52Machine *m) {
    m->cpu.bus = m;
    map(m);
    set_budget(m);
}

/* ANTIC's cycles hold the CPU, WSYNC its reads until horizontal blank (and any of ANTIC's cycles there). */
static void wait_for_bus(A52Machine *m, int reading) {
    for (;;) {
        unsigned taken = 0;
        while (m->cycle + taken < A52_CYCLES && m->steal[m->cycle + taken]) ++taken;
        if (m->wsync == WSYNC_PENDING) {
            /* RDY arrives a cycle after the write. A CPU read has already
             * started by then, unless ANTIC took that cycle. */
            m->wsync = WSYNC_HELD;
            if (!taken) return;
        } else if (taken) {
            run(m, taken);
        } else if (reading && m->wsync) {
            run(m, to_point(m));
        } else return;
    }
}

static uint8_t pot_target(const A52Machine *m, unsigned pot) {
    return m->gtia.reg[0x1f] & 4 ? (uint8_t)~m->pokey.pot[pot] : 228;
}

/* VCOUNT, the scan line over two: the next line's from cycle 111 (Altirra
 * Hardware Reference Manual 4.10), and on the last line $83 for that one cycle
 * before it wraps to 0. A game waiting on it (The Activision Decathlon) runs
 * the rest of its frame from there. */
static uint8_t vcount(const A52Machine *m) {
    /* The cycle the read took: run() has moved one past it (Altirra's $82 there, not $83). */
    unsigned line = m->line, cycle = m->cycle;
    if (cycle) --cycle;
    else line = (line + A52_LINES - 1) % A52_LINES, cycle = A52_CYCLES - 1;
    if (cycle >= VCOUNT_CYCLE) {
        ++line;
        if (line == A52_LINES) line = cycle == VCOUNT_CYCLE ? A52_LINES : 0;
    }
    return (uint8_t)(line >> 1);
}

uint8_t cpu_read(Cpu *cpu, uint16_t addr) {
    A52Machine *m = cpu->bus;
    catch_up(m);
    wait_for_bus(m, 1);
    unsigned read_cycle = m->cycle;
    run(m, 1);
    uint8_t value;
    if ((addr & 0xf000) == 0xc000) {
        if ((addr & 31) < 16 && m->cycle > 16)
            a52_antic_draw(&m->video, &m->gtia, memory, m, 4 * (m->cycle - 16));
        value = a52_gtia_read(&m->gtia, addr, m->triggers);
    }
    else if ((addr & 0xff00) == 0xd400) {
        switch (addr & 15) {
        case 11: value = vcount(m); break;
        case 15: value = m->video.status | 0x1f; break;
        default: value = 0xff; break; /* ANTIC drives $FF on its other reads (Acid5200 antic_default) */
        }
    } else if ((addr & 0xf800) == 0xe800) {
        value = pokey_read(&m->pokey, addr);
        /* The pot scan (Altirra HRM 5.9): from POTGO a counter goes up a line to
         * 228; a POT reads it until it reaches the stick's value, ALLPOT has the
         * bit of each still counting. CONSOL bit 2 powers the sticks; without it
         * every POT goes to 228 (13.3). */
        if ((addr & 15) <= 8) {
            unsigned bits = 0;
            for (unsigned i = 0; i < 8; ++i)
                if (m->pot_count < pot_target(m, i)) bits |= 1u << i;
            if ((addr & 15) == 8) value = m->pot_count < 228 ? (uint8_t)bits : 0;
            else value = bits >> (addr & 7) & 1 ? m->pot_count : pot_target(m, addr & 7);
        }
    } else if (addr >= 0xc000 && addr < 0xf800) value = cpu->open_bus; /* nothing drives the bus here (HRM 13.2) */
    else value = memory(m, addr);
    remap(m);
    set_budget(m);
    if (read_cycle >= A52_DMA_END) a52_antic_virtual_fetch(&m->video, read_cycle, value);
    return cpu->open_bus = value;
}

void cpu_write(Cpu *cpu, uint16_t addr, uint8_t value) {
    A52Machine *m = cpu->bus;
    /* ANTIC HALT holds both bus directions. WSYNC asserts RDY for reads. */
    catch_up(m);
    wait_for_bus(m, 0);
    unsigned write_cycle = m->cycle;
    run(m, 1);
    cpu->open_bus = value;
    if (write_cycle >= A52_DMA_END) a52_antic_virtual_fetch(&m->video, write_cycle, value);
    if (addr < 0x4000) m->ram[addr] = value;
    else if (addr < 0xc000) a52_cart_select(&m->cart, addr);
    else if ((addr & 0xf000) == 0xc000) {
        /* GTIA takes a write from a colour clock on (the Altirra Hardware
         * Reference Manual, Table 18): colours 2c-1, PRIOR 2c, sprite images
         * and sizes 2c+1, positions 2c+3; pixel x is (colour clock - $20) * 2.
         * The line is drawn with the old value up to there. */
        unsigned reg = addr & 31;
        int late = reg <= 7 ? 3 : reg <= 0x11 || reg == 0x1e ? 1 : reg == 0x1b ? 0 : -1;
        int x = (2 * (int)m->cycle + late - 0x20) * 2;
        if (m->cycle > NMIST_CYCLE && x > 0) a52_antic_draw(&m->video, &m->gtia, memory, m, (unsigned)x);
        a52_gtia_write(&m->gtia, addr, value);
    }
    else if ((addr & 0xff00) == 0xd400) {
        unsigned reg = addr & 15;
        if ((reg == 1 || reg == 9) && m->cycle > NMIST_CYCLE) a52_antic_fetch(&m->video, memory, m, m->cycle); /* CHACTL, CHBASE: the font bytes before */
        if (reg == 10) {
            if (!m->wsync || write_cycle == WSYNC_CYCLE - 1) m->wsync = WSYNC_PENDING;
        }
        else if (reg == 15) {
            if (m->cycle != NMIST_CYCLE || !m->nmi_event) m->video.status = 0;
        } else if (reg == 5) {
            /* The DLI decision is made before the rest of the line setup.
             * A later write can still change the row count for the next line. */
            if (write_cycle >= VSCROL_DLI_CYCLE && write_cycle < NMIST_CYCLE)
                m->late_vscroll = (uint8_t)(16 | (value & 15));
            else
                a52_antic_vscroll(&m->video, value, write_cycle >= NMIST_CYCLE && write_cycle < 109);
        } else {
            /* A late enable can still raise the edge, with one cycle of delay. */
            if (reg == 14 && m->cycle == NMIST_CYCLE && !m->nmi_cycle && (value & m->nmi_event))
                m->nmi_cycle = NMI_CYCLE + 1;
            int retime = (reg == 0 || reg == 4) && m->cycle > NMIST_CYCLE &&
                         m->video.reg[reg] != value;
            if (retime && m->cycle > 16)
                a52_antic_draw(&m->video, &m->gtia, memory, m, 4 * (m->cycle - 16));
            m->video.reg[reg] = value;
            if (retime) a52_antic_retime(&m->video, memory, m, m->cycle, m->steal);
            if (reg == 2) m->video.list = (uint16_t)((m->video.list & 0xff00) | value);
            if (reg == 3) m->video.list = (uint16_t)((m->video.list & 0x00ff) | ((unsigned)value << 8));
        }
    } else if ((addr & 0xf800) == 0xe800) {
        if ((addr & 15) == 11) m->pot_count = 0; /* POTGO */
        pokey_write(&m->pokey, addr, value);
        m->cpu.irq = pokey_irq(&m->pokey) != 0;
    }
    remap(m);
    set_budget(m);
}

void a52_input(A52Machine *m, const A52Pad pads[4]) {
    m->triggers = 15;
    m->pokey.allpot = 255;
    for (unsigned i = 0; i < 4; ++i) {
        m->pads[i] = pads[i];
        if (pads[i].fire) m->triggers &= (uint8_t)~(1u << i);
        m->pokey.pot[2 * i] = (uint8_t)~pads[i].x;
        m->pokey.pot[2 * i + 1] = (uint8_t)~pads[i].y;
    }
}

int a52_init(A52Machine *m, const uint8_t *rom, size_t size,
             const uint8_t *bios, size_t bios_size) {
    A52Cart cart;
    if (!bios || bios_size != 0x800 || a52_cart_init(&cart, rom, size)) return -1;
    memset(m, 0, sizeof *m);
    m->cart = cart;
    m->bios = bios;
    m->gtia.trigger_latch = 15;
    m->pokey.key = 0xff; /* KBCODE reads $00 until a key is scanned (Altirra); H.E.R.O. reads it unpressed */
    m->pot_count = 228; /* no scan until POTGO */
    const A52Pad idle = {A52_POT_CENTER, A52_POT_CENTER, 0, 0, 0};
    const A52Pad pads[4] = {idle, idle, idle, idle};
    a52_input(m, pads);
    m->cpu.bus = m;
    m->cpu.decimal_enabled = 1;
    a52_resume(m);
    cpu_reset(&m->cpu);
    return 0;
}

int a52_block_ready(A52Machine *m, uint16_t pc) {
    if (pc < 0x4000 || pc >= 0xc000) return 0;
    /* ANTIC can change a bank during DMA. A constant fetch can occur as
     * late as JSR's sixth CPU cycle. Let the interpreter cross the DMA
     * boundary or a bus stall when instruction bytes are banked. */
    return !a52_code_banked(&m->cart, pc) ||
           a52_bank_fetch_ready(m);
}

static unsigned step(A52Machine *m) {
    Cpu *cpu = &m->cpu;
    if (cpu->jammed) {
        catch_up(m);
        run(m, 1);
        set_budget(m);
        return 1;
    }
    if ((m->recomp.program || m->recomp.trace) && !cpu->poll_prev &&
        a52_block_ready(m, cpu->pc)) {
        unsigned bank = a52_code_bank(&m->cart, cpu->pc);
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

int a52_diff_frame(A52Machine *m, A52Machine *reference) {
    unsigned frame = m->frames;
    m->sample_count = 0;
    if (reference) reference->sample_count = 0;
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
    catch_up(m);
    set_budget(m);
    if (reference) {
        catch_up(reference);
        set_budget(reference);
    }
    if (reference && memcmp((const unsigned char *)m + offsetof(A52Machine, cart),
                            (const unsigned char *)reference + offsetof(A52Machine, cart),
                            offsetof(A52Machine, recomp) - offsetof(A52Machine, cart))) {
        fprintf(stderr, "Atari diff: machine state diverged at frame %u\n", m->frames);
        return -1;
    }
    return 0;
}

void a52_frame(A52Machine *m) {
    (void)a52_diff_frame(m, NULL);
}

