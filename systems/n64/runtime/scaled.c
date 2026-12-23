/* The scaled copy of RDRAM (scaled.h). Whatever writes to RDRAM, the RDP
 * aside, is found by comparison: no one has to say so, and a loaded state
 * needs nothing. Such pixels appear at the console's resolution. */
#include "scaled.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"

/* -- the thread and its messages ------------------------------------------ */

enum { RING = 32 << 20, ALIGN = 64 };                            /* the longest message, a full queue of the RDP's, is under 4 MB */

typedef struct message {
    void (*run)(n64_scaled *s, const void *message);             /* NULL: only the ring's unused end */
    size_t size;                                                 /* with this header, which takes ALIGN bytes */
} message;

typedef struct scaled_thread {
    n64_scaled *s;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t sent, moved;                                  /* for the thread; for the machine */
    bool runs;                                                   /* no: messages are run as they are sent */
    size_t writing;                                              /* the machine's: where the next message goes */
    /* under the lock */
    bool end;
    size_t head, tail;                                           /* bytes sent and done, ever */
    unsigned long asked, shown;                                  /* pictures */
    uint32_t *picture;
    unsigned width, height;
    /* the thread's */
    uint32_t *canvas;
    uint8_t *ring;
} scaled_thread;

static size_t rounded(size_t size) { return (size + ALIGN - 1) & ~(size_t)(ALIGN - 1); }

static void *reader(void *context)
{
    scaled_thread *t = context;
    pthread_mutex_lock(&t->lock);
    for (;;) {
        while (t->head == t->tail && !t->end) pthread_cond_wait(&t->sent, &t->lock);
        if (t->end) break;
        const message *m = (const message *)(t->ring + t->tail % RING);
        pthread_mutex_unlock(&t->lock);
        if (m->run) m->run(t->s, (const uint8_t *)m + ALIGN);
        pthread_mutex_lock(&t->lock);
        t->tail += m->size;
        pthread_cond_signal(&t->moved);
    }
    pthread_mutex_unlock(&t->lock);
    return NULL;
}

void *scaled_room(n64_scaled *s, size_t size)
{
    scaled_thread *t = s->thread;
    const size_t need = ALIGN + rounded(size), at = t->writing % RING, skip = at + need > RING ? RING - at : 0;
    pthread_mutex_lock(&t->lock);
    while (t->writing + skip + need - t->tail > RING) pthread_cond_wait(&t->moved, &t->lock);
    pthread_mutex_unlock(&t->lock);
    if (skip) *(message *)(t->ring + at) = (message){NULL, skip};
    t->writing += skip;
    return t->ring + t->writing % RING + ALIGN;
}

void scaled_send(n64_scaled *s, size_t size, void (*run)(n64_scaled *, const void *))
{
    scaled_thread *t = s->thread;
    message *m = (message *)(t->ring + t->writing % RING);
    *m = (message){run, ALIGN + rounded(size)};
    t->writing += m->size;
    if (!t->runs) run(s, (uint8_t *)m + ALIGN);
    pthread_mutex_lock(&t->lock);
    t->head = t->writing;
    if (!t->runs) t->tail = t->head;
    pthread_cond_signal(&t->sent);
    pthread_mutex_unlock(&t->lock);
}

void scaled_showing(n64_scaled *s)
{
    scaled_thread *t = s->thread;
    pthread_mutex_lock(&t->lock);
    while (t->asked - t->shown > 1) pthread_cond_wait(&t->moved, &t->lock);
    ++t->asked;
    pthread_mutex_unlock(&t->lock);
}

bool scaled_on_gpu(n64_scaled *s) { return s->gpu && !s->failed; }   /* only this thread sets it */

void scaled_fail(n64_scaled *s)
{
    pthread_mutex_lock(&s->thread->lock);
    s->failed = true;
    pthread_mutex_unlock(&s->thread->lock);
}

