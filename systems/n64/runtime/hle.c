/* Fast graphics (hle.h): display lists for F3DEX2 and S2DEX2, read as those
 * microcodes read them; the commands are as the N64 SDK's manuals describe
 * them (n64brew.dev). What is the RDP's own, its registers, TMEM, modes,
 * texels and times, is rdp.c's.
 * A list is the game's data: any address, count or number in it may be wrong. */
#include "hle.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "rdp_job.h"
#include "vi_job.h"

enum { UNKNOWN, F3DEX2, L3DEX2, S2DEX2, PLAIN_RDP };
enum { GEO_Z = 1, GEO_SHADE = 4, GEO_CULL_FRONT = 0x200, GEO_CULL_BACK = 0x400, GEO_FOG = 0x10000, GEO_LIGHTING = 0x20000,
       GEO_TEXGEN = 0x40000, GEO_TEXGEN_LINEAR = 0x80000, GEO_SMOOTH = 0x200000 };
enum { OUT_NEAR = 16 };             /* of a point's `out`: left 1, right 2, below 4, above 8, before 16 and behind 32 the view */
enum { POINTS = 64, LISTS = 18, MATRICES = 32, LIGHTS = 10 };
enum { MOST_WORK = 1 << 18 };       /* of a task, in commands: a list may never end */
enum { PAGE = 4096, PAGES = N64_RDRAM / PAGE, PAGE_LINES = PAGE / 16 };  /* as the CPU counts writes: by lines of 16 bytes */
enum { VERTICES = 3 << 13, DRAWS = 2048, TEXELS = 1 << 20, BUCKETS = 1024 };   /* TEXELS: a tile's most */
enum { NO_TILE = 8, IMAGE_PAGES = 640 * 576 * 4 / PAGE + 1 };
static const uint8_t opaque[4] = {0, 4, 0, 3};                   /* a blender's step: all of the pixel, nothing of the image */

typedef struct matrix { float at[4][4]; } matrix;               /* of row vectors */
typedef struct light { float color[3], from[3], at[3]; } light; /* at: the direction in the model's space, 1 long */

typedef struct point {
    float at[4];                    /* as hle_vertex's */
    float x, y;                     /* on the image, in pixels; not if `out` has OUT_NEAR */
    float s, t;                     /* in 32nds of a texel */
    uint8_t shade[4], out;
} point;

typedef struct image {
    uint32_t addr, width, size, height;     /* size: a pixel's bytes */
    uint32_t rows, used;                    /* as far down as the scissor lets */
    uint32_t span[2], fresh[2];             /* the rows drawn to: ever, and since the last `claim` */
    uint32_t seen[IMAGE_PAGES];             /* the CPU's count of writes to each page, at the last look */
} image;
typedef struct texture { uint64_t key; uint32_t used; uint16_t next; } texture;  /* next: in its bucket, + 1 */

typedef struct hle {
    N64 *n;
    hle_card *card;
    bool beside;
    rdp *r, own;                    /* the RDP's registers: the machine's, or beside it a copy */
    hle_counts counts;

    /* the microcode's */
    int ucode;
    bool no_near, by_w;             /* what is before the view is drawn too; 0x04 goes by w (F3DZEX) */
    uint32_t segment[16], geometry, half, rect[2];
    uint32_t mode[2];               /* its own copy of the RDP's modes, of which 0xe2 and 0xe3 change a part */
    matrix model[MATRICES], projection, mvp;
    unsigned deep;                  /* the matrix of `model` in use */
    bool mvp_old, lights_old;       /* to be made again */
    float view[6];                  /* the viewport: scales, then its middle */
    float fog[2];
    float scale[2];                 /* of the texture coordinates */
    unsigned tile, levels;          /* and how many more tiles hold it smaller */
    light light[LIGHTS];            /* two for texture coordinates made of normals; the lights; the light from everywhere */
    unsigned lights;
    point point[POINTS];

    /* S2DEX2's */
    uint32_t status[4];             /* say which textures and lists were loaded last */
    uint32_t edges;                 /* how sprites are drawn there: OBJ_BILERP... */
    float turn[4], move[2], base[2];    /* its matrix: x to turn[0] * x + turn[1] * y + move[0]; or, unturned, x / base[0] + move[0] */

    /* the draw being made */
    bool old, split;                /* `now` is to be made again; the last of `draw` may not be like it */
    hle_draw now;
    modes modes;
    uint32_t what;                  /* what `prepare` was asked for */
    bool lod;                       /* its texture's level is each pixel's own; if not, it is the last */
    float st[2][2];                 /* texture coordinates to hle_vertex's: scales and offsets */
    float prim_z;                   /* the depth for all of it, or -1 */
    hle_vertex same;                /* what its vertices have in common */

    /* the task's time */
    uint32_t sync;                  /* where its SYNC_FULL is; 0: it has none */
    uint64_t held;                  /* what a frozen RDP still has to do for it, in half cycles */
    uint32_t primitives, triangles, commands, lines, pixels;
    uint32_t work;                  /* commands, and what takes longer than one */
    uint64_t rcp;

    bool shown;
    uint32_t tall;                  /* how far down the VI looked at an image */
    uint32_t time;                  /* counts what `used` is compared with */
    image image[HLE_IMAGES];
    uint8_t owner[PAGES];           /* of each page of RDRAM: the image drawn there that it has not got, + 1; */
    uint32_t stamp[PAGES];          /* and the count of writes to it then */
    texture texture[HLE_TEXTURES];
    uint16_t bucket[BUCKETS];
    bool made[HLE_PIPELINES];
    hle_pipeline pipeline[HLE_PIPELINES];
    unsigned draws, vertices;
    hle_draw draw[DRAWS];
    hle_vertex vertex[VERTICES];
    rdp scratch;                    /* TMEM for a background's rows */
    uint8_t ram[N64_RDRAM];         /* images' RDRAM at the last look */
    _Alignas(4) uint8_t rgba[TEXELS * 4 * 2];                    /* a texture, and room to change its size */
} hle;

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static float s16(const uint8_t *p) { return (int16_t)be16(p); }
static float least(float a, float b) { return a < b ? a : b; }  /* b if either is no number */
static float most(float a, float b) { return a > b ? a : b; }

/* RDRAM at an address; NULL if it has not so many bytes there */
static const uint8_t *ram(const hle *h, uint32_t a, uint32_t size)
{
    return a <= N64_RDRAM && size <= N64_RDRAM - a ? h->n->rdram + a : NULL;
}
static uint32_t address(const hle *h, uint32_t a) { return (h->segment[a >> 24 & 15] + a) & 0xffffff; }

static void unknown(hle *h, uint32_t what)
{
    ++h->counts.unknown;
    h->counts.last_unknown = what;
}

/* -- to the card ------------------------------------------------------------ */

static void flush(hle *h)
{
    if (h->draws) h->card->draw(h->card, h->draw, h->draws, h->vertex, h->vertices);
    h->counts.draws += h->draws;
    h->draws = h->vertices = 0;
}

/* Room for the vertices of `now` */
static hle_vertex *append(hle *h, unsigned count)
{
    if (h->vertices + count > VERTICES || h->draws == DRAWS) flush(h);
    hle_draw *d = h->draws ? &h->draw[h->draws - 1] : NULL;
    if (d) h->now.first = d->first, h->now.count = d->count;
    if (!d || (h->split && memcmp(d, &h->now, sizeof *d))) {
        d = &h->draw[h->draws++];
        *d = h->now;
        d->first = h->vertices;
        d->count = 0;
    }
    h->split = false;
    d->count += count;
    h->vertices += count;
    return &h->vertex[h->vertices - count];
}

static unsigned pipeline_id(hle *h, const hle_pipeline *p)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < sizeof *p; ++i) hash = (hash ^ ((const uint8_t *)p)[i]) * 16777619u;
    unsigned id = hash % HLE_PIPELINES;
    for (unsigned tried = 0; h->made[id] && tried < HLE_PIPELINES; ++tried, id = (id + 1) % HLE_PIPELINES)
        if (!memcmp(&h->pipeline[id], p, sizeof *p)) return id;
    if (h->made[id]) flush(h);                                   /* all in use: this one is replaced */
    h->made[id] = true;
    h->pipeline[id] = *p;
    h->card->pipeline(h->card, id, p);
    return id;
}

/* Two triangles with texture HLE_TEXTURES over all of an image, where it is not transparent */
static void paint(hle *h, unsigned id)
{
    const image *m = &h->image[id];
    hle_pipeline p = {.test = 1};
    memset(p.color, HLE_ZERO, sizeof p.color);
    memset(p.alpha, HLE_ZERO, sizeof p.alpha);
    p.color[1][3] = p.alpha[1][3] = HLE_TEXEL;
    memcpy(p.blend[0], opaque, 4);
    memcpy(p.blend[1], opaque, 4);
    h->draw[0] = (hle_draw){.image = id, .count = 6, .pipeline = pipeline_id(h, &p), .texture = HLE_TEXTURES, .width = m->width, .height = m->height};
    h->draws = 1;
    h->vertices = 6;
    for (unsigned i = 0; i < 6; ++i) {
        const float x = (float)(i % 2), y = (float)((i + 1) / 3 % 2);
        h->vertex[i] = (hle_vertex){.at = {x * (float)m->width, y * (float)m->height, 0, 1}, .st = {x, y}, .test = 128};
    }
    flush(h);
    h->split = true;
}

/* What was written into an image's RDRAM since the last look, by the CPU, a DMA or the RDP itself, is drawn over it. Of a
 * page only what changed; but all of one that was written line by line: a clear, or a picture like the last. */
