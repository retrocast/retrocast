/* The threads that draw the RDP's primitives and the VI's picture (pool.h). */
#include "pool.h"

#if defined __EMSCRIPTEN__ && !defined __EMSCRIPTEN_PTHREADS__

unsigned pool_size(void) { return 1; }
void pool_run(void (*fn)(void *, unsigned), void *context, unsigned parts)
{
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

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER, done = PTHREAD_COND_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static unsigned threads = 1;
static unsigned long job;                       /* under the lock, with the next five */
static unsigned running;                        /* threads still in the job */
static void (*job_fn)(void *, unsigned);
static void *job_context;
static unsigned job_parts;
static atomic_uint next_part;

static void take(void (*fn)(void *, unsigned), void *context, unsigned parts)
{
    for (unsigned i; (i = atomic_fetch_add(&next_part, 1)) < parts;) fn(context, i);
}

static void *worker(void *unused)
{
    (void)unused;
    unsigned long seen = 0;
    pthread_mutex_lock(&lock);
    for (;;) {
        while (job == seen) pthread_cond_wait(&work, &lock);
        seen = job;
        void (*fn)(void *, unsigned) = job_fn;
        void *context = job_context;
        unsigned parts = job_parts;
        pthread_mutex_unlock(&lock);
        take(fn, context, parts);
        pthread_mutex_lock(&lock);
        if (!--running) pthread_cond_signal(&done);
    }
    return NULL;
}

static void start(void)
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
    while ((long)threads < want) {
        pthread_t t;
        if (pthread_create(&t, NULL, worker, NULL)) break;
        pthread_detach(t);
        ++threads;
    }
}

unsigned pool_size(void)
{
    pthread_once(&once, start);
    return threads;
}

void pool_run(void (*fn)(void *, unsigned), void *context, unsigned parts)
{
    if (pool_size() == 1 || parts < 2) {
        for (unsigned i = 0; i < parts; ++i) fn(context, i);
        return;
    }
    pthread_mutex_lock(&lock);
    job_fn = fn;
    job_context = context;
    job_parts = parts;
    atomic_store(&next_part, 0);
    running = threads - 1;
    ++job;
    pthread_cond_broadcast(&work);
    pthread_mutex_unlock(&lock);
    take(fn, context, parts);
    pthread_mutex_lock(&lock);
    while (running) pthread_cond_wait(&done, &lock);
    pthread_mutex_unlock(&lock);
}

#endif