bool n64_scaled_failed(N64 *n)
{
    if (!n->scaled.thread) return false;
    pthread_mutex_lock(&n->scaled.thread->lock);
    const bool failed = n->scaled.failed;
    pthread_mutex_unlock(&n->scaled.thread->lock);
    return failed;
}

uint32_t *scaled_canvas(n64_scaled *s) { return s->thread->canvas; }

void scaled_shown(n64_scaled *s, unsigned width, unsigned height)
{
    scaled_thread *t = s->thread;
    pthread_mutex_lock(&t->lock);
    uint32_t *done = t->canvas;
    t->canvas = t->picture;
    t->picture = done;
    t->width = width;
    t->height = height;
    ++t->shown;
    pthread_cond_signal(&t->moved);
    pthread_mutex_unlock(&t->lock);
}

static bool past(const struct timespec *until)                   /* asked first: Windows waits a tick even then */
{
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    return now.tv_sec > until->tv_sec || (now.tv_sec == until->tv_sec && now.tv_nsec >= until->tv_nsec);
}

void n64_scaled_picture(N64 *n, uint32_t *to, size_t most, unsigned *width, unsigned *height, const struct timespec *until)
{
    scaled_thread *t = n->scaled.thread;
    pthread_mutex_lock(&t->lock);
    while (until ? t->shown != t->asked : t->head != t->tail) {
        if (!until) pthread_cond_wait(&t->moved, &t->lock);
        else if (past(until) || pthread_cond_timedwait(&t->moved, &t->lock, until)) break;
    }
    const size_t size = (size_t)t->width * t->height;
    if (most) memcpy(to, t->picture, (size < most ? size : most) * sizeof *to);
    *width = t->width;
    *height = t->height;
    pthread_mutex_unlock(&t->lock);
}

static void stop(scaled_thread *t)
{
    if (!t) return;
    if (t->runs) {
        pthread_mutex_lock(&t->lock);
        t->end = true;
        pthread_cond_signal(&t->sent);
        pthread_mutex_unlock(&t->lock);
        pthread_join(t->thread, NULL);
    }
    pthread_cond_destroy(&t->sent);
    pthread_cond_destroy(&t->moved);
    pthread_mutex_destroy(&t->lock);
    free(t->picture);
    free(t->canvas);
    free(t->ring);
    free(t);
}

static scaled_thread *start(n64_scaled *s)
{
    scaled_thread *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    const size_t pixels = (size_t)(640 * 288) << 2 * s->plane.log2;
    t->s = s;
    t->picture = calloc(pixels, sizeof *t->picture);
    t->canvas = calloc(pixels, sizeof *t->canvas);
    t->ring = malloc(RING);
    pthread_mutex_init(&t->lock, NULL);
    pthread_cond_init(&t->sent, NULL);
    pthread_cond_init(&t->moved, NULL);
    if (!t->picture || !t->canvas || !t->ring) return stop(t), NULL;
    t->runs = !(s->gpu && s->gpu->shows) && !pthread_create(  /* the browser's card: on the page's own thread only */
        &t->thread, NULL, reader, t);
    return t;
}

bool n64_scale(N64 *n, unsigned times) { return n64_scale_gpu(n, times, NULL); }

bool n64_scale_gpu(N64 *n, unsigned times, scaled_gpu *gpu)
{
    n64_scaled *s = &n->scaled;
    stop(s->thread);
    if (s->gpu) s->gpu->close(s->gpu);
    free(s->plane.ram);
    free(s->plane.hidden);
    free(s->copy);
    free(s->layout);
    memset(s, 0, sizeof *s);
    if (!times) return true;
    const unsigned log2 = times / 2;
    const uint32_t size = (uint32_t)N64_RDRAM << 2 * log2;
    s->plane = (rdp_plane){NULL, NULL, UINT32_MAX, size, log2};
    s->gpu = gpu;                                                /* with a plane of its own */
    if (!gpu) s->plane.ram = calloc(1, size), s->plane.hidden = calloc(1, size / 2);
    s->copy = calloc(1, N64_RDRAM);
    s->layout = calloc(N64_RDRAM / CELL, sizeof *s->layout);
    s->least = 256;
    if ((gpu || (s->plane.ram && s->plane.hidden)) && s->copy && s->layout) s->thread = start(s);
    s->on = s->thread;
    return s->on || (n64_scale(n, 0), false);
}