static void look(hle *h, unsigned id)
{
    image *m = &h->image[id];
    const uint32_t *written = h->n->cpu.written, first = m->addr / PAGE, row = m->width * m->size;
    const uint32_t size = m->height * row, fits = m->addr < N64_RDRAM ? N64_RDRAM - m->addr : 0;
    const uint32_t end = m->addr + (size < fits ? size : fits);
    if (h->beside || m->size < 2 || end <= m->addr || (end - 1) / PAGE - first >= IMAGE_PAGES) return;
    bool any = false;
    for (uint32_t page = first; page * PAGE < end; ++page) any |= written[page] != m->seen[page - first];
    if (!any) return;
    flush(h);
    any = false;
    uint8_t *to = h->rgba;
    memset(to, 0, m->width * m->height * 4);
    for (uint32_t at = m->addr; at < end; ) {
        const uint32_t page = at / PAGE, next = (page + 1) * PAGE < end ? (page + 1) * PAGE : end;
        const uint32_t times = written[page] - m->seen[page - first];
        const uint8_t *now = h->n->rdram;
        const bool all = times >= PAGE_LINES;
        if (times && (all || memcmp(now + at, h->ram + at, next - at))) {
            any = true;
            for (uint32_t a = at; a + m->size <= next; a += m->size) {
                if (!all && !memcmp(now + a, h->ram + a, m->size)) continue;
                uint8_t *pixel = to + (a - m->addr) / m->size * 4;
                const uint32_t v = be16(now + a);
                if (m->size == 4) memcpy(pixel, now + a, 3);
                else for (unsigned i = 0; i < 3; ++i) pixel[i] = (uint8_t)((v >> (11 - 5 * i) & 31) * 33 >> 2);
                pixel[3] = 255;
            }
            memcpy(h->ram + at, now + at, next - at);
        }
        m->seen[page - first] = written[page];
        at = next;
    }
    if (!any) return;
    ++h->counts.painted;
    h->card->texture(h->card, HLE_TEXTURES, 0, 1, h->rgba, m->width, m->height);
    paint(h, id);
}

/* The pages that this task drew to are the images' now: RDRAM has not got them */
static void claim(hle *h)
{
    for (unsigned id = 0; id < HLE_IMAGES; ++id) {
        image *m = &h->image[id];
        const uint32_t row = m->width * m->size, end = m->addr + m->fresh[1] * row;
        if (m->fresh[0] < m->fresh[1])
            for (uint32_t page = (m->addr + m->fresh[0] * row) / PAGE; page < PAGES && page * PAGE < end; ++page) h->owner[page] = (uint8_t)(id + 1), h->stamp[page] = h->n->cpu.written[page];
        m->fresh[0] = m->fresh[1] = 0;
    }
}

/* RDRAM gets an image's pages, but those that others wrote to since */
static void deliver(hle *h, unsigned id)
{
    image *m = &h->image[id];
    const uint32_t row = m->width * m->size, first = m->addr + m->span[0] * row, end = m->addr + m->span[1] * row;
    ++h->counts.reads;
    flush(h);
    h->card->read(h->card, id, h->rgba);
    for (uint32_t page = first / PAGE; page < PAGES && page * PAGE < end; ++page) {
        if (h->owner[page] != id + 1) continue;
        h->owner[page] = 0;
        if (h->stamp[page] != h->n->cpu.written[page]) continue;
        const uint32_t from = page * PAGE > first ? page * PAGE : first, to = (page + 1) * PAGE < end ? (page + 1) * PAGE : end;
        uint8_t *rdram = h->n->rdram;
        for (uint32_t a = from; a + m->size <= to; a += m->size) {
            const uint8_t *pixel = h->rgba + (a - m->addr) / m->size * 4;
            const uint32_t v = (uint32_t)(pixel[0] >> 3 << 11 | pixel[1] >> 3 << 6 | pixel[2] >> 3 << 1 | 1);
            if (m->size == 4) memcpy(rdram + a, pixel, 3), rdram[a + 3] = 0xe0;  /* coverage: all of it */
            else rdram[a] = (uint8_t)(v >> 8), rdram[a + 1] = (uint8_t)v;
        }
        memcpy(h->ram + from, rdram + from, to - from);
        vr4300_ram_written(&h->n->cpu, from, to - from);
        if (page - m->addr / PAGE < IMAGE_PAGES) m->seen[page - m->addr / PAGE] = h->n->cpu.written[page];
    }
}

/* A game loads what lies there: if it is of an image, RDRAM has to have that first. In a page that others wrote to since,
 * it is not: games use old images' memory for other things. */
static void take_back(hle *h, uint32_t from, uint32_t end)
{
    if (h->beside) return;                                       /* the RDP drew it there */
    claim(h);
    for (uint32_t page = from / PAGE; page < PAGES && page * PAGE < end; ++page) {
        if (!h->owner[page] || h->stamp[page] != h->n->cpu.written[page]) continue;
        const image *m = &h->image[h->owner[page] - 1];
        const uint32_t row = m->width * m->size;
        if (m->size > 1 && from < m->addr + m->span[1] * row && end > m->addr + m->span[0] * row) deliver(h, h->owner[page] - 1u);
    }
}

/* The RDP's colour image. Nothing says how high it is: at least 3 to 4 as a screen, or as far as is drawn; but a screen is
 * not higher than a PAL one, or than the VI shows, whatever the scissor says. */
static unsigned image_id(hle *h)
{
    const rdp *r = h->r;
    const uint32_t width = r->color_width, least_rows = width * 3 / 4;
    const uint32_t most_rows = width < 256 ? 1024 : width * 9 / 10 > h->tall ? width * 9 / 10 : h->tall;
    uint32_t rows = (uint32_t)(r->syhi + 3) >> 2;
    if (rows > most_rows) rows = most_rows;
    unsigned id = 0;
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        image *m = &h->image[i];
        if (m->width == width && m->addr == r->color_addr && m->size == 1u << r->color_size >> 1) {
            if (rows > m->height) { id = i; break; }             /* higher than it seemed: a new one */
            if (rows > m->rows) m->rows = rows;
            if (m->used != h->time) look(h, i);
            return m->used = h->time, i;
        }
        if (m->used < h->image[id].used) id = i;
    }
    flush(h);
    image *m = &h->image[id];
    *m = (image){.addr = r->color_addr, .width = width, .size = 1u << r->color_size >> 1, .height = rows > least_rows ? rows : least_rows, .rows = rows, .used = h->time};
    h->card->image(h->card, id, width, m->height);
    for (unsigned i = 0; i < PAGES; ++i) if (h->owner[i] == id + 1) h->owner[i] = 0;
    for (unsigned i = 0; i < IMAGE_PAGES && m->addr / PAGE + i < PAGES; ++i) m->seen[i] = h->n->cpu.written[m->addr / PAGE + i] - PAGE_LINES;
    look(h, id);
    return id;
}

/* -- textures ---------------------------------------------------------------- */

static uint64_t hashed(uint64_t hash, const uint8_t *p, size_t size)
{
    while (size) {
        uint64_t v = 0;
        const size_t part = size < 8 ? size : 8;
        if (part == 8) memcpy(&v, p, 8);
        else memcpy(&v, p, part);
        hash = (hash ^ v) * 0x9e3779b97f4a7c15ull;
        hash ^= hash >> 29;
        p += part;
        size -= part;
    }
    return hash;
}

/* So many bytes of TMEM, which starts again after `wraps` */
static uint64_t hashed_tmem(uint64_t hash, const uint8_t *tmem, uint32_t from, uint32_t size, uint32_t wraps)
{
    from %= wraps;
    if (size > wraps) size = wraps;
    const uint32_t first = size < wraps - from ? size : wraps - from;
    return hashed(hashed(hash, tmem + from, first), tmem, size - first);
}

static uint64_t hashed_tlut(uint64_t hash, const rdp *r, unsigned size, unsigned palette)
{
    return size ? hashed(hash, r->tmem + 0x800, 0x800) : hashed(hash, r->tmem + 0x800 + palette * 128, 128);
}

/* The texture with such a key; *fresh: a new one, to be sent */
static unsigned texture_id(hle *h, uint64_t key, bool *fresh)
{
    if (!key) key = 1;                                           /* 0: none */
    uint16_t *bucket = &h->bucket[key % BUCKETS];
    *fresh = false;
    for (unsigned i = *bucket; i; i = h->texture[i - 1].next)
        if (h->texture[i - 1].key == key) return h->texture[i - 1].used = h->time, i - 1;
    unsigned id = h->counts.textures;
    if (id >= HLE_TEXTURES) {                                    /* the one unused for longest makes room */
        id = 0;
        for (unsigned i = 1; i < HLE_TEXTURES; ++i) if (h->texture[i].used < h->texture[id].used) id = i;
        flush(h);
        uint16_t *link = &h->bucket[h->texture[id].key % BUCKETS];
        while (*link != id + 1) link = &h->texture[*link - 1].next;
        *link = h->texture[id].next;
    }
    ++h->counts.textures;
    h->texture[id] = (texture){key, h->time, *bucket};
    *bucket = (uint16_t)(id + 1);
    *fresh = true;
    return id;
}

static unsigned extent(bool clamped, uint32_t mask, int32_t low, int32_t high)
{
    const unsigned whole = (unsigned)((high >> 2) - (low >> 2) + 1) & 0x3ff;
    return !clamped ? 1u << mask : whole ? whole : 1024;
}

static uint32_t wrapping(bool clamped, bool mirrored) { return clamped ? HLE_CLAMP : mirrored ? HLE_MIRROR : HLE_REPEAT; }
static float shifted(uint32_t shift) { return shift < 11 ? 1.0f / (float)(1 << shift) : (float)(1 << (16 - shift)); }

/* Whether half of each texel is in each half of TMEM */
static bool halves(const hle *h, const rdp_tile *t) { return t->size == 3 || (t->fmt == FMT_YUV && !h->modes.tlut); }

/* A tile's size in texels: no more than TMEM has, as many say 1024 for "all there is" */
static void extents(const hle *h, const rdp_tile *t, unsigned size[2])
{
    const uint32_t half = halves(h, t) || h->modes.tlut ? 0x800 : 0x1000, room = half - t->addr % half;
    const uint32_t most[2] = {room * 2 >> (t->size < 2 ? t->size : 2), t->line ? (room + t->line - 1) / t->line : 1};
    size[0] = extent(t->clamp_s, t->mask_s, t->slo, t->shi);
    size[1] = extent(t->clamp_t, t->mask_t, t->tlo, t->thi);
    for (unsigned i = 0; i < 2; ++i) if (size[i] > most[i]) size[i] = most[i];
}

