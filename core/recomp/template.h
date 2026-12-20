/* Instruction templates, shared by every CPU's recompiler (cpu/6502,
 * cpu/sm83): each instruction is a few lines of C, and every use of the PC
 * in them is a marker, never C text, so one template serves the
 * interpreter (the PC read at run time) and recompiled code (the PC and
 * the code bytes as constants):
 *   @F  operand fetch        rd(c, c->pc++)
 *   @R  read at the PC       rd(c, c->pc)
 *   @P  the PC's value       c->pc
 *   @I  step the PC          c->pc++
 *   @J  jump                 c->pc =   (from the next line on the PC is a run-time value)
 *   @B  taken branch         c->pc =   (inside a condition: on the other path the PC stays known)
 * The 68000 fetches words through its prefetch queue (the PC is the next
 * prefetch address, two words past the opcode):
 *   @W  extension word       fetch_w(c)   the queued word; the next one read at the PC
 *   @N  prefetch             prefetch(c)  the instruction's last queue refill
 *   @Q  the queued word      c->irc       without a bus access (a branch's displacement)
 * A CPU's helpers (rd, fetch_k) take the Cpu as `c`. */
#ifndef CORE_TEMPLATE_H
#define CORE_TEMPLATE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

enum { MAX_LINES = 32, LINE_LEN = 128 };
typedef struct {
    int n;
    char s[MAX_LINES][LINE_LEN];
} Lines;

/* Append a line; stops the program on a raw c->pc (a template must use a
 * marker) or when the lines run out. */
void lines_add(Lines *o, const char *fmt, ...);

typedef struct {
    char *s;
    size_t len, cap;
} Buf;

void bprintf(Buf *b, const char *fmt, ...);
void buf_write_file(const char *path, const Buf *b);  /* exits on error */
/* The same, but leaves the file alone if it already holds this: the build
 * then recompiles only the parts that changed. */
void buf_write_changed(const char *path, const Buf *b);

/* A recompiled game's blocks go in RECOMP_PARTS files beside OUTPUT.c (or
 * OUTPUT.inc), OUTPUT_00.c to OUTPUT_15.c, by the code's address: 64 KB in
 * each, in turn, unless the recompiler slices finer.
 * The count is fixed: the build lists them (recomp_parts in CMakeLists.txt).
 * Smaller files compile in parallel and in less memory, and new misses
 * rewrite only the parts they land in. */
#define RECOMP_PARTS 16
#define recomp_part_of(offset) ((unsigned)((offset) >> 16) % RECOMP_PARTS)
void recomp_part_path(char *path, size_t n, const char *output_c, unsigned part);
/* Each part's text, starting with head; then written beside output_c (only
 * the changed ones) and freed. */
void recomp_parts_begin(Buf parts[RECOMP_PARTS], const char *head);
void recomp_parts_write(Buf parts[RECOMP_PARTS], const char *output_c);

/* One template line as C. With pc = NULL, the interpreter's C: the PC is
 * read at run time. With pc = the address the next fetch reads: code
 * fetches become fetch_k() with the byte from mem as a constant, the PC's
 * value a constant; *fetched gets bit k for each byte fetched at offset k
 * from `at`, and @J sets *jump. Addresses are 32 bits, wrapped by `mask`
 * (the 6502 and SM83: $FFFF; the 68000: $FFFFFF; mem holds mask + 1
 * bytes). @W gives the queued word (at PC - 2) as a big-endian constant and
 * reads at the PC; both word markers step the PC by 2. */
void template_expand(Buf *o, const char *s, uint32_t *pc, const uint8_t *mem, uint32_t mask, uint32_t at,
                     unsigned *fetched, int *jump);
/* indent, the line as the interpreter's C, newline */
void template_plain(Buf *o, const char *indent, const char *line);

#endif
