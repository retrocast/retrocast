/* The recompiler cuts a long straight run into blocks, and writes the
 * blocks by address into parts (m68k_recomp.c). Argument: a folder to write in. */
#include "m68k_recomp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    static char text[1 << 20];
    size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f);
    text[n] = 0;
    return f ? text : NULL;
}

int main(int argc, char **argv) {
    if (argc != 2) return fputs("Usage: m68k_recomp_tests FOLDER\n", stderr), 2;
    static uint8_t code[0x10000 + 0x1000], entries[sizeof code + 8];
    for (size_t a = 0; a < sizeof code; a += 2) code[a] = 0x4E, code[a + 1] = 0x71;  /* NOP */
    code[0x10800] = 0x4E, code[0x10801] = 0x75;  /* RTS */
    entries[0] = 1;
    char pattern[1024];
    snprintf(pattern, sizeof pattern, "%s/part_%%02u.c", argv[1]);
    M68kRecomp r = {.code = code, .end = sizeof code, .entries = entries, .bus_decl = "", .after = "",
                    .stop = "0", .fn_type = "Fn", .part_path = pattern, .part_head = "/* head */\n", .nparts = 2};
    Buf o = {0};
    int bad = m68k_recomp_analyse(&r) || m68k_recomp_emit(&r, &o);
    char path[1024];
    snprintf(path, sizeof path, pattern, 0u);
    const char *p0 = slurp(path);
    bad |= !p0 || !strstr(p0, "void b_000000(") || !strstr(p0, "void b_0007D0(");  /* cut after 1000 */
    snprintf(path, sizeof path, pattern, 1u);
    const char *p1 = slurp(path);
    bad |= !p1 || !strstr(p1, "void b_0101D0(") || strstr(p1, "void b_000000(");  /* a cut every 0x7D0: the 34th block */
    bad |= r.nblocks != 34 || !strstr(o.s, "lookup");
    printf("%ld blocks: %s\n", r.nblocks, bad ? "FAILED" : "ok");
    m68k_recomp_free(&r);
    free(o.s);
    return bad;
}