/* What tile t's texels depend on */
static uint64_t tile_key(const hle *h, const rdp_tile *t)
{
    const rdp *r = h->r;
    const modes *m = &h->modes;
    unsigned of[2];
    extents(h, t, of);
    const bool yuv = t->fmt == FMT_YUV && !m->tlut, split = halves(h, t);
    const uint32_t across = t->mask_s && 1u << t->mask_s < of[0] ? 1u << t->mask_s : of[0];
    const uint32_t down = t->mask_t && 1u << t->mask_t < of[1] ? 1u << t->mask_t : of[1];
    const uint32_t bytes = (across << (split ? 2 : t->size)) / 2 + 7, size = t->line * (down - 1) + (bytes & ~7u);
    uint64_t key = t->fmt | t->size << 3 | t->palette << 5 | t->mask_s << 9 | t->mask_t << 13 | (uint32_t)t->mirror_s << 17 |
                   (uint32_t)t->mirror_t << 18 | (uint32_t)m->tlut << 19 | (uint32_t)m->tlut_ia << 20 |
                   (uint64_t)t->line << 21 | (uint64_t)of[0] << 33 | (uint64_t)of[1] << 44;
    key = hashed_tmem(hashed(0, (const uint8_t *)&key, sizeof key), r->tmem, t->addr, size, split || m->tlut ? 0x800 : 0x1000);
    if (split) key = hashed_tmem(key, r->tmem + 0x800, t->addr, size, 0x800);
    if (yuv) key = hashed(key, (const uint8_t *)r->convert, sizeof r->convert);
    return m->tlut ? hashed_tlut(key, r, t->size, t->palette) : key;
}

/* A tile's texels in h->rgba, in another size if it has not this one */
static void texels(hle *h, const rdp_tile *t, unsigned width, unsigned height)
{
    unsigned of[2];
    extents(h, t, of);
    h->work += of[0] * of[1] / 64;
    rdp_texture(h->r, t, h->modes.tlut, h->modes.tlut_ia, of[0], of[1], h->rgba);
    if (of[0] == width && of[1] == height) return;
    uint32_t *to = (uint32_t *)h->rgba + TEXELS;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) memcpy(to++, h->rgba + (y * of[1] / height * of[0] + x * of[0] / width) * 4, 4);
    memcpy(h->rgba, h->rgba + TEXELS * 4, width * height * 4);
}

/* A tile and so many more, each a level of it, as a texture; st: from a vertex's coordinates to the texture's, a scale and an offset each */
static void use_tile(hle *h, unsigned tile, unsigned more, bool smooth, uint32_t *texture, uint32_t *sampling, float st[2][2])
{
    const rdp_tile *t = &h->r->tile[tile & 7];
    unsigned of[2];
    extents(h, t, of);
    while (more && !((of[0] | of[1]) >> more)) --more;           /* a card's levels end with one of 1x1 */
    uint64_t key = tile_key(h, t);
    for (unsigned k = 1; k <= more; ++k) {
        const uint64_t next = tile_key(h, &h->r->tile[(tile + k) & 7]);
        key = hashed(key, (const uint8_t *)&next, sizeof next);
    }
    bool fresh;
    *texture = texture_id(h, key, &fresh);
    for (unsigned k = 0; fresh && k <= more; ++k) {
        const unsigned width = of[0] >> k ? of[0] >> k : 1, height = of[1] >> k ? of[1] >> k : 1;
        texels(h, &h->r->tile[(tile + k) & 7], width, height);
        h->card->texture(h->card, *texture, k, more + 1, h->rgba, width, height);
    }
    *sampling = wrapping(t->clamp_s, t->mirror_s) | wrapping(t->clamp_t, t->mirror_t) << 2 | (smooth ? HLE_SMOOTH : 0);
    /* the RDP's filter has texel 0 at 0, a card's at a half */
    const float half = smooth ? 0.5f : 0;
    st[0][0] = shifted(t->shift_s) / 32 / (float)of[0];
    st[0][1] = (half - (float)t->slo / 4) / (float)of[0];
    st[1][0] = shifted(t->shift_t) / 32 / (float)of[1];
    st[1][1] = (half - (float)t->tlo / 4) / (float)of[1];
}

/* -- the RDP's modes for the card --------------------------------------------- */

static void set(hle *h, const uint32_t w[2])
{
    const unsigned c = w[0] >> 24 & 63;
    if (c == 0x30 || c == 0x33 || c == 0x34) {                   /* a load, of so many bytes at most */
        const rdp *r = h->r;
        const uint32_t row = r->tex_width << r->tex_size >> 1, top = c == 0x34 ? w[0] >> 2 & 0x3ff : w[0] & 0xfff;
        const uint32_t from = r->tex_addr + top * row, texels = (w[1] >> 12 & 0xfff) + 1;
        take_back(h, from, c == 0x34 ? r->tex_addr + ((w[1] >> 2 & 0x3ff) + 1) * row : from + ((w[0] >> 12 & 0xfff) + texels) * 4);
    }
    const uint32_t cycles = rdp_set(h->n, h->r, w);
    h->rcp += cycles;
    h->work += cycles / 64;
    h->old = true;
}

/* What selector x of the combiner's step c takes as its input k: a, b, c or d */
static uint8_t input(hle *h, unsigned x, unsigned c, unsigned k, bool alpha)
{
    /* the textures: one step has only the first; the second of two finds them one place on, the first again as its second */
    const bool two = h->modes.cycle == CYCLE_2;
    const uint8_t texel = c && two ? HLE_TEXEL1 : HLE_TEXEL, texel1 = c ? HLE_TEXEL : HLE_TEXEL1, lod = h->lod ? HLE_LOD : HLE_ONE;
    const uint8_t inputs[8] = {HLE_COMBINED, texel, texel1, HLE_PRIM, HLE_SHADE, HLE_ENV, HLE_ONE, HLE_ZERO};
    if (alpha) return k != 2 || (x && x != 6) ? inputs[x] : x ? HLE_PRIM_LOD : lod;
    if (x < 6 || k == 3) return inputs[x];
    if (k == 2) {
        const uint8_t more[16] = {[6] = HLE_ZERO, HLE_COMBINED | HLE_ALPHA, texel | HLE_ALPHA, texel1 | HLE_ALPHA, HLE_PRIM | HLE_ALPHA,
                                  HLE_SHADE | HLE_ALPHA, HLE_ENV | HLE_ALPHA, lod, HLE_PRIM_LOD, HLE_K5};
        if (x != 6) return x < 16 ? more[x] : HLE_ZERO;
    } else if (k || x != 6) {
        if (x > 7) return HLE_ZERO;
        if (x == 7) return k ? HLE_K4 : HLE_NOISE;
    } else {
        return HLE_ONE;
    }
    unknown(h, 0xfc000000 | k << 8 | x);                         /* shortcut: chroma keys, when a game has them */
    return HLE_ZERO;
}

static void combiner(hle *h, const uint8_t x[4], unsigned c, bool alpha, uint8_t to[4])
{
    for (unsigned k = 0; k < 4; ++k) to[k] = input(h, x[k], c, k, alpha);
    if (to[0] == to[1] || to[2] == HLE_ZERO) to[0] = to[1] = to[2] = HLE_ZERO;
}

/* The blender's steps, the image's part of them done by the card. Without FORCE_BL the last is for edges alone, where the
 * RDP's coverage says how much and the VI softens them: only coverage made of alpha (cut) does it here, and not if depth
 * is written, as what is behind may be drawn later. */
static void blending(const modes *m, hle_pipeline *p)
{
    static const uint8_t over[4] = {0, 0, 1, 0};
    const bool copy = m->cycle == CYCLE_COPY;
    memcpy(p->blend[0], m->cycle == CYCLE_2 ? m->blend[0] : opaque, 4);
    memcpy(p->blend[1], copy ? opaque : m->force_blend ? m->blend[m->cycle == CYCLE_2] : m->cvg_alpha && !m->z_update ? over : opaque, 4);
    if (p->blend[1][3] == 1) p->blend[1][3] = 0;                 /* the image's coverage */
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t *b = p->blend[i];                                /* p, a, m, b: p * a + m * b */
        if (b[0] == b[2] && !b[3]) b[1] = 4, b[2] = 0, b[3] = 3; /* of one colour all */
        if (!b[1] && m->alpha_cvg && !m->cvg_alpha) b[1] = 4;    /* alpha is coverage: all of it */
        p->blends |= (b[0] == 1 && b[1] != 3) || (b[2] == 1 && b[3] != 3 && !(b[3] == 0 && b[1] == 4));
    }
}

/* The time of what was drawn with `modes` */
static void count_time(hle *h)
{
    if (h->pixels) h->rcp += rdp_time(h->n, h->r, &h->modes, h->lines, h->pixels);
    h->lines = h->pixels = 0;
}

static void rgba(uint8_t to[4], uint32_t v) { to[0] = (uint8_t)(v >> 24), to[1] = (uint8_t)(v >> 16), to[2] = (uint8_t)(v >> 8), to[3] = (uint8_t)v; }

/* `now`, for a primitive with the registers as they are. levels: of its texture, but the first; nearest: whatever they
 * say, no filter. */
