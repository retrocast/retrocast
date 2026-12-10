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

static int sound_valid(const QSound *q)
{
    if (q->state_counter < 0 || q->state_counter > 5 ||
        q->echo.delay_pos < 0 || q->echo.delay_pos >= 1024)
        return 0;
    for (int ch = 0; ch < 2; ++ch) {
        const QsFir *f = &q->filter[ch], *alt = &q->alt_filter[ch];
        const QsDelay *dry = &q->dry[ch], *wet = &q->wet[ch];
        if (f->tap_count < 0 || f->tap_count > 95 || f->delay_pos < 0 || f->delay_pos >= 95 ||
            alt->tap_count < 0 || alt->tap_count > 95 || alt->delay_pos < 0 || alt->delay_pos >= 95 ||
            (unsigned)dry->read_pos >= 51 || (unsigned)dry->write_pos >= 51 ||
            (unsigned)wet->read_pos >= 51 || (unsigned)wet->write_pos >= 51)
            return 0;
    }
    return 1;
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
    int bad = copy->object_bank > 1 || copy->scanline >= 262 || copy->rendered > 224 ||
              copy->cpu.ipl > 7 || copy->audio_bank >= 16 ||
              (s->audio_program && 0x14000u + copy->audio_bank * 0x4000u > s->audio_size) ||
              !sound_valid(&copy->sound);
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
