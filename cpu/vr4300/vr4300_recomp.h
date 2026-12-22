/* The VR4300 recompiler's emitter (a build-time tool): C for a set of code
 * regions (vr4300_regions.h), one function each. */
#ifndef VR4300_RECOMP_H
#define VR4300_RECOMP_H

#include "template.h"
#include "vr4300_regions.h"

/* The functions in RECOMP_PARTS files beside part_path; into o, the tables
 * and `const vr4300_program NAME`. -1: out of memory. */
int vr4300_recomp_emit(Buf *o, const char *part_path, const char *name, const vr4300_regions *set, long *instructions);

#endif
