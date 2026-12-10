/* libFuzzer target: the ZIP reader (arcade sets) over any bytes. */
#include <stdlib.h>

#include "zip.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    Zip z;
    if (zip_open(&z, data, size)) return 0;
    for (int i = 0; i < z.count; i++) {
        if (z.entries[i].size > (1u << 24)) continue;  /* the cap a set's loader would apply */
        uint8_t *out = malloc(z.entries[i].size + 1);
        zip_read(&z, &z.entries[i], out);
        free(out);
    }
    zip_close(&z);
    return 0;
}
