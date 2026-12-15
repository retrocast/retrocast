#include "detect_snes.h"
#include "file.h"
#include "snes.h"
#include "system.h"

#include <errno.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static const SettingOption options[] = {
    {"ipl", NULL, NULL, "ipl.rom", "64-byte SPC700 IPL file, or set SNES_IPL.", 0},
    {"dsp1", NULL, NULL, "dsp1.rom", "DSP-1 firmware for Pilotwings, or set SNES_DSP1.", 0},
    {"dsp1b", NULL, NULL, "dsp1b.rom", "Revised DSP-1 firmware, or set SNES_DSP1B.", 0},
    {NULL, NULL, NULL, NULL, NULL, 0},
};

static char support_names[][512] = {"ipl.rom", "dsp1.rom", "dsp1b.rom"};
static const char *const support_env[] = {"SNES_IPL", "SNES_DSP1", "SNES_DSP1B"};
enum { IPL, DSP1, DSP1B };

typedef struct {
    snes_machine machine;
    uint8_t *rom, *support[3];
    size_t rom_size;
    char save_path[1024];
    uint8_t saved[sizeof(((snes_machine *)0)->sram)];
} Cartridge;

static Cartridge *current;

static int setting(const char *key, const char *value)
{
    for (unsigned i = 0; i < sizeof(support_names) / sizeof(*support_names); ++i) {
        if (strcmp(key, options[i].key)) continue;
        if (!*value || strlen(value) >= sizeof(support_names[i])) return 0;
        strcpy(support_names[i], value);
        return 1;
    }
    return 0;
}

static bool read_support(Cartridge *cart, unsigned index, size_t expected, const char *path)
{
    const char *name = support_names[index];
    if (!strcmp(name, options[index].def)) {
        const char *environment = getenv(support_env[index]);
        if (environment && *environment) name = environment;
    }
    size_t size = 0;
    uint8_t *data = file_read_beside(name, path, &size);
    if (!data || size != expected) { free(data); return false; }
    cart->support[index] = data;
    return true;
}

static void discard(Cartridge *cart)
{
    if (!cart) return;
    for (unsigned i = 0; i < sizeof(cart->support) / sizeof(*cart->support); ++i) free(cart->support[i]);
    free(cart->rom);
    free(cart);
}

static bool save(Cartridge *cart)
{
    size_t size = cart->machine.sram_size;
    const uint8_t *ram = cart->machine.sram;
    if (!cart->machine.battery || !size || !memcmp(ram, cart->saved, size)) return true;
    char temp[sizeof(cart->save_path) + 32];
#ifdef _WIN32
    unsigned long process = (unsigned long)GetCurrentProcessId();
#else
    unsigned long process = (unsigned long)getpid();
#endif
    snprintf(temp, sizeof temp, "%s.%lu.tmp", cart->save_path, process);
    bool ok = file_save(temp, ram, size);
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(temp, cart->save_path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
        ok = rename(temp, cart->save_path) == 0;
#endif
    }
    if (!ok) { remove(temp); return false; }
    memcpy(cart->saved, ram, size);
    return true;
}

static snes_cart_result power(Cartridge *cart)
{
    return snes_power_cart(&cart->machine, cart->rom, cart->rom_size, cart->support[IPL],
                           cart->support[DSP1], cart->support[DSP1B]);
}

