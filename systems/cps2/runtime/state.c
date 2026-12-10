#include "machine.h"

#include "state_file.h"
#include "zip.h" /* zip_crc32 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE_VERSION 1 /* raised when what a state holds changes */

static uint32_t game(const RomSet *rom) /* the set's name */
{
    return zip_crc32((const uint8_t *)rom->game->id, strlen(rom->game->id));
}

int cps2_state_save(const Cps2Machine *s, const RomSet *rom, const char *path)
{
    Cps2Machine *copy = malloc(sizeof(*copy));
    if (!copy)
        return -1;
    memcpy(copy, s, sizeof(*copy));
    copy->cpu.bus = copy->audio_cpu.bus = NULL;
    memset(copy->cpu.abort, 0, sizeof(copy->cpu.abort));
    copy->program = copy->audio_program = copy->sound.rom = NULL;
    copy->sound.dsp = copy->opcodes = NULL;
    copy->tiles = copy->executed = NULL;
    copy->record_misses = 0;
    copy->recomp = NULL;
    copy->audio_sample = NULL;
    copy->audio_context = NULL;
    copy->native_clocks = 0;
    int bad = state_file_save(path, "CPS2", STATE_VERSION, game(rom), &(StatePart){copy, sizeof(*copy)}, 1);
    free(copy);
    return bad ? -1 : 0;
}

int cps2_state_load(Cps2Machine *s, const RomSet *rom, const char *path,
                    char *error, size_t error_size)
{
    Cps2Machine *copy = malloc(sizeof(*copy));
    if (!copy) {
        snprintf(error, error_size, "out of memory");
        return -1;
    }
    if (state_file_load(path, "CPS2", STATE_VERSION, game(rom), &(StatePart){copy, sizeof(*copy)}, 1,
                        error, error_size)) {
        free(copy);
        return -1;
    }
    /* the clocks run one step at a time to the frame's end (deadline): at most a frame apart */
    uint64_t frame = 262 * 1024, cycles = copy->cpu.cycles, z80 = copy->audio_cpu.tstates;
    int bad = cycles >= 1ull << 56 || z80 >= 1ull << 56 || /* centuries: no sum below overflows */
              copy->deadline > cycles + frame || copy->line_clock > cycles + frame || copy->line_clock + frame < cycles ||
              (s->audio_program && z80 + frame < cycles / 2) || copy->sample_clock / 15 + frame < z80 ||
              copy->object_bank > 1 || copy->scanline >= 262 || copy->rendered > 224 ||
              copy->cpu.ipl > 7 || copy->audio_bank >= 16 ||
              (s->audio_program && 0x14000u + copy->audio_bank * 0x4000u > s->audio_size) ||
              !qsound_state_ok(&copy->sound);
    if (bad) {
        free(copy);
        snprintf(error, error_size, "a damaged state");
        return -1;
    }
    copy->cpu.bus = copy->audio_cpu.bus = s;
    memset(copy->cpu.abort, 0, sizeof(copy->cpu.abort));
    copy->program = s->program;
    copy->program_size = s->program_size;
    copy->opcodes = s->opcodes;
    copy->tiles = s->tiles;
    copy->tile_size = s->tile_size;
    memcpy(copy->dsp, s->dsp, sizeof(copy->dsp));
    copy->sound.dsp = s->sound.dsp;
    copy->sound.rom = s->sound.rom;
    copy->sound.size = s->sound.size;
    copy->audio_program = s->audio_program;
    copy->audio_size = s->audio_size;
    copy->audio_sample = s->audio_sample;
    copy->audio_context = s->audio_context;
    copy->recomp = s->recomp;
    copy->executed = s->executed;
    copy->record_misses = s->record_misses;
    copy->native_clocks = s->native_clocks;
    copy->dead_board = s->dead_board;
    memcpy(s, copy, sizeof(*s));
    free(copy);
    return 0;
}
