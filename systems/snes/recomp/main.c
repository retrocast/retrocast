/* snesrecomp: an SNES cartridge's code to guarded C blocks (blocks.inc,
 * compiled by recomp/compile.c).
 *
 *   snesrecomp [ROM] -o OUT [--frames N] [--dsp1 F] [--dsp1b F] [--embed] [--trace F]...
 *
 * The blocks are the instructions a run executed, by address and M/X mode:
 * the same bytes decode differently in each mode, so a trace says which
 * applies. With ROM: the reset and interrupt entries, then --frames N of
 * scripted play (runtime/play.h) in the interpreter, recording what ran;
 * --embed puts the cartridge in the program. --trace adds snes_headless
 * --trace files (alone, without ROM: their cartridge, no seeds). The
 * DSP-1 firmware: the option, else $SNES_DSP1 / $SNES_DSP1B, else
 * dsp1.rom or dsp1b.rom beside the ROM or in the current folder;
 * without them a run cannot start, and only the entries are compiled. */
#include "detect_snes.h"
#include "play.h"
#include "snes.h"
#include "template.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODES = 5, SPACE = 1 << 24 };

typedef struct { uint32_t key; uint8_t opcode; } Entry;  /* key: mode << 24 | address */

static uint8_t *seen;  /* a bit per (mode, address): the first opcode is kept */
static Entry *entries;
static size_t count, capacity;
static char failure[512];

static bool add(unsigned mode, unsigned address, uint8_t opcode)
{
    uint32_t key = (uint32_t)mode << 24 | (address & 0xffffff);
    if (seen[key >> 3] & (1u << (key & 7))) return true;
    if (count == capacity) {
        size_t more = capacity ? capacity * 2 : 4096;
        Entry *grown = realloc(entries, more * sizeof *entries);
        if (!grown) return false;
        entries = grown;
        capacity = more;
    }
    seen[key >> 3] |= (uint8_t)(1u << (key & 7));
    entries[count++] = (Entry){key, opcode};
    return true;
}

static uint8_t *read_file(const char *path, size_t limit, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *data = malloc(limit + 1);
    size_t n = data ? fread(data, 1, limit + 1, f) : 0;
    fclose(f);
    if (!data || n > limit) { free(data); return NULL; }
    *size = n;
    return data;
}

/* The option, the variable, or the default name beside the ROM, then here. */
static uint8_t *support(const char *option, const char *variable, const char *name,
                        const char *rom, size_t expected)
{
    const char *path = option ? option : getenv(variable);
    size_t size = 0;
    uint8_t *data = NULL;
    if (path && *path)
        data = read_file(path, expected, &size);
    else {
        char beside[4096];
        const char *slash = rom ? strrchr(rom, '/') : NULL, *back = rom ? strrchr(rom, '\\') : NULL;
        if (back > slash) slash = back;
        int dir = slash ? (int)(slash - rom + 1) : 0;
        if (snprintf(beside, sizeof beside, "%.*s%s", dir, rom ? rom : "", name) < (int)sizeof beside)
            data = read_file(beside, expected, &size);
        if (!data) data = read_file(name, expected, &size);
    }
    if (data && size != expected) { free(data); data = NULL; }
    return data;
}

static uint64_t rom_hash(const uint8_t *rom, size_t size)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ rom[i]) * UINT64_C(1099511628211);
    return hash;
}

/* Reset enters emulation mode; the native vectors may run in any M/X mode. */
static bool seed(const uint8_t *rom, size_t size, const uint8_t *h, bool hirom)
{
    static const unsigned vectors[] = {60, 58, 62, 52, 56, 36, 38, 40, 42, 46};
    for (unsigned i = 0; i < sizeof vectors / sizeof *vectors; ++i) {
        unsigned pc = h[vectors[i]] | (unsigned)h[vectors[i] + 1] << 8;
        size_t at = hirom ? pc : pc & 0x7fff;
        if (pc < 0x8000 || at >= size) continue;
        for (unsigned mode = vectors[i] >= 52 ? 4 : 0; mode < (vectors[i] >= 52 ? 5u : 4u); ++mode)
            if (!add(mode, pc, rom[at])) return false;
    }
    return true;
}

static snes_machine machine;