static int open_game(const char *path, const Settings *cfg, SysInfo *info, char *err, size_t len)
{
    (void)cfg;
    bool embedded = false;
    char embedded_path[1024];
#ifdef SNES_BUILD_CART
    embedded = !path && snes_rom_code.rom;
    if (embedded) {
        if (snprintf(embedded_path, sizeof embedded_path, "%s%s", file_program_dir(), SNES_ROM_NAME)
            >= (int)sizeof embedded_path)
            return snprintf(err, len, "the program path is too long"), 1;
        path = embedded_path;
    }
#else
    (void)embedded_path;
#endif
    if (!path) return snprintf(err, len, "usage: pass an SNES cartridge path"), 2;
    if (!embedded) {
        long long length = file_size(path);
        if (length < 0 || length > 32LL * 1024 * 1024)
            return snprintf(err, len, "%s: missing or too large to be an SNES cartridge archive", path), 1;
    }
    Cartridge *next = calloc(1, sizeof(*next));
    if (!next) return snprintf(err, len, "Could not allocate the SNES machine"), 1;
    if (strlen(path) + sizeof ".state.png" > sizeof info->state_path ||
        snprintf(next->save_path, sizeof next->save_path, "%s.sav", path) >= (int)sizeof next->save_path) {
        snprintf(err, len, "%s: the path is too long", path);
        goto failed;
    }
#ifdef SNES_BUILD_CART
    if (embedded) {
        next->rom_size = snes_rom_code.rom_size;
        next->rom = malloc(next->rom_size);
        if (next->rom) memcpy(next->rom, snes_rom_code.rom, next->rom_size);
    } else
#endif
        next->rom = file_read(path, &next->rom_size);
    if (!next->rom) {
        snprintf(err, len, "%s: %s", path, strerror(errno));
        goto failed;
    }
    if (next->rom_size >= 4 && !memcmp(next->rom, "PK\x03\x04", 4)) {
        int confidence;
        uint8_t *image = snes_zip_cartridge(next->rom, next->rom_size, &next->rom_size, &confidence, true);
        free(next->rom);
        next->rom = image;
        if (!image) {
            snprintf(err, len, "%s: expected one readable SNES cartridge in the ZIP", path);
            goto failed;
        }
    }
    snes_cart_result result = power(next);
    if (result == SNES_CART_UNSUPPORTED) {
        snprintf(err, len, "%s: unsupported cartridge header or coprocessor", path);
        goto failed;
    }
    if (!read_support(next, IPL, SNES_APU_IPL_SIZE, path)) {
        snprintf(err, len, "SNES needs a 64-byte SPC700 IPL. Set %s or place %s next to the game or program.",
                 support_env[IPL], support_names[IPL]);
        goto failed;
    }
    if (result == SNES_CART_NEEDS_DSP1 || result == SNES_CART_NEEDS_DSP1B) {
        unsigned index = result == SNES_CART_NEEDS_DSP1 ? DSP1 : DSP1B;
        if (!read_support(next, index, SNES_DSP1_FIRMWARE_SIZE, path)) {
            snprintf(err, len, "This cartridge needs 8192-byte firmware. Set %s or place %s next to the game or program.",
                     support_env[index], support_names[index]);
            goto failed;
        }
    }
    if (power(next) != SNES_CART_OK) {
        snprintf(err, len, "%s: could not power on cartridge", path);
        goto failed;
    }
#ifdef SNES_BUILD_CART
    if (!snes_recompiled_matches(&next->machine, &snes_rom_code)) {
        snprintf(err, len, "%s: cartridge does not match the compiled ROM identity", path);
        goto failed;
    }
#endif
    if (current && !save(current)) {
        snprintf(err, len, "%s: could not write cartridge save", current->save_path);
        goto failed;
    }
    if (next->machine.battery && next->machine.sram_size) {
        size_t size = next->machine.sram_size;
        if (file_size(next->save_path) == (long long)size) {
            size_t bytes = 0;
            uint8_t *data = file_read(next->save_path, &bytes);
            if (!data || bytes != size) {
                free(data);
                snprintf(err, len, "%s: could not read cartridge save", next->save_path);
                goto failed;
            }
            memcpy(next->machine.sram, data, size);
            free(data);
        }
        memcpy(next->saved, next->machine.sram, size);
    }
    discard(current);
    current = next;
    const char *name = path;
    for (const char *p = path; *p; ++p) if (*p == '/' || *p == '\\') name = p + 1;
    *info = (SysInfo){
        .width = SNES_WIDTH, .height = SNES_HEIGHT, .cols = SNES_WIDTH, .lines = SNES_HEIGHT,
        .fps = next->machine.pal ? 21281370.0 / (312 * 1364) : 21477272.0 / (262 * 1364 - 2),
        .aspect = 8.0 / 7.0, .sample_rate = SNES_SAMPLE_RATE, .channels = 2, .players = 2,
    };
    snprintf(info->name, sizeof info->name, "%s", name);
    snprintf(info->tag, sizeof info->tag, "%s", next->machine.pal ? "PAL" : "NTSC");
    snprintf(info->state_path, sizeof info->state_path, "%s.state.png", path);
    return 0;

failed:
    discard(next);
    return 1;
}

static void reset(void)
{
    size_t size = current->machine.sram_size;
    uint8_t *ram = size ? malloc(size) : NULL;
    if (size && !ram) { fprintf(stderr, "Could not preserve cartridge RAM during reset\n"); return; }
    if (ram) memcpy(ram, current->machine.sram, size);
    power(current);
    if (ram) memcpy(current->machine.sram, ram, size);
    free(ram);
}

