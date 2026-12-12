/* Files: a whole file read or written, a file's presence, the program's
 * folder and a folder's files. The systems' window code uses these instead
 * of SDL's, so it needs no SDL (retrocast --headless never starts it). */
#ifndef CORE_FILE_H
#define CORE_FILE_H

#include <stddef.h>
#include <stdint.h>

/* The file's bytes (malloc'd, the caller frees; one zero byte past the end,
 * so a text file is a string) and their count in *size (may be NULL); NULL
 * when it cannot be read (errno set). */
uint8_t *file_read(const char *path, size_t *size);

/* The whole file written: 1, or 0 (errno set). */
int file_save(const char *path, const void *data, size_t size);

/* The size of the regular file at path, or -1 when there is none. */
long long file_size(const char *path);

/* strcasecmp, ASCII only, on every platform. */
int text_casecmp(const char *a, const char *b);

/* The program's folder with a separator at its end ("" when unknown). */
const char *file_program_dir(void);

/* A support file (a BIOS) by its setting's value: `name` as a full path,
 * else beside the program, else beside the file `beside` (may be NULL);
 * file_read's result, or NULL when none of them can be read. */
uint8_t *file_read_beside(const char *name, const char *beside, size_t *size);

/* The names of the regular files in dir (malloc'd array of malloc'd
 * strings, *n of them; file_list_free frees it); NULL when it can't be read. */
char **file_list(const char *dir, int *n);
void file_list_free(char **names, int n);

#endif