static void prepare(hle *h, unsigned tile, unsigned levels, bool nearest)
{
    const uint32_t what = tile | levels << 4 | (uint32_t)nearest << 8;
    if (!h->old && what == h->what) return;
    const rdp *r = h->r;
    count_time(h);
    const modes *m = &h->modes;
    h->modes = rdp_modes(r);
    h->old = false;
    h->split = true;
    h->what = what;
    h->lod = m->lod && tile < NO_TILE && (levels || m->detail || m->sharpen);

    hle_draw d = {.kind = HLE_TRIANGLES, .image = image_id(h)};
    hle_pipeline p = {.k4 = 0};
    static const uint8_t whole[4] = {HLE_ZERO, HLE_ZERO, HLE_ZERO, HLE_COMBINED};
    memset(p.color, HLE_ZERO, sizeof p.color);
    memset(p.alpha, HLE_ZERO, sizeof p.alpha);
    blending(m, &p);
    if (m->cycle == CYCLE_COPY) {
        p.color[1][3] = p.alpha[1][3] = HLE_TEXEL;
        p.test = m->alpha_test;
    } else {
        for (unsigned c = m->cycle != CYCLE_2; c < 2; ++c) {
            combiner(h, m->rgb[c], c, false, p.color[c]);
            combiner(h, m->alpha[c], c, true, p.alpha[c]);
        }
        p.test = !m->alpha_test || (m->alpha_cvg && !m->cvg_alpha) ? 0 : m->alpha_dither ? 2 : r->blend & 0xff ? 1 : 0;  /* coverage: all of it */
        p.cut = !m->cvg_alpha ? 0 : p.blends ? 1 : 4;
        bool alpha = p.test || p.cut || !p.blend[0][1] || !p.blend[1][1];
        for (unsigned k = 0; k < 4; ++k) alpha |= p.color[1][k] == (HLE_COMBINED | HLE_ALPHA);
        if (!alpha) memset(p.alpha, HLE_ZERO, sizeof p.alpha);   /* nobody asks: fewer textures, and fewer pipelines */
        p.two = m->cycle == CYCLE_2 && (memcmp(p.color[1], whole, 4) || (alpha && memcmp(p.alpha[1], whole, 4)));
        if (m->cycle == CYCLE_2 && !p.two) {                     /* the second step only hands on the first */
            memcpy(p.color[1], p.color[0], 4);
            memcpy(p.alpha[1], p.alpha[0], 4);
            memset(p.color[0], HLE_ZERO, 4);
            memset(p.alpha[0], HLE_ZERO, 4);
        }
        const bool z = h->geometry & GEO_Z || r->mode[1] & 4;
        if (z) d.depth = (m->z_compare ? HLE_Z_TEST : 0) | (m->z_update ? HLE_Z_WRITE : 0) | (m->z_compare && m->z_mode == 3 ? HLE_Z_DECAL : 0);
        if (h->no_near || fabsf(h->view[5] - h->view[2]) > 1.0f / 64) d.depth |= HLE_Z_CLAMP;  /* or the near plane is not at 0 */
    }
    unsigned inputs = 0;                                         /* a bit for each that is used */
    for (unsigned c = 0; c < 2; ++c)
        for (unsigned k = 0; k < 4; ++k) inputs |= 1u << (p.color[c][k] & 15) | 1u << (p.alpha[c][k] & 15);
    if (inputs >> HLE_K4 & 1) p.k4 = (int16_t)(((r->convert[4] + 0x80) & 0x1ff) - 0x80);
    if (inputs >> HLE_K5 & 1) p.k5 = (int16_t)(((r->convert[5] + 0x100) & 0x1ff) - 0x100);
    if (h->lod) p.lod = HLE_LODS | (m->tex_lod ? HLE_LEVELS : 0) | (m->detail ? HLE_DETAIL : 0) | (m->sharpen ? HLE_SHARPEN : 0);
    const bool detail = p.lod & HLE_DETAIL && p.lod & HLE_LEVELS;
    p.second = tile < NO_TILE && (inputs >> HLE_TEXEL1 & 1 || p.lod & HLE_LEVELS);
    d.pipeline = pipeline_id(h, &p);
    const image *to = &h->image[d.image];
    const uint32_t right = least((float)((r->sxhi + 3) >> 2), (float)to->width), bottom = least((float)((r->syhi + 3) >> 2), (float)to->height);
    d.x = (uint32_t)r->sxlo >> 2;
    d.y = (uint32_t)r->sylo >> 2;
    d.width = right > d.x ? right - d.x : 0;
    d.height = bottom > d.y ? bottom - d.y : 0;
    h->now = d;

    const bool smooth = m->quad && !nearest;
    const unsigned chain = p.lod & HLE_LEVELS ? levels : 0;
    if (tile < NO_TILE && (p.lod || inputs & (1 << HLE_TEXEL | 1 << HLE_TEXEL1)))
        use_tile(h, tile, detail ? 0 : chain, smooth, &h->now.texture, &h->now.sampling, h->st);
    if (p.second) {
        float st[2][2];                                          /* the next tile; but both are the last level's if no pixel has its own */
        use_tile(h, tile + (chain || m->tex_lod ? detail : 1), chain, smooth, &h->now.texture1, &h->now.sampling1, st);
        for (unsigned i = 0; i < 2; ++i) h->now.st1[i] = st[i][0] / h->st[i][0], h->now.st1[2 + i] = st[i][1] - h->st[i][1] * h->now.st1[i];
    }
    if (p.lod) h->now.lod[0] = 1 / h->st[0][0], h->now.lod[1] = 1 / h->st[1][0], h->now.lod[2] = (float)levels, h->now.lod[3] = (float)r->prim_min_lod;

    h->prim_z = r->mode[1] & 4 ? (float)r->prim_z / 2147483648.0f : -1;
    rgba(h->same.prim, r->prim);
    rgba(h->same.env, r->env);
    rgba(h->same.fog, r->fog);
    unsigned others = 0;                                         /* which of the blender's own colours it takes */
    for (unsigned i = 0; i < 4; ++i) others |= 1u << p.blend[i / 2][i % 2 * 2];
    if (others & 4) for (unsigned i = 0; i < 3; ++i) h->same.fog[i] = (uint8_t)(r->blend >> (24 - 8 * i));
    if (others >> 2 == 3) unknown(h, 0xef000000);                /* shortcut: both, when a game has it */
    h->same.test = m->cycle == CYCLE_COPY ? 128 : r->blend & 0xff;
    h->same.lod = (uint8_t)r->prim_lod_frac;
}

/* -- primitives ---------------------------------------------------------------- */

/* Not a row too many: they are written into RDRAM, where something else may follow */
static void touch(image *m, uint32_t top, uint32_t bottom)
{
    if (bottom > m->height) bottom = m->height;
    if (top >= bottom) return;
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t *rows = i ? m->span : m->fresh;
        if (rows[0] >= rows[1]) rows[0] = top, rows[1] = bottom;
        if (top < rows[0]) rows[0] = top;
        if (bottom > rows[1]) rows[1] = bottom;
    }
}

static void drawn(hle *h, float top, float bottom, float pixels)
{
    ++h->primitives;
    h->lines += (uint32_t)(bottom - top) + 1;
    h->pixels += (uint32_t)pixels;
    touch(&h->image[h->now.image], (uint32_t)top, (uint32_t)ceilf(bottom));
}

/* The part of a triangle in front of the eye, on the image: its corners, up to 4 */
static unsigned in_front(const hle *h, const point *const p[3], float x[4], float y[4])
{
    const float near_plane = h->view[5] - h->view[2];            /* the depth there */
    unsigned count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        const float *a = p[i]->at, *b = p[(i + 1) % 3]->at;
        const float from = h->no_near ? a[3] - 0.5f : a[2] - a[3] * near_plane, to = h->no_near ? b[3] - 0.5f : b[2] - b[3] * near_plane;
        if (!(p[i]->out & OUT_NEAR)) x[count] = p[i]->x, y[count++] = p[i]->y;
        if (!(p[i]->out & OUT_NEAR) == !(p[(i + 1) % 3]->out & OUT_NEAR) || from == to) continue;
        const float part = from / (from - to), w = a[3] + part * (b[3] - a[3]);
        if (w > 0) x[count] = (a[0] + part * (b[0] - a[0])) / w, y[count++] = (a[1] + part * (b[1] - a[1])) / w;
    }
    return count;
}

/* A point as a corner of `now`; shaded: whose shade it gets. The microcode gives the RDP texture coordinates times 1/w, at
 * most a half; without perspective nothing divides them by that again. shortcut: right for corners equally far away */
static void place(const hle *h, hle_vertex *v, const point *p, const point *shaded, bool behind)
{
    *v = h->same;
    memcpy(v->at, p->at, sizeof v->at);
    if (h->prim_z >= 0) v->at[2] = h->prim_z * v->at[3];
    const float whole = h->modes.perspective ? 1 : 0.5f;
    v->st[0] = p->s * whole * h->st[0][0] + h->st[0][1];
    v->st[1] = p->t * whole * h->st[1][0] + h->st[1][1];
    if (h->geometry & GEO_SHADE) memcpy(v->shade, shaded->shade, 4);
    v->behind = behind ? 255 : 0;
}

static void triangle(hle *h, uint32_t corners)
{
    const point *const p[3] = {&h->point[corners >> 17 & 63], &h->point[corners >> 9 & 63], &h->point[corners >> 1 & 63]};
    const rdp *r = h->r;
    ++h->triangles;
    float x[4], y[4], left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY, turn = 0;
    const unsigned count = in_front(h, p, x, y);
    if (count < 3) return;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned next = (i + 1) % count;
        left = least(left, x[i]), right = most(right, x[i]), top = least(top, y[i]), bottom = most(bottom, y[i]);
        turn += (x[i] - x[0]) * (y[next] - y[0]) - (x[next] - x[0]) * (y[i] - y[0]);  /* twice its area, and which way round */
    }
    left = most(left, (float)r->sxlo / 4), top = most(top, (float)r->sylo / 4);
    right = least(right, (float)r->sxhi / 4), bottom = least(bottom, (float)r->syhi / 4);
    if (!(left < right && top < bottom) || turn == 0 || h->geometry & (turn > 0 ? GEO_CULL_BACK : GEO_CULL_FRONT)) return;
    const float pixels = least(fabsf(turn) / 2, (right - left) * (bottom - top));
    const bool behind = (p[0]->out | p[1]->out | p[2]->out) & OUT_NEAR;
    prepare(h, h->tile, h->levels, false);
    drawn(h, top, bottom, pixels);
    hle_vertex *v = append(h, 3);
    for (unsigned i = 0; i < 3; ++i) place(h, v + i, p[i], p[h->geometry & GEO_SMOOTH ? i : 0], behind);
}

