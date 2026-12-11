/* Save states: the machine struct with its pointers cleared. Taken between frames. */
#include "state_file.h"
#include "machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION 2  /* raised when what a state holds changes */

static uint32_t game(const A52Machine *m) {
    return cpu6502_rom_hash(m->cart.rom, m->cart.size) ^ cpu6502_rom_hash(m->bios, 2048);
}

static void clear(A52Machine *m) {
    memset((void *)m->cpu.read_map, 0, sizeof m->cpu.read_map);
    memset(m->cpu.write_map, 0, sizeof m->cpu.write_map);
    m->cpu.bus = NULL;
    m->cart.rom = m->bios = NULL;
    m->recomp = (Cpu6502RecompRun){0};
}

/* The same game, and the fields used as indexes, counts or times hold values
 * the machine can have. */
static int sane(const A52Machine *s, const A52Machine *m) {
    const A52Antic *v = &s->video;
    return s->cart.size == m->cart.size && s->cart.type == m->cart.type &&
           s->cart.bank[0] < a52_code_banks(&m->cart) && s->cart.bank[1] < a52_code_banks(&m->cart) &&
           !s->cpu.bus_pending && s->cycle < A52_CYCLES && s->line < A52_LINES && s->wsync <= 2 && s->scan < 64 && s->key_state <= 3 && s->pot_count <= 228 && s->key_compare < 64 && s->triggers <= 15 &&
           v->row <= 15 && v->row_mode <= 15 && v->row_on <= 2 && v->remaining <= 16 && v->drawn <= A52_WIDTH && v->row_y < A52_HEIGHT && v->row_count <= 48 && v->row_glyphs <= v->row_count && v->row_rate <= 8 && s->sample_count <= A52_AUDIO_MAX &&
           s->sample_phase < A52_CLOCK && s->sample_clocks <= A52_CLOCK / A52_RATE + 1;
}

int a52_state_save(const A52Machine *m, const char *path) {
    A52Machine *copy = malloc(sizeof *copy);
    if (!copy) return -1;
    memcpy(copy, m, sizeof *copy);
    clear(copy);
    int bad = state_file_save(path, "A5200", VERSION, game(m), &(StatePart){copy, sizeof *copy}, 1);
    free(copy);
    return bad;
}

int a52_state_load(A52Machine *m, const char *path, char *err, size_t errlen) {
    A52Machine *copy = malloc(sizeof *copy);
    if (!copy) return snprintf(err, errlen, "out of memory"), -1;
    int bad = state_file_load(path, "A5200", VERSION, game(m), &(StatePart){copy, sizeof *copy}, 1, err, errlen);
    if (!bad && !sane(copy, m)) bad = -1, snprintf(err, errlen, "damaged");
    if (!bad) {
        copy->cart.rom = m->cart.rom;
        copy->bios = m->bios;
        copy->recomp = m->recomp;
        memcpy(m, copy, sizeof *m);
        a52_resume(m);
    }
    free(copy);
    return bad;
}
