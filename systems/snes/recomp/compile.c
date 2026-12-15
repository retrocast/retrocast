#include "recompiled.h"

/* Use the interpreter's instruction implementations in this translation unit
 * so the C compiler sees the opcode and width constants at each entry. */
#define CPU65816_ROM_BLOCKS "blocks.inc"
#include "cpu65816.c"
