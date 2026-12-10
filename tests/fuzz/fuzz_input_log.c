/* libFuzzer target: input recordings (core/input_log.h) of any bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "input_log.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char path[64];
    if (!path[0]) snprintf(path, sizeof path, "/tmp/fuzz-%d.rcin", (int)getpid());
    FILE *f = fopen(path, "wb");
    if (!f) abort();
    fwrite(data, 1, size, f);
    fclose(f);
    InputLog log = {0};
    if (input_log_load(path, &log) == 0) {
        volatile unsigned sum = 0;  /* every frame read: ASan sees a count past the array */
        for (long i = 0; i < log.count; i++) sum += log.frames[i].pad[0];
        input_log_free(&log);
    }
    remove(path);
    return 0;
}
