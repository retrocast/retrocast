/* A function for each kind of RSP instruction, from rsp_ops.h with the bits that choose the kind constant, so that
 * the compiler folds the decoding away: only the registers' numbers and the immediate are read from the word. */
#include "rsp_kinds.h"

#include "rsp_ops.h"

#define KIND(name, mask, bits) static void name(N64 *n, uint32_t op) { rsp_plain(n, (op & ~(uint32_t)(mask)) | (uint32_t)(bits)); }
#define EIGHT(M, x) M(x##0) M(x##1) M(x##2) M(x##3) M(x##4) M(x##5) M(x##6) M(x##7)
#define SIXTEEN(M, x) EIGHT(M, x) M(x##8) M(x##9) M(x##a) M(x##b) M(x##c) M(x##d) M(x##e) M(x##f)

/* by the word's top 6 bits, SPECIAL's by its low 6, the vector loads and stores by theirs */
#define TOP(k) KIND(top_##k, 0xfc000000, (uint32_t)k << 26)
#define LOW(k) KIND(low_##k, 0xfc00003f, k)
#define LOAD(k) KIND(load_##k, 0xfc00f800, 0x32u << 26 | k << 11)
#define STORE(k) KIND(store_##k, 0xfc00f800, 0x3au << 26 | k << 11)
SIXTEEN(TOP, 0x0) SIXTEEN(TOP, 0x1) SIXTEEN(TOP, 0x2) SIXTEEN(TOP, 0x3)
SIXTEEN(LOW, 0x0) SIXTEEN(LOW, 0x1) SIXTEEN(LOW, 0x2) SIXTEEN(LOW, 0x3)
SIXTEEN(LOAD, 0x0) SIXTEEN(STORE, 0x0)

/* the vector unit's by their low 6 bits, and by how they pick vt's lanes */
#define VECTOR(e, k) KIND(vector_##e##_##k, 0xffe0003f, 0x4au << 24 | (uint32_t)e << 21 | k)
#define VECTORS(e) \
    VECTOR(e, 0x00) VECTOR(e, 0x01) VECTOR(e, 0x04) VECTOR(e, 0x05) VECTOR(e, 0x06) VECTOR(e, 0x07) \
    VECTOR(e, 0x08) VECTOR(e, 0x09) VECTOR(e, 0x0c) VECTOR(e, 0x0d) VECTOR(e, 0x0e) VECTOR(e, 0x0f) \
    VECTOR(e, 0x10) VECTOR(e, 0x11) VECTOR(e, 0x13) VECTOR(e, 0x14) VECTOR(e, 0x15) VECTOR(e, 0x1d) \
    VECTOR(e, 0x20) VECTOR(e, 0x21) VECTOR(e, 0x22) VECTOR(e, 0x23) VECTOR(e, 0x24) VECTOR(e, 0x25) VECTOR(e, 0x26) VECTOR(e, 0x27) \
    VECTOR(e, 0x28) VECTOR(e, 0x29) VECTOR(e, 0x2a) VECTOR(e, 0x2b) VECTOR(e, 0x2c) VECTOR(e, 0x2d) \
    VECTOR(e, 0x30) VECTOR(e, 0x31) VECTOR(e, 0x32) VECTOR(e, 0x33) VECTOR(e, 0x34) VECTOR(e, 0x35) VECTOR(e, 0x36) VECTOR(e, 0x37)
SIXTEEN(VECTORS, 0x)

#define TOPS(k) top_##k,
#define LOWS(k) low_##k,
#define LOADS(k) load_##k,
#define STORES(k) store_##k,
static const rsp_kind tops[64] = {SIXTEEN(TOPS, 0x0) SIXTEEN(TOPS, 0x1) SIXTEEN(TOPS, 0x2) SIXTEEN(TOPS, 0x3)};
static const rsp_kind lows[64] = {SIXTEEN(LOWS, 0x0) SIXTEEN(LOWS, 0x1) SIXTEEN(LOWS, 0x2) SIXTEEN(LOWS, 0x3)};
static const rsp_kind loads[16] = {SIXTEEN(LOADS, 0x0)}, stores[16] = {SIXTEEN(STORES, 0x0)};
#undef VECTOR
#define VECTOR(e, k) [k] = vector_##e##_##k,
#define ROW(e) {VECTORS(e)},
static const rsp_kind vectors[16][64] = {SIXTEEN(ROW, 0x)};      /* the rest: NULL */

rsp_kind rsp_kind_of(uint32_t op)
{
    const unsigned top = op >> 26, move = op >> 11 & 31;         /* a load or store's; from 12 on they do nothing */
    if (top == 0) return lows[op & 63];
    if (top == 0x32 || top == 0x3a) return (top == 0x32 ? loads : stores)[move < 16 ? move : 15];
    if (top != 0x12 || !(op & 1u << 25)) return tops[top];
    const rsp_kind kind = vectors[op >> 21 & 15][op & 63];
    return kind ? kind : tops[top];
}
