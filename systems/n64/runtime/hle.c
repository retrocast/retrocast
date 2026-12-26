/* Fast graphics (hle.h): display lists for Fast3D, F3DEX, F3DEX2 and their kin, read as
 * those microcodes read them; the commands are as the N64 SDK's manuals describe
 * them (n64brew.dev), the arithmetic as the microcodes' results show it. What is
 * the RDP's own, its registers, TMEM, modes, texels and times, is rdp.c's.
 * A list is the game's data: any address, count or number in it may be wrong. */
#include "hle.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "n64.h"
#include "rdp_job.h"
#include "vi_job.h"

enum { UNKNOWN, F3DEX2, L3DEX2, S2DEX2, PLAIN_RDP,
       F3DEX, F3DEX_095, FAST3D, WAVE, GOLDENEYE, S2DEX, L3DEX, FAST3D_H };       /* from F3DEX on: the older command layout */
enum { GEO_Z = 1, GEO_SHADE = 4, GEO_GLOW = 0x80, GEO_CULL_FRONT = 0x200, GEO_CULL_BACK = 0x400, GEO_FOG = 0x10000, GEO_LIGHTING = 0x20000,
       GEO_TEXGEN = 0x40000, GEO_TEXGEN_LINEAR = 0x80000, GEO_SMOOTH = 0x200000 };
enum { OUT_NEAR = 16 };             /* of a point's `out`: left 1, right 2, below 4, above 8, before 16 and behind 32 the view */
enum { PLANES = 6 };                /* that a triangle is cut by: see `outside` */
enum { POINTS = 128 /* F3DLP.Rej has 80 */, LISTS = 18, MATRICES = 32, LIGHTS = 10 };
enum { MOST_WORK = 1 << 18 };       /* of a task, in commands: a list may never end */
enum { PAGE = 4096, PAGE_WRITTEN = PAGE / 16 * 2 };     /* a page written once, as the CPU counts */
enum { UNIT = 64, UNITS = N64_RDRAM / UNIT };   /* an image starts at a multiple */
enum { VERTICES = 3 << 13, DRAWS = 2048, TEXELS = 1 << 20, BUCKETS = 1024 };   /* TEXELS: a tile's most */
enum { DEPTH = HLE_IMAGES };
enum { NO_TILE = 8, IMAGE_PAGES = 640 * 576 * 4 / PAGE + 1 };
static const uint8_t opaque[4] = {0, 4, 0, 3};                   /* a blender's step: all of the pixel, nothing of the image */

typedef struct matrix { int32_t at[4][4]; } matrix;             /* of row vectors; 16.16, as the RSP reckons */
typedef struct light { float color[2][3], at[3]; int16_t from[3]; } light;  /* color: for a load's second, fourth... vertex; for the others. at: the direction in the model's space, 1 long */

typedef struct point {
    int32_t clip[4];                /* in 16.16; what is seen is from -w to w, the last */
    float at[4];                    /* as hle_vertex's */
    float x, y;                     /* on the image, in pixels; not behind the eye */
    float s, t;                     /* in 32nds of a texel */
    uint8_t shade[4], out, cut;     /* cut: a bit for each of PLANES it is outside of */
} point;

typedef struct image {
    uint32_t addr, width, size, height;     /* size: a pixel's bytes */
    uint32_t rows, columns, used;           /* as far down and to the right as the scissor lets */
    uint32_t span[2], fresh[2];             /* the rows drawn to: ever, and since the last `claim` */
    hle_draw cleared;                       /* its last fill, as one of a depth image, till something is drawn on it; or no width */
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
    bool no_near, rejects, by_w;    /* what is before the view is drawn too; no triangle is cut, but left out; 0x04 goes by w (F3DZEX) */
    unsigned stack;                 /* bytes for matrices, by the task */
    bool upright;                   /* SETA's: the viewport's height is negative, where others turn it round themselves */
    bool shines;                    /* F3DFLX, F-Zero X's own: how far a normal is along the second direction makes alpha, by a table */
    uint8_t shine[256];
    bool glows;                     /* Turok 2's: with GEO_GLOW, lights by how near they are are added to the vertices' colours: */
    uint8_t glow[8][16];            /* in the view's space x, y, z; RGBA; how far they reach, or none; and how strong a step nearer makes them */
    uint32_t segment[16], geometry, half, rect[2];
    uint32_t mode[2];               /* its own copy of the RDP's modes, of which 0xe2 and 0xe3 change a part */
    matrix model[MATRICES], projection, mvp;
    unsigned deep;                  /* the matrix of `model` in use */
    bool mvp_old, lights_old;       /* to be made again */
    float view[6];                  /* the viewport: scales, then its middle */
    int32_t reach;                  /* triangles are cut off so many times as far from the middle as the view's edges */
    uint32_t per_w;                 /* each w times this many 65536ths, before the RSP divides by it */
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
    struct sheet { const uint8_t *from; uint32_t row, bytes, height; uint64_t key; } sheet;  /* the last picture that `bitmap` read: a task may draw hundreds of parts of it */

    /* the task's time */
    uint32_t sync;                  /* where its SYNC_FULL is; 0: it has none */
    uint64_t held;                  /* what a frozen RDP still has to do for it, in half cycles */
    uint32_t primitives, triangles, loaded, commands, lines, pixels;  /* loaded: vertices */
    uint32_t work;                  /* commands, and what takes longer than one */
    uint64_t rcp;

    bool shown;
    enum { NONE, AHEAD, SEEN } ahead;   /* the card has the picture from before the last task, shown or not */
    uint32_t ahead_at;              /* and its address */
    uint32_t time;                  /* counts what `used` is compared with */
    image image[HLE_IMAGES + 1];    /* and DEPTH: the depth image, if the card can read its own */
    unsigned depth_of;              /* the image it was drawn with */
    uint32_t aside;                 /* the RDP's colour image starts so many pixels to the right in the one `image_id` gave */
    uint8_t owner[UNITS];           /* of each unit of RDRAM: the image drawn there that it has not got, + 1 */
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

/* A draw without vertices */
static void send(hle *h, const hle_draw *d)
{
    if (h->draws == DRAWS) flush(h);
    h->draw[h->draws++] = *d;
    h->split = true;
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

/* How often a page was written to */
static uint32_t writes(const hle *h, uint32_t page) { return h->n->cpu.written[page] & ~VR4300_AWAY; }

/* What was written into an image's RDRAM since the last look, by the CPU, a DMA or the RDP itself, is drawn over it. Of a
 * page only what changed; but all of one that was written line by line: a clear, or a picture like the last. */
static void look(hle *h, unsigned id)
{
    image *m = &h->image[id];
    const uint32_t first = m->addr / PAGE, row = m->width * m->size;
    const uint32_t size = m->height * row, fits = m->addr < N64_RDRAM ? N64_RDRAM - m->addr : 0;
    const uint32_t end = m->addr + (size < fits ? size : fits);
    if (h->beside || !m->size || end <= m->addr || (end - 1) / PAGE - first >= IMAGE_PAGES) return;
    bool any = false;
    for (uint32_t page = first; page * PAGE < end; ++page) any |= writes(h, page) != m->seen[page - first];
    if (!any) return;
    flush(h);
    any = false;
    uint8_t *to = h->rgba;
    memset(to, 0, m->width * m->height * 4);
    for (uint32_t at = m->addr; at < end; ) {
        const uint32_t page = at / PAGE, next = (page + 1) * PAGE < end ? (page + 1) * PAGE : end;
        const uint32_t times = writes(h, page) - m->seen[page - first];
        const uint8_t *now = h->n->rdram;
        const bool all = times >= PAGE_WRITTEN;
        if (times && (all || memcmp(now + at, h->ram + at, next - at))) {
            any = true;
            for (uint32_t a = at; a + m->size <= next; a += m->size) {
                if (!all && !memcmp(now + a, h->ram + a, m->size)) continue;
                uint8_t *pixel = to + (a - m->addr) / m->size * 4;
                const uint32_t v = be16(now + (a & ~1u));
                if (m->size == 4) memcpy(pixel, now + a, 3);
                else if (m->size == 1) memset(pixel, now[a], 3);
                else for (unsigned i = 0; i < 3; ++i) pixel[i] = (uint8_t)((v >> (11 - 5 * i) & 31) * 33 >> 2);
                pixel[3] = m->size == 1 || (m->size == 2 ? v & 1 : now[a + 3] >> 7) ? 255 : 128;
            }
            memcpy(h->ram + at, now + at, next - at);
        }
        m->seen[page - first] = writes(h, page);
        at = next;
    }
    if (!any) return;
    ++h->counts.painted;
    h->card->texture(h->card, HLE_TEXTURES, 0, 1, h->rgba, m->width, m->height);
    send(h, &(hle_draw){.kind = HLE_PAINT, .image = id, .width = m->width, .height = m->height});
    flush(h);
}

/* The end of an image's RDRAM, or of what it knows of it: a list may say more */
static uint32_t image_end(const image *m, uint32_t rows)
{
    const uint32_t end = m->addr + rows * m->width * m->size, known = (m->addr / PAGE + IMAGE_PAGES) * PAGE;
    return end < known ? end < N64_RDRAM ? end : N64_RDRAM : known < N64_RDRAM ? known : N64_RDRAM;
}

/* What this task drew is the images' now: RDRAM has not got it */
static void claim(hle *h)
{
    for (unsigned id = DEPTH + 1; id--; ) {                      /* where a colour is too, that is what counts */
        image *m = &h->image[id];
        const uint32_t row = m->width * m->size, used = m->columns < m->width ? m->columns * m->size : row;
        const uint32_t end = image_end(m, m->fresh[1]);
        const bool any = used && !h->beside && m->fresh[0] < m->fresh[1];
        for (uint32_t y = m->fresh[0]; any && y < m->fresh[1] && m->addr + y * row + used <= end; ++y) {
            const uint32_t first = (m->addr + y * row) / UNIT, last = (m->addr + y * row + used - 1) / UNIT;
            memset(h->owner + first, (int)id + 1, last - first + 1);
            for (uint32_t page = first * UNIT / PAGE; page <= last * UNIT / PAGE; ++page) h->n->cpu.written[page] |= VR4300_AWAY;
        }
        m->fresh[0] = m->fresh[1] = 0;
    }
}

/* Nothing in a page is an image's any more */
static void release(hle *h, uint32_t page, unsigned id)
{
    bool any = false;
    for (uint32_t unit = page * (PAGE / UNIT); unit < (page + 1) * (PAGE / UNIT); ++unit) {
        if (h->owner[unit] == id + 1) h->owner[unit] = 0;
        any |= h->owner[unit] != 0;
    }
    if (!any) h->n->cpu.written[page] &= ~VR4300_AWAY;
}

/* The depth image is another one, or the card has it no more */
static void forget_depth(hle *h)
{
    image *z = &h->image[DEPTH];
    for (uint32_t page = z->addr / PAGE; z->width && page * PAGE < image_end(z, z->span[1]); ++page) release(h, page, DEPTH);
    *z = (image){.addr = 0};
}

/* A depth from the card, in 24 bits, as the depth image keeps it: z_compress in rdp.c. shortcut: without its steepness, the last
 * 4 bits; if a game ever looks at that */
static uint32_t stored_depth(const uint8_t *p)
{
    const uint32_t z = (p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16) >> 6;
    unsigned e = 0;
    while (e < 7 && z >= 0x40000u - (0x20000u >> e)) ++e;
    return e << 13 | (z >> (e < 6 ? 6 - e : 0) & 0x7ff) << 2;
}

/* RDRAM gets what an image has for it */
static void deliver(hle *h, unsigned id)
{
    image *m = &h->image[id];
    uint8_t *rdram = h->n->rdram;
    const uint32_t row = m->width * m->size, first = m->addr + m->span[0] * row, end = image_end(m, m->span[1]);
    bool have = false;
    for (uint32_t page = first / PAGE; first < end && page * PAGE < end; ++page) {
        const uint32_t was = writes(h, page), last = (page + 1) * PAGE < end ? (page + 1) * PAGE : end;
        uint32_t to = 0;                                         /* as far as something was put there */
        for (uint32_t a = page * PAGE > first ? page * PAGE : first; a + m->size <= last; a += m->size) {
            if (h->owner[a / UNIT] != id + 1) continue;
            if (!have) {
                have = true;
                ++h->counts.reads;
                flush(h);
                if (id == DEPTH) h->card->depth(h->card, h->depth_of, h->rgba);
                else h->card->read(h->card, id, h->rgba);
                h->sheet.from = NULL;
            }
            const uint8_t *pixel = h->rgba + (a - m->addr) / m->size * 4, covered = pixel[3] >> 7;
            const uint32_t v = id == DEPTH ? stored_depth(pixel) : (uint32_t)(pixel[0] >> 3 << 11 | pixel[1] >> 3 << 6 | pixel[2] >> 3 << 1 | covered);
            if (m->size == 4) memcpy(rdram + a, pixel, 3), rdram[a + 3] = covered ? 0xe0 : 0;
            else if (m->size == 1) rdram[a] = pixel[0];
            else rdram[a] = (uint8_t)(v >> 8), rdram[a + 1] = (uint8_t)v;
            memcpy(h->ram + a, rdram + a, m->size);
            to = a + m->size;
        }
        if (to) vr4300_ram_written(&h->n->cpu, page * PAGE, to - page * PAGE);
        for (unsigned i = 0; to && i < HLE_IMAGES; ++i) {        /* nobody else wrote there */
            const uint32_t at = page - h->image[i].addr / PAGE;
            if (at < IMAGE_PAGES && h->image[i].seen[at] == was) h->image[i].seen[at] = writes(h, page);
        }
        release(h, page, id);
    }
}

/* Somebody is about to read or write there: if it is of an image, RDRAM has to have that first */
static void take_back(hle *h, uint32_t from, uint32_t end)
{
    bool any = false;
    for (unsigned id = 0; id <= DEPTH; ++id) any |= from < image_end(&h->image[id], h->image[id].span[1]) && end > h->image[id].addr;
    if (!any || h->beside) return;                               /* beside: the RDP drew it there */
    claim(h);
    for (uint32_t unit = from / UNIT; unit < UNITS && unit * UNIT < end; ++unit)
        if (h->owner[unit]) deliver(h, h->owner[unit] - 1u);
}

void hle_fetch(const N64 *n, uint32_t from, uint32_t end) { take_back(n->hle, from, end); }

/* How high a screen so wide can be: as a PAL one; or as the VI shows, and a bit more, as it need not start with the first row */
static uint32_t screen_rows(const uint32_t *vi, uint32_t width)
{
    const uint32_t lines = ((vi[VI_V_START] & 0x3ff) - (vi[VI_V_START] >> 16 & 0x3ff)) >> 1 & 0x1ff;
    const uint32_t rows = (lines * (vi[VI_Y_SCALE] & 0xfff) >> 10) * (vi[VI_WIDTH] & 0xfff) / width + 8;
    const uint32_t pal = width * 9 / 10, shown = rows < 576 ? rows : 576;
    return shown > pal ? shown : pal;
}

/* The RDP's colour image. Nothing says how high it is: at least 3 to 4 as a screen, or as far as is drawn; but no higher
 * than a screen can be, whatever the scissor says. */
static unsigned image_id(hle *h)
{
    const rdp *r = h->r;
    const uint32_t width = r->color_width, least_rows = width * 3 / 4, most_rows = width < 256 ? 1024 : screen_rows(h->n->vi, width);
    const uint32_t columns = (uint32_t)(r->sxhi + 3) >> 2;
    uint32_t rows = (uint32_t)(r->syhi + 3) >> 2;
    if (rows > most_rows) rows = most_rows;
    /* A part of a screen that this task draws, by an address in its first row: the right half of two (Super Bowling) */
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        image *m = &h->image[i];
        const uint32_t size = 1u << r->color_size >> 1, bytes = r->color_addr - m->addr;
        if (m->used != h->time || m->width != width || m->size != size || !bytes || bytes >= width * size || bytes % size) continue;
        if (bytes / size + columns > width || rows > m->height) continue;
        h->aside = bytes / size;
        if (rows > m->rows) m->rows = rows;
        if (h->aside + columns > m->columns) m->columns = h->aside + columns;
        return i;
    }
    h->aside = 0;
    unsigned id = 0;
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        image *m = &h->image[i];
        if (m->width == width && m->addr == r->color_addr && m->size == 1u << r->color_size >> 1) {
            if (rows > m->height) { id = i; break; }             /* higher than it seemed: a new one */
            if (rows > m->rows) m->rows = rows;
            if (columns > m->columns) m->columns = columns;
            if (m->used != h->time) look(h, i);
            return m->used = h->time, i;
        }
        if (m->used < h->image[id].used) id = i;
    }
    flush(h);
    image *m = &h->image[id];
    claim(h);
    if (id == h->depth_of) forget_depth(h);
    if (!h->beside) deliver(h, id);                              /* the one that it replaces: a game may load it still */
    *m = (image){.addr = r->color_addr, .width = width, .size = 1u << r->color_size >> 1, .height = rows > least_rows ? rows : least_rows, .rows = rows, .columns = columns, .used = h->time};
    h->card->image(h->card, id, width, m->height);
    for (unsigned i = 0; i < IMAGE_PAGES && m->addr / PAGE + i < N64_RDRAM / PAGE; ++i) m->seen[i] = writes(h, m->addr / PAGE + i) - PAGE_WRITTEN;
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

/* A tile's size in texels, and how it goes on after that, as a draw's `sampling`. Many say 1024 for "all there is": unless it is
 * EXACT, no more than twice what TMEM has, as some draw a little past its end, where it starts again (Knife Edge's letters); but
 * one that repeats goes on to (Super Smash Bros.' walls). */
enum { TRIANGLE = 1, SHARP = 2, EXACT = 4 };                     /* `prepare`'s: how */
static uint32_t extents(const hle *h, const rdp_tile *t, unsigned size[2])
{
    const uint32_t half = halves(h, t) || h->modes.tlut ? 0x800 : 0x1000, room = half - t->addr % half;
    const uint32_t most[2] = {room * 2 >> (t->size < 2 ? t->size : 2), t->line ? (room + t->line - 1) / t->line * 2 : 1};
    const uint32_t mask[2] = {t->mask_s, t->mask_t};
    bool clamp[2] = {t->clamp_s, t->clamp_t};
    size[0] = extent(t->clamp_s, t->mask_s, t->slo, t->shi);
    size[1] = extent(t->clamp_t, t->mask_t, t->tlo, t->thi);
    for (unsigned i = 0; i < 2; ++i) {
        if (size[i] <= most[i] || (h->what >> 8 & EXACT && clamp[i])) continue;
        clamp[i] &= !mask[i] || 1u << mask[i] > most[i];
        size[i] = clamp[i] || 1u << mask[i] > most[i] ? most[i] : 1u << mask[i];
    }
    return wrapping(clamp[0], t->mirror_s) | wrapping(clamp[1], t->mirror_t) << 2;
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
    if (1u << t->mask_s == width) of[0] = width;                 /* the first one's repeats are left out: here too */
    if (1u << t->mask_t == height) of[1] = height;
    h->work += of[0] * of[1] / 64;
    rdp_texture(h->r, t, h->modes.tlut, h->modes.tlut_ia, of[0], of[1], h->rgba);
    if (of[0] == width && of[1] == height) return;
    uint32_t *to = (uint32_t *)h->rgba + TEXELS;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) memcpy(to++, h->rgba + (y * of[1] / height * of[0] + x * of[0] / width) * 4, 4);
    memcpy(h->rgba, h->rgba + TEXELS * 4, width * height * 4);
}

