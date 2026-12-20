/* What the recompiler leaves to the interpreter, on a made-up ROM. */
#include "cpu6502_recomp.h"
#include "template.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

/* NOPs in $8000-$9FFF, but for a hotspot at $8100. */
static int code(void *context, unsigned bank, uint16_t pc) {
    (void)context, (void)bank;
    return pc < 0x8000 || pc >= 0xA000 || pc == 0x8100 ? -1 : 0xEA;
}

static void stop(void *context, unsigned bank, uint16_t pc, char *out, size_t size) {
    (void)context, (void)bank, (void)pc;
    snprintf(out, size, "0");
}

int main(int argc, char **argv) {
    static const uint8_t image[1] = {0xEA};
    static Cpu6502Trace trace;
    static char text[1 << 16];
    if (argc != 2) return 2;
    static const uint16_t at[] = {0x8FF8, 0x8FFC, 0x8FFD, 0x8FFF, 0x80FC, 0x80FD, 0x9FFD};
    for (unsigned i = 0; i < sizeof at / sizeof *at; i++) cpu6502_trace_mark(&trace, 0, at[i]);
    const Cpu6502Recomp r = {NULL, code, 1, 12, NULL, 0, &trace, "none.h", "", "folder/a \"b\".bin", stop};
    cpu6502_recomp_emit(&r, argv[1], image, sizeof image, 0);
    size_t n = 0;
    for (unsigned k = 0; k <= RECOMP_PARTS; k++) {  /* the main file, then its parts (the blocks) */
        char path[1024];
        if (k) recomp_part_path(path, sizeof path, argv[1], k - 1);
        else snprintf(path, sizeof path, "%s", argv[1]);
        FILE *f = fopen(path, "rb");
        CHECK(f);
        n += fread(text + n, 1, sizeof text - 1 - n, f);
        fclose(f);
        remove(path);
    }
    text[n] = 0;
    /* an instruction's four bytes (its own and the dummy reads') stay in the page */
    CHECK(strstr(text, "block_0_8ff8(Cpu") && strstr(text, "c->pc = 0x8ffd;"));
    CHECK(!strstr(text, "c->pc = 0x8ffe;") && !strstr(text, "c->pc = 0x9000;"));
    CHECK(!strstr(text, "case 0x008ffd:") && !strstr(text, "case 0x008fff:") && !strstr(text, "case 0x009ffd:"));
    /* and off what is not plain ROM */
    CHECK(strstr(text, "block_0_80fc(Cpu") && strstr(text, "c->pc = 0x80fd;"));
    CHECK(!strstr(text, "c->pc = 0x80fe;"));
    CHECK(strstr(text, "\"a \\042b\\042.bin\""));
    puts("6502 recompiler: all checks passed");
    return 0;
}