static uint16_t serial_pad(uint16_t input)
{
    static const uint16_t order[] = {PAD_B, PAD_Y, PAD_SELECT, PAD_START, PAD_UP, PAD_DOWN,
                                    PAD_LEFT, PAD_RIGHT, PAD_A, PAD_X, PAD_L, PAD_R};
    unsigned pad = 0;
    for (unsigned i = 0; i < sizeof(order) / sizeof(*order); ++i)
        if (input & order[i]) pad |= 0x8000u >> i;
    return (uint16_t)pad;
}

typedef struct { float *out; int count, limit; } Audio;

static void sample(void *context, int16_t left, int16_t right)
{
    Audio *audio = context;
    if (audio->count == audio->limit) return;
    audio->out[audio->count * 2] = left / 32768.0f;
    audio->out[audio->count * 2 + 1] = right / 32768.0f;
    ++audio->count;
}

static unsigned expand(unsigned c) { return (c << 3) | (c >> 2); }

static int frame(const InputFrame *in, uint32_t *rgb, float *samples, int max)
{
    snes_machine *machine = &current->machine;
    machine->joy[0] = serial_pad(in->pad[0]);
    machine->joy[1] = serial_pad(in->pad[1]);
    Audio audio = {samples, 0, samples && max > 0 ? max : 0};
#ifdef SNES_BUILD_CART
    machine->audio_emit = sample;
    machine->audio_context = &audio;
    snes_frame_recompiled(machine, &snes_rom_code);
    machine->audio_emit = NULL;
    machine->audio_context = NULL;
#else
    snes_frame_audio(machine, sample, &audio);
#endif
    const snes_ppu *ppu = &machine->ppu;
    unsigned scale_x = SNES_WIDTH / ppu->width;
    unsigned scale_y = ppu->height <= 239 ? 2 : 1;
    unsigned top = (SNES_HEIGHT - ppu->height * scale_y) / 2;
    memset(rgb, 0, SNES_WIDTH * SNES_HEIGHT * sizeof(*rgb));
    for (unsigned y = 0; y < ppu->height; ++y) {
        uint32_t *dst = rgb + (top + y * scale_y) * SNES_WIDTH;
        for (unsigned x = 0; x < ppu->width; ++x) {
            unsigned c = ppu->picture[y][x];
            uint32_t pixel = (expand(c & 31) << 16) | (expand((c >> 5) & 31) << 8) | expand(c >> 10);
            dst[x * scale_x] = pixel;
            if (scale_x == 2) dst[x * 2 + 1] = pixel;
        }
        if (scale_y == 2) memcpy(dst + SNES_WIDTH, dst, SNES_WIDTH * sizeof(*dst));
    }
    return audio.count;
}

static const char *halted(char *buf, size_t size)
{
    if (!current->machine.cpu.stopped) return NULL;
    snprintf(buf, size, "65816 stopped at $%02X:%04X\nF5 reset", current->machine.cpu.pbr, current->machine.cpu.pc);
    return buf;
}

static int state_save(const char *path) { return snes_state_save(&current->machine, path); }
static int state_load(const char *path, char *err, size_t size)
{
    return snes_state_load(&current->machine, path, err, size);
}

static const char *key(int code, char *buf, size_t size)
{
    (void)code;
    (void)buf;
    (void)size;
    return NULL;
}

static void close_game(void)
{
    if (current && !save(current)) fprintf(stderr, "%s: could not write cartridge save\n", current->save_path);
    discard(current);
    current = NULL;
}

static const PadShape pad[] = {
    {0, 0, 0, 100, 50, 20},
    PAD_PILL(PAD_L, 24, 2, 24, 6), PAD_PILL(PAD_R, 76, 2, 24, 6),
    PAD_CROSS(21, 25, 8),
    PAD_PILL(PAD_SELECT, 43, 30, 8, 4), PAD_PILL(PAD_START, 54, 30, 8, 4),
    PAD_ROUND(PAD_X, 78, 13, 9), PAD_ROUND(PAD_Y, 66, 25, 9),
    PAD_ROUND(PAD_A, 90, 25, 9), PAD_ROUND(PAD_B, 78, 37, 9),
    {0},
};

const System snes_system = {
    .detector = &snes_detector, .app = "snes", .settings = options, .setting = setting,
    .open = open_game, .reset = reset, .frame = frame, .halted = halted,
    .state_save = state_save, .state_load = state_load, .key = key, .close = close_game, .pad = pad,
};