static bool play(const uint8_t *rom, size_t size, const char *path, long frames,
                 const char *dsp1_option, const char *dsp1b_option)
{
    snes_cart_result cart = snes_power_cart(&machine, rom, size, NULL, NULL);
    uint8_t *firmware = NULL;
    if (cart == SNES_CART_NEEDS_DSP1 || cart == SNES_CART_NEEDS_DSP1B) {
        bool original = cart == SNES_CART_NEEDS_DSP1;
        firmware = original ? support(dsp1_option, "SNES_DSP1", "dsp1.rom", path, SNES_DSP1_FIRMWARE_SIZE)
                            : support(dsp1b_option, "SNES_DSP1B", "dsp1b.rom", path, SNES_DSP1_FIRMWARE_SIZE);
        if (firmware)
            cart = snes_power_cart(&machine, rom, size, original ? firmware : NULL, original ? NULL : firmware);
        else
            printf("snesrecomp: no %s firmware: only the entries are compiled\n", original ? "DSP-1" : "DSP-1B");
    }
    bool ok = true;
    if (cart == SNES_CART_OK) {
        while (ok && machine.frames < (unsigned long)frames) {
            machine.joy[0] = (uint16_t)snes_play_pad(machine.frames);
            unsigned address, mode;
            uint8_t opcode;
            if (snes_trace_opcode(&machine, &address, &mode, &opcode)) ok = add(mode, address, opcode);
            snes_step(&machine);
        }
    } else if (!firmware && cart != SNES_CART_NEEDS_DSP1 && cart != SNES_CART_NEEDS_DSP1B) {
        snprintf(failure, sizeof failure, "%s: unsupported cartridge header or coprocessor", path);
        ok = false;
    }
    free(firmware);
    return ok;
}

static bool hex_field(const char **p, unsigned digits, uint64_t *value)
{
    *value = 0;
    for (unsigned i = 0; i < digits; ++i, ++*p) {
        char c = **p;
        unsigned v = c >= '0' && c <= '9' ? (unsigned)(c - '0') : c >= 'a' && c <= 'f' ? (unsigned)(c - 'a' + 10) : 16;
        if (v > 15) return false;
        *value = *value << 4 | v;
    }
    return true;
}

/* snes_headless --trace: "snes-trace-v1 SIZE HASH HIROM", then "AAAAAA M OO" lines. */
static bool read_trace(const char *path, size_t *size, uint64_t *hash, unsigned *hirom, bool known)
{
    size_t length = 0;
    char *text = (char *)read_file(path, (size_t)1 << 30, &length);
    if (!text) { snprintf(failure, sizeof failure, "%s: %s", path, strerror(errno)); return false; }
    text[length] = 0;
    unsigned long long trace_size = 0;
    char hash_text[17] = "";
    unsigned trace_hirom = 2;
    int used = 0;
    bool ok = sscanf(text, "snes-trace-v1 %7llu %16[0-9a-f] %1u\n%n", &trace_size, hash_text, &trace_hirom, &used) == 3 &&
              used > 0 && trace_size && strlen(hash_text) == 16 && trace_hirom < 2;
    uint64_t trace_hash = 0;
    const char *p = hash_text;
    ok = ok && hex_field(&p, 16, &trace_hash);
    if (!ok) snprintf(failure, sizeof failure, "%s: invalid trace header", path);
    else if (known && (trace_size != *size || trace_hash != *hash || trace_hirom != *hirom)) {
        snprintf(failure, sizeof failure, "%s: a trace of another cartridge", path);
        ok = false;
    }
    *size = (size_t)trace_size, *hash = trace_hash, *hirom = trace_hirom;
    unsigned line = 2;
    for (p = text + used; ok && *p; ++line) {
        uint64_t address, mode, opcode;
        ok = hex_field(&p, 6, &address) && *p++ == ' ' && hex_field(&p, 1, &mode) && mode < MODES &&
             *p++ == ' ' && hex_field(&p, 2, &opcode) && (*p != '\r' || *++p) && *p++ == '\n';  /* \r\n: Windows text mode */
        if (!ok) snprintf(failure, sizeof failure, "%s:%u: invalid instruction entry", path, line);
        else if (!add((unsigned)mode, (unsigned)address, (uint8_t)opcode)) {
            snprintf(failure, sizeof failure, "out of memory");
            ok = false;
        }
    }
    free(text);
    return ok;
}

static int by_key(const void *a, const void *b)
{
    uint32_t x = ((const Entry *)a)->key, y = ((const Entry *)b)->key;
    return (x > y) - (x < y);
}

/* A block: up to 12 entries in one page, each at most 4 bytes after the last
 * (an instruction's length), all in one mode (the mode is in the key). */
static size_t block_end(size_t first)
{
    size_t i = first + 1;
    while (i < count && i - first < 12 && entries[i].key >> 8 == entries[i - 1].key >> 8 &&
           entries[i].key - entries[i - 1].key <= 4)
        ++i;
    return i;
}

