#ifndef MSX_MAPPER_H
#define MSX_MAPPER_H

#include <stddef.h>
#include <stdint.h>

enum { MSX_PLAIN, MSX_KONAMI, MSX_KONAMI_SCC, MSX_ASCII8, MSX_ASCII16, MSX_RTYPE, MSX_CROSSBLAIM, MSX_GAMEMASTER2 };

/* Known boards that need more than the generic mapper guess. */
unsigned msx_special_mapper(const uint8_t *rom, size_t size);

#endif