/* L3DEX2's: a strip 1.5 pixels wide, and half a pixel more for each of `width`; across or down, whichever way it goes less */
static void strip(hle *h, uint32_t ends, uint32_t width)
{
    const point *const p[2] = {&h->point[ends >> 17 & 63], &h->point[ends >> 9 & 63]};
    if (p[0]->out & p[1]->out) return;
    const float *a = p[0]->at, *b = p[1]->at, half = 0.75f + (float)width / 4;
    const float across = fabsf(b[0] * a[3] - a[0] * b[3]), down = fabsf(b[1] * a[3] - a[1] * b[3]);  /* on the image, times both w */
    const unsigned wide = across > down;                         /* where it gets its width */
    prepare(h, h->tile, h->levels, false);
    const bool behind = (p[0]->out | p[1]->out) & OUT_NEAR;
    const float top = most(least(p[0]->y, p[1]->y) - half, (float)h->now.y);
    const float bottom = least(most(p[0]->y, p[1]->y) + half, (float)(h->now.y + h->now.height));
    if (behind) touch(&h->image[h->now.image], h->now.y, h->now.y + h->now.height);
    else if (top < bottom) drawn(h, top, bottom, least(most(across, down) / (a[3] * b[3]), 1023) * half * 2);
    hle_vertex *v = append(h, 6);
    for (unsigned i = 0; i < 6; ++i) {
        const unsigned end = (i + 1) / 3 % 2;
        place(h, v + i, p[end], p[h->geometry & GEO_SMOOTH ? end : 0], behind);
        v[i].at[wide] += (i % 2 ? half : -half) * v[i].at[3];
    }
}

/* A parallelogram of `now`, by three corners: left top, right top, left bottom; st at its left, top, right and bottom, in
 * 32nds of a texel. flipped: s goes down. */
static void quad(hle *h, const float at[3][2], const float st[4], bool flipped)
{
    const rdp *r = h->r;
    const float wide[2] = {at[1][0] - at[0][0], at[1][1] - at[0][1]}, high[2] = {at[2][0] - at[0][0], at[2][1] - at[0][1]};
    float low[2], top[2];                                        /* the box around it */
    for (unsigned i = 0; i < 2; ++i) {
        low[i] = most(at[0][i] + least(wide[i], 0) + least(high[i], 0), (float)(i ? r->sylo : r->sxlo) / 4);
        top[i] = least(at[0][i] + most(wide[i], 0) + most(high[i], 0), (float)(i ? r->syhi : r->sxhi) / 4);
    }
    if (!(low[0] < top[0] && low[1] < top[1])) return;
    drawn(h, low[1], top[1], least(fabsf(wide[0] * high[1] - wide[1] * high[0]), (top[0] - low[0]) * (top[1] - low[1])));
    hle_vertex *v = append(h, 6);
    for (unsigned i = 0; i < 6; ++i, ++v) {
        const unsigned x = i % 2, y = (i + 1) / 3 % 2;           /* left top, right top, left bottom; right bottom... */
        *v = h->same;
        for (unsigned k = 0; k < 2; ++k) v->at[k] = at[0][k] + (float)x * wide[k] + (float)y * high[k];
        v->at[2] = h->prim_z >= 0 ? h->prim_z : 0;
        v->at[3] = 1;
        v->st[0] = st[(flipped ? y : x) * 2] * h->st[0][0] + h->st[0][1];
        v->st[1] = st[(flipped ? x : y) * 2 + 1] * h->st[1][0] + h->st[1][1];
    }
}

/* Fill mode: a colour; or the depth image, which games clear as if it were a picture */
static void fill(hle *h, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    const rdp *r = h->r;
    x0 = x0 > r->sxlo >> 2 ? x0 : r->sxlo >> 2;
    y0 = y0 > r->sylo >> 2 ? y0 : r->sylo >> 2;
    x1 = x1 < (r->sxhi + 3) >> 2 ? x1 : (r->sxhi + 3) >> 2;
    y1 = y1 < (r->syhi + 3) >> 2 ? y1 : (r->syhi + 3) >> 2;
    if (x0 >= x1 || y0 >= y1) return;
    hle_draw d = {.kind = HLE_FILL_COLOR, .x = (uint32_t)x0, .y = (uint32_t)y0, .width = (uint32_t)(x1 - x0), .height = (uint32_t)(y1 - y0)};
    if (r->color_addr == r->z_addr) {
        const uint32_t v = r->fill >> 2 & 0x3fff, e = v >> 11;   /* 14 bits of an 18-bit depth: z_decompress in rdp.c */
        d.kind = HLE_FILL_DEPTH;
        d.first = ((v & 0x7ff) << (e < 6 ? 6 - e : 0)) + 0x40000 - (0x40000 >> e);
        unsigned i = 0;                                          /* any image of its size: they share it */
        for (unsigned k = 1; k < HLE_IMAGES; ++k)
            if (h->image[k].width == r->color_width && (h->image[i].width != r->color_width || h->image[k].used > h->image[i].used)) i = k;
        d.image = i;
        if (h->image[i].width != r->color_width) return;         /* none yet: a new one starts clear */
    } else {
        uint8_t c[4];
        rgba(c, r->fill);
        if (r->color_size == 2)                                  /* shortcut: the first of its two pixels, when they differ */
            for (unsigned i = 0; i < 3; ++i) c[i] = (uint8_t)((r->fill >> (27 - 5 * i) & 31) * 33 >> 2);
        d.image = image_id(h);
        d.first = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | 0xff000000u;
    }
    if (h->draws == DRAWS) flush(h);
    h->draw[h->draws++] = d;
    h->split = true;
    ++h->primitives;
    if (d.kind == HLE_FILL_COLOR) touch(&h->image[d.image], d.y, d.y + d.height);
    h->rcp += ((uint64_t)(d.width * d.height) << r->color_size >> 4) + 12 * d.height;
}

/* Rectangle commands: w the first two words; the texture's coordinates and steps, or 0: all of its first texel */
static void rectangle(hle *h, const uint32_t w[2], uint32_t st, uint32_t steps)
{
    const unsigned cycle = h->r->mode[0] >> 20 & 3;
    float at[4] = {(float)(w[1] >> 12 & 0xfff) / 4, (float)(w[1] & 0xfff) / 4, (float)(w[0] >> 12 & 0xfff) / 4, (float)(w[0] & 0xfff) / 4};
    if (cycle >= CYCLE_COPY) at[2] = floorf(at[2]) + 1, at[3] = floorf(at[3]) + 1;  /* the last ones too */
    if (cycle == CYCLE_FILL) {
        fill(h, (int32_t)at[0], (int32_t)at[1], (int32_t)at[2], (int32_t)at[3]);
        return;
    }
    const bool flipped = w[0] >> 24 == 0xe5;
    float ds = (float)((int32_t)steps >> 16) / 32, dt = (float)(int16_t)steps / 32;  /* 32nds of a texel */
    if (cycle == CYCLE_COPY) ds /= 4;                            /* four pixels a cycle */
    const bool same = fabsf(ds) == 32 && fabsf(dt) == 32;        /* a texel a pixel: no filter blurs it at any resolution */
    float s = (float)((int32_t)st >> 16), t = (float)(int16_t)st;
    rdp_tile *tile = &h->r->tile[w[1] >> 24 & 7];
    const rdp_tile was = *tile;
    if (cycle == CYCLE_COPY) {                                   /* it knows no last texel: Tonic Trouble says a quarter of the size */
        const int32_t right = (int32_t)(s + ds * (at[2] - at[0])) / 32 * 4 - 4, bottom = (int32_t)(t + dt * (at[3] - at[1])) / 32 * 4 - 4;
        if (!tile->mask_s && !flipped && right > tile->shi && right < 4096) tile->shi = right, h->old = true;
        if (!tile->mask_t && !flipped && bottom > tile->thi && bottom < 4096) tile->thi = bottom, h->old = true;
    }
    prepare(h, w[1] >> 24 & 7, 0, same);
    if (tile->shi != was.shi || tile->thi != was.thi) *tile = was, h->old = true;
    if (h->now.sampling & HLE_SMOOTH) s -= ds / 2, t -= dt / 2;  /* the RDP samples at a pixel's corner */
    const float across = at[2] - at[0], down = at[3] - at[1];
    quad(h, (const float[3][2]){{at[0], at[1]}, {at[2], at[1]}, {at[0], at[3]}},
         (float[4]){s, t, s + ds * (flipped ? down : across), t + dt * (flipped ? across : down)}, flipped);
}

/* S2DEX2's backgrounds, a picture of any size in RDRAM: uObjBg, or uObjScaleBg */
static void background(hle *h, uint32_t a, bool scaled)
{
    const rdp *r = h->r;
    const uint8_t *bg = ram(h, a, 40);
    if (!bg) return;
    const unsigned size = bg[23] & 3, height = be16(bg + 10) >> 2, given = be16(bg + 2) >> 2;
    const uint32_t row = given << size >> 1 & ~7u, width = row * 2 >> size;  /* whole words of TMEM: Worms Armageddon gives one texel more */
    const uint8_t *from = ram(h, address(h, be32(bg + 16)), row * height);
    if (from) take_back(h, address(h, be32(bg + 16)), address(h, be32(bg + 16)) + row * height);
    const bool tlut = r->mode[0] >> 15 & 1;
    if (!from || !width || width > 1024 || height - 1 > 1023 || size == 3 || row > (tlut ? 0x800 : 0x1000)) {
        unknown(h, 0x09000000 | size);                           /* shortcut: 32 bits a texel, larger ones, when a game has them */
        return;
    }
    prepare(h, NO_TILE, 0, false);
    const float du = scaled ? (float)be16(bg + 28) / 1024 : 1, dv = scaled ? (float)be16(bg + 30) / 1024 : 1;
    const bool smooth = h->modes.quad && (du != 1 || dv != 1);
    const rdp_tile t = {.fmt = bg[22] & 7, .size = size, .palette = be16(bg + 24) & 15};
    uint64_t key = ~(uint64_t)(t.fmt | size << 3 | t.palette << 5 | (uint32_t)tlut << 9 | (uint32_t)h->modes.tlut_ia << 10 | (uint64_t)width << 11 | (uint64_t)height << 25);
    h->work += width * height / 64;
    key = hashed(hashed(0, (const uint8_t *)&key, sizeof key), from, row * height);
    if (tlut) key = hashed_tlut(key, r, size, t.palette);
    bool fresh;
    h->now.texture = texture_id(h, key, &fresh);
    if (fresh) {
        memcpy(h->scratch.tmem + 0x800, r->tmem + 0x800, 0x800);
        for (unsigned y = 0; y < height; ++y) {
            memcpy(h->scratch.tmem, from + y * row, row);
            rdp_texture(&h->scratch, &t, tlut, h->modes.tlut_ia, width, 1, h->rgba + y * width * 4);
        }
        h->card->texture(h->card, h->now.texture, 0, 1, h->rgba, width, height);
    }
    h->now.sampling = smooth ? HLE_SMOOTH : 0;                   /* it starts again after its end */
    h->st[0][0] = 1 / (float)width, h->st[1][0] = 1 / (float)height, h->st[0][1] = h->st[1][1] = 0;
    const float x = s16(bg + 4) / 4, y = s16(bg + 12) / 4;
    float across = (float)be16(bg + 6) / 4, down = (float)be16(bg + 14) / 4;
    if (scaled) across = least(across, (float)(given - 1) / du), down = least(down, (float)(height - 1) / dv);  /* its last ones only for the filter */
    float u = (float)be16(bg) / 32, v = (float)be16(bg + 8) / 32;
    if (smooth) u += (1 - du) / 2, v += (1 - dv) / 2;
    const bool turned = be16(bg + 26) & 1;
    quad(h, (const float[3][2]){{x, y}, {x + across, y}, {x, y + down}},
         (float[4]){turned ? u + du * across : u, v, turned ? u : u + du * across, v + dv * down}, false);
    h->old = true;                                               /* `now` has this texture, which no register says */
}