/* A part: the interpreter's instructions (CPU65816_BLOCKS_PART: without its
 * public functions, which the main file has), then its blocks. */
#define PART_HEAD "/* Generated by systems/snes/recomp (snesrecomp). */\n" \
    "#include \"recompiled.h\"\n#define CPU65816_BLOCKS_PART\n#include \"cpu65816.c\"\n\n"

static bool generate(FILE *out, const char *out_path, size_t size, uint64_t hash, unsigned hirom, const uint8_t *embedded)
{
    qsort(entries, count, sizeof *entries, by_key);
    fprintf(out, "/* Generated by systems/snes/recomp (snesrecomp). */\n\n");
    if (embedded) {
        fprintf(out, "static const uint8_t embedded_rom[] = {\n");
        for (size_t at = 0; at < size; at += 24) {
            fprintf(out, "    ");
            for (size_t i = at; i < size && i < at + 24; ++i) fprintf(out, "0x%02x,", embedded[i]);
            fprintf(out, "\n");
        }
        fprintf(out, "};\n\n");
    }
    const char *args = "cpu65816_state *cpu, cpu65816_bus bus, void *context";
    /* the blocks in parts by bank, each with the opcode wrappers its blocks use */
    static uint8_t used[RECOMP_PARTS][MODES][256];
    memset(used, 0, sizeof used);
    Buf body[RECOMP_PARTS] = {{0}};
    for (size_t first = 0; first < count; first = block_end(first)) {
        size_t end = block_end(first);
        uint32_t key = entries[first].key;
        unsigned mode = key >> 24, part = recomp_part_of(key & 0xffffff);
        Buf *o = &body[part];
        for (size_t i = first; i < end; ++i) used[part][mode][entries[i].opcode] = 1;
        fprintf(out, "bool block_%07" PRIx32 "(%s, bool (*proceed)(void *));\n", key, args);
        bprintf(o, "bool block_%07" PRIx32 "(%s, bool (*proceed)(void *))\n{\n", key, args);
        if (end - first == 1) {
            bprintf(o, "    (void)proceed;\n    return op_%u_%02x(cpu, bus, context);\n}\n\n", mode, entries[first].opcode);
            continue;
        }
        bprintf(o, "    bool ran = false;\n    switch (cpu->pc) {\n");
        for (size_t i = first; i < end; ++i)
            bprintf(o, "    case 0x%04" PRIx32 ": goto entry_%02" PRIx32 ";\n", entries[i].key & 0xffff, entries[i].key & 255);
        bprintf(o, "    default: return false;\n    }\n");
        for (size_t i = first; i < end; ++i) {
            bprintf(o, "entry_%02" PRIx32 ":\n    if (!op_%u_%02x(cpu, bus, context)) return ran;\n",
                    entries[i].key & 255, mode, entries[i].opcode);
            if (i + 1 == end)
                bprintf(o, "    return true;\n");
            else
                bprintf(o, "    ran = true;\n    if (!proceed || !proceed(context) || program_address(cpu) != 0x%06" PRIx32
                        " || snes_cpu_mode(cpu) != %u) return true;\n", entries[i + 1].key & 0xffffff, mode);
        }
        bprintf(o, "}\n\n");
    }
    fprintf(out, "\n");
    Buf parts[RECOMP_PARTS];
    recomp_parts_begin(parts, PART_HEAD);
    for (unsigned k = 0; k < RECOMP_PARTS; ++k) {
        for (unsigned mode = 0; mode < MODES; ++mode)
            for (unsigned op = 0; op < 256; ++op)
                if (used[k][mode][op])
                    bprintf(&parts[k], "static bool op_%u_%02x(%s)\n{\n    return compiled_opcode(cpu, bus, context, 0x%02x,"
                            " instructions[0x%02x], 0x%02x);\n}\n\n", mode, op, args, op, op, mode == 4 ? 0x30 : mode << 4);
        if (body[k].s) bprintf(&parts[k], "%s", body[k].s);
        free(body[k].s);
    }
    recomp_parts_write(parts, out_path);
    fprintf(out, "static bool run_blocks(%s, bool (*proceed)(void *))\n{\n"
                 "    unsigned key = snes_cpu_mode(cpu) << 24 | program_address(cpu);\n"
                 "    switch (key >> 8) {\n", args);
    for (size_t first = 0; first < count;) {
        uint32_t page = entries[first].key >> 8;
        fprintf(out, "    case 0x%05" PRIx32 ":\n        switch (key & 255) {\n", page);
        for (; first < count && entries[first].key >> 8 == page; first = block_end(first)) {
            for (size_t i = first; i < block_end(first); ++i)
                fprintf(out, "        case 0x%02" PRIx32 ":\n", entries[i].key & 255);
            fprintf(out, "            return block_%07" PRIx32 "(cpu, bus, context, proceed);\n", entries[first].key);
        }
        fprintf(out, "        default: return false;\n        }\n");
    }
    fprintf(out, "    default: return false;\n    }\n}\n\n");
    fprintf(out, "const snes_recompiled snes_rom_code = {%zu, UINT64_C(0x%016" PRIx64 "), %u, run_blocks, %s};\n",
            size, hash, hirom, embedded ? "embedded_rom" : "NULL");
    return !ferror(out);
}

