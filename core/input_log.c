#include "input_log.h"

#include <stdlib.h>
#include <string.h>

static const char V1[5] = {'N', 'E', 'S', 'I', 1}, V2[5] = {'R', 'C', 'I', 'N', 2},
                  V3[5] = {'R', 'C', 'I', 'N', 3}, V4[5] = {'R', 'C', 'I', 'N', 4};

FILE *input_log_create(const char *path, const char *system, int pads, int analog) {
    FILE *f = fopen(path, "wb");
    char sys[4] = {0};
    for (size_t i = 0; i < sizeof sys && system[i]; i++) sys[i] = system[i];
    if (f) fwrite(analog ? V4 : pads > 2 ? V3 : V2, 1, sizeof V2, f), fwrite(sys, 1, sizeof sys, f);
    return f;
}

void input_log_write(FILE *f, InputFrame fr, int pads, int analog) { input_log_write_settings(f, fr, pads, analog, NULL, 0); }

void input_log_write_settings(FILE *f, InputFrame fr, int pads, int analog, const char *const *settings, int n_set) {
    if (n_set > 255) n_set = 255;
    fr.flags = (uint8_t)(n_set > 0 ? fr.flags | INPUT_SETTINGS : fr.flags & ~INPUT_SETTINGS);
    uint8_t b[17];
    const int n = analog || pads > 2 ? 4 : 2, per = analog ? 4 : 2;  /* bytes a pad */
    for (int i = 0; i < n; i++) {
        b[i * per] = (uint8_t)fr.pad[i], b[i * per + 1] = (uint8_t)(fr.pad[i] >> 8);
        if (analog) b[i * per + 2] = (uint8_t)fr.stick[i][0], b[i * per + 3] = (uint8_t)fr.stick[i][1];
    }
    b[n * per] = fr.flags;
    fwrite(b, 1, (size_t)(n * per + 1), f);
    if (n_set <= 0) return;
    fputc(n_set, f);
    for (int i = 0; i < n_set; i++) {
        size_t len = strlen(settings[i]);
        if (len >= INPUT_SETTING_MAX) len = INPUT_SETTING_MAX - 1;
        fputc((int)len, f);
        fwrite(settings[i], 1, len, f);
    }
}

void input_log_settings(const InputLog *log, long frame, int (*setting)(const char *key, const char *value)) {
    for (long i = 0; i < log->n_settings; i++) {
        if (log->settings[i].frame != frame) continue;
        char key[INPUT_SETTING_MAX];
        memcpy(key, log->settings[i].text, sizeof key);
        char *eq = strchr(key, '=');  /* the loader made sure there is one */
        *eq = 0;
        setting(key, eq + 1);
    }
}

/* Append to a growing array; 0 ok. */
static int grow(void **items, long count, long *cap, size_t size) {
    if (count < *cap) return 0;
    long more = *cap ? *cap * 2 : 256;
    if ((uintmax_t)more > SIZE_MAX / size) return -1;
    void *p = realloc(*items, (size_t)more * size);
    if (!p) return -1;
    *items = p, *cap = more;
    return 0;
}

int input_log_load(const char *path, InputLog *log) {
    memset(log, 0, sizeof *log);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    char head[9] = {0};
    int v = 0, ok = fread(head, 1, 5, f) == 5;  /* v: 1 to 4 */
    if (ok && (!memcmp(head, V2, 5) || !memcmp(head, V3, 5) || !memcmp(head, V4, 5))) v = head[4], ok = fread(head + 5, 1, 4, f) == 4;
    else if (ok && !memcmp(head, V1, 5)) v = 1;
    else ok = 0;
    if (!ok) { fclose(f); return -1; }
    memcpy(log->system, v > 1 ? head + 5 : "nes", 4);
    const long per = v == 4 ? 17 : v == 3 ? 9 : v == 2 ? 5 : 3;
    long cap = 0, set_cap = 0;
    for (;;) {
        uint8_t b[17];
        size_t got = fread(b, 1, (size_t)per, f);
        if (got == 0) break;
        if (got != (size_t)per || grow((void **)&log->frames, log->count, &cap, sizeof *log->frames)) goto bad;
        InputFrame fr = {{0}, b[per - 1], {{0}}};
        const int w = v == 4 ? 4 : 2;  /* bytes a pad */
        for (int k = 0; k < (v >= 3 ? 4 : 2); k++) {
            fr.pad[k] = v == 1 ? b[k] : (uint16_t)(b[k * w] | b[k * w + 1] << 8);
            if (v == 4) fr.stick[k][0] = (int8_t)b[k * w + 2], fr.stick[k][1] = (int8_t)b[k * w + 3];
        }
        if (v > 1 && (fr.flags & INPUT_SETTINGS)) {
            int n = fgetc(f);
            if (n <= 0) goto bad;
            for (int i = 0; i < n; i++) {
                int len = fgetc(f);
                if (len <= 0 || len >= INPUT_SETTING_MAX || grow((void **)&log->settings, log->n_settings, &set_cap, sizeof *log->settings)) goto bad;
                InputSetting *s = &log->settings[log->n_settings];
                memset(s, 0, sizeof *s);
                if (fread(s->text, 1, (size_t)len, f) != (size_t)len || !strchr(s->text, '=') || memchr(s->text, 0, (size_t)len)) goto bad;
                s->frame = log->count;
                log->n_settings++;
            }
        }
        log->frames[log->count++] = fr;
    }
    if (!log->frames && !(log->frames = malloc(sizeof *log->frames))) goto bad;  /* empty but loaded */
    fclose(f);
    return 0;
bad:
    fclose(f);
    input_log_free(log);
    return -1;
}

void input_log_free(InputLog *log) {
    free(log->frames);
    free(log->settings);
    memset(log, 0, sizeof *log);
}

uint16_t input_clean(uint16_t b) {
    if ((b & (PAD_LEFT | PAD_RIGHT)) == (PAD_LEFT | PAD_RIGHT)) b &= (uint16_t)~(PAD_LEFT | PAD_RIGHT);
    if ((b & (PAD_UP | PAD_DOWN)) == (PAD_UP | PAD_DOWN)) b &= (uint16_t)~(PAD_UP | PAD_DOWN);
    return b;
}
