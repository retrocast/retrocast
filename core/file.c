#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L  /* readlink, S_ISREG under -std=c11 */
#endif
#include "file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)  /* MSVC */
#endif

uint8_t *file_read(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    long n = -1;
    uint8_t *data = NULL;
    if (f && !fseek(f, 0, SEEK_END)) n = ftell(f);
    if (f && n >= 0 && !fseek(f, 0, SEEK_SET) && (data = malloc((size_t)n + 1)) &&
        fread(data, 1, (size_t)n, f) == (size_t)n) {
        data[n] = 0;
        if (size) *size = (size_t)n;
    } else {
        free(data);
        data = NULL;
    }
    if (f) fclose(f);
    return data;
}

int file_save(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

long long file_size(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISREG(st.st_mode) ? (long long)st.st_size : -1;
}

int text_casecmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : (unsigned char)*a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : (unsigned char)*b;
        if (x != y || !x) return x - y;
    }
}

const char *file_program_dir(void) {
    static char dir[4096];
    if (*dir) return dir;
    char path[4096] = "";
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, path, sizeof path);
    if (!n || n >= sizeof path) return "";
#elif defined(__APPLE__)
    uint32_t n = sizeof path;
    if (_NSGetExecutablePath(path, &n)) return "";
#else
    ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    if (n <= 0) return "";
    path[n] = 0;
#endif
    char *slash = strrchr(path, '/');
#ifdef _WIN32
    char *back = strrchr(path, '\\');
    if (!slash || (back && back > slash)) slash = back;
#endif
    if (!slash) return "";
    slash[1] = 0;
    snprintf(dir, sizeof dir, "%s", path);
    return dir;
}

char **file_list(const char *dir, int *n) {
    char **names = NULL;
    int count = 0, cap = 0;
    char path[4096];
#ifdef _WIN32
    WIN32_FIND_DATAA d;
    snprintf(path, sizeof path, "%s\\*", dir);
    HANDLE h = FindFirstFileA(path, &d);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    do {
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const char *name = d.cFileName;
#else
    DIR *h = opendir(dir);
    if (!h) return NULL;
    for (struct dirent *e; (e = readdir(h));) {
        const char *name = e->d_name;
        snprintf(path, sizeof path, "%s/%s", dir, name);
        if (file_size(path) < 0) continue;
#endif
        if (count == cap) {
            char **more = realloc(names, sizeof *names * (size_t)(cap = cap ? cap * 2 : 16));
            if (!more) break;
            names = more;
        }
        size_t len = strlen(name) + 1;
        if ((names[count] = malloc(len))) memcpy(names[count++], name, len);
#ifdef _WIN32
    } while (FindNextFileA(h, &d));
    FindClose(h);
#else
    }
    closedir(h);
#endif
    *n = count;
    return names ? names : calloc(1, sizeof *names);
}

void file_list_free(char **names, int n) {
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
}

uint8_t *file_read_beside(const char *name, const char *beside, size_t *size) {
    if (!*name) return NULL;
    if (name[0] == '/' || name[0] == '\\' || name[1] == ':') return file_read(name, size);
    char path[8192];  /* the program's folder is up to 4095 */
    snprintf(path, sizeof path, "%s%s", file_program_dir(), name);
    uint8_t *data = file_read(path, size);
    if (data || !beside) return data;
    const char *slash = strrchr(beside, '/'), *back = strrchr(beside, '\\');
    if (back > slash) slash = back;
    snprintf(path, sizeof path, "%.*s%s", slash ? (int)(slash - beside + 1) : 0, beside, name);
    return file_read(path, size);
}
