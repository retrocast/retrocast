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

/* Why the loaded state l cannot run on s's game, or NULL. A crafted file can
 * hold any value: what the game fixes is taken from s, sound registers are
 * cut to their bits, and the clocks the machine catches up one step at a time
 * may be at most a frame apart (tests/fuzz: fuzz_state_cps1). */
static const char *state_bad(const Cps1 *s, Cps1 *l) {
    l->line_clocks = s->line_clocks;
    opm_state_fix(&l->opm);
    oki_state_fix(&l->oki);
    if (l->oki_out < -4 * 2048 * 32 || l->oki_out > 4 * 2048 * 32) l->oki_out = 0;  /* four voices' sum */
    l->oki_acc %= (l->oki.pin7 ? 132ull : 165ull) * CPS1_Z80_CLOCK;  /* sample() takes the OKI's samples it is behind */
    if (s->rom->game->group == CPS1_QSOUND && !qsound_state_ok(&l->qs)) return "the sound out of range";
    uint64_t frame = (uint64_t)CPS1_LINES * 768, z80 = l->z80.tstates;  /* clocks a frame: CPU at most, Z80 */
    if (l->line < 0 || l->line > CPS1_LINES) return "the line out of range";  /* cps1_frame runs lines up to CPS1_LINES */
    if (l->cpu.cycles >= 1ull << 56 || z80 >= 1ull << 56) return "the clocks out of range";  /* centuries: no sum below overflows */
    if (l->line_end > l->cpu.cycles + frame || l->lines >= 1ull << 32) return "the clocks out of step";
    uint64_t end = s->rom->game->group == CPS1_QSOUND ? l->lines * 512 : l->lines * CPS1_Z80_CLOCK * 512 / 8000000;  /* as run_z80 */
    if (end > z80 + frame) return "the clocks out of step";
    if (s->rom->game->group == CPS1_QSOUND ? l->snd_next / 15 + frame < z80 || l->qirq_next + frame < z80
                                           : l->snd_next + frame < z80)
        return "the clocks out of step";
    return NULL;
}

int cps1_state_load(Cps1 *s, const char *path, char *err, size_t errlen) {
    static Cps1 loaded;
    if (state_file_load(path, "CPS1", STATE_VERSION, game(s), &(StatePart){&loaded, sizeof loaded}, 1, err, errlen))
        return 1;
    const char *bad = state_bad(s, &loaded);
    if (bad) return snprintf(err, errlen, "a damaged state: %s", bad), 1;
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
