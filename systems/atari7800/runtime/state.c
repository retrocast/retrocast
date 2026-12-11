/* Save states: the machine struct with its pointers cleared. Taken between frames. */
#include "state_file.h"
#include "machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION 2  /* raised when what a state holds changes */

static uint32_t game(const A78Machine *m) {
    return cpu6502_rom_hash(m->cart.rom, m->cart.size) ^ (m->bios_size ? cpu6502_rom_hash(m->bios, m->bios_size) : 0);
}

static void clear(A78Machine *m) {
    memset((void *)m->cpu.read_map, 0, sizeof m->cpu.read_map);
    memset(m->cpu.write_map, 0, sizeof m->cpu.write_map);
    m->cpu.bus = NULL;
    m->cart.rom = m->bios = NULL;
    m->recomp = (Cpu6502RecompRun){0};
}

/* The same game on the same machine, and the fields used as indexes, counts
 * or times hold values it can have. */
static int sane(const A78Machine *s, const A78Machine *m) {
    const A26Tia *t = &s->tia;
    if (s->cart.size != m->cart.size || s->cart.type != m->cart.type || s->cart.ram_mask != m->cart.ram_mask ||
        s->cart.swap != m->cart.swap || s->cart.bank >= a78_code_banks(&m->cart) ||
        s->pal != m->pal || s->bios_size != m->bios_size || t->color_rate != m->tia.color_rate ||
        s->pokey_config.base[0] != m->pokey_config.base[0] || s->pokey_config.base[1] != m->pokey_config.base[1] ||
        s->pokey_config.irq_mask != m->pokey_config.irq_mask) return 0;
    if (s->cpu.bus_pending || s->clock >= 454 || s->line >= (m->pal ? 313u : 263u) || s->ri_phase >= 4 || s->pokey_phase > 3 ||
        s->maria.offset < -1 || s->maria.offset > 15) return 0;
    if (s->riot.divider != 1 && s->riot.divider != 8 && s->riot.divider != 64 && s->riot.divider != 1024) return 0;
    /* as a26_load */
    if (t->x >= 228 || t->y >= A26_HEIGHT || t->sample_count > 2048 || t->pf_pixel > 1 || t->pf_reflect > 1 ||
        t->rsync_skip > t->x || t->next_hmove > 6 || t->motion_counter > 16 || t->moving > 0x1f || t->audio_clock >= 228 ||
        (t->next_hmove && t->next_hmove <= t->pending_delay[0x2a])) return 0;
    for (unsigned i = 0; i < 5; ++i)
        if ((unsigned)t->position[i] >= A26_WIDTH) return 0;
    unsigned pending = 0;
    for (unsigned i = 0; i < 64; ++i) {
        if (t->pending_delay[i] > (i >= sizeof t->reg ? 0 : i == 0x2a ? 6 : 2)) return 0;
        if (t->pending_delay[i]) ++pending;
    }
    return pending == t->pending_count;
}

int a78_state_save(const A78Machine *m, const char *path) {
    A78Machine *copy = malloc(sizeof *copy);
    if (!copy) return -1;
    memcpy(copy, m, sizeof *copy);
    clear(copy);
    int bad = state_file_save(path, "A7800", VERSION, game(m), &(StatePart){copy, sizeof *copy}, 1);
    free(copy);
    return bad;
}

int a78_state_load(A78Machine *m, const char *path, char *err, size_t errlen) {
    A78Machine *copy = malloc(sizeof *copy);
    if (!copy) return snprintf(err, errlen, "out of memory"), -1;
    int bad = state_file_load(path, "A7800", VERSION, game(m), &(StatePart){copy, sizeof *copy}, 1, err, errlen);
    if (!bad && !sane(copy, m)) bad = -1, snprintf(err, errlen, "damaged, or of another setting");
    if (!bad) {
        clear(copy);  /* the loaded pointers: a78_resume makes them again */
        copy->cart.rom = m->cart.rom;
        copy->bios = m->bios;
        copy->recomp = m->recomp;
        memcpy(m, copy, sizeof *m);
        a78_resume(m);
    }
    free(copy);
    return bad;
}
