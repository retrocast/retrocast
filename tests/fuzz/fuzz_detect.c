/* libFuzzer target: every system's detector (core/detect.h) over any bytes. */
#include "detect.h"

extern const SystemDetector *const detector_list[];
extern const int detector_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int scores[64];
    char err[256];
    if (detector_count <= 64) detect_scores(detector_list, detector_count, data, size, "game.bin", scores);
    detect_system(detector_list, detector_count, data, size, "game.bin", err, sizeof err);
    return 0;
}
