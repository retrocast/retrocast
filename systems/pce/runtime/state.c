/* Save states (core/state_file.h): the machine struct with its pointers
 * cleared. Taken between frames. */
#include "pce.h"

#include "state_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE_VERSION 1  /* raised when what a state holds changes */

/* What a state does not keep: where things are, and the program's own counts. */
static void clear(Pce *m) {
    memset((void *)m->cpu.read_map, 0, sizeof m->cpu.read_map);
    memset(m->cpu.write_map, 0, sizeof m->cpu.write_map);
    m->cpu.bus = NULL;
    m->rom = m->misses = NULL;
    m->recomp_on = 0;
    m->cycles_native = m->cycles_interp = 0;
}

/* The fields used as indexes, counts or times hold values the machine can have. */
static int sane(const Pce *m) {
    const PceVideo *v = &m->video;
    for (int i = 0; i < 6; i++)
        if (m->psg.ch[i].index > 31) return 0;
    return m->cpu.fast <= 1 && m->cpu.step[0] == 12 && m->cpu.step[1] == 3 && v->ar < 32 && v->vce_addr < 512 &&
           v->width >= 8 && v->width <= PCE_MAX_WIDTH && m->psg.clocks < PSG_CLOCKS_PER_SAMPLE && m->psg_rest < 6 &&
           m->audio_count <= PCE_AUDIO_MAX && m->tap <= 6 && m->line >= 0 && m->line < PCE_LINES &&
           m->point >= 0 && m->point <= 2 && m->line_end >= m->clock && m->line_end - m->clock <= PCE_LINE_CLOCKS &&
           m->timer_clock < 3072 && m->budget == m->cpu.wait && m->budget >= 0 && m->budget <= 3072 * 128;
}

int pce_state_save(const Pce *m, const char *path) {
    Pce *copy = malloc(sizeof *copy);
    if (!copy) return -1;
    memcpy(copy, m, sizeof *copy);
    clear(copy);
    int bad = state_file_save(path, "PCE", STATE_VERSION, m->crc, &(StatePart){copy, sizeof *copy}, 1);
    free(copy);
    return bad ? -1 : 0;
}

int pce_state_load(Pce *m, const char *path, char *err, size_t errlen) {
    Pce *copy = malloc(sizeof *copy);
    int bad = !copy;
    if (bad) snprintf(err, errlen, "out of memory");
    else if (state_file_load(path, "PCE", STATE_VERSION, m->crc, &(StatePart){copy, sizeof *copy}, 1, err, errlen)) bad = 1;
    else if (copy->crc != m->crc || copy->rom_size != m->rom_size || copy->populous != m->populous ||
             (m->sf2 ? copy->sf2 < 1 || copy->sf2 > 4 : copy->sf2 != 0) || !sane(copy))
        bad = 1, snprintf(err, errlen, "damaged");
    if (bad) {
        free(copy);
        return -1;
    }
    clear(copy);  /* the loaded pointers: pce_map makes them again */
    copy->rom = m->rom;
    copy->misses = m->misses;
    copy->recomp_on = m->recomp_on;
    copy->cycles_native = m->cycles_native;
    copy->cycles_interp = m->cycles_interp;
    copy->japan = m->japan;  /* settings, not the machine's state */
    copy->six = m->six;
    memcpy(m, copy, sizeof *m);
    free(copy);
    pce_map(m);
    return 0;
}