/* Whether something is still to be loaded, by one of S2DEX2's status words; which then says it is there */
static bool missing(hle *h, uint32_t which, uint32_t flag, uint32_t mask)
{
    uint32_t *status = &h->status[which / 4 % 4];
    if ((*status & mask) == flag) return false;
    *status = (*status & ~mask) | (flag & mask);
    return true;
}

/* Its uObjTxtr: a texture or a palette for TMEM. The kind is the RDP's command: LOAD_BLOCK, LOAD_TILE or LOAD_TLUT */
static void load_object(hle *h, uint32_t a)
{
    const uint8_t *p = ram(h, a, 24);
    if (!p || !missing(h, be16(p + 14), be32(p + 16), be32(p + 20))) return;
    const uint32_t kind = p[3], size = be16(p + 10), line = kind == 0x34 ? (size + 1) >> 2 & 0x1ff : 0;
    if (kind != 0x30 && kind != 0x33 && kind != 0x34) {
        unknown(h, 0x05000000 | kind);
        return;
    }
    const uint32_t commands[3][2] = {{0xfd100000 | (size & 0xfff), address(h, be32(p + 4))},
                                     {(kind == 0x30 ? 0xf5000000 : 0xf5100000) | line << 9 | (be16(p + 8) & 0x1ff), 0x07000000},
                                     {0xc0000000 | kind << 24, 0x07000000 | (size & 0x3ff) << 14 | (be16(p + 12) & 0xfff)}};
    for (unsigned i = 0; i < 3; ++i) set(h, commands[i]);
}

static void load_object_matrix(hle *h, uint32_t at, uint32_t a)
{
    const uint8_t *p = ram(h, a, 24);
    if (!p || (at != 0 && at != 2)) return;                      /* 8: F3DEX2's viewport, which it has not */
    if (!at) for (unsigned i = 0; i < 4; ++i) h->turn[i] = (float)(int32_t)be32(p + i * 4) / 65536;
    p += at ? 0 : 16;
    for (unsigned i = 0; i < 2; ++i) h->move[i] = s16(p + i * 2) / 4, h->base[i] = (float)be16(p + 4 + i * 2) / 1024;
}

/* Its uObjSprite: a tile of TMEM, drawn where it says; moved and scaled by the matrix; or turned by it too */
enum { PLAIN, MOVED, TURNED };
enum { OBJ_BILERP = 8, OBJ_SHRINK_1 = 0x10, OBJ_SHRINK_2 = 0x20, OBJ_WIDEN = 0x40 };
static void sprite(hle *h, uint32_t a, int how)
{
    const uint8_t *p = ram(h, a, 24);
    if (!p) return;
    const uint32_t size[2] = {be16(p + 4), be16(p + 12)};        /* in 32nds of a texel */
    const uint32_t tile[2][2] = {{0xf5000000 | (p[20] & 7u) << 21 | (p[21] & 3u) << 19 | (be16(p + 16) & 0x1ff) << 9 | (be16(p + 18) & 0x1ff),
                                  (p[22] & 15u) << 20 | 0x80200},
                                 {0xf2000000, (((size[0] >> 3) - 4) & 0xfff) << 12 | (((size[1] >> 3) - 4) & 0xfff)}};
    for (unsigned i = 0; i < 2; ++i) set(h, tile[i]);
    const float turn[4] = {how == PLAIN ? 1 : how == MOVED ? 1 / h->base[0] : h->turn[0], how == TURNED ? h->turn[1] : 0,
                           how == TURNED ? h->turn[2] : 0, how == PLAIN ? 1 : how == MOVED ? 1 / h->base[1] : h->turn[3]};
    const float scale[2] = {(float)be16(p + 2) / 1024, (float)be16(p + 10) / 1024};  /* texels for each of its pixels */
    const float step[2] = {scale[0] / turn[0], scale[1] / turn[3]};
    prepare(h, 0, 0, step[0] == 1 && step[1] == 1);              /* a texel a pixel: no filter blurs it at any resolution */
    if (h->edges & OBJ_WIDEN) unknown(h, 0x0b000000 | h->edges);  /* shortcut: 3/8 of a texel wider, when a game has it */
    const float cut = h->edges & OBJ_SHRINK_2 ? 32 : h->edges & OBJ_SHRINK_1 ? 16 : 0;  /* all round */
    float at[2][2], st[4];
    for (unsigned i = 0; i < 2; ++i) {
        const float first = cut, last = (float)size[i] - cut, from = s16(p + i * 8) / 4;
        at[0][i] = from + first / 32 / scale[i];
        at[1][i] = from + last / 32 / scale[i];
        const bool back = p[23] >> (i * 4) & 1;
        /* Where the RDP finds texel 0: with BILERP in the middle of its first pixel, else at its corner */
        const float half = !(h->now.sampling & HLE_SMOOTH) ? 0 : h->edges & OBJ_BILERP ? 16 : how == TURNED ? 0 : (back ? -16 : 16) * step[i];
        st[i] = (back ? (float)size[i] - first : first) - half;
        st[2 + i] = (back ? (float)size[i] - last : last) - half;
    }
    float corner[3][2];
    for (unsigned k = 0; k < 3; ++k)
        for (unsigned i = 0; i < 2; ++i)
            corner[k][i] = turn[i * 2] * at[k == 1][0] + turn[i * 2 + 1] * at[k == 2][1] + (how == PLAIN ? 0 : h->move[i]);
    quad(h, corner, st, false);
}

/* -- matrices, lights and vertices ---------------------------------------------- */

static matrix multiply(const matrix *a, const matrix *b)
{
    matrix m;
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 4; ++j)
            m.at[i][j] = a->at[i][0] * b->at[0][j] + a->at[i][1] * b->at[1][j] + a->at[i][2] * b->at[2][j] + a->at[i][3] * b->at[3][j];
    return m;
}

/* 16.16, all the wholes first */
static matrix matrix_at(const uint8_t *p)
{
    matrix m;
    for (unsigned i = 0; i < 16; ++i) m.at[i / 4][i % 4] = (float)(int32_t)(be16(p + i * 2) << 16 | be16(p + 32 + i * 2)) / 65536;
    return m;
}

static void renew_mvp(hle *h)
{
    if (h->mvp_old) h->mvp = multiply(&h->model[h->deep], &h->projection);
    h->mvp_old = false;
}

static void load_matrix(hle *h, uint32_t flags, uint32_t a)
{
    const uint8_t *p = ram(h, a, 64);
    if (!p) return;
    const matrix m = matrix_at(p);
    h->mvp_old = true;
    if (flags & 4) {
        h->projection = flags & 2 ? m : multiply(&m, &h->projection);
        return;
    }
    if (!(flags & 1) && h->deep + 1 < MATRICES) {
        h->model[h->deep + 1] = h->model[h->deep];
        ++h->deep;
    }
    h->model[h->deep] = flags & 2 ? m : multiply(&m, &h->model[h->deep]);
    h->lights_old = true;
}

/* Two neighbours of the finished matrix written over: their wholes (at 0-31), or their fractions (32-63) */
static void insert(hle *h, uint32_t at, uint32_t v)
{
    renew_mvp(h);
    for (unsigned i = 0; i < 2; ++i, v <<= 16) {
        const unsigned k = (at / 2 + i) % 32;
        float *to = &h->mvp.at[k % 16 / 4][k % 4];
        uint32_t f = fabsf(*to) < 32768 ? (uint32_t)(int32_t)(*to * 65536) : 0;
        f = k < 16 ? (v & 0xffff0000u) | (f & 0xffff) : (f & 0xffff0000u) | v >> 16;
        *to = (float)(int32_t)f / 65536;
    }
}

static float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void turn_lights(hle *h)
{
    const matrix *m = &h->model[h->deep];
    for (unsigned k = 0; k < 2 + h->lights; ++k) {
        light *l = &h->light[k];
        for (unsigned i = 0; i < 3; ++i) l->at[i] = dot(m->at[i], l->from);
        const float length = dot(l->at, l->at), to_1 = length > 0 ? 1 / sqrtf(length) : 0;
        for (unsigned i = 0; i < 3; ++i) l->at[i] *= to_1;
    }
    h->lights_old = false;
}

static void lit(const hle *h, const float normal[3], uint8_t to[4])
{
    const light *everywhere = &h->light[2 + h->lights];
    float c[3] = {everywhere->color[0], everywhere->color[1], everywhere->color[2]};
    for (unsigned k = 0; k < h->lights; ++k) {
        const light *l = &h->light[2 + k];
        const float bright = dot(normal, l->at);
        if (bright > 0) for (unsigned i = 0; i < 3; ++i) c[i] += bright * l->color[i];
    }
    for (unsigned i = 0; i < 3; ++i) to[i] = (uint8_t)least(c[i], 255);
}

/* A texture coordinate made of a normal: 0 to 1024 texels, as it looks away from or towards a direction */
static float generated(const hle *h, float towards)
{
    if (!(h->geometry & GEO_TEXGEN_LINEAR)) return 0x4000 + towards * 0x4000;
    return acosf(least(most(-towards, -1), 1)) * (0x8000 / 3.14159265f);
}

