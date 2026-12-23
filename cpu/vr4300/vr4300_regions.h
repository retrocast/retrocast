/* Sets of VR4300 code regions: what the interpreter ran, as the recompiler
 * reads it. A region is part of one 4 KB page: the words that were code
 * there at the same time and belong together. The same page may hold
 * several, also at the same addresses (overlays). */
#ifndef VR4300_REGIONS_H
#define VR4300_REGIONS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct vr4300_region {
    uint32_t page;                /* the virtual address of the page */
    bool known[1024];             /* these words are code */
    uint32_t word[1024];
    struct vr4300_region *next;   /* in the same page's list */
} vr4300_region;

typedef struct vr4300_regions {
    vr4300_region *list[1024];    /* by page number, hashed */
    unsigned count;
    bool changed;
} vr4300_regions;

/* What an instruction does to the flow of the code */
enum { VR4300_PLAIN, VR4300_BRANCH, VR4300_JUMP, VR4300_CALL, VR4300_RETURN, VR4300_CALL_REGISTER, VR4300_STOP };
int vr4300_flow(uint32_t word);
/* "b self" or "j self", at pc: a game's idle loop, if a nop follows */
static inline bool vr4300_to_itself(uint32_t w, uint32_t pc)
{
    return w == 0x1000ffff || (w >> 26 == 2 && !((w ^ pc >> 2) & 0x3ffffff));
}

/* Follows the code from word `at` of a page within the page, into region->known. */
void vr4300_explore(vr4300_region *region, unsigned at);
/* Adds it: joined with those it shares words with, if no word differs. False: out of memory. */
bool vr4300_regions_add(vr4300_regions *set, const vr4300_region *region);
/* A text file of them: "CODE page word:hex..." lines. Load adds. False: it cannot be read (or written). */
bool vr4300_regions_load(vr4300_regions *set, const char *path);
bool vr4300_regions_save(const vr4300_regions *set, const char *path);
void vr4300_regions_free(vr4300_regions *set);

#endif
