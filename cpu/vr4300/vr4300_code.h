/* Recompiled VR4300 code at run time. Games load code into RAM, so an
 * address does not name it: a region (code of one 4 KB page that belongs
 * together, about a function) carries its instruction words, and runs only
 * while RAM holds the same words. They are compared when the page has been
 * written to since the last look (vr4300.written). Anything else is the
 * interpreter's, and can be recorded for the next build. */
#ifndef VR4300_CODE_H
#define VR4300_CODE_H

#include "vr4300.h"
#include "vr4300_regions.h"

/* Runs from c->pc. False: go on at c->pc; true: the interpreter runs the
 * instruction there first (or the time is up). `page`: the RAM page the
 * code is in, for stores into it. */
typedef bool (*vr4300_block)(vr4300 *c, uint32_t page);

typedef struct vr4300_run_of_words { uint16_t at, count; uint32_t from; } vr4300_run_of_words;  /* at: the word in the page; from: in words */
typedef struct vr4300_program {
    uint32_t entry_count;
    const uint32_t *entry_pc;             /* every instruction's address, ascending; one in two regions twice */
    const uint32_t *entry_region;
    const uint32_t *region_run;           /* a region's first run; the next region's ends them */
    const vr4300_run_of_words *run;
    const uint32_t *word;                 /* the bytes as RAM has them */
    const vr4300_block *block;            /* a region's function */
} vr4300_program;

/* The first region with this address whose words the page (4 KB, as RAM has
 * it) holds, or UINT32_MAX; and whether it holds one region's. */
uint32_t vr4300_region_at(const vr4300_program *program, uint32_t pc, const uint8_t *page);
bool vr4300_region_matches(const vr4300_program *program, uint32_t region, const uint8_t *page);
uint32_t vr4300_first_entry(const vr4300_program *program, uint32_t pc);  /* the first in the tables with this address or a later one */

enum { VR4300_CODE_CACHE = 1 << 14 };
typedef struct vr4300_code {
    const vr4300_program *program;        /* NULL: none, only recording */
    struct { uint32_t pc, page, written; vr4300_block block; } cache[VR4300_CODE_CACHE];
    uint64_t interpreted;                 /* instructions the interpreter ran */
    uint64_t skipped;                     /* in vr4300.steps, but nothing ran them: rounds of an idle loop */
    vr4300_regions *record;               /* where interpreted code goes, or NULL */
    uint32_t *seen;                       /* recording: a word's page generation when its code was recorded, plus 1 */
} vr4300_code;

vr4300_code *vr4300_code_new(const vr4300_program *program, bool record);  /* NULL: out of memory */
void vr4300_code_free(vr4300_code *code);
/* The recompiled code at c->pc, or NULL. */
vr4300_block vr4300_code_at(vr4300 *c, uint32_t *page);

#endif