/* A tile and so many more, each a level of it, as a texture; st: from a vertex's coordinates to the texture's, a scale and an offset
 * each. corner: it is sampled at the pixels' corners. */
static void use_tile(hle *h, unsigned tile, unsigned more, bool smooth, bool corner, uint32_t *texture, uint32_t *sampling, float st[2][2])
{
    const rdp_tile *t = &h->r->tile[tile & 7];
    unsigned of[2];
    const uint32_t goes_on = extents(h, t, of);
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
    *sampling = goes_on | (smooth ? HLE_SMOOTH : 0);
    /* the RDP's filter has texel 0 at 0, a card's at a half. Without one, a corner may lie just on a texel's edge: a little into it */
    const float half = smooth ? 0.5f : corner ? 1.0f / 64 : 0;
    st[0][0] = shifted(t->shift_s) / 32 / (float)of[0];
    st[0][1] = (half - (float)t->slo / 4) / (float)of[0];
    st[1][0] = shifted(t->shift_t) / 32 / (float)of[1];
    st[1][1] = (half - (float)t->tlo / 4) / (float)of[1];
}

/* -- the RDP's modes for the card --------------------------------------------- */

static void set(hle *h, const uint32_t w[2])
{
    const uint32_t cycles = rdp_set(h->n, h->r, w);
    h->rcp += cycles;
    h->work += cycles / 64;
    h->old = true;
}

/* What selector x of the combiner's step c takes as its input k: a, b, c or d. A chroma key's centre and scale (6) have K4's and K5's place */
static uint8_t input(hle *h, unsigned x, unsigned c, unsigned k, bool alpha)
{
    /* the textures: one step has only the first; the second of two finds them one place on, the first again as its second */
    const bool two = h->modes.cycle == CYCLE_2;
    const uint8_t texel = c && two ? HLE_TEXEL1 : HLE_TEXEL, texel1 = c ? HLE_TEXEL : HLE_TEXEL1, lod = h->lod ? HLE_LOD : HLE_ONE;
    const uint8_t inputs[8] = {HLE_COMBINED, texel, texel1, HLE_PRIM, HLE_SHADE, HLE_ENV, HLE_ONE, HLE_ZERO};
    if (alpha) return k != 2 || (x && x != 6) ? inputs[x] : x ? HLE_PRIM_LOD : lod;
    if (x < 6 || k == 3) return inputs[x];
    if (k == 2) {
        const uint8_t more[16] = {[6] = HLE_K5, HLE_COMBINED | HLE_ALPHA, texel | HLE_ALPHA, texel1 | HLE_ALPHA, HLE_PRIM | HLE_ALPHA,
                                  HLE_SHADE | HLE_ALPHA, HLE_ENV | HLE_ALPHA, lod, HLE_PRIM_LOD, HLE_K5};
        return x < 16 ? more[x] : HLE_ZERO;
    }
    if (x > 7) return HLE_ZERO;
    return k ? HLE_K4 : x == 7 ? HLE_NOISE : HLE_ONE;
}

static void combiner(hle *h, const uint8_t x[4], unsigned c, bool alpha, uint8_t to[4])
{
    for (unsigned k = 0; k < 4; ++k) to[k] = input(h, x[k], c, k, alpha);
    if (to[0] == to[1] || to[2] == HLE_ZERO) to[0] = to[1] = to[2] = HLE_ZERO;
}

/* Whether a pixel that is covered in part, on one that is there whole, stays so: the VI then mixes it with those around */
static bool soft(const modes *m) { return m->aa && (m->cvg_dest == 1 || (!m->cvg_dest && !m->force_blend)); }

/* The blender's steps, the image's part of them done by the card. Without FORCE_BL the last is for edges alone, where the
 * RDP's coverage says how much: only coverage made of alpha (cut) does it here, and not if there may be something behind
 * that is drawn later. */