static void load_points(hle *h, uint32_t a, unsigned first, unsigned count)
{
    const uint8_t *v = ram(h, a, count * 16);
    if (!v) return;
    renew_mvp(h);
    if (h->geometry & GEO_LIGHTING && h->lights_old) turn_lights(h);
    h->counts.vertices += count;
    const matrix *m = &h->mvp;
    for (; count; --count, ++first, v += 16) {
        point *p = &h->point[first % POINTS];
        const float x = s16(v), y = s16(v + 2), z = s16(v + 4);
        float c[4];
        for (unsigned i = 0; i < 4; ++i) c[i] = x * m->at[0][i] + y * m->at[1][i] + z * m->at[2][i] + m->at[3][i];
        const float w = c[3];
        p->out = (uint8_t)((c[0] < -w) | (c[0] > w) << 1 | (c[1] < -w) << 2 | (c[1] > w) << 3 | ((c[2] < -w && !h->no_near) || w <= 0) << 4 | (c[2] > w) << 5);
        for (unsigned i = 0; i < 3; ++i) p->at[i] = c[i] * h->view[i] + w * h->view[3 + i];
        p->at[3] = w;
        if (!(p->out & OUT_NEAR)) p->x = p->at[0] / w, p->y = p->at[1] / w;
        float s = s16(v + 8), t = s16(v + 10);
        memcpy(p->shade, v + 12, 4);
        if (h->geometry & GEO_LIGHTING) {
            const float normal[3] = {(float)(int8_t)v[12] / 128, (float)(int8_t)v[13] / 128, (float)(int8_t)v[14] / 128};
            lit(h, normal, p->shade);
            if (h->geometry & GEO_TEXGEN) s = generated(h, dot(normal, h->light[0].at)), t = generated(h, dot(normal, h->light[1].at));
        }
        p->s = s * h->scale[0];
        p->t = t * h->scale[1];
        if (h->geometry & GEO_FOG) p->shade[3] = p->out & OUT_NEAR ? 0 : (uint8_t)least(most(c[2] / w * h->fog[0] + h->fog[1], 0), 255);
    }
}

/* -- the other commands ----------------------------------------------------------- */

static void move_word(hle *h, uint32_t at, uint32_t v)
{
    const uint32_t offset = at & 0xffff;
    switch (at >> 16 & 0xff) {
    case 0x00: insert(h, offset, v); break;
    case 0x02:                                                   /* the lights' number */
        h->lights = v / 24 < LIGHTS - 3 ? v / 24 : LIGHTS - 3;
        h->lights_old = true;
        break;
    case 0x04: case 0x0c: case 0x0e: break;                      /* clipping, a whole matrix (it comes itself), 1/w: only the RSP's own */
    case 0x06: h->segment[offset / 4 % 16] = v & 0xffffff; break;
    case 0x08:
        if (h->ucode == S2DEX2) h->status[offset / 4 % 4] = v;
        else h->fog[0] = (float)((int32_t)v >> 16), h->fog[1] = (float)(int16_t)v;
        break;
    case 0x0a:                                                   /* a light's colour; its second copy is for the RSP */
        if (offset % 24 < 4) for (unsigned i = 0; i < 3; ++i) h->light[2 + offset / 24 % (LIGHTS - 2)].color[i] = (float)(v >> (24 - 8 * i) & 0xff);
        break;
    default: unknown(h, 0xdb000000 | at);
    }
}

static void move_memory(hle *h, uint32_t at, uint32_t a)
{
    const uint8_t *p = ram(h, a, 64);
    if (!p) return;
    const uint32_t offset = (at >> 8 & 0xff) * 8;
    switch (at & 0xff) {
    case 8:                                                      /* the viewport */
        for (unsigned i = 0; i < 6; ++i) h->view[i] = s16(p + i / 3 * 8 + i % 3 * 2) / (i % 3 == 2 ? 1024 : i == 1 ? -4 : 4);
        break;
    case 10:                                                     /* a light, or a direction for `generated` */
        if (offset / 24 >= LIGHTS) break;
        for (unsigned i = 0; i < 3; ++i) h->light[offset / 24].color[i] = p[i], h->light[offset / 24].from[i] = (int8_t)p[8 + i];
        h->lights_old = true;
        break;
    case 14: h->mvp = matrix_at(p), h->mvp_old = false; break;
    default: unknown(h, 0xdc000000 | at);
    }
}

static void modify_point(hle *h, uint32_t which, uint32_t v)
{
    point *p = &h->point[(which & 0xffff) / 2 % POINTS];
    const float high = (float)((int32_t)v >> 16), low = (float)(int16_t)v;
    switch (which >> 16 & 0xff) {
    case 0x10: rgba(p->shade, v); break;
    case 0x14: p->s = high, p->t = low; break;
    case 0x18: p->x = high / 4, p->y = low / 4, p->at[0] = p->x * p->at[3], p->at[1] = p->y * p->at[3]; break;
    case 0x1c: p->at[2] = (float)(int32_t)v / (1024 * 65536.0f) * p->at[3]; break;
    default: unknown(h, 0x02000000 | which);
    }
}

/* Whether a list's vertices from one to another are all on one side of the view */
static bool unseen(const hle *h, uint32_t first, uint32_t last)
{
    unsigned out = first <= last ? 63 : 0;
    for (; first <= last && first < POINTS; ++first) out &= h->point[first].out;
    return out;
}

static bool nearer(const hle *h, unsigned i, uint32_t z)
{
    const point *p = &h->point[i % POINTS];
    if (h->by_w) return p->at[3] < (float)(int32_t)z;
    return p->out & OUT_NEAR || p->at[2] / p->at[3] * (1024 * 65536.0f) < (float)(int32_t)z;
}

/* By its name, as "RSP Gfx ucode F3DEX.NoN   fifo 2.08  Yoshitaka Yasumoto 1999 Nintendo." Those with
 * .NoN or .Rej do not cut off what is before the view; the latter leaves out what reaches far beyond its edges, which here
 * is cut off as always. */
static int ucode_at(hle *h, uint32_t data)
{
    enum { TITLE = 14, NAME = 12, KIND = 5, LONG = TITLE + NAME + KIND + 2 };
    const uint8_t *p = ram(h, data & 0xffffff, 0x800);
    for (unsigned i = 0; p && i < 0x800 - LONG; ++i) {
        if (p[i] != 'R' || memcmp(p + i, "RSP Gfx ucode ", TITLE)) continue;
        const char *name = (const char *)p + i + TITLE, *kind = name + NAME;
        if (!memcmp(kind - 1, "fifo", 4)) --kind;                /* "F3DEX.NoN'/fifo 2.05", Jeremy McGrath Supercross 2000 */
        if ((memcmp(kind, "fifo ", KIND) && memcmp(kind, "xbus ", KIND)) || memcmp(kind + KIND, "2.", 2)) return UNKNOWN;
        if (!memcmp(name, "S2DEX ", 6)) {
            memset(h->status, 0, sizeof h->status);
            h->edges = 0;
            h->turn[0] = h->turn[3] = h->base[0] = h->base[1] = 1;
            h->turn[1] = h->turn[2] = h->move[0] = h->move[1] = 0;
            return S2DEX2;
        }
        h->by_w = !memcmp(name, "F3DZEX", 6);
        if (!h->by_w && memcmp(name, "F3DEX ", 6) && memcmp(name, "F3DEX.", 6) && memcmp(name, "F3DLX.", 6) && memcmp(name, "F3DFLX.", 7) &&
            memcmp(name, "L3DEX ", 6)) return UNKNOWN;
        const char *end = memchr(name, '.', NAME - 4);
        h->no_near = end && (!memcmp(end, ".NoN", 4) || !memcmp(end, ".Rej", 4));
        return *name == 'L' ? L3DEX2 : F3DEX2;
    }
    return UNKNOWN;
}

static void other_modes(hle *h, uint32_t high, uint32_t low)
{
    h->mode[0] = high | 0xef000000, h->mode[1] = low;
    set(h, h->mode);
}

static void change_mode(hle *h, unsigned which, uint32_t w0, uint32_t w1)
{
    const unsigned bits = (w0 & 31) + 1, at = 32 - (w0 >> 8 & 31) - bits;
    const uint32_t mask = at < 32 ? (uint32_t)((1ull << bits) - 1) << at : 0;
    h->mode[which] = (h->mode[which] & ~mask) | (w1 & mask);
    other_modes(h, h->mode[0], h->mode[1]);
}

