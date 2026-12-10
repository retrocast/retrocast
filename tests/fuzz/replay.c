/* main() for compilers without libFuzzer (GCC): runs a fuzz target over the
 * files given, so saved crash files replay as tests under -DSANITIZE=ON. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);
int LLVMFuzzerInitialize(int *argc, char ***argv) __attribute__((weak));  /* as libFuzzer: when the target has one */

int main(int argc, char **argv) {
    if (LLVMFuzzerInitialize) LLVMFuzzerInitialize(&argc, &argv);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        if (!f) return fprintf(stderr, "%s: cannot open\n", argv[i]), 2;
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        uint8_t *data = malloc(n ? n : 1);
        if (fread(data, 1, n, f) != (size_t)n) return fprintf(stderr, "%s: cannot read\n", argv[i]), 2;
        fclose(f);
        LLVMFuzzerTestOneInput(data, n);
        free(data);
    }
    return 0;
}