static void blending(const modes *m, bool later, hle_pipeline *p)
{
    static const uint8_t over[4] = {0, 0, 1, 0};
    const bool copy = m->cycle == CYCLE_COPY;
    memcpy(p->blend[0], m->cycle == CYCLE_2 ? m->blend[0] : opaque, 4);
    memcpy(p->blend[1], copy ? opaque : m->force_blend ? m->blend[m->cycle == CYCLE_2] : m->cvg_alpha && soft(m) && !later ? over : opaque, 4);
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

/* A depth as the depth image keeps it, without its lowest bits: z_compress in rdp.c */
static float kept_depth(uint32_t z)
{
    unsigned lost = 6;
    while (lost && z >= 0x40000u - (0x800u << lost)) --lost;
    return (float)(z >> lost << lost) / 262144.0f;
}

/* The depth that a fill with `v` leaves: 14 bits of an 18-bit one: z_decompress in rdp.c */
static uint32_t filled_depth(uint32_t v)
{
    v = v >> 2 & 0x3fff;
    const uint32_t e = v >> 11;
    return ((v & 0x7ff) << (e < 6 ? 6 - e : 0)) + 0x40000 - (0x40000 >> e);
}

/* `now`, for a primitive with the registers as they are. levels: of its texture, but the first. how: TRIANGLE: of a microcode,
 * with its geometry mode; SHARP: a texel for each pixel, which no filter is to blur at any resolution; EXACT: `extents`. */
static void prepare(hle *h, unsigned tile, unsigned levels, unsigned how)
{
    const uint32_t what = tile | levels << 4 | how << 8;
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
    /* what has no depth of its own is at 0, before all else */
    const bool own_z = how & TRIANGLE && h->geometry & GEO_Z, prim_z = r->mode[1] & 4;
    bool center = false, scale = false;                          /* of a chroma key */
    blending(m, m->z_update && (own_z || prim_z), &p);
    if (m->cycle == CYCLE_COPY) {
        p.color[1][3] = p.alpha[1][3] = HLE_TEXEL;
        p.test = m->alpha_test;
    } else {
        for (unsigned c = m->cycle != CYCLE_2; c < 2; ++c) {
            combiner(h, m->rgb[c], c, false, p.color[c]);
            combiner(h, m->alpha[c], c, true, p.alpha[c]);
            center |= m->rgb[c][1] == 6, scale |= m->rgb[c][2] == 6;
        }
        p.bits = r->color_size != 2 ? 0 : m->rgb_dither != 3 ? 1 : 2;
        p.alpha_dither = m->a_dither != 3;
        p.test = !m->alpha_test || (m->alpha_cvg && !m->cvg_alpha) ? 0 : m->alpha_dither ? 2 : r->blend & 0xff ? 1 : 0;  /* coverage: all of it */
        p.cut = !m->cvg_alpha || !(m->aa || m->color_on_cvg) ? 0 : p.blends || !soft(m) ? 1 : 3;  /* the VI fills holes from the pixels around */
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
        const bool decal = m->z_compare && m->z_mode == 3;
        /* A decal keeps the depth of what it lies on: the card draws it nearer, and with that depth stored, one on it (a shadow on
         * a leaf) would win or lose by rounding. */
        d.depth = (m->z_compare ? HLE_Z_TEST : 0) | (m->z_update && !decal ? HLE_Z_WRITE : 0) | (decal ? HLE_Z_DECAL : 0);
        /* Its depth image may have been cleared as a picture, before it was named one: Ocarina of Time's Link on the pause screen */
        for (unsigned k = 0; d.depth && r->z_addr != r->color_addr && k < HLE_IMAGES; ++k) {
            image *z = &h->image[k];
            if (!z->cleared.width || z->addr != r->z_addr || z->width != h->image[d.image].width) continue;
            z->cleared.image = d.image;
            send(h, &z->cleared);
            z->cleared.width = z->fresh[0] = z->fresh[1] = 0;    /* RDRAM is to have the depths, not that picture */
        }
        if (h->no_near || fabsf(h->view[5] - h->view[2]) > 1.0f / 64) d.depth |= HLE_Z_CLAMP;  /* or the near plane is not at 0 */
    }
    unsigned inputs = 0;                                         /* a bit for each that is used */
    for (unsigned c = 0; c < 2; ++c)
        for (unsigned k = 0; k < 4; ++k) inputs |= 1u << (p.color[c][k] & 15) | 1u << (p.alpha[c][k] & 15);
    /* shortcut: a key's red for all three, and not K4 or K5 beside it; till a game has more (Taz Express: 255, NBA Live 2000: never set, 0) */
    if (inputs >> HLE_K4 & 1) p.k4 = (int16_t)(center ? r->key_center[0] : ((r->convert[4] + 0x80) & 0x1ff) - 0x80);
    if (inputs >> HLE_K5 & 1) p.k5 = (int16_t)(scale ? r->key_scale[0] : ((r->convert[5] + 0x100) & 0x1ff) - 0x100);
    if (h->lod) p.lod = HLE_LODS | (m->tex_lod ? HLE_LEVELS : 0) | (m->detail ? HLE_DETAIL : 0) | (m->sharpen ? HLE_SHARPEN : 0);
    const bool detail = p.lod & HLE_DETAIL && p.lod & HLE_LEVELS;
    p.second = tile < NO_TILE && (inputs >> HLE_TEXEL1 & 1 || p.lod & HLE_LEVELS);
    d.pipeline = pipeline_id(h, &p);
    const image *to = &h->image[d.image];
    const uint32_t right = (uint32_t)least((float)((r->sxhi + 3) >> 2), (float)to->width), bottom = (uint32_t)least((float)((r->syhi + 3) >> 2), (float)to->height);
    d.x = (uint32_t)r->sxlo >> 2;
    d.y = (uint32_t)r->sylo >> 2;
    d.width = right > d.x ? right - d.x : 0;
    d.x += h->aside;
    d.height = bottom > d.y ? bottom - d.y : 0;
    h->now = d;

    const bool smooth = m->quad && !(how & SHARP), corner = how & TRIANGLE || !(smooth || how & SHARP);
    const unsigned chain = p.lod & HLE_LEVELS ? levels : 0;
    if (tile < NO_TILE && (p.lod || inputs & (1 << HLE_TEXEL | 1 << HLE_TEXEL1)))
        use_tile(h, tile, detail ? 0 : chain, smooth, corner, &h->now.texture, &h->now.sampling, h->st);
    if (p.second) {
        float st[2][2];                                          /* the next tile; but both are the last level's if no pixel has its own */
        use_tile(h, tile + (chain || m->tex_lod ? detail : 1), chain, smooth, corner, &h->now.texture1, &h->now.sampling1, st);
        for (unsigned i = 0; i < 2; ++i) h->now.st1[i] = st[i][0] / h->st[i][0], h->now.st1[2 + i] = st[i][1] - h->st[i][1] * h->now.st1[i];
    }
    if (p.lod) h->now.lod[0] = 1 / h->st[0][0], h->now.lod[1] = 1 / h->st[1][0], h->now.lod[2] = (float)levels, h->now.lod[3] = (float)r->prim_min_lod;

    h->prim_z = prim_z ? kept_depth((uint32_t)r->prim_z >> 13) : own_z ? -1 : 0;  /* in Mahjong Master 7 is as near as 0, and so its letters stay */
    h->same.corner = corner ? 255 : 0;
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

/* The depth image has these rows of `now`'s. Ocarina of Time looks there for what is before a flame, and gives it a halo if nothing is.
 * shortcut: the last one alone, and none for a picture that starts within another; if a game reads those */
static void deepen(hle *h, uint32_t top, uint32_t bottom)
{
    image *z = &h->image[DEPTH];
    const image *m = &h->image[h->now.image];
    if (!h->card->depth || h->beside || h->aside || h->r->z_addr == h->r->color_addr) return;
    if (z->addr != h->r->z_addr || z->width != m->width || z->height != m->height) {
        forget_depth(h);
        *z = (image){.addr = h->r->z_addr, .width = m->width, .size = 2, .height = m->height};
    }
    h->depth_of = h->now.image;
    z->columns = m->columns;
    touch(z, top, bottom);
}

static void drawn(hle *h, float top, float bottom, float pixels)
{
    ++h->primitives;
    h->lines += (uint32_t)(bottom - top) + 1;
    h->pixels += (uint32_t)pixels;
    touch(&h->image[h->now.image], (uint32_t)top, (uint32_t)ceilf(bottom));
    if (h->now.depth & HLE_Z_WRITE) deepen(h, (uint32_t)top, (uint32_t)ceilf(bottom));
    h->image[h->now.image].cleared.width = 0;
}

static int32_t clamped(int64_t v) { return (int32_t)(v < INT32_MIN ? INT32_MIN : v > INT32_MAX ? INT32_MAX : v); }

/* How far a place in the view (`clip`) is beyond one of the planes that the microcode cuts by, in its order: front, back, and
 * `reach` times as far from the middle as the top, the right, the bottom and the left */
static int64_t outside(const hle *h, const int32_t clip[4], unsigned plane)
{
    const int64_t x = clip[0], y = clip[1], z = clip[2], w = clip[3], far = w * h->reach;
    switch (plane) {
    case 0: return h->rejects ? -z - far : h->no_near ? -w : -z - w;
    case 1: return z - (h->rejects ? far : w);
    case 2: return y - far;
    case 3: return x - far;
    case 4: return -y - far;
    default: return -x - far;
    }
}

/* What follows from a point's `clip` */
static void project(const hle *h, point *p)
{
    const int64_t x = p->clip[0], y = p->clip[1], z = p->clip[2], w = p->clip[3];
    p->out = (uint8_t)((x <= -w) | (x >= w) << 1 | (y <= -w) << 2 | (y >= w) << 3 | (h->no_near ? w <= 0 : z <= -w) << 4 | (z >= w) << 5);
    p->cut = 0;
    for (unsigned i = 0; p->out && i < PLANES; ++i) p->cut |= (uint8_t)((outside(h, p->clip, i) >= (i > 1 && !h->rejects)) << i);  /* cut on a side itself, it would be the same */
    p->at[3] = (float)w / 65536;
    for (unsigned i = 0; i < 3; ++i) p->at[i] = (float)p->clip[i] / 65536 * h->view[i] + p->at[3] * h->view[3 + i];
    if (w > 0) p->x = p->at[0] / p->at[3], p->y = p->at[1] / p->at[3];
}

static void fog(const hle *h, point *p)
{
    const float deep = (float)p->clip[2], w = (float)p->clip[3];
    const float depth = w > 0 ? deep / w : deep < 0 ? -32768 : 32767;  /* 1/w is at most 32768, and so it is behind the eye */
    p->shade[3] = (uint8_t)least(most(depth * h->fog[0] + h->fog[1], 0), 255);
}

/* Where the line from a point inside a plane to one outside goes through it */
static const point *between(const hle *h, const point *in, const point *out, unsigned plane, point *p)
{
    const double from = (double)outside(h, in->clip, plane), whole = (double)outside(h, out->clip, plane) - from;
    const int64_t part = from < 0 && whole > 0 ? (int64_t)(-from / whole * 65536) : 0, to = part < 1 ? 1 : part > 65535 ? 65535 : part;
    for (unsigned i = 0; i < 4; ++i) {
        p->clip[i] = (int32_t)((out->clip[i] * to + in->clip[i] * (65536 - to)) >> 16);
        p->shade[i] = (uint8_t)((out->shade[i] * to + in->shade[i] * (65536 - to)) >> 16);
    }
    p->s = floorf(in->s + (out->s - in->s) * (float)to / 65536);
    p->t = floorf(in->t + (out->t - in->t) * (float)to / 65536);
    project(h, p);
    if (h->geometry & GEO_FOG && h->ucode != F3DEX2 && h->ucode != L3DEX2) fog(h, p);  /* the later ones keep the mean: Mission Impossible's water */
    return p;
}

/* The part of a triangle inside all planes, as the microcode cuts it: the corners in p, new ones in `made`; how many */
static unsigned cut(const hle *h, const point *p[3 + PLANES], point made[2 * PLANES])
{
    unsigned count = 3, more = 0;
    for (unsigned plane = 0; plane < PLANES; ++plane) {
        const point *was[3 + PLANES];
        const unsigned had = count, bit = 1u << plane;
        memcpy(was, p, sizeof was);
        count = 0;
        for (unsigned i = 0; i < had; ++i) {
            const point *a = was[(i ? i : had) - 1], *b = was[i];
            const bool crosses = (a->cut ^ b->cut) & bit, stays = !(b->cut & bit);
            if (count + crosses + stays > 3 + PLANES || (crosses && more == 2 * PLANES)) return 0;  /* so thin that its corners are not in order */
            if (crosses) p[count++] = a->cut & bit ? between(h, b, a, plane, &made[more++]) : between(h, a, b, plane, &made[more++]);
            if (stays) p[count++] = b;
        }
    }
    return count;
}

/* 1/w in 16.16, as the RSP has it */
static uint32_t over_w(const hle *h, const point *p)
{
    const int64_t w = (int64_t)p->clip[3] * h->per_w >> 16;
    /* the older microcodes' stays below a power of two: Mace's letters were half as large. F3DEX2's does not (Taz Express) */
    const bool below = h->ucode != F3DEX2 && h->ucode != L3DEX2;
    return w < 3 ? INT32_MAX : (uint32_t)(((1ll << 32) - below) / w);
}

/* The RDP gets texture coordinates times their 1/w, over twice the triangle's largest, and divides them by the same again; but
 * without perspective they stay so. Then this is what 1/w is multiplied by for that, of which a small h->per_w leaves few bits
 * (Taz Express: 7/16, not a half), from the RSP's table of 512; else 0. */
static uint32_t nearest_of(const hle *h, const point *const p[], unsigned count)
{
    if (h->modes.perspective) return 0;
    uint32_t largest = 1;
    unsigned bits = 0;
    for (unsigned i = 0; i < count; ++i) if (over_w(h, p[i]) > largest) largest = over_w(h, p[i]);
    while (largest >> bits > 1023) ++bits;
    return INT32_MAX / (largest >> bits << bits);
}

/* A point as a corner of `now`; shaded: whose colour it gets, though its alpha (or fog) is its own; nearest: of its triangle */
static void place(const hle *h, hle_vertex *v, const point *p, const point *shaded, uint32_t nearest)
{
    *v = h->same;
    memcpy(v->at, p->at, sizeof v->at);
    if (h->prim_z >= 0) v->at[2] = h->prim_z * v->at[3];
    float part = 1;
    if (nearest && p->at[3] > 0) {
        part = (float)(over_w(h, p) * (uint64_t)nearest >> 16) / 65536;
        for (unsigned i = 0; i < 4; ++i) v->at[i] /= p->at[3];
    }
    v->at[0] += (float)h->aside * v->at[3];
    v->st[0] = p->s * part * h->st[0][0] + h->st[0][1];
    v->st[1] = p->t * part * h->st[1][0] + h->st[1][1];
    if (h->geometry & GEO_SHADE) memcpy(v->shade, shaded->shade, 3), v->shade[3] = p->shade[3];
}

static void triangle(hle *h, uint32_t corners)
{
    const point *const first = &h->point[corners >> 17 & 127], *p[3 + PLANES] = {first, &h->point[corners >> 9 & 127], &h->point[corners >> 1 & 127]};
    point made[2 * PLANES];
    ++h->triangles;
    const unsigned cuts = p[0]->cut | p[1]->cut | p[2]->cut;
    if (h->rejects ? cuts : p[0]->out & p[1]->out & p[2]->out) return;
    const unsigned count = cuts ? cut(h, p, made) : 3;
    if (count < 3) return;
    const rdp *r = h->r;
    float left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY, turn = 0;
    for (unsigned i = 0; i < count; ++i) {
        const point *const next = p[(i + 1) % count];
        left = least(left, p[i]->x), right = most(right, p[i]->x), top = least(top, p[i]->y), bottom = most(bottom, p[i]->y);
        turn += (p[i]->x - p[0]->x) * (next->y - p[0]->y) - (next->x - p[0]->x) * (p[i]->y - p[0]->y);  /* twice its area, and which way round */
    }
    left = most(left, (float)r->sxlo / 4), top = most(top, (float)r->sylo / 4);
    right = least(right, (float)r->sxhi / 4), bottom = least(bottom, (float)r->syhi / 4);
    if (!(left < right && top < bottom) || turn == 0 || h->geometry & (turn > 0 ? GEO_CULL_BACK : GEO_CULL_FRONT)) return;
    prepare(h, h->tile, h->levels, TRIANGLE);
    drawn(h, top, bottom, least(fabsf(turn) / 2, (right - left) * (bottom - top)));
    /* One that lies flat gets the depth that the depth image keeps: Nagano Winter Olympics hides a frame behind a strip that is
     * less than that nearer. shortcut: others stay exact, which would take a depth from each pixel */
    bool flat = h->prim_z < 0 && p[0]->at[2] >= 0 && p[0]->at[2] < p[0]->at[3];
    for (unsigned i = 1; i < count; ++i) flat &= p[i]->at[2] == p[0]->at[2] && p[i]->at[3] == p[0]->at[3];
    const float z = flat ? kept_depth((uint32_t)(p[0]->at[2] / p[0]->at[3] * 262144)) : 0;
    hle_vertex *v = append(h, (count - 2) * 3);
    for (unsigned i = 0; i + 2 < count; ++i) {                   /* a fan around its last corner */
        const point *const of[3] = {p[i], p[i + 1], p[count - 1]};
        const uint32_t nearest = nearest_of(h, of, 3);
        for (unsigned k = 0; k < 3; ++k) {
            place(h, v, of[k], h->geometry & GEO_SMOOTH ? of[k] : first, nearest);
            if (flat) v->at[2] = z * v->at[3];
            ++v;
        }
    }
}

/* L3DEX2's: a strip 1.5 pixels wide, and half a pixel more for each of `width`; across or down, whichever way it goes less */
static void strip(hle *h, uint32_t ends, uint32_t width)
{
    const point *const first = &h->point[ends >> 17 & 127], *p[2] = {first, &h->point[ends >> 9 & 127]};
    point made[PLANES];
    if (p[0]->out & p[1]->out) return;
    for (unsigned i = 0; i < PLANES; ++i) {
        const unsigned bit = 1u << i, far = p[1]->cut & bit ? 1 : 0;
        if (p[0]->cut & p[1]->cut & bit) return;
        if ((p[0]->cut | p[1]->cut) & bit) p[far] = between(h, p[!far], p[far], i, &made[i]);
    }
    const float *a = p[0]->at, *b = p[1]->at, half = 0.75f + (float)width / 4;
    const float across = fabsf(p[1]->x - p[0]->x), down = fabsf(p[1]->y - p[0]->y);
    if (!(a[3] > 0 && b[3] > 0)) return;
    const unsigned wide = across > down;                         /* where it gets its width */
    prepare(h, h->tile, h->levels, TRIANGLE);
    const float top = most(least(p[0]->y, p[1]->y) - half, (float)h->now.y);
    const float bottom = least(most(p[0]->y, p[1]->y) + half, (float)(h->now.y + h->now.height));
    if (!(top < bottom)) return;
    drawn(h, top, bottom, least(most(across, down), 1023) * half * 2);
    hle_vertex *v = append(h, 6);
    const uint32_t nearest = nearest_of(h, p, 2);
    for (unsigned i = 0; i < 6; ++i) {
        const point *const end = p[(i + 1) / 3 % 2];
        place(h, v + i, end, h->geometry & GEO_SMOOTH ? end : first, nearest);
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
        v->at[0] += (float)h->aside;
        v->at[2] = h->prim_z;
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
        d.kind = HLE_FILL_DEPTH;
        d.first = filled_depth(r->fill);
        if (h->image[DEPTH].addr == r->z_addr && h->image[DEPTH].width == r->color_width) touch(&h->image[DEPTH], d.y, d.y + d.height);
        /* The card has a depth buffer for each size of image; a new one starts clear. Here all have the same memory: Mario Tennis
         * clears 11 rows of 384 for figures of 64x64 */
        for (unsigned k = 0; k < HLE_IMAGES; ++k) {
            const image *m = &h->image[k];
            unsigned first = 0;
            while (h->image[first].width != m->width || h->image[first].height != m->height) ++first;
            if (first < k || !m->width) continue;
            hle_draw cleared = d;
            cleared.image = k;
            if (m->width != r->color_width) {
                if (x0 || x1 < (int32_t)r->color_width) continue;
                cleared.width = m->width;
                cleared.y = d.y * r->color_width / m->width;
                cleared.height = (d.y + d.height) * r->color_width / m->width - cleared.y;
            }
            send(h, &cleared);
        }
    }
    /* A picture too, if there is one: the depth image's address may be an old one (Ide Yosuke no Mahjong Juku's menus) */
    bool picture = r->color_addr != r->z_addr;
    for (unsigned k = 0; k < HLE_IMAGES && !picture; ++k) picture = h->image[k].width == r->color_width && h->image[k].addr == r->color_addr && h->image[k].size == 1u << r->color_size >> 1;
    if (picture) {
        d.kind = HLE_FILL_COLOR;
        uint8_t c[4];
        rgba(c, r->fill);
        if (r->color_size == 2) {                                /* shortcut: the first of its two pixels, when they differ */
            for (unsigned i = 0; i < 3; ++i) c[i] = (uint8_t)((r->fill >> (27 - 5 * i) & 31) * 33 >> 2);
            c[3] = (uint8_t)(r->fill >> 16 << 7);
        }
        d.image = image_id(h);
        d.x += h->aside;
        d.first = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (c[3] >> 7) * 0xff000000u;
        send(h, &d);
        image *m = &h->image[d.image];
        touch(m, d.y, d.y + d.height);
        m->cleared = d;
        m->cleared.kind = HLE_FILL_DEPTH;
        m->cleared.first = filled_depth(r->fill);
        if (r->color_addr == r->z_addr) m->cleared.width = 0;    /* that is done */
    }
    ++h->primitives;
    h->rcp += ((uint64_t)(d.width * d.height) << r->color_size >> 4) + 12 * d.height;
}

/* Of a tile that says it is far larger than TMEM only what a rectangle shows, from from[] to to[] in texels before the tile's shift:
 * Mario Tennis draws a part of the picture as 19x16 of 1024x206, and strips of it as the last of so many rows that TMEM kept only those */
static bool shorten(rdp_tile *t, const float from[2], const float to[2])
{
    if (extent(t->clamp_s, t->mask_s, t->slo, t->shi) * extent(t->clamp_t, t->mask_t, t->tlo, t->thi) <= 8192) return false;
    for (unsigned i = 0; i < 2; ++i) {
        bool *const clamp = i ? &t->clamp_t : &t->clamp_s;
        int32_t *const low = i ? &t->tlo : &t->slo, *const high = i ? &t->thi : &t->shi;
        const float shift = shifted(i ? t->shift_t : t->shift_s), first = from[i] * shift - (float)*low / 4;
        const int32_t size = (int32_t)extent(*clamp, i ? t->mask_t : t->mask_s, *low, *high);
        float last = to[i] * shift - (float)*low / 4 + 1;        /* one more, for the filter */
        if (!*clamp && (first < 0 || last > (float)size)) continue;     /* it does repeat */
        *clamp = true;
        *high = *low + (size - 1) * 4;
        if (i && !t->mask_t && first >= 3) {                     /* from an even row: odd ones have their words the other way round */
            const int32_t skip = (int32_t)least(first - 1, (float)(size - 1)) & ~1;
            t->addr = (t->addr + (uint32_t)skip * t->line) & 0xfff;
            *low += skip * 4;
            last -= (float)skip;
        }
        int32_t texels = 4;                                      /* few sizes, or there were many textures of one tile */
        while ((float)texels <= last) texels *= 2;
        if (*low + (texels - 1) * 4 < *high) *high = *low + (texels - 1) * 4;
    }
    return true;
}

/* One that shows a tile only where it has repeated some times (or is mirrored), where it does so first: the texture may be shorter
 * than the size it repeats with. Jikkyou J.League Perfect Striker's boxes have their lower edge 1016 rows down, mirrored at 512. */
static void first_time(float *s, float *step, float pixels, uint32_t mask, bool mirrored)
{
    const float size = (float)(32 << mask), times = floorf(*s / size);
    if (!times || times != floorf((*s + *step * (pixels - 1)) / size)) return;
    if (!mirrored || !((int)times & 1)) *s -= times * size;
    else if (!fmodf(*s, 32) && !fmodf(*step, 32)) *s = (times + 1) * size - 32 - *s, *step = -*step;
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
    if (at[0] >= at[2] || at[1] >= at[3]) return;                /* Bassmasters 2000's go from 1004 to 4 */
    const bool flipped = w[0] >> 24 == 0xe5;
    float ds = (float)((int32_t)steps >> 16) / 32, dt = (float)(int16_t)steps / 32;  /* 32nds of a texel */
    if (cycle == CYCLE_COPY) ds /= 4;                            /* four pixels a cycle */
    const bool parts = h->r->mode[0] >> 13 & 1 && (st & 0x1f001f || w[1] & 0x3003);  /* of texels, for the filter */
    const bool same = fabsf(ds) == 32 && fabsf(dt) == 32 && !parts;
    float s = (float)((int32_t)st >> 16), t = (float)(int16_t)st;
    rdp_tile *const tile = &h->r->tile[w[1] >> 24 & 7], *const next = &h->r->tile[((w[1] >> 24) + 1) & 7];
    const rdp_tile was[2] = {*tile, *next};
    if (cycle != CYCLE_2 && tile->mask_s && !tile->clamp_s && !tile->slo && !tile->shift_s) first_time(&s, &ds, at[2 + flipped] - at[flipped], tile->mask_s, tile->mirror_s);
    if (cycle != CYCLE_2 && tile->mask_t && !tile->clamp_t && !tile->tlo && !tile->shift_t) first_time(&t, &dt, at[3 - flipped] - at[1 - flipped], tile->mask_t, tile->mirror_t);
    const float ends[2] = {s + ds * (at[2 + flipped] - at[flipped]), t + dt * (at[3 - flipped] - at[1 - flipped])};
    bool other = false;                                          /* the tiles are not as the game set them */
    if (cycle == CYCLE_COPY && !flipped) {                       /* it knows no last texel: Tonic Trouble says a quarter of the size */
        const int32_t right = (int32_t)ends[0] / 32 * 4 - 4, bottom = (int32_t)ends[1] / 32 * 4 - 4;
        if (!tile->mask_s && right > tile->shi && right < 4096) tile->shi = right, other = true;
        if (!tile->mask_t && bottom > tile->thi && bottom < 4096) tile->thi = bottom, other = true;
    }
    const float first[2] = {least(s, ends[0]) / 32, least(t, ends[1]) / 32};
    const float last[2] = {(most(s, ends[0]) + fabsf(ds)) / 32, (most(t, ends[1]) + fabsf(dt)) / 32};  /* a pixel more: it may end inside one */
    other |= shorten(tile, first, last);
    other |= shorten(next, first, last);
    h->old |= other;
    prepare(h, w[1] >> 24 & 7, 0, (same ? SHARP : 0) | EXACT);
    if (other) *tile = was[0], *next = was[1], h->old = true;
    /* The RDP has them at a pixel's left and at its line's top; and with coverage for nothing, only draws pixels whose corner is in it */
    const float from[2] = {cycle == CYCLE_COPY ? floorf(at[0]) : at[0], floorf(at[1])};
    for (unsigned i = 0; i < 4; ++i) at[i] = cycle == CYCLE_COPY ? floorf(at[i]) : h->modes.aa ? at[i] : ceilf(at[i]);
    s += ds * (at[flipped] - from[flipped]), t += dt * (at[!flipped] - from[!flipped]);
    if (same) s = floorf(s / 32) * 32 + (ds < 0 ? 32 : 0), t = floorf(t / 32) * 32 + (dt < 0 ? 32 : 0);  /* in its middle */
    else if (h->now.sampling & HLE_SMOOTH) s -= ds / 2, t -= dt / 2;
    const float across = at[2] - at[0], down = at[3] - at[1];
    quad(h, (const float[3][2]){{at[0], at[1]}, {at[2], at[1]}, {at[0], at[3]}},
         (float[4]){s, t, s + ds * (flipped ? down : across), t + dt * (flipped ? across : down)}, flipped);
}

/* Sprite2D and S2DEX can both draw straight from RDRAM. The caller
 * checks that a row fits in TMEM and the whole image in rgba. */
static bool bitmap(hle *h, const uint8_t *from, unsigned row, unsigned width, unsigned height, rdp_tile t,
                   bool tlut, const uint8_t *colors, bool sharp, bool turned)
{
    const rdp *r = h->r;
    const unsigned size = t.size;
    prepare(h, NO_TILE, 0, sharp ? SHARP : 0);
    const bool smooth = h->modes.quad && !sharp;

    uint64_t key = ~(uint64_t)(t.fmt | size << 3 | t.palette << 5 | (uint32_t)tlut << 9 | (uint32_t)h->modes.tlut_ia << 10 | (uint64_t)width << 11 | (uint64_t)height << 25);
    const unsigned bytes = ((width << size) + 1) / 2;
    if (h->sheet.from != from || h->sheet.row != row || h->sheet.bytes != bytes || h->sheet.height != height) {
        uint64_t all = 0;
        if (row == bytes) all = hashed(all, from, row * height);
        else for (unsigned y = 0; y < height; ++y) all = hashed(all, from + y * row, bytes);
        h->work += width * height / 64;
        h->sheet = (struct sheet){from, row, bytes, height, all};
    }
    key = hashed(hashed(0, (const uint8_t *)&key, sizeof key), (const uint8_t *)&h->sheet.key, sizeof h->sheet.key);
    if (colors) key = hashed(key, colors, size ? 512 : 32);
    else if (tlut) key = hashed_tlut(key, r, size, t.palette);
    bool fresh;
    h->now.texture = texture_id(h, key, &fresh);
    if (fresh) {
        if (colors) {
            /* rdp_texture samples the first bank of the palette. */
            for (unsigned i = 0; i < (size ? 256u : 16u); ++i) memcpy(h->scratch.tmem + 0x800 + i * 8, colors + i * 2, 2);
        } else memcpy(h->scratch.tmem + 0x800, r->tmem + 0x800, 0x800);
        for (unsigned y = 0; y < height; ++y) {
            memcpy(h->scratch.tmem, from + y * row, bytes);
            rdp_texture(&h->scratch, &t, tlut, h->modes.tlut_ia, width, 1, h->rgba + y * width * 4);
        }
        h->card->texture(h->card, h->now.texture, 0, 1, h->rgba, width, height);
    }
    h->now.sampling = smooth ? HLE_SMOOTH : 0;                   /* it starts again after its end */
    const float inside = h->same.corner ? 1.0f / 64 : 0;         /* as in use_tile */
    h->st[0][0] = 1 / (float)width, h->st[1][0] = 1 / (float)height;
    h->st[0][1] = (turned ? -inside : inside) / (float)width, h->st[1][1] = inside / (float)height;
    return smooth;
}

/* Sprite2D's base, scale and draw commands. A sprite can show just
 * part of a wider image and supply its own RGBA16 palette. */
static void sprite2d(hle *h, uint32_t a, const uint8_t *scale)
{
    const uint8_t *p = ram(h, a, 24);
    if (!p) return;
    const unsigned stride = be16(p + 8), width = be16(p + 10), height = be16(p + 12);
    const unsigned size = p[15] & 3, row = (stride << size) >> 1;
    const bool tlut = (p[14] & 7) == 2 && size < 2;              /* others name one too: WCW Nitro, Midway's Greatest Arcade Hits */
    const uint8_t *colors = tlut ? ram(h, address(h, be32(p + 4)), size ? 512 : 32) : NULL;
    if (!stride || !width || width > 1024 || !height || height > 1024 || size == 3 ||
        !row || (!size && (stride & 1)) || (tlut && !colors)) {
        unknown(h, 0x09000018);
        return;
    }
    /* The offsets are in source pixels. Start at the byte holding the
     * first one, keeping a leading nibble for a 4-bit image at odd X. */
    const unsigned skip = !size && (p[17] & 1);
    const unsigned span = width + skip;
    if (span > 1024) return;
    const uint64_t start = address(h, be32(p)) + (uint64_t)be16(p + 18) * row + ((be16(p + 16) << size) >> 1);
    const unsigned bytes = (height - 1) * row + ((span << size) + 1) / 2;
    if (start >= N64_RDRAM) return;
    const uint8_t *from = ram(h, (uint32_t)start, bytes);
    const float du = (float)be16(scale + 4) / 1024, dv = (float)be16(scale + 6) / 1024;
    if (!from || !du || !dv) return;
    take_back(h, (uint32_t)start, (uint32_t)start + bytes);
    const bool flip_x = scale[2] != 0, flip_y = scale[3] != 0;
    const rdp_tile tile = {.fmt = p[14] & 7, .size = size};
    const bool smooth = bitmap(h, from, row, span, height, tile, tlut, colors, du == 1 && dv == 1, flip_x);
    const float x = s16(scale + 12) / 4, y = s16(scale + 14) / 4;
    const float u = (float)skip + (smooth ? (1 - du) / 2 : 0), v = smooth ? (1 - dv) / 2 : 0;
    const float w = (float)width, high = (float)height;
    quad(h, (const float[3][2]){{x, y}, {x + w / du, y}, {x, y + high / dv}},
         (float[4]){flip_x ? u + w : u, flip_y ? v + high : v, flip_x ? u : u + w, flip_y ? v : v + high}, false);
    h->old = true;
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
    const float du = scaled ? (float)be16(bg + 28) / 1024 : 1, dv = scaled ? (float)be16(bg + 30) / 1024 : 1;
    const bool sharp = du == 1 && dv == 1, turned = be16(bg + 26) & 1;
    const rdp_tile t = {.fmt = bg[22] & 7, .size = size, .palette = be16(bg + 24) & 15};
    const bool smooth = bitmap(h, from, row, width, height, t, tlut, NULL, sharp, turned);
    const float x = s16(bg + 4) / 4, y = s16(bg + 12) / 4;
    float across = (float)be16(bg + 6) / 4, down = (float)be16(bg + 14) / 4;
    const unsigned last = h->modes.quad;                         /* its last ones only for the filter */
    if (scaled) across = least(across, (float)(given - last) / du), down = least(down, (float)(height - last) / dv);
    float u = s16(bg) / 32, v = s16(bg + 8) / 32;                /* below zero: Evangelion's sky */
    if (smooth) u += (1 - du) / 2, v += (1 - dv) / 2;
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
    prepare(h, 0, 0, step[0] == 1 && step[1] == 1 ? SHARP : 0);
    const float cut = h->edges & OBJ_SHRINK_2 ? 32 : h->edges & OBJ_SHRINK_1 ? 16 : h->edges & OBJ_WIDEN ? -12 : 0;  /* all round */
    float at[2][2], st[4];
    for (unsigned i = 0; i < 2; ++i) {
        const float first = cut, last = (float)size[i] - cut, from = s16(p + i * 8) / 4;
        at[0][i] = from + first / 32 / scale[i];
        at[1][i] = from + last / 32 / scale[i];
        const bool back = p[23] >> (i * 4) & 1;
        /* Where the RDP finds texel 0: with BILERP in the middle of its first pixel, else at its corner */
        const float half = !(h->now.sampling & HLE_SMOOTH) ? back && h->same.corner : h->edges & OBJ_BILERP ? 16 : how == TURNED ? 0 : (back ? -16 : 16) * step[i];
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

/* Each product is cut off as the RSP does it: small matrices move things a little, and games were made to look right so */
static matrix multiply(const matrix *a, const matrix *b)
{
    matrix m;
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 4; ++j) {
            int64_t sum = 0;
            for (unsigned k = 0; k < 4; ++k) sum += (int64_t)a->at[i][k] * b->at[k][j] >> 16;
            m.at[i][j] = clamped(sum);
        }
    return m;
}

/* All the wholes first, then the fractions */
static matrix matrix_at(const uint8_t *p)
{
    matrix m;
    for (unsigned i = 0; i < 16; ++i) m.at[i / 4][i % 4] = (int32_t)(be16(p + i * 2) << 16 | be16(p + 32 + i * 2));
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
    h->mvp_old = h->lights_old = true;
    if (flags & 4) {
        h->projection = flags & 2 ? m : multiply(&m, &h->projection);
        return;
    }
    /* The older microcodes ignore a push when the stack is full: Space Station Silicon Valley makes room for two, and goes on as if it had more. */
    const unsigned full = h->ucode == F3DEX || h->ucode == F3DEX_095 || h->ucode == L3DEX ? h->stack / 64 :
        h->ucode == FAST3D || h->ucode == FAST3D_H || h->ucode == WAVE || h->ucode == GOLDENEYE ? 10 : MATRICES - 1;
    if (!(flags & 1) && h->deep < full && h->deep + 1 < MATRICES) {
        h->model[h->deep + 1] = h->model[h->deep];
        ++h->deep;
    }
    h->model[h->deep] = flags & 2 ? m : multiply(&m, &h->model[h->deep]);
}

/* Two neighbours of the finished matrix written over: their wholes (at 0-31), or their fractions (32-63) */
static void insert(hle *h, uint32_t at, uint32_t v)
{
    renew_mvp(h);
    for (unsigned i = 0; i < 2; ++i, v <<= 16) {
        const unsigned k = (at / 2 + i) % 32;
        int32_t *to = &h->mvp.at[k % 16 / 4][k % 4];
        *to = (int32_t)(k < 16 ? (v & 0xffff0000u) | ((uint32_t)*to & 0xffff) : ((uint32_t)*to & 0xffff0000u) | v >> 16);
    }
}

/* As far as both show the same way: -1 to 1, though neither is quite 1 long */
static float along(const float a[3], const float b[3]) { return least(most(a[0] * b[0] + a[1] * b[1] + a[2] * b[2], -1), 1); }

/* The RSP makes them 1 long with few bits: a model of a small scale is lit by more or less than that. F3DFLX keeps 16 bits of them, others 8 */
static void turn_lights(hle *h)
{
    const matrix *m = &h->model[h->deep];
    const float step = h->shines ? 1 : 256;
    for (unsigned k = 0; k < 2 + h->lights; ++k) {
        light *l = &h->light[k];
        int64_t at[3], squares = 0;                              /* in 65536ths */
        for (unsigned i = 0; i < 3; ++i) {
            at[i] = 0;
            for (unsigned j = 0; j < 3; ++j) at[i] += (int64_t)m->at[i][j] * l->from[j];
            at[i] = clamped(at[i] >> 16);
            squares += at[i] * at[i] >> 16;
        }
        unsigned bits = 0;                                       /* its table of roots knows the first 9, and is never above the right one */
        while (squares >> bits > 511) ++bits;
        const float to_1 = 127.999f / sqrtf(squares ? (float)(squares >> bits << bits) : 1);
        for (unsigned i = 0; i < 3; ++i) l->at[i] = floorf(least(most((float)at[i] * to_1, -32768), 32767) / step) * step / 32768;
    }
    h->lights_old = false;
}

static void lit(const hle *h, const float normal[3], unsigned copy, uint8_t to[4])
{
    const light *everywhere = &h->light[2 + h->lights];
    float c[3];
    memcpy(c, everywhere->color[copy], sizeof c);
    for (unsigned k = 0; k < h->lights; ++k) {
        const light *l = &h->light[2 + k];
        const float bright = along(normal, l->at);
        if (bright > 0) for (unsigned i = 0; i < 3; ++i) c[i] += bright * l->color[copy][i];
    }
    for (unsigned i = 0; i < 3; ++i) to[i] = (uint8_t)least(c[i], 255);
}

static void glow(const hle *h, point *p)
{
    uint32_t c[4];                                               /* in 128ths */
    for (unsigned i = 0; i < 4; ++i) c[i] = (uint32_t)p->shade[i] << 7;
    for (unsigned k = 0; k < 8; ++k) {
        const uint8_t *l = h->glow[k];
        int nearer = (int16_t)be16(l + 10);
        for (unsigned i = 0; i < 3; ++i) nearer -= abs((int16_t)be16(l + i * 2) - (p->clip[i] >> 16));
        if (nearer <= 0) continue;
        const uint32_t bright = (uint32_t)nearer * be16(l + 12) & 0xffff;
        for (unsigned i = 0; i < 4; ++i) c[i] += ((uint32_t)l[6 + i] << 7) * bright >> 16, c[i] = c[i] < 255 << 7 ? c[i] : 255 << 7;
    }
    for (unsigned i = 0; i < 4; ++i) p->shade[i] = (uint8_t)(c[i] >> 7);
}

/* A texture coordinate made of a normal: 0 to 1024 texels, as it looks away from or towards a direction; LINEAR: about as
 * the angle goes */
static float generated(const hle *h, float towards)
{
    const float x = towards * 0x4000;
    return 0x4000 + (h->geometry & GEO_TEXGEN_LINEAR ? x * (0x44d3 + towards * towards * (0x7fff + 0x6cb3) / 4) / 0x8000 : x);
}

static void load_points(hle *h, uint32_t a, unsigned first, unsigned count)
{
    const uint8_t *v = ram(h, a, count * 16);
    if (!v) return;
    renew_mvp(h);
    if (h->geometry & GEO_LIGHTING && h->lights_old) turn_lights(h);
    h->loaded += count;
    const matrix *m = &h->mvp;
    for (unsigned k = 0; k < count; ++k, v += 16) {
        point *p = &h->point[(first + k) % POINTS];
        const int64_t x = (int16_t)be16(v), y = (int16_t)be16(v + 2), z = (int16_t)be16(v + 4);
        for (unsigned i = 0; i < 4; ++i) p->clip[i] = clamped(x * m->at[0][i] + y * m->at[1][i] + z * m->at[2][i] + m->at[3][i]);
        project(h, p);
        float s = s16(v + 8), t = s16(v + 10);
        memcpy(p->shade, v + 12, 4);
        if (h->geometry & GEO_LIGHTING) {
            const float normal[3] = {(float)(int8_t)v[12] / 128, (float)(int8_t)v[13] / 128, (float)(int8_t)v[14] / 128};
            lit(h, normal, !(k & 1), p->shade);
            if (h->geometry & GEO_TEXGEN && h->shines) p->shade[3] = h->shine[(int)least(floorf(along(normal, h->light[1].at) * 128), 127) + 128];
            else if (h->geometry & GEO_TEXGEN) s = generated(h, along(normal, h->light[0].at)), t = generated(h, along(normal, h->light[1].at));
        }
        if (h->glows && h->geometry & GEO_GLOW) glow(h, p);
        p->s = floorf(s * h->scale[0]);
        p->t = floorf(t * h->scale[1]);
        if (h->geometry & GEO_FOG) fog(h, p);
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
    case 0x04:
        if (offset == 4) h->reach = (int16_t)v;
        break;
    case 0x0c: break;                                            /* a whole matrix is there: it comes itself */
    case 0x0e: h->per_w = v & 0xffff; break;
    case 0x06: h->segment[offset / 4 % 16] = v & 0xffffff; break;
    case 0x08:
        if (h->ucode == S2DEX2 || h->ucode == S2DEX) h->status[offset / 4 % 4] = v;
        else h->fog[0] = (float)((int32_t)v >> 16), h->fog[1] = (float)(int16_t)v;
        break;
    case 0x0a:                                                   /* a light's colour */
        if (offset % 24 < 8) for (unsigned i = 0; i < 3; ++i) h->light[2 + offset / 24 % (LIGHTS - 2)].color[offset / 4 % 2][i] = (float)(v >> (24 - 8 * i) & 0xff);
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
        for (unsigned i = 0; i < 6; ++i) {
            const float v = s16(p + i / 3 * 8 + i % 3 * 2) / (i % 3 == 2 ? 1024 : i == 1 && !h->upright ? -4 : 4);
            h->old |= v != h->view[i];
            h->view[i] = v;
        }
        break;
    case 10:                                                     /* a light, or a direction for `generated`; the other lights are behind them */
        if (h->glows && offset >= 96) memcpy(h->glow[(offset - 96) / 16 % 8], p, 16);
        if (offset / 24 >= LIGHTS) break;
        for (unsigned i = 0; i < 6; ++i) h->light[offset / 24].color[i / 3][i % 3] = p[i + i / 3];
        for (unsigned i = 0; i < 3; ++i) h->light[offset / 24].from[i] = (int16_t)(h->shines && offset == 24 ? be16(p + 8 + i * 2) : be16(p + 8 + i) & 0xff00);
        break;                                                   /* it turns with the next matrix, or number of lights */
    case 14: h->mvp = matrix_at(p), h->mvp_old = false; break;
    default: unknown(h, 0xdc000000 | at);
    }
}

static void modify_point(hle *h, uint32_t which, uint32_t v)
{
    point *p = &h->point[(which & 0xffff) / 2 % POINTS];
    const float high = (float)((int32_t)v >> 16), low = (float)(int16_t)v;
    if (p->at[3] == 0) p->at[3] = 1;                             /* never loaded: all of it comes this way (Rat Attack's light) */
    switch (which >> 16 & 0xff) {
    case 0x10: rgba(p->shade, v); break;
    case 0x14: p->s = high, p->t = low; break;
    case 0x18:
        p->x = high / 4, p->y = low / 4, p->at[0] = p->x * p->at[3], p->at[1] = p->y * p->at[3];
        if (h->rejects) p->out = p->cut = 0;                     /* .Rej keeps them in y's upper bits (WWF Attitude's windows) */
        break;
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

/* By its name, as "RSP Gfx ucode F3DEX.NoN   fifo 2.08  Yoshitaka Yasumoto 1999 Nintendo.", or "RSP Gfx[Safe] S2DEX ..." (Ocarina of
 * Time). Those with .NoN or .Rej do not cut off what is before the view; the latter cuts nothing, but leaves out triangles that reach
 * far beyond it. */
static int ucode_at(hle *h, uint32_t data, uint32_t code)
{
    enum { TITLE = 14, NAME = 12, KIND = 5, LONG = TITLE + NAME + KIND + 2 };
    const uint8_t *p = ram(h, data & 0xffffff, 0x800);
    h->upright = false;
    for (unsigned i = 0; p && i < 0x800 - LONG; ++i) {
        if (p[i] != 'R') continue;
        if (!memcmp(p + i, "RSP SW Version: 2.0", 19)) {
            h->by_w = h->shines = h->rejects = h->no_near = false;
            if (p[i + 19] == 'D') {
                /* Wave Race's vertex loader is 0x60 bytes later. */
                const uint8_t *v = ram(h, (code & 0xffffff) + 0x3b8, 4);
                if (v && be32(v) == 0x9369fffa) return F3DEX_095;  /* Power League 64: F3DEX's, but still by this name */
                return v && be32(v) == 0x3026000f ? WAVE : FAST3D;
            }
            if (p[i + 19] == 'H') return FAST3D_H;
            if (p[i + 19] == 'G') return GOLDENEYE;
            return UNKNOWN;
        }
        if (memcmp(p + i, "RSP Gfx ucode ", TITLE) && memcmp(p + i, "RSP Gfx[Safe] ", TITLE)) continue;
        const char *name = (const char *)p + i + TITLE, *kind = name + NAME;
        if (!memcmp(kind - 1, "fifo", 4)) --kind;                /* "F3DEX.NoN'/fifo 2.05", Jeremy McGrath Supercross 2000 */
        const bool sprite1 = !memcmp(name, "S2DEX  1.", 9);
        if (!memcmp(name, "L3DEX ", 6) || !memcmp(name, "F3DLP.", 6) || !memcmp(name, "F3DEX ", 6) ||
            !memcmp(name, "F3DEX.", 6) || !memcmp(name, "F3DLX.", 6) || !memcmp(name, "F3DLX ", 6)) {
            const bool first = !memcmp(name + 14, "0.95", 4);
            if (first || !memcmp(name + 14, "1.", 2) || !memcmp(name + 14, "0.96", 4)) {
                h->by_w = h->shines = false;
                h->rejects = !memcmp(name + 5, ".Rej", 4);
                h->no_near = h->rejects || !memcmp(name + 5, ".NoN", 4);
                return *name == 'L' ? L3DEX : first ? F3DEX_095 : F3DEX;
            }
        }
        if (!sprite1 && ((memcmp(kind, "fifo ", KIND) && memcmp(kind, "xbus ", KIND)) || memcmp(kind + KIND, "2.", 2))) return UNKNOWN;
        if (!memcmp(name, "S2DEX ", 6)) {
            memset(h->status, 0, sizeof h->status);
            h->edges = 0;
            h->turn[0] = h->turn[3] = h->base[0] = h->base[1] = 1;
            h->turn[1] = h->turn[2] = h->move[0] = h->move[1] = 0;
            return sprite1 ? S2DEX : S2DEX2;
        }
        h->by_w = !memcmp(name, "F3DZEX", 6);
        h->shines = !memcmp(name, "F3DFLX", 6);
        if (!h->by_w && memcmp(name, "F3DEX ", 6) && memcmp(name, "F3DEX.", 6) && memcmp(name, "F3DLX.", 6) && memcmp(name, "F3DFLX.", 7) &&
            memcmp(name, "L3DEX ", 6)) return UNKNOWN;
        const char *end = memchr(name, '.', NAME - 4);
        h->rejects = end && !memcmp(end, ".Rej", 4);
        h->no_near = h->rejects || (end && !memcmp(end, ".NoN", 4));
        return *name == 'L' ? L3DEX2 : F3DEX2;
    }
    /* Some early games have no name in the data. Identify them by
     * the hash of the first 2 KiB of the task's code. */
    const uint8_t *u = ram(h, code & 0xffffff, 0x800);
    if (!p || !u) return UNKNOWN;
    h->upright = be32(p + 0x50) != 0x0001ffff;                   /* what the others multiply it by */
    h->by_w = h->shines = h->rejects = h->no_near = false;
    switch (hashed(0, u, 0x800)) {
    case 0x38cd7fcc851fb030ull: return FAST3D;                   /* Saikyou Habu Shougi */
    case 0x3f2e664beff5c199ull:                                   /* Tetris 64 */
    case 0xe1b8a92bc2070936ull:                                   /* Eikou no Saint Andrews */
    case 0x1503da46452d76c4ull: return FAST3D_H;                 /* Morita Shougi 64 */
    default: return UNKNOWN;
    }
}

/* Turok 2's and its kin have no name of their own, but ask for GEO_GLOW where they load vertices: andi s3, s3, 0x80 */
static bool glowing(const hle *h, uint32_t code)
{
    const uint8_t *p = ram(h, (code & 0xffffff) + (h->ucode == L3DEX2 ? 0x3c8 : 0x5c0), 4);
    return p && be32(p) == 0x32730080;
}

/* A microcode brings its data with it, at a task's start or in a list (0xdd), and what was set there is gone; but not the matrices,
 * the viewport, the segments and the modes, which are before what a list loads (Space Invaders' fades) */
static void anew(hle *h)
{
    memset(h->light, 0, sizeof h->light);
    /* Mario Kart's logo uses the two look-at directions supplied in
     * the old microcode data, in Y then X order, without loading its own. */
    if (h->ucode >= F3DEX) h->light[0].from[1] = h->light[1].from[0] = 0x7f00;
    memset(h->glow, 0, sizeof h->glow);
    h->geometry = h->lights = h->tile = h->levels = 0;
    h->fog[0] = h->fog[1] = h->scale[0] = h->scale[1] = 0;
    h->reach = h->ucode >= F3DEX && !h->rejects ? 1 : 2;         /* the older ones cut at the view's edges: Extreme-G has its code right after a picture */
    h->mvp_old = h->lights_old = h->old = true;
}

static void other_modes(hle *h, uint32_t high, uint32_t low)
{
    h->mode[0] = (high & 0xffffff) | 0xef000000, h->mode[1] = low;
    set(h, h->mode);
}

static void change_mode(hle *h, unsigned which, uint32_t w0, uint32_t w1)
{
    const uint32_t mask = ~(0x7fffffffu >> (w0 & 31)) >> (w0 >> 8 & 31);  /* as the RSP makes it: some ask for a bit too many (Monopoly) */
    h->mode[which] = (h->mode[which] & ~mask) | w1;
    other_modes(h, h->mode[0], h->mode[1]);
}

/* The RDP packs the whole parts of a pair together, then the
 * fractions four words later (rdp.c, attributes). */
static float coefficient(const uint32_t *p, unsigned i)
{
    p += i / 2;
    const unsigned shift = i & 1 ? 0 : 16;
    return (float)(int16_t)(p[0] >> shift) + (float)(p[4] >> shift & 0xffff) / 65536;
}

/* A corner of an RDP triangle: its gradients at (x, y), from the long edge's start */
static hle_vertex raw_corner(const hle *h, const uint32_t w[40], float x, float y, float dy, float edge)
{
    float a[7];
    for (unsigned j = 0; j < 7; ++j) {
        const uint32_t *base = w + (j < 4 ? 8 : 24);
        a[j] = coefficient(base, j % 4) + dy * coefficient(base + 8, j % 4) + (x - edge) * coefficient(base + 2, j % 4);
    }
    hle_vertex v = h->same;
    const float scale = h->modes.perspective && w[0] >> 25 & 1 ? 32768 / most(1, a[6]) : 1;
    v.at[0] = (x + (float)h->aside) * scale;
    v.at[1] = y * scale;
    v.at[2] = 0;
    v.at[3] = scale;
    for (unsigned j = 0; j < 4; ++j) v.shade[j] = (uint8_t)least(255, most(0, a[j]));
    for (unsigned j = 0; j < 2; ++j) v.st[j] = a[4 + j] * scale * h->st[j][0] + h->st[j][1];
    return v;
}

/* A triangle as the RDP has it: its edges, then 16 words of shade and 16 of texture (0 if it has none). Games that make their own
 * cut it at the view's edges: its top and bottom may be flat, up to a whole rectangle. So it is two parts, above and below the
 * short edges' meeting, each between the long edge and one short edge. */
static void raw_triangle(hle *h, const uint32_t w[40])
{
    const float y[3] = {(float)((int32_t)(w[1] << 18) >> 18) / 4, (float)((int32_t)(w[1] << 2) >> 18) / 4,
                        (float)((int32_t)(w[0] << 18) >> 18) / 4};
    if (y[2] <= y[0] || y[1] < y[0] || y[1] > y[2]) return;
    float x[3], slope[3];                                        /* the lower short edge, the long one, the upper short one */
    for (unsigned i = 0; i < 3; ++i) {
        x[i] = (float)((int32_t)(w[2 + 2 * i] << 4) >> 4) / 65536;
        slope[i] = (float)(int32_t)w[3 + 2 * i] / 65536;
    }
    const float first = floorf(y[0]);
    prepare(h, w[0] >> 25 & 1 ? w[0] >> 16 & 7 : NO_TILE, w[0] >> 19 & 7, TRIANGLE);
    ++h->triangles;
    for (unsigned part = 0; part < 2; ++part) {
        const unsigned side = part ? 0 : 2;
        const float from = part ? y[1] : first;
        hle_vertex v[2][2];                                      /* above and below; on the long edge and the short one */
        float width[2];
        for (unsigned i = 0; i < 2; ++i) {
            const float at = y[part + i], edge = x[1] + (at - first) * slope[1], other = x[side] + (at - from) * slope[side];
            v[i][0] = raw_corner(h, w, edge, at, at - first, edge);
            v[i][1] = raw_corner(h, w, other, at, at - first, edge);
            width[i] = fabsf(other - edge);
        }
        const float top = most(y[part], (float)h->r->sylo / 4), bottom = least(y[part + 1], (float)h->r->syhi / 4);
        if (bottom <= top) continue;
        for (unsigned i = 0; i < 2; ++i) {
            if (width[i] < 0.25f) continue;                      /* the edges meet here */
            drawn(h, top, bottom, least(width[i], 1024) * (bottom - top) / 2);
            hle_vertex *to = append(h, 3);
            to[0] = v[i][0], to[1] = v[i][1], to[2] = v[!i][i];
        }
    }
}

/* GoldenEye's sky: a shaded, textured triangle split into 40 half commands */
static bool sky(hle *h, uint32_t pc)
{
    const uint8_t *p = ram(h, pc, 40 * 8);
    if (!p) return false;
    uint32_t w[40];
    for (unsigned i = 0; i < 40; ++i, p += 8) {
        if (*p != (i == 39 ? 0xb3 : i & 1 ? 0xb2 : 0xb4)) return false;
        w[i] = be32(p + 4);
    }
    raw_triangle(h, w);
    return true;
}

/* One in a list for the RDP itself: Killer Instinct Gold's sky. Returns its length after the first 8 bytes. */
static uint32_t listed_triangle(hle *h, uint32_t pc, unsigned c)
{
    const uint32_t shade = c & 4 ? 64 : 0, texture = c & 2 ? 64 : 0, length = 24 + shade + texture + (c & 1 ? 16 : 0);
    const uint8_t *p = ram(h, pc - 8, 8 + length);
    if (!p || c & 1) {                                           /* shortcut: none with a depth of its own, when a game has one */
        unknown(h, c << 24);
        return length;
    }
    uint32_t w[40] = {0};
    for (unsigned i = 0; i < 8; ++i) w[i] = be32(p + 4 * i);
    for (unsigned i = 0; i < shade / 4; ++i) w[8 + i] = be32(p + 32 + 4 * i);
    for (unsigned i = 0; i < texture / 4; ++i) w[24 + i] = be32(p + 32 + shade + 4 * i);
    raw_triangle(h, w);
    return length;
}

/* Before F3DEX2 the two cull bits and smooth shading were elsewhere. */
static uint32_t old_geometry(uint32_t bits)
{
    return (bits & 0xf0005) | ((bits & 0x3000) >> 3) | ((bits & 0x200) << 12);
}

/* Translate the older display lists to the same operations. A command
 * handled here becomes a no-op in the common reader. */
static unsigned older(hle *h, unsigned c, uint32_t w[2])
{
    const uint32_t a = w[0], b = w[1], index = a >> 16 & 255;
    const bool extended = h->ucode == L3DEX || h->ucode == F3DEX || h->ucode == F3DEX_095;
    const bool early = h->ucode == FAST3D || h->ucode == WAVE || h->ucode == F3DEX_095;
    const unsigned stride = extended ? 2 : h->ucode == WAVE ? 5 : 10;
    if (h->ucode == S2DEX) {
        switch (c) {
        case 0x01: return 0x109;
        case 0x02: return 0x10a;
        case 0x03: return 0x101;
        case 0x04: return 0x102;
        case 0x05: return 0x1dc;
        case 0xb0: return 0x104;
        case 0xb1: return 0x10b;
        case 0xb2: return 0x1da;
        case 0xc1: case 0xc2: case 0xc3: case 0xc4: return c + 0x44;
        }
    }
    switch (c) {
    case 0x01:
        load_matrix(h, (index & 1) << 2 | (index & 2) | !(index & 4), address(h, b));
        break;
    case 0x03:
        if (index == 0x80) move_memory(h, 8, address(h, b));
        else if (index >= 0x82 && index <= 0x94) {
            unsigned light = (index - 0x82) / 2;
            if (light < 2) light ^= 1;
            move_memory(h, 10 | (light * 3 << 8), address(h, b));
        } else if (index == 0x9e) move_memory(h, 14, address(h, b));
        else if (index != 0x98 && index != 0x9a && index != 0x9c) unknown(h, a);
        break;
    case 0x04:
        if (extended) load_points(h, address(h, b), index / 2, a >> 10 & 63);
        else if (h->ucode == WAVE) load_points(h, address(h, b), index / 5, a >> 9 & 127);
        else load_points(h, address(h, b), index & 15, (index >> 4) + 1);
        break;
    case 0x06: return 0xde;
    case 0xaf: return 0xdd;
    case 0xb0: return 0x04;
    case 0xb1:
        if (extended) return 0x06;
        if (h->ucode != GOLDENEYE) { unknown(h, a); break; }
        /* GoldenEye packs four triangles into twelve nibbles. */
        for (unsigned i = 0; i < 4; ++i) {
            const unsigned x = b >> (8 * i + 4) & 15, y = a >> (4 * i) & 15, z = b >> (8 * i) & 15;
            if (x != y && y != z && z != x) triangle(h, x << 17 | y << 9 | z << 1);
        }
        break;
    /* The earliest lists use B3/B2 for a rectangle's two halves and
     * B4 for perspective normalization. Later ones use B4/B3. */
    case 0xb2: return early ? 0xf1 : 0x02;
    case 0xb3: return early ? 0xe1 : 0xf1;
    case 0xb4:
        if (!early) return 0xe1;
        h->per_w = b & 0xffff;
        break;
    case 0xb5: {
        if (h->ucode == L3DEX) { strip(h, b, b & 255); break; }
        const unsigned x = (b >> 24) / stride, y = (b >> 16 & 255) / stride;
        const unsigned z = (b >> 8 & 255) / stride, t = (b & 255) / stride;
        triangle(h, x << 17 | y << 9 | z << 1);
        triangle(h, x << 17 | z << 9 | t << 1);
        break;
    }
    case 0xb6: case 0xb7:
        w[0] = c == 0xb6 ? ~old_geometry(b) : UINT32_MAX;
        w[1] = c == 0xb7 ? old_geometry(b) : 0;
        /* In the older .Rej lists back takes precedence when both
         * bits are set (Mortal Kombat 4's menus and fighters). */
        if (h->rejects && (w[1] & GEO_CULL_BACK)) w[1] &= ~(uint32_t)GEO_CULL_FRONT;
        return 0xd9;
    case 0xb8: return 0xdf;
    case 0xb9: case 0xba: {
        const unsigned length = a & 255;
        const uint32_t mask = (length >= 32 ? UINT32_MAX : (1u << length) - 1) << (a >> 8 & 31);
        h->mode[c == 0xb9] = (h->mode[c == 0xb9] & ~mask) | b;
        other_modes(h, h->mode[0], h->mode[1]);
        break;
    }
    case 0xbb: return 0xd7;
    case 0xbc: {
        unsigned offset = a >> 8 & 0xffff;
        const unsigned what = a & 255;
        if (what == 0x0c) modify_point(h, (offset % 40 << 16) | (offset / 40 * 2), b);
        else {
            if (what == 0x0a) offset = offset / 32 * 24 + offset % 32;
            const unsigned lights = (b & 0x7fffffff) / 32;
            move_word(h, what << 16 | offset, what == 2 ? (lights ? lights - 1 : 0) * 24 : b);
        }
        break;
    }
    case 0xbd: w[1] = 64; return 0xd8;
    case 0xbe:
        if (!extended) {
            w[0] = (a & 0xffff) / 40 * 2;
            w[1] = ((b & 0xffff) / 40 - 1) * 2;
        }
        return 0x03;
    case 0xbf:
        if (extended) triangle(h, b);
        else triangle(h, ((b >> 16 & 255) / stride << 17) | ((b >> 8 & 255) / stride << 9) | ((b & 255) / stride << 1));
        break;
    case 0x00: case 0xc0: break;
    default: unknown(h, a);
    }
    return 0;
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
        /* Some 2.0D builds use the newer B4/B3 rectangle pair. */
        if (h->ucode == FAST3D && h->rect[0] && (c == 0xb4 || (c == 0xb3 && at[8] != 0xb2))) {
            c = c == 0xb4 ? 0xe1 : 0xf1;
        } else if (h->ucode == FAST3D_H && c == 0x09 && ram(h, pc, 16) && at[8] == 0xbe && at[16] == 0xbd) {
            sprite2d(h, address(h, w[1]), at + 8);
            pc += 16;
            h->work += 2;
            h->commands += 2;
            c = 0;
        } else if (h->ucode == GOLDENEYE && c == 0xb4 && w[1] >> 24 == 0xce && sky(h, pc - 8)) {
            pc += 39 * 8;
            h->work += 39;
            h->commands += 39;
            c = 0;
        } else if (h->ucode >= F3DEX && h->ucode != S2DEX && h->ucode != FAST3D_H && c == 0x09) c = 0;  /* theirs does nothing (WCW Nitro) */
        else if (h->ucode >= F3DEX && c < 0xe4) c = older(h, c, w);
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
        case 0xd5:                                               /* the finished matrix anew; or, in Cruis'n Exotica's, so many commands from there */
            if (!w[1]) { h->mvp_old = true; break; }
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
        case 0xd6: {                                             /* RDRAM into the RSP's: known is F3DFLX's table */
            const uint8_t *from = ram(h, address(h, w[1]), sizeof h->shine);
            if (h->shines && w[0] == 0xd622c0ff && from) memcpy(h->shine, from, sizeof h->shine);
            else unknown(h, w[0]);
            break;
        }
        case 0xda: load_matrix(h, w[0], address(h, w[1])); break;
        case 0xdb: move_word(h, w[0], w[1]); break;
        case 0xdc: move_memory(h, w[0], address(h, w[1])); break;
        case 0xdd:
            h->ucode = ucode_at(h, address(h, h->half), address(h, w[1]));
            if (!h->ucode) {
                unknown(h, w[0]);
                return;
            }
            h->glows = glowing(h, address(h, w[1]));
            anew(h);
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
            if (h->ucode == PLAIN_RDP && c >= 0xc8 && c < 0xd0) pc += listed_triangle(h, pc, c);
            else unknown(h, w[0]);
        }
        if (ends) {
            if (!deep) return;
            pc = back[--deep].pc;
            left = back[deep].left;
        }
    }
    if (!h->sync) h->sync = pc;                                  /* too much for one task: the rest is left out, but the game goes on */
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
    h->sheet.from = NULL;
    memset(&h->same, 0, sizeof h->same);
    anew(h);
    h->deep = h->half = h->rect[0] = 0;
    h->mode[0] = 0x080cff, h->mode[1] = 0;                       /* as each microcode's data has them; the RDP gets them with the first change */
    h->per_w = 0xffff;
    h->sync = 0;
    h->primitives = h->triangles = h->loaded = h->commands = h->work = 0;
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
    h->counts.vertices += h->loaded;
    h->counts.triangles += h->triangles;
    h->counts.drawn += h->primitives;
    if (h->beside || !h->sync) return;
    const uint64_t rdp = h->rcp * 3;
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
    const int ucode = ucode_at(h, be32(task + 0x18), be32(task + 0x10));
    if (!ucode) {
        ++h->counts.unrecognized;
        return;
    }
    vi_ahead(n);
    begin(h, ucode);
    h->glows = glowing(h, be32(task + 0x10));
    h->stack = be32(task + 0x24);
    run_list(h, be32(task + 0x30) & 0xffffff, N64_RDRAM);
    /* About as long as the RSP would take, so that the game goes on as fast: fitted to 216,000 tasks of 225 games, of which
     * half are less than 10% off, one in ten more than 23% */
    const uint64_t rsp = 46ull * h->commands + 70ull * h->loaded + 180ull * h->triangles + 3000;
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

/* Whether a task is not over yet: its RSP, its RDP, or one that is frozen till the pictures change (Banjo-Kazooie again); beside
 * the machine, whose RSP does it, any task */
static bool working(const N64 *n)
{
    return n->hle_due || n->dp_done || (n->hle->held && n->rdp.status & DPC_FREEZE) || (n->hle->beside && !(n->sp_status & 1));
}

/* The card's image for a field; false: RDRAM has it, or some of it */
static bool show(hle *h, const scan *c, int start, unsigned height)
{
    const uint32_t origin = (uint32_t)c->from.line, size = c->from.size;
    /* The image it starts in; of several the one used last, but of those in use together the one that starts last: rows are a guess */
    unsigned id = HLE_IMAGES;
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        const image *m = &h->image[i], *best = &h->image[id % HLE_IMAGES];
        if (!m->width || m->size != size || origin < m->addr || origin >= m->addr + m->width * m->rows * size) continue;
        /* another screen's; one that is interlaced skips every other row, but no more (Ocarina of Time draws Link, 64 wide, where the screen will be) */
        if ((uint32_t)c->from.step % (m->width * size) || (uint32_t)c->from.step > 2 * m->width * size) continue;
        const uint32_t column = (origin - m->addr) / size % m->width;
        if (column >= m->columns && column + 16 < m->width) continue;  /* two side by side (Lode Runner 3-D) */
        if (id == HLE_IMAGES || m->used > best->used + 8 || (m->used + 8 >= best->used && m->addr > best->addr)) id = i;
    }
    const image *m = &h->image[id % HLE_IMAGES];
    /* shortcut: one that goes on in the image behind it, as pictures slide in (Beetle Adventure Racing), is no finer than the console's */
    const uint32_t end = origin + (uint32_t)((c->ys + c->lines * c->yadd) >> 10) * (uint32_t)c->from.step;
    bool whole = id < HLE_IMAGES;
    for (unsigned i = 0; i < HLE_IMAGES && whole; ++i) {
        const image *next = &h->image[i];
        const uint32_t row = m->width * size;
        whole = next->width != m->width || next->size != size || next->addr < m->addr + m->rows * row || next->addr + 8 * row >= end;
    }
    if (!whole) return false;
    look(h, id);
    const uint32_t pixel = (origin - m->addr) / size;
    float x = (float)(pixel % m->width), y = (float)(pixel / m->width);
    if (x > (float)(m->width / 2)) x -= (float)m->width, ++y;    /* a little before a row, not far into the one above */
    const float across = (float)m->width * 1024, down = (float)m->height * 1024;
    const float rows = (float)c->from.step / (float)size / (float)m->width;  /* of the image, a row of the VI's */
    h->card->show(h->card, id, &(hle_view){
        {(x * 1024 + (float)((c->first - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)c->ys * rows) / down,
         (x * 1024 + (float)((c->last - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)(c->ys + c->lines * c->yadd) * rows) / down},
        {(float)c->first / WIDTH, (float)start / (float)height, (float)c->last / WIDTH, (float)(start + c->lines) / (float)height},
        size == 2 ? 248 / 255.0f : 1, c->from.control & 8 ? c->from.control & 4 ? 3 : 1 : 0});  /* the VI shows 5 bits as 8 with three zeros */
    return true;
}

bool hle_show(N64 *n, const scan *c, int start, unsigned height)
{
    hle *h = n->hle;
    const uint32_t origin = (uint32_t)c->from.line;
    h->shown = true;
    if (!c->lines) return h->ahead = NONE, h->card->show(h->card, 0, NULL), !h->beside;
    /* A task that still runs may be drawing into it: Banjo-Kazooie begins just before the VI goes on to the next picture */
    if (h->ahead && h->ahead_at == origin && working(n)) return h->ahead = SEEN, !h->beside;
    h->ahead = NONE;
    if (show(h, c, start, height)) return !h->beside;
    take_back(h, origin, origin + (uint32_t)((c->ys + c->lines * c->yadd) >> 10) * (uint32_t)c->from.step);
    return h->shown = false;
}

void hle_ahead(N64 *n, const scan *c, int start, unsigned height)
{
    hle *h = n->hle;
    const uint32_t origin = (uint32_t)c->from.line;
    if (h->ahead == AHEAD && h->ahead_at == origin && working(n)) return;  /* two tasks for a picture: from before the first */
    h->ahead = show(h, c, start, height) ? AHEAD : NONE;
    h->ahead_at = origin;
}

void hle_picture(N64 *n)
{
    if (!n->hle->shown) n->hle->card->picture(n->hle->card, n->picture, n->width, n->height);
}

bool hle_open(N64 *n, hle_card *card, bool beside)
{
    if (n->hle) {
        take_back(n->hle, 0, N64_RDRAM);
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
