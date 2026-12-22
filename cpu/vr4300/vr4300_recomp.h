/* The VR4300 recompiler's emitter (a build-time tool): C for a set of code
 * regions (vr4300_regions.h), one function each. */
#ifndef VR4300_RECOMP_H
#define VR4300_RECOMP_H

#include "template.h"
#include "vr4300_regions.h"

/* How a CPU's regions become C: the VR4300's, and the N64's RSP's. */
typedef struct vr4300_emitter {
    const char *block, *arguments;  /* the function type's name; its parameters */
    /* One region's function; entry: where it can start. */
    void (*function)(Buf *o, const vr4300_region *region, const char *name, bool entry[1024]);
} vr4300_emitter;
extern const vr4300_emitter vr4300_recomp;

/* The functions go into `parts`; into o, `static const BLOCK
 * NAME_block[]` and TABLES, a vr4300_program's other fields (to be undefined
 * after use). The includes are the caller's. -1: out of memory. */
int vr4300_recomp_emit(Buf *o, Buf parts[RECOMP_PARTS], const vr4300_emitter *e, const char *name, const vr4300_regions *set, long *instructions);

#endif
