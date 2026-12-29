/* libFuzzer target: the decoders of core/unpack.c, and inflate: the first byte says which, the next two the size to fill. */
#include <stdlib.h>
#include <string.h>

#include "unpack.h"
#include "zip.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) return 0;
    const size_t room = (size_t)(data[1] | data[2] << 8), n = size - 3;
    uint8_t *in = malloc(n + !n), *out = malloc(room + !room);  /* of just their sizes: a byte past either is seen */
    if (!in || !out) abort();
    memcpy(in, data + 3, n);
    size_t used = 0;
    switch (data[0] % 4) {
    case 0: lzma_unpack(in, n, out, room); break;
    case 1: if (!flac_unpack(in, n, out, room, &used) && used > n) abort(); break;
    case 2: zstd_unpack(in, n, out, room); break;
    default: inflate_raw(in, n, out, room);
    }
    free(in), free(out);
    return 0;
}
