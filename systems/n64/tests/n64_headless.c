/* The Nintendo 64 without a window, for tests.
 *   n64_headless ROM [--frames N] [--ppm FILE] [--text] [--until TEXT]
 *   --ppm    write the last field the VI scanned out
 *   --text   print what the game wrote to the ISViewer port
 *   --until  stop once the ISViewer text holds TEXT (n64-systemtest: "Done!")
 * Runs N fields (default 300). Last line: "result: frames N, pc X, text N
 * bytes"; exit code 0, or 1 when --until's text never came. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "file.h"
#include "n64.h"

int main(int argc, char **argv)
{
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: n64_headless ROM [--frames N] [--ppm FILE] [--text] [--until TEXT]\n");
        return 2;
    }
    long frames = 300;
    const char *ppm = NULL, *until = NULL;
    bool text = false;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = strtol(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--ppm") && i + 1 < argc) ppm = argv[++i];
        else if (!strcmp(argv[i], "--until") && i + 1 < argc) until = argv[++i];
        else if (!strcmp(argv[i], "--text")) text = true;
        else {
            fprintf(stderr, "n64_headless: unknown option %s\n", argv[i]);
            return 2;
        }
    }
    size_t size;
    uint8_t *data = file_read(argv[1], &size);
    if (!data) {
        fprintf(stderr, "n64_headless: cannot read %s\n", argv[1]);
        return 2;
    }
    static N64 n;
    char err[200];
    int loaded = n64_load(&n, data, size, err, sizeof err);
    free(data);
    if (loaded) {
        fprintf(stderr, "n64_headless: %s\n", err);
        return 2;
    }
    bool found = false;
    for (long f = 0; f < frames && !found; ++f) {
        n64_run_frame(&n);
        found = until && n.text && strstr(n.text, until);
    }
    if (text && n.text) fputs(n.text, stdout);
    if (ppm && n.width && capture_ppm(ppm, n.picture, (int)n.width, (int)n.height, (int)n.width)) {
        fprintf(stderr, "n64_headless: cannot write %s\n", ppm);
        n64_free(&n);
        return 2;
    }
    printf("result: frames %u, pc %08x, text %zu bytes\n", n.frames, (unsigned)n.cpu.pc, n.text_length);
    n64_free(&n);
    return until && !found;
}
