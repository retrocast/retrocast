#ifndef N64_RSP_KINDS_H
#define N64_RSP_KINDS_H

#include <stdint.h>

struct N64;

/* Runs an instruction of its kind that does not branch, touch COP0 or break, as rsp_plain (rsp_ops.h) does. */
typedef void (*rsp_kind)(struct N64 *n, uint32_t op);
rsp_kind rsp_kind_of(uint32_t op);

#endif