static void run_list(hle *h, uint32_t pc, uint32_t end)
{
    struct { uint32_t pc, left; } back[LISTS];
    unsigned deep = 0;
    uint32_t left = 0;                                           /* commands until this list ends by itself; 0: it does not */
    for (; h->work < MOST_WORK; ++h->work, ++h->commands) {
        const uint8_t *at = ram(h, pc, 16);
        if (!at || pc >= end) return;
        uint32_t w[2] = {be32(at), be32(at + 4)};
        unsigned c = w[0] >> 24;
        pc += 8;
        if (h->ucode == S2DEX2 && (c < 0x10 || c == 0xda || c == 0xdc)) c |= 0x100;
        if (h->ucode == PLAIN_RDP) c |= 0xc0;
        bool ends = left == 1;
        left -= left > 0;
        switch (c) {
        case 0x00: case 0x100: case 0xe0: case 0xe6: case 0xe7: case 0xe8: h->rcp += c < 0xe1 ? 0 : 36; break;  /* nothing; the RDP's waits */
        case 0x01: load_points(h, address(h, w[1]), (w[0] >> 1 & 127) - (w[0] >> 12 & 255), w[0] >> 12 & 255); break;
        case 0x02: modify_point(h, w[0], w[1]); break;
        case 0x03: ends = unseen(h, (w[0] & 0xffff) / 2, (w[1] & 0xffff) / 2); break;
        case 0x04: if (nearer(h, (w[0] & 0xfff) / 2, w[1])) pc = address(h, h->half); break;
        case 0x05: triangle(h, w[0]); break;
        case 0x06: case 0x07: triangle(h, w[0]), triangle(h, w[1]); break;
        case 0x101: sprite(h, address(h, w[1]), PLAIN); break;
        case 0x102: sprite(h, address(h, w[1]), TURNED); break;
        case 0x1da: sprite(h, address(h, w[1]), MOVED); break;
        case 0x08: strip(h, w[0], w[0] & 0xff); break;
        case 0x105: case 0x106: case 0x107: case 0x108:          /* a texture; and its sprite */
            load_object(h, address(h, w[1]));
            if (c != 0x105) sprite(h, address(h, w[1]) + 24, c == 0x106 ? TURNED : c == 0x107 ? PLAIN : MOVED);
            break;
        case 0x109: case 0x10a: background(h, address(h, w[1]), c == 0x109); break;
        case 0x10b: h->edges = w[1]; break;
        case 0x1dc: load_object_matrix(h, w[0] & 0xffff, address(h, w[1])); break;
        case 0xd5:                                               /* the matrices anew; or so many commands of another list (Cruis'n Exotica) */
            if (!(w[0] & 0xffff)) { h->mvp_old = true; break; }
            if (deep == LISTS) return;
            if (!ends) back[deep].pc = pc, back[deep++].left = left;
            pc = address(h, w[1]);
            left = w[0] & 0xffff;
            ends = false;
            break;
        case 0xd7:
            h->scale[0] = (float)(w[1] >> 16) / 65536, h->scale[1] = (float)(w[1] & 0xffff) / 65536;
            h->tile = w[0] >> 8 & 7;
            h->levels = w[0] >> 11 & 7;
            break;
        case 0xd8:
            h->deep = w[1] / 64 < h->deep ? h->deep - w[1] / 64 : 0;
            h->mvp_old = h->lights_old = true;
            break;
        case 0xd9: {
            const uint32_t was = h->geometry;
            h->geometry = (was & w[0]) | w[1];
            h->old |= (was ^ h->geometry) & GEO_Z;
            break;
        }
        case 0xda: load_matrix(h, w[0], address(h, w[1])); break;
        case 0xdb: move_word(h, w[0], w[1]); break;
        case 0xdc: move_memory(h, w[0], address(h, w[1])); break;
        case 0xdd:
            h->ucode = ucode_at(h, address(h, h->half));
            if (!h->ucode) {
                unknown(h, w[0]);
                return;
            }
            break;
        case 0x104: {                                            /* a list that loads something, if it is not there; the rest is in 0xe4 */
            const bool load = missing(h, h->rect[0] >> 16 & 0xff, h->rect[1], w[1]);
            w[1] = w[0] << 16 | (h->rect[0] & 0xffff);
            h->rect[0] = 0;
            if (!load) break;
        }   /* fallthrough */
        case 0xde:
            if (!(w[0] >> 16 & 255) && !ends) {
                if (deep == LISTS) return;
                back[deep].pc = pc, back[deep++].left = left;
            }
            pc = address(h, w[1]);
            left = 0;
            ends = false;
            break;
        case 0xdf: ends = true; break;
        case 0xe1: h->half = w[1]; break;
        case 0xe2: case 0xe3: change_mode(h, c == 0xe2, w[0], w[1]); break;
        case 0xef: other_modes(h, w[0], w[1]); break;
        case 0xe4: case 0xe5:                                    /* the rest comes in 0xe1 and 0xf1; or, for the RDP itself, at once */
            if (h->ucode == PLAIN_RDP) rectangle(h, w, be32(at + 8), be32(at + 12)), pc += 8;
            else h->rect[0] = w[0], h->rect[1] = w[1];
            break;
        case 0xf1: if (h->rect[0]) rectangle(h, h->rect, h->half, w[1]), h->rect[0] = 0; break;
        case 0xf6: rectangle(h, w, 0, 0); break;
        case 0xe9: h->sync = pc - 8; break;
        case 0xfd: case 0xfe: case 0xff: w[1] = address(h, w[1]);  /* fallthrough */
        case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xf0: case 0xf2: case 0xf3: case 0xf4: case 0xf5:
        case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc:
            set(h, w);
            break;
        default:
            unknown(h, w[0]);
            if (h->ucode == PLAIN_RDP && c < 0xd0) pc += 24 + (c & 4 ? 64 : 0) + (c & 2 ? 64 : 0) + (c & 1 ? 16 : 0);  /* shortcut: its triangles */
        }
        if (ends) {
            if (!deep) return;
            pc = back[--deep].pc;
            left = back[deep].left;
        }
    }
}

/* -- the machine's side ------------------------------------------------------------- */

static void begin(hle *h, int ucode)
{
    N64 *n = h->n;
    rdp_flush(n);                                                /* what the RDP itself still has to draw goes by the registers before */
    h->ucode = ucode;
    if (h->beside) h->own = n->rdp;
    h->r = h->beside ? &h->own : &n->rdp;
    memset(h->segment, 0, sizeof h->segment);
    memset(&h->same, 0, sizeof h->same);
    h->geometry = h->deep = h->lights = h->tile = h->levels = h->half = h->rect[0] = 0;
    h->mode[0] = 0x080cff, h->mode[1] = 0;                       /* as each microcode's data has them; the RDP gets them with the first change */
    h->mvp_old = h->lights_old = h->old = true;
    h->sync = 0;
    h->primitives = h->triangles = h->commands = h->work = 0;
    h->rcp = 0;
    ++h->time;
}

/* All is drawn; rsp: how long the RSP would have taken before it */
static void end(hle *h, uint64_t rsp)
{
    N64 *n = h->n;
    count_time(h);
    flush(h);
    claim(h);
    ++h->counts.tasks;
    h->counts.commands += h->commands;
    h->counts.triangles += h->triangles;
    h->counts.drawn += h->primitives;
    if (h->beside || !h->sync) return;
    const uint64_t rdp = (h->rcp + 12ull * h->primitives) * 3;
    if (rdp_stand(n, h->sync)) {
        h->held = rdp;
        return;
    }
    n->rdp.busy = n->cpu.cycles * 2 + (rdp > rsp * 2 ? rdp : rsp * 2);
    n64_rdp_sync(n);
}

void hle_go_on(N64 *n)
{
    n->rdp.busy = (n->rdp.busy > n->cpu.cycles * 2 ? n->rdp.busy : n->cpu.cycles * 2) + n->hle->held;
    n->hle->held = 0;
}

void hle_start(N64 *n)
{
    hle *h = n->hle;
    const uint8_t *task = n->sp_mem + 0xfc0;                     /* libultra's OSTask: type, flags; +18 the microcode's data, +30 the list */
    if (n->rsp.pc || be32(task) != 1 || be32(task + 4) & 1) return;  /* flags & 1: goes on after a yield */
    const int ucode = ucode_at(h, be32(task + 0x18));
    if (!ucode) return;
    begin(h, ucode);
    run_list(h, be32(task + 0x30) & 0xffffff, N64_RDRAM);
    /* About as long as the RSP would take, so that the game goes on as fast; fitted to 1,322 tasks of Kirby 64: 8,000 cycles
     * off on average, of 158,000. shortcut: other games' tasks may be further off */
    const uint64_t rsp = 150ull * h->commands + 7ull * h->triangles + 210ull * h->primitives + 1000;
    if (!h->beside) n->hle_due = n->cpu.cycles + rsp;
    end(h, rsp);
}

bool hle_list(N64 *n, uint32_t from, uint32_t to)
{
    hle *h = n->hle;
    begin(h, PLAIN_RDP);
    run_list(h, from, to);
    end(h, 0);
    return !h->beside;
}

bool hle_show(N64 *n, const scan *c, int start, unsigned height)
{
    hle *h = n->hle;
    h->shown = true;
    if (!c->lines) return h->card->show(h->card, 0, NULL), !h->beside;
    const uint32_t origin = (uint32_t)c->from.line, size = c->from.size;
    /* The image it starts in; of several the one used last, but of those in use together the one that starts last: rows are a guess */
    unsigned id = HLE_IMAGES;
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        const image *m = &h->image[i], *best = &h->image[id % HLE_IMAGES];
        if (!m->width || m->size != size || origin < m->addr || origin >= m->addr + m->width * m->rows * size) continue;
        if ((uint32_t)c->from.step % (m->width * size)) continue;  /* another screen's */
        if (id == HLE_IMAGES || m->used > best->used + 8 || (m->used + 8 >= best->used && m->addr > best->addr)) id = i;
    }
    if (id == HLE_IMAGES) return h->shown = false;
    look(h, id);
    const image *m = &h->image[id];
    const uint32_t pixel = (origin - m->addr) / size;
    float x = (float)(pixel % m->width), y = (float)(pixel / m->width);
    if (x > (float)(m->width / 2)) x -= (float)m->width, ++y;    /* a little before a row, not far into the one above */
    const float across = (float)m->width * 1024, down = (float)m->height * 1024;
    const float rows = (float)c->from.step / (float)size / (float)m->width;  /* of the image, a row of the VI's */
    h->tall = (uint32_t)(least(y + (float)(c->ys + c->lines * c->yadd) * rows / 1024, 575)) + 1;
    h->card->show(h->card, id, &(hle_view){
        {(x * 1024 + (float)((c->first - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)c->ys * rows) / down,
         (x * 1024 + (float)((c->last - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)(c->ys + c->lines * c->yadd) * rows) / down},
        {(float)c->first / WIDTH, (float)start / (float)height, (float)c->last / WIDTH, (float)(start + c->lines) / (float)height},
        size == 2 ? 248 / 255.0f : 1, c->from.control >> 3 & 1});    /* the VI shows 5 bits as 8 with three zeros */
    return !h->beside;
}

void hle_picture(N64 *n)
{
    if (!n->hle->shown) n->hle->card->picture(n->hle->card, n->picture, n->width, n->height);
}

bool hle_open(N64 *n, hle_card *card, bool beside)
{
    if (n->hle) {
        n->hle->card->close(n->hle->card);
        free(n->hle);
        n->hle = NULL;
        n->hle_due = 0;
    }
    if (!card) return true;
    n->hle = calloc(1, sizeof *n->hle);
    if (!n->hle) return card->close(card), false;
    n->hle->n = n;
    n->hle->card = card;
    n->hle->beside = beside;
    return true;
}

hle_counts hle_counted(const N64 *n) { return n->hle ? n->hle->counts : (hle_counts){0}; }
