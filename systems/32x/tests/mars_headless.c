#include "mars_internal.h"

#include "capture.h"
#include "file.h"
#include "input_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    unsigned frames = 120;
    const char *ppm = NULL, *wav = NULL, *replay = NULL, *dump = NULL, *ram = NULL;
    if (argc < 5) {
        fputs("usage: 32x_headless CART BIOS_68K BIOS_MASTER BIOS_SLAVE "
              "[--frames N] [--replay FILE] [--ppm FILE] [--wav FILE] [--dump DIR] [--ram FILE]\n", stderr);
        return 2;
    }
    for (int i = 5; i < argc; ++i) {
        if (i + 1 == argc) return 2;
        if (!strcmp(argv[i], "--frames")) {
            char *end;
            unsigned long n = strtoul(argv[++i], &end, 10);
            if (*end || !n || n > 1000000) return 2;
            frames = (unsigned)n;
        } else if (!strcmp(argv[i], "--ppm")) ppm = argv[++i];
        else if (!strcmp(argv[i], "--wav")) wav = argv[++i];
        else if (!strcmp(argv[i], "--replay")) replay = argv[++i];
        else if (!strcmp(argv[i], "--dump")) dump = argv[++i];
        else if (!strcmp(argv[i], "--ram")) ram = argv[++i];
        else return 2;
    }

    static const long long ceilings[4] = {0x400000, 256, 2048, 1024};
    MarsImage images[4] = {0};
    uint8_t *bytes[4] = {0};
    char err[256] = "";
    Mars *mars = NULL;
    for (unsigned i = 0; i < 4; ++i) {
        long long size = file_size(argv[i + 1]);
        if (size < 0 || size > ceilings[i]) {
            snprintf(err, sizeof err, "missing or oversized image: %s", argv[i + 1]);
            break;
        }
        bytes[i] = file_read(argv[i + 1], &images[i].size);
        if (!bytes[i]) {
            snprintf(err, sizeof err, "cannot read %s", argv[i + 1]);
            break;
        }
        images[i].data = bytes[i];
    }
    if (!err[0]) mars = mars_open(images[0], images + 1, err, sizeof err);
    for (unsigned i = 0; i < 4; ++i) free(bytes[i]);
    if (!mars) {
        fprintf(stderr, "%s\n", err);
        return 2;
    }

    InputLog log = {0};
    if (replay && input_log_load(replay, &log)) {
        fprintf(stderr, "cannot read recording: %s\n", replay);
        mars_close(mars);
        return 2;
    }
    FILE *audio = wav ? capture_wav_open(wav) : NULL;
    int failed = wav && !audio;
    Md *md = mars_genesis(mars);
    for (unsigned frame = 0; !failed && frame < frames && !md->cpu.halted; ++frame) {
        md->pad[0] = (long)frame < log.count ? log.frames[frame].pad[0] : 0;
        md->pad[1] = (long)frame < log.count ? log.frames[frame].pad[1] : 0;
        md_run_frame(md);
        if (dump) {
            char path[2048];
            int length = snprintf(path, sizeof path, "%s/%05u.ppm", dump, frame + 1);
            if (length < 0 || (size_t)length >= sizeof path ||
                capture_ppm(path, md->vdp.frame, md->vdp.frame_w, md->vdp.frame_h, 320)) failed = 1;
        }
        float samples[2 * SND_BUF];
        int n = snd_take(&md->snd, samples, SND_BUF);
        if (audio) {
            int16_t pcm[2 * SND_BUF];
            for (int i = 0; i < 2 * n; ++i) pcm[i] = (int16_t)(samples[i] * 32767);
            capture_wav_samples(audio, pcm, (size_t)n * 2);
        }
    }
    if (audio && capture_wav_close(audio, (unsigned)md_sample_rate(md), 2)) failed = 1;
    if (ppm && capture_ppm(ppm, md->vdp.frame, md->vdp.frame_w, md->vdp.frame_h, 320)) failed = 1;
    if (ram && !file_save(ram, md->wram, sizeof md->wram)) failed = 1;
    printf("32X: %u frames, 68000 PC $%06X, adapter $%04X\n", md->frame_count,
           (md->cpu.pc - 4) & 0xffffff, md_read16(md, 0xa15100));
    printf("SH-2 PCs: %08X %08X; communication:", mars->sh[0].cpu.pc, mars->sh[1].cpu.pc);
    for (unsigned i = 0; i < 8; ++i) printf(" %04X", mars->comm[i]);
    putchar('\n');
    if (md->cpu.halted || !(md_read16(md, 0xa15100) & 1)) failed = 1;
    input_log_free(&log);
    mars_close(mars);
    return failed;
}
