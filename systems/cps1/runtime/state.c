/* Save states (cps1.h, core/state_file.h): Cps1 with its pointers cleared,
 * read into a copy, so a refused file (cut, damaged, another game or version)
 * leaves the machine as it was. */
#include <stdio.h>
#include <string.h>

#include "cps1.h"
#include "state_file.h"

#define STATE_VERSION 1  /* raised when what a state holds changes */

static uint32_t game(const Cps1 *s) {  /* the set's name */
    return zip_crc32((const uint8_t *)s->rom->game->id, strlen(s->rom->game->id));
}

int cps1_state_save(const Cps1 *s, const char *path) {
    static Cps1 copy;
    copy = *s;
    copy.rom = NULL, copy.cpu.bus = NULL, copy.z80.bus = NULL, copy.oki.rom = NULL, copy.recomp = NULL, copy.misses = NULL;
    copy.qs.dsp = NULL, copy.qs.rom = NULL;
    return state_file_save(path, "CPS1", STATE_VERSION, game(s), &(StatePart){&copy, sizeof copy}, 1) != 0;
}

int cps1_state_load(Cps1 *s, const char *path, char *err, size_t errlen) {
    static Cps1 loaded;
    if (state_file_load(path, "CPS1", STATE_VERSION, game(s), &(StatePart){&loaded, sizeof loaded}, 1, err, errlen))
        return 1;
    const Cps1Rom *rom = s->rom;
    const Cps1RecompProgram *recomp = s->recomp;  /* this program's code and misses, not the file's */
    uint8_t recomp_on = s->recomp_on, *misses = s->misses;
    *s = loaded;
    s->rom = rom, s->cpu.bus = s, s->z80.bus = s;
    s->recomp = recomp, s->recomp_on = recomp_on, s->misses = misses;
    s->oki.rom = rom->region[CPS1_R_OKI], s->oki.size = rom->size[CPS1_R_OKI];  /* the ROM's, not the file's */
    s->qs.dsp = rom->dsp, s->qs.rom = rom->region[CPS1_R_QSOUND], s->qs.size = rom->size[CPS1_R_QSOUND];
    if (s->snd_n < 0 || s->snd_n > CPS1_SND_BUF) s->snd_n = 0;
    return 0;
}
