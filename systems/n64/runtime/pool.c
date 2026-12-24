/* The threads that draw the RDP's primitives and the VI's picture (pool.h). */
#include "pool.h"

#if defined __EMSCRIPTEN__ && !defined __EMSCRIPTEN_PTHREADS__

struct pool { char unused; };
pool machine_pool, scaled_pool;
unsigned pool_size(pool *p) { (void)p; return 1; }
void pool_run(pool *p, void (*fn)(void *, unsigned), void *context, unsigned parts)
{
    (void)p;
    for (unsigned i = 0; i < parts; ++i) fn(context, i);
}

#else

#include <pthread.h>
#include <stdatomic.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

enum { MOST = 8 };

struct pool {
    pthread_mutex_t lock;
    pthread_cond_t work, done;
    /* under the lock */
    unsigned threads;                           /* 0: not started */
    unsigned long job;
    unsigned running;                           /* threads still in the job */
    void (*fn)(void *, unsigned);
    void *context;
    unsigned parts;
    atomic_uint next_part;
};
pool machine_pool = {.lock = PTHREAD_MUTEX_INITIALIZER, .work = PTHREAD_COND_INITIALIZER, .done = PTHREAD_COND_INITIALIZER};
pool scaled_pool = {.lock = PTHREAD_MUTEX_INITIALIZER, .work = PTHREAD_COND_INITIALIZER, .done = PTHREAD_COND_INITIALIZER};

static void take(pool *p, void (*fn)(void *, unsigned), void *context, unsigned parts)
{
    for (unsigned i; (i = atomic_fetch_add(&p->next_part, 1)) < parts;) fn(context, i);
}

static void *worker(void *of)
{
    pool *p = of;
    unsigned long seen = 0;
    pthread_mutex_lock(&p->lock);
    for (;;) {
        while (p->job == seen) pthread_cond_wait(&p->work, &p->lock);
        seen = p->job;
        if (!p->parts) continue;                /* the caller finished before we woke */
        ++p->running;
        void (*fn)(void *, unsigned) = p->fn;
        void *context = p->context;
        unsigned parts = p->parts;
        pthread_mutex_unlock(&p->lock);
        take(p, fn, context, parts);
        pthread_mutex_lock(&p->lock);
        if (!--p->running) pthread_cond_signal(&p->done);
    }
    return NULL;
}

static void start(pool *p)
{
#ifdef _WIN32
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    long processors = (long)info.dwNumberOfProcessors;
#else
    long processors = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    long want = processors / 2;                 /* often two to a core; the rest for the window and the sound */
    if (want > MOST) want = MOST;
    p->threads = 1;
    while ((long)p->threads < want) {
        pthread_t t;
        if (pthread_create(&t, NULL, worker, p)) break;
        pthread_detach(t);
        ++p->threads;
    }
}

unsigned pool_size(pool *p)
{
    pthread_mutex_lock(&p->lock);
    if (!p->threads) start(p);
    const unsigned threads = p->threads;
    pthread_mutex_unlock(&p->lock);
    return threads;
}

void pool_run(pool *p, void (*fn)(void *, unsigned), void *context, unsigned parts)
{
    if (parts < 2 || pool_size(p) == 1) {
        for (unsigned i = 0; i < parts; ++i) fn(context, i);
        return;
    }
    pthread_mutex_lock(&p->lock);
    p->fn = fn;
    p->context = context;
    p->parts = parts;
    atomic_store(&p->next_part, 0);
    ++p->job;
    pthread_cond_broadcast(&p->work);
    pthread_mutex_unlock(&p->lock);
    take(p, fn, context, parts);
    pthread_mutex_lock(&p->lock);
    /* Stop admission under the same lock as the workers take the job.
     * Only those already using the context need to return it. */
    p->parts = 0;
    while (p->running) pthread_cond_wait(&p->done, &p->lock);
    pthread_mutex_unlock(&p->lock);
}

#endif
