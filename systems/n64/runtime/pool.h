/* A few threads that share a job's parts; the caller works too and waits. */
#ifndef N64_POOL_H
#define N64_POOL_H

/* Two: the scaled picture (scaled.h) is drawn while the machine draws. */
typedef struct pool pool;
extern pool machine_pool, scaled_pool;

/* How many threads work, the caller's included (1: no others). */
unsigned pool_size(pool *p);
/* fn(context, 0) to fn(context, parts - 1), each once, in any order and on
 * any thread; returns when all are done. One caller at a time for each pool. */
void pool_run(pool *p, void (*fn)(void *context, unsigned part), void *context, unsigned parts);

#endif
