/* Save states (core/state_file.h): the machine struct with its pointers
 * cleared. Taken between frames. */
#include "pce.h"

#include "state_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE_VERSION 3  /* raised when what a state holds changes */

/* What a state does not keep: where things are, and the program's own counts. */
static void clear(Pce *m) {
    memset((void *)m->cpu.read_map, 0, sizeof m->cpu.read_map);
    memset(m->cpu.write_map, 0, sizeof m->cpu.write_map);
    m->cpu.bus = NULL;
    m->rom = m->misses = NULL;
    m->recomp_on = 0;
    m->cycles_native = m->cycles_interp = 0;
    m->cd.disc = NULL;
}

/* A HuCard's state is the machine without the CD unit, as before there was one. */
static size_t held(const Pce *m) { return m->cd.disc ? sizeof *m : offsetof(Pce, cd); }

/* The fields used as indexes, counts or times hold values the machine can have. */
static int sane(const Pce *m) {
    const PceVideo *v = &m->video;
    if (m->sgx.enabled && (m->sgx.video.ar >= 32 || m->sgx.vpc[6] > 1 || m->sgx.latched > 3)) return 0;
    for (int i = 0; i < 6; i++)
        if (m->psg.ch[i].index > 31) return 0;
    for (int y = 0; y < PCE_HEIGHT; y++) {
        const PceVideoRow *row = &v->row[y];
        if (row->dots > PCE_MAX_WIDTH ||
            (row->dots && (row->clocks_per_dot < 2 || row->clocks_per_dot > 4)) || row->hds > 0x7F) return 0;
    }
    return m->cpu.fast <= 1 && m->cpu.step[0] == 12 && m->cpu.step[1] == 3 && v->ar < 32 && v->vce_addr < 512 &&
           v->width >= 8 && v->width <= PCE_MAX_WIDTH && m->psg.clocks < PSG_CLOCKS_PER_SAMPLE && m->psg_rest < 6 &&
           m->audio_count <= PCE_AUDIO_MAX && m->tap <= 6 && m->line >= 0 && m->line < PCE_LINES &&
           m->point >= 0 && m->point <= 3 && m->line_end >= m->clock && m->line_end - m->clock <= PCE_LINE_CLOCKS &&
           m->timer_clock < 3072 && m->budget == m->cpu.wait && m->budget >= 0 && m->budget <= 3072 * 128;
}

int pce_state_save(const Pce *m, const char *path) {
    Pce *copy = malloc(sizeof *copy);
    if (!copy) return -1;
    memcpy(copy, m, sizeof *copy);
    clear(copy);
    int bad = state_file_save(path, "PCE", STATE_VERSION, m->crc, &(StatePart){copy, held(m)}, 1);
    free(copy);
    return bad ? -1 : 0;
}

/* The first format has the same machine bytes except for the row geometry.
 * Recreate what that renderer showed using its single frame-wide mode. */
static int load_v1(Pce *copy, const char *path, uint32_t crc) {
    size_t before = offsetof(Pce, video) + offsetof(PceVideo, row);
    size_t after = offsetof(Pce, psg);
    size_t rom = offsetof(Pce, rom);
    size_t middle = offsetof(Pce, bram_status) + 1 - after;
    /* Removing the video fields also changes the padding before the first pointer. */
    size_t alignment = _Alignof(uint8_t *);
    size_t padding = (alignment - (before + middle) % alignment) % alignment;
    uint8_t ignored[sizeof(uint8_t *)];
    StatePart parts[] = {{copy, before}, {(uint8_t *)copy + after, middle},
                         {ignored, padding}, {(uint8_t *)copy + rom, offsetof(Pce, sgx) - rom}};
    char err[128];
    if (state_file_load(path, "PCE", 1, crc, parts, 4, err, sizeof err)) return -1;
    PceVideo *v = &copy->video;
    if (v->width < 8 || v->width > PCE_MAX_WIDTH) return -1;
    memset(v->row, 0, sizeof v->row);
    for (int y = 0; y < PCE_HEIGHT; y++) {
        v->row[y].dots = (uint16_t)v->width;
        v->row[y].clocks_per_dot = v->vce_ctrl & 2 ? 2 : v->vce_ctrl & 1 ? 3 : 4;
        v->row[y].border = v->rgb[256];
    }
    pce_video_latch(v);  /* version 1 read the scroll when drawing */
    if (copy->point) copy->point++;  /* its points: display, raster, end */
    return 0;
}

int pce_state_load(Pce *m, const char *path, char *err, size_t errlen) {
    Pce *copy = calloc(1, sizeof *copy);
    int bad = !copy;
    if (bad) snprintf(err, errlen, "out of memory");
    else if (state_file_load(path, "PCE", STATE_VERSION, m->crc, &(StatePart){copy, held(m)}, 1, err, errlen)) {
        char legacy_err[128];
        StatePart legacy = {copy, offsetof(Pce, sgx)};
        bad = m->sgx.enabled || m->cd.disc ||
              (state_file_load(path, "PCE", 2, m->crc, &legacy, 1, legacy_err, sizeof legacy_err) &&
               load_v1(copy, path, m->crc));
    }
    if (!bad && (copy->sgx.enabled != m->sgx.enabled || copy->crc != m->crc || copy->rom_size != m->rom_size ||
        copy->populous != m->populous || (m->sf2 ? copy->sf2 < 1 || copy->sf2 > 4 : copy->sf2 != 0) || !sane(copy) ||
        (m->cd.disc && !pce_cd_sane(&copy->cd))))
        bad = 1, snprintf(err, errlen, "damaged");
    if (bad) {
        free(copy);
        return -1;
    }
    clear(copy);  /* the loaded pointers: pce_map makes them again */
    copy->rom = m->rom;
    copy->cd.disc = m->cd.disc;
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
