/* Save states (core/state_file.h): the machine struct with its pointers
 * cleared, then for kof10th the fix layer it writes into the loaded ROM. */
#include "machine.h"

#include "state_file.h"
#include "zip.h" /* zip_crc32 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATE_VERSION 1 /* raised when what a state holds changes */

static uint32_t game(const NeoMachine *s) /* the set's name */
{
    return zip_crc32((const uint8_t *)s->game->id, strlen(s->game->id));
}

/* What a state does not keep: where the ROMs and the program's hooks are. */
static void clear_pointers(NeoMachine *m)
{
    m->cpu.bus = m->audio.bus = NULL;
    memset(m->cpu.abort, 0, sizeof(m->cpu.abort));
    m->game = NULL;
    m->program = m->bios = m->audio_bios = m->audio_rom = NULL;
    m->fix = m->fix_bios = m->sprites = m->zoom = NULL;
    m->ym.rom_a = m->ym.rom_b = NULL;
    m->cart.fix = NULL;
    m->recomp = NULL;
    m->executed = NULL;
    m->native_clocks = 0;
    m->ym_trace = NULL;
    m->ym_trace_context = NULL;
}

/* the fix layer kof10th rewrites, kept after the machine */
static size_t fix_kept(const NeoMachine *s) { return s->cart.fix ? s->fix_size : 0; }

int neogeo_state_save(const NeoMachine *s, const char *path)
{
    NeoMachine *copy = malloc(sizeof(*copy));
    if (!copy)
        return -1;
    memcpy(copy, s, sizeof(*copy));
    clear_pointers(copy);
    StatePart parts[2] = {{copy, sizeof(*copy)}, {s->cart.fix, fix_kept(s)}};
    int bad = state_file_save(path, "NEOGEO", STATE_VERSION, game(s), parts, fix_kept(s) ? 2 : 1);
    free(copy);
    return bad ? -1 : 0;
}

/* The clocks the machine catches up one step at a time more than a frame
 * apart (tests/fuzz: fuzz_state_neogeo). */
static int clocks_apart(const NeoMachine *m)
{
    uint64_t frame = (uint64_t)NEOGEO_LINES * NEOGEO_LINE_CLOCKS, cycles = m->cpu.cycles, z80 = m->audio.tstates;
    return cycles >= 1ull << 56 || z80 >= 1ull << 56 || /* centuries: no sum below overflows */
           m->frame_start > cycles + frame || z80 + frame < cycles / 3 || m->sample_due + frame < z80 ||
           m->rtc.second_clock + 2 * 12000000ull < cycles;
}

int neogeo_state_load(NeoMachine *s, const char *path, char *error, size_t error_size)
{
    NeoMachine *copy = malloc(sizeof(*copy));
    uint8_t *fix = fix_kept(s) ? malloc(fix_kept(s)) : NULL;
    StatePart parts[2] = {{copy, sizeof(*copy)}, {fix, fix_kept(s)}};
    int bad = !copy || (fix_kept(s) && !fix);
    if (bad)
        snprintf(error, error_size, "out of memory");
    else if (state_file_load(path, "NEOGEO", STATE_VERSION, game(s), parts, fix ? 2 : 1, error, error_size))
        bad = 1;
    else if (copy->sample_count > NEOGEO_AUDIO_MAX || copy->cpu.ipl > 7 ||
             copy->code_size != s->code_size || copy->aes != s->aes)
        bad = 1, snprintf(error, error_size, "a damaged state, or of the other machine (AES or MVS)");
    else if (clocks_apart(copy))
        bad = 1, snprintf(error, error_size, "a damaged state: the clocks out of step");
    if (!bad)
        ym2610_state_fix(&copy->ym, &s->ym);
    if (bad) {
        free(copy);
        free(fix);
        return -1;
    }
    copy->cpu.bus = copy->audio.bus = s;
    copy->game = s->game;
    copy->program = s->program, copy->bios = s->bios;
    copy->audio_bios = s->audio_bios, copy->audio_rom = s->audio_rom;
    copy->fix = s->fix, copy->fix_bios = s->fix_bios;
    copy->sprites = s->sprites, copy->zoom = s->zoom;
    copy->ym.rom_a = s->ym.rom_a, copy->ym.rom_b = s->ym.rom_b;
    /* the ROMs' sizes are the game's, not the file's */
    copy->program_size = s->program_size, copy->bios_size = s->bios_size;
    copy->audio_bios_size = s->audio_bios_size, copy->audio_size = s->audio_size;
    copy->fix_size = s->fix_size, copy->fix_bios_size = s->fix_bios_size;
    copy->sprite_size = s->sprite_size, copy->sprite_mask = s->sprite_mask;
    copy->ym.rom_a_size = s->ym.rom_a_size, copy->ym.rom_b_size = s->ym.rom_b_size;
    copy->cart.fix = s->cart.fix;
    copy->recomp = s->recomp;
    copy->executed = s->executed;
    copy->native_clocks = s->native_clocks;
    copy->overclock = s->overclock;  /* a setting, not the machine's state */
    copy->ym_trace = s->ym_trace;
    copy->ym_trace_context = s->ym_trace_context;
    if (fix)
        memcpy(s->cart.fix, fix, fix_kept(s));
    memcpy(s, copy, sizeof(*s));
    free(copy);
    free(fix);
    return 0;
}