static int usage(const char *message)
{
    fprintf(stderr, "snesrecomp: %s\nusage: snesrecomp [ROM] -o OUT [--frames N] [--dsp1 FILE] "
                    "[--dsp1b FILE] [--embed] [--trace FILE]...\n", message);
    return 2;
}

int main(int argc, char **argv)
{
    const char *rom_path = NULL, *out_path = NULL, *dsp1 = NULL, *dsp1b = NULL;
    const char *traces[64];
    int ntraces = 0;
    long frames = 0;
    bool embed = false;
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--embed")) { embed = true; continue; }
        if (a[0] != '-') {
            if (rom_path) return usage("one ROM");
            rom_path = a;
            continue;
        }
        if (!v) return usage(a);
        if (!strcmp(a, "-o")) out_path = v;
        else if (!strcmp(a, "--frames")) frames = strtol(v, NULL, 10);
        else if (!strcmp(a, "--dsp1")) dsp1 = v;
        else if (!strcmp(a, "--dsp1b")) dsp1b = v;
        else if (!strcmp(a, "--trace") && ntraces < 64) traces[ntraces++] = v;
        else return usage(a);
        ++i;
    }
    if (!out_path || (!rom_path && !ntraces)) return usage("a ROM or a trace, and -o OUT");
    if (!rom_path && (embed || frames)) return usage("--embed and --frames need the ROM");
    if (frames < 0) return usage("--frames must not be negative");
    seen = calloc((size_t)MODES * SPACE / 8, 1);
    if (!seen) return fprintf(stderr, "snesrecomp: out of memory\n"), 1;

    uint8_t *file = NULL, *image = NULL;
    const uint8_t *rom = NULL, *h = NULL;
    size_t size = 0;
    uint64_t hash = 0;
    unsigned hirom = 0;
    bool ok = true;
    if (rom_path) {
        size_t file_size = 0;
        file = read_file(rom_path, 32u * 1024 * 1024, &file_size);
        if (!file) return fprintf(stderr, "snesrecomp: %s: missing, unreadable or too large\n", rom_path), 1;
        image = file;
        if (file_size >= 4 && !memcmp(file, "PK\x03\x04", 4)) {
            int confidence;
            image = snes_zip_cartridge(file, file_size, &file_size, &confidence, true);
            if (!image) return fprintf(stderr, "snesrecomp: %s: expected one SNES cartridge in the ZIP\n", rom_path), 1;
        }
        rom = image;
        size = file_size;
        bool high;
        h = snes_cart_header(&rom, &size, &high);
        if (!h) return fprintf(stderr, "snesrecomp: %s: not an SNES cartridge\n", rom_path), 1;
        hirom = high;
        hash = rom_hash(rom, size);
        ok = seed(rom, size, h, high) && play(rom, size, rom_path, frames, dsp1, dsp1b);
    }
    for (int i = 0; ok && i < ntraces; ++i)
        ok = read_trace(traces[i], &size, &hash, &hirom, rom_path || i > 0);
    if (ok && !count) { snprintf(failure, sizeof failure, "no entries to compile"); ok = false; }
    FILE *out = ok ? fopen(out_path, "w") : NULL;
    if (ok && !out) snprintf(failure, sizeof failure, "%s: %s", out_path, strerror(errno));
    ok = out && generate(out, out_path, size, hash, hirom, embed ? rom : NULL);
    if (out && fclose(out) != 0) ok = false;
    if (!ok) fprintf(stderr, "snesrecomp: %s\n", *failure ? failure : "could not write the blocks");
    else printf("snesrecomp: %zu entries\n", count);
    if (image != file) free(image);
    free(file);
    free(entries);
    free(seen);
    return ok ? 0 : 1;
}
