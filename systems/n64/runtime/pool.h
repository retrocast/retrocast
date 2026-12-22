/* A few threads that share a job's parts; the caller works too and waits. */
#ifndef N64_POOL_H
#define N64_POOL_H

/* How many threads work, the caller's included (1: no others). */
unsigned pool_size(void);
/* fn(context, 0) to fn(context, parts - 1), each once, in any order and on
 * any thread; returns when all are done. One caller at a time. */
void pool_run(void (*fn)(void *context, unsigned part), void *context, unsigned parts);

#endif