/* -- what others write to RDRAM ------------------------------------------- */

static uint32_t layout_of(uint32_t base, uint32_t row, unsigned size) { return row << 16 | (base % row) << 2 | size >> 1; }

/* A pixel over its square of the plane */
static void put(const rdp_plane *p, uint32_t a, const uint8_t *ram, const uint8_t *hidden, uint32_t phase, uint32_t row, unsigned size)
{
    const uint32_t x = (a + row - phase) % row;                  /* in bytes */
    if (x > a) return;                                           /* a line that starts before RDRAM */
    for (uint32_t v = 0; v < 1u << p->log2; ++v) {
        uint32_t to = ((a - x) << 2 * p->log2) + (v * row << p->log2) + (x << p->log2);
        for (uint32_t u = 0; u < 1u << p->log2; ++u, to += size) {
            if (to + size > p->size) return;                     /* a line that ends after it */
            memcpy(p->ram + to, ram, size);
            memcpy(p->hidden + to / 2, hidden, size / 2);
        }
    }
}

void scaled_put_cells(n64_scaled *s, const cells *m)
{
    for (const cell *c = m->cell; c < m->cell + m->count; ++c)
        for (uint32_t i = 0; i < CELL; i += m->size)
            if (c->words >> i / 2 & 1) put(&s->plane, c->at + i, c->ram + i, c->hidden + i / 2, m->phase, m->row, m->size);
}

static void put_cells(n64_scaled *s, const void *message)
{
    if (!s->gpu) scaled_put_cells(s, message);
    else if (scaled_on_gpu(s) && !s->gpu->cells(s->gpu, message)) scaled_fail(s);
}

void scaled_sync(N64 *n, uint32_t from, uint32_t to, uint32_t base, uint32_t row, unsigned size)
{
    n64_scaled *s = &n->scaled;
    if (to > N64_RDRAM) to = N64_RDRAM;
    if (from >= to || !row) return;
    const uint32_t layout = layout_of(base, row, size);
    cells *m = NULL;
    for (uint32_t i = from / CELL; i <= (to - 1) / CELL; ++i) {
        const uint32_t at = i * CELL;
        const bool other = s->layout[i] != layout;
        if (!other && !memcmp(s->copy + at, n->rdram + at, CELL)) continue;
        if (!m) {
            m = scaled_room(s, sizeof *m + CELLS * sizeof(cell));
            *m = (cells){base % row, row, size, 0};
        }
        cell *c = &m->cell[m->count++];
        c->at = at;
        c->words = 0;
        for (uint32_t a = 0; a < CELL; a += size)
            if (other || memcmp(s->copy + at + a, n->rdram + at + a, size)) c->words |= 1u << a / 2;
        memcpy(c->ram, n->rdram + at, CELL);
        memcpy(c->hidden, n->hidden + at / 2, CELL / 2);
        memcpy(s->copy + at, n->rdram + at, CELL);
        s->layout[i] = layout;
        if (m->count < CELLS) continue;
        scaled_send(s, sizeof *m + CELLS * sizeof(cell), put_cells);
        m = NULL;
    }
    if (m) scaled_send(s, sizeof *m + m->count * sizeof(cell), put_cells);
}

void scaled_drawn(N64 *n, uint32_t from, uint32_t to)
{
    if (from < to) memcpy(n->scaled.copy + from, n->rdram + from, to - from);
}

bool scaled_rows(const N64 *n, uint32_t address, unsigned size, uint32_t *base, uint32_t *row)
{
    const uint32_t layout = address < N64_RDRAM ? n->scaled.layout[address / CELL] : 0;
    *row = layout >> 16;
    *base = layout >> 2 & 0x3fff;
    return layout && (layout & 3) == size >> 1;
}
