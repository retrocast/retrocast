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

enum { UNKNOWN, F3DEX2, S2DEX2 };
enum { GEO_Z = 1, GEO_SHADE = 4, GEO_CULL_FRONT = 0x200, GEO_CULL_BACK = 0x400, GEO_FOG = 0x10000, GEO_LIGHTING = 0x20000,
       GEO_TEXGEN = 0x40000, GEO_TEXGEN_LINEAR = 0x80000, GEO_SMOOTH = 0x200000 };
enum { OUT_NEAR = 16 };             /* of a point's `out`: left 1, right 2, below 4, above 8, before 16 and behind 32 the view */
enum { POINTS = 64, LISTS = 18, MATRICES = 32, LIGHTS = 10 };
enum { MOST_WORK = 1 << 18 };       /* of a task, in commands: a list may never end */
enum { VERTICES = 3 << 13, DRAWS = 2048, TEXELS = 1 << 20, BUCKETS = 1024 };   /* TEXELS: a tile's most */
enum { NO_TILE = 8 };

typedef struct matrix { float at[4][4]; } matrix;               /* of row vectors */
typedef struct light { float color[3], from[3], at[3]; } light; /* at: the direction in the model's space, 1 long */

typedef struct point {
    float at[4];                    /* as hle_vertex's */
    float x, y;                     /* on the image, in pixels; not if `out` has OUT_NEAR */
    float s, t;                     /* in 32nds of a texel */
    uint8_t shade[4], out;
} point;

typedef struct image { uint32_t addr, width, height, used; } image;
typedef struct texture { uint64_t key; uint32_t used; uint16_t next; } texture;  /* next: in its bucket, + 1 */

typedef struct hle {
    N64 *n;
    hle_card *card;
    bool beside;
    rdp *r, own;                    /* the RDP's registers: the machine's, or beside it a copy */
    hle_counts counts;

    /* the microcode's */
    int ucode;
    uint32_t segment[16], geometry, half, rect[2];
    matrix model[MATRICES], projection, mvp;
    unsigned deep;                  /* the matrix of `model` in use */
    bool mvp_old, lights_old;       /* to be made again */
    float view[6];                  /* the viewport: scales, then its middle */
    float fog[2];
    float scale[2];                 /* of the texture coordinates */
    unsigned tile;
    light light[LIGHTS];            /* two for texture coordinates made of normals; the lights; the light from everywhere */
    unsigned lights;
    point point[POINTS];

    /* the draw being made */
    bool old, split;                /* `now` is to be made again; the last of `draw` may not be like it */
    hle_draw now;
    modes modes;
    unsigned now_tile;
    bool nearest;
    float st[2][2];                 /* texture coordinates to hle_vertex's: scales and offsets */
    float prim_z;                   /* the depth for all of it, or -1 */
    hle_vertex same;                /* what its vertices have in common */

    /* the task's time */
    bool synced;
    uint32_t primitives, triangles, commands, lines, pixels;
    uint32_t work;                  /* commands, and what takes longer than one */
    uint64_t rcp;

    bool shown;
    uint32_t time;                  /* counts what `used` is compared with */
    image image[HLE_IMAGES];
    texture texture[HLE_TEXTURES];
    uint16_t bucket[BUCKETS];
    bool made[HLE_PIPELINES];
    hle_pipeline pipeline[HLE_PIPELINES];
    unsigned draws, vertices;
    hle_draw draw[DRAWS];
    hle_vertex vertex[VERTICES];
    rdp scratch;                    /* TMEM for a background's rows */
    uint8_t rgba[TEXELS * 4];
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

/* The RDP's colour image */
static unsigned image_id(hle *h)
{
    const rdp *r = h->r;
    unsigned oldest = 0;
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        image *m = &h->image[i];
        if (m->width == r->color_width && m->addr == r->color_addr) return m->used = h->time, i;
        if (m->used < h->image[oldest].used) oldest = i;
    }
    flush(h);
    /* shortcut: nothing says how high it is: 3 to 4 as a screen, or as far as is drawn now */
    const uint32_t drawn = (uint32_t)(r->syhi + 3) >> 2, height = r->color_width * 3 / 4;
    h->image[oldest] = (image){r->color_addr, r->color_width, drawn > height ? drawn : height, h->time};
    h->card->image(h->card, oldest, h->image[oldest].width, h->image[oldest].height);
    return oldest;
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

/* Tile t as a texture; st: from a vertex's coordinates to the texture's, a scale and an offset each */
static void use_tile(hle *h, const rdp_tile *t, bool smooth, uint32_t *texture, uint32_t *sampling, float st[2][2])
{
    const rdp *r = h->r;
    const modes *m = &h->modes;
    const unsigned width = extent(t->clamp_s, t->mask_s, t->slo, t->shi);
    const unsigned height = extent(t->clamp_t, t->mask_t, t->tlo, t->thi);
    const bool split = t->size == 3;                             /* half of each texel in each half of TMEM */
    const uint32_t across = t->mask_s && 1u << t->mask_s < width ? 1u << t->mask_s : width;
    const uint32_t down = t->mask_t && 1u << t->mask_t < height ? 1u << t->mask_t : height;
    const uint32_t bytes = (across << (split ? 2 : t->size)) / 2 + 7, size = t->line * (down - 1) + (bytes & ~7u);
    uint64_t key = t->fmt | t->size << 3 | t->palette << 5 | t->mask_s << 9 | t->mask_t << 13 | (uint32_t)t->mirror_s << 17 |
                   (uint32_t)t->mirror_t << 18 | (uint32_t)m->tlut << 19 | (uint32_t)m->tlut_ia << 20 |
                   (uint64_t)t->line << 21 | (uint64_t)width << 33 | (uint64_t)height << 44;
    key = hashed_tmem(hashed(0, (const uint8_t *)&key, sizeof key), r->tmem, t->addr, size, split || m->tlut ? 0x800 : 0x1000);
    if (split) key = hashed_tmem(key, r->tmem + 0x800, t->addr, size, 0x800);
    if (m->tlut) key = hashed_tlut(key, r, t->size, t->palette);
    bool fresh;
    *texture = texture_id(h, key, &fresh);
    if (fresh) {
        h->work += width * height / 64;
        rdp_texture(r, t, m->tlut, m->tlut_ia, width, height, h->rgba);
        h->card->texture(h->card, *texture, h->rgba, width, height);
    }
    *sampling = wrapping(t->clamp_s, t->mirror_s) | wrapping(t->clamp_t, t->mirror_t) << 2 | (smooth ? HLE_SMOOTH : 0);
    /* the RDP's filter has texel 0 at 0, a card's at a half */
    const float half = smooth ? 0.5f : 0;
    st[0][0] = shifted(t->shift_s) / 32 / (float)width;
    st[0][1] = (half - (float)t->slo / 4) / (float)width;
    st[1][0] = shifted(t->shift_t) / 32 / (float)height;
    st[1][1] = (half - (float)t->tlo / 4) / (float)height;
}

/* -- the RDP's modes for the card --------------------------------------------- */

static void set(hle *h, const uint32_t w[2])
{
    const uint32_t cycles = rdp_set(h->n, h->r, w);
    h->rcp += cycles;
    h->work += cycles / 64;
    h->old = true;
}

/* What selector x of the combiner's step c takes as its input k: a, b, c or d */
static uint8_t input(hle *h, unsigned x, unsigned c, unsigned k, bool alpha)
{
    /* the textures: one step has only the first; the second of two finds them one place on, the first again as its second */
    const uint8_t second = h->modes.cycle == CYCLE_2 ? HLE_TEXEL1 : HLE_TEXEL;
    const uint8_t inputs[8] = {HLE_COMBINED, c && h->modes.cycle == CYCLE_2 ? HLE_TEXEL1 : HLE_TEXEL, c ? HLE_TEXEL : second, HLE_PRIM, HLE_SHADE, HLE_ENV, HLE_ONE, HLE_ZERO};
    if (alpha) {
        if (k != 2 || (x && x != 6)) return inputs[x];
    } else {
        if (x < 6 || (x == 6 && (k == 0 || k == 3)) || (x == 7 && k == 3)) return inputs[x];
        if (k != 2 && x > 7) return HLE_ZERO;
        if (k == 2 && x > 15) return HLE_ZERO;
        if (k == 2 && x == 7) return HLE_COMBINED | HLE_ALPHA;
        if (k == 2 && x > 7 && x < 13) return inputs[x - 7] | HLE_ALPHA;
    }
    unknown(h, 0xfc000000 | k << 8 | x);                         /* shortcut: LOD, noise, keys, K4 and K5, the same */
    return HLE_ZERO;
}

static void combiner(hle *h, const uint8_t x[4], unsigned c, bool alpha, uint8_t to[4])
{
    for (unsigned k = 0; k < 4; ++k) to[k] = input(h, x[k], c, k, alpha);
    if (to[0] == to[1] || to[2] == HLE_ZERO) to[0] = to[1] = to[2] = HLE_ZERO;
}

/* A step of the blender that leaves the pixel as it is */
static bool passes(const uint8_t b[4]) { return !b[2] && ((b[1] == 3 && b[3] == 2) || (!b[0] && !b[3])); }

/* The blender's last step, the image's part of it done by the card. Without FORCE_BL it is for edges alone, where the
 * RDP's coverage says how much and the VI softens them: only coverage made of alpha (cut) does it here, and not if depth
 * is written, as what is behind may be drawn later. */
static uint32_t blending(hle *h, const modes *m, hle_pipeline *p)
{
    const uint8_t *b = m->blend[m->cycle == CYCLE_2];            /* p, a, m, b: p * a + m * b */
    if (!m->force_blend) return m->cvg_alpha && !m->z_update ? HLE_BY_ALPHA << 2 | HLE_BY_REST : HLE_OPAQUE;
    if (b[0] != 1 && b[2] != 1) {
        if (!passes(b)) memcpy(p->mix, b, 4), p->mixes = true;
        return HLE_OPAQUE;
    }
    const uint32_t alpha = m->alpha_cvg && !m->cvg_alpha ? HLE_BY_ONE : HLE_BY_ALPHA, rest = alpha == HLE_BY_ONE ? HLE_BY_ZERO : HLE_BY_REST;
    const uint32_t first = b[1] == 3 ? HLE_BY_ZERO : alpha, last = b[3] == 2 ? HLE_BY_ONE : b[3] == 3 ? HLE_BY_ZERO : rest;
    if (b[0] == b[2]) return HLE_BY_ONE;
    if ((b[0] | b[2]) != 1 || (b[1] && b[1] != 3)) unknown(h, 0xef000000);  /* shortcut: fog's colour or the shade's alpha here */
    return b[2] == 1 ? first << 2 | last : last << 2 | first;
}

/* The time of what was drawn with `modes` */
static void count_time(hle *h)
{
    if (h->pixels) h->rcp += rdp_time(h->n, h->r, &h->modes, h->lines, h->pixels);
    h->lines = h->pixels = 0;
}

static void rgba(uint8_t to[4], uint32_t v) { to[0] = (uint8_t)(v >> 24), to[1] = (uint8_t)(v >> 16), to[2] = (uint8_t)(v >> 8), to[3] = (uint8_t)v; }

/* `now`, for a primitive with the registers as they are. nearest: whatever they say, no filter. */
static void prepare(hle *h, unsigned tile, bool nearest)
{
    if (!h->old && tile == h->now_tile && nearest == h->nearest) return;
    const rdp *r = h->r;
    count_time(h);
    const modes *m = &h->modes;
    h->modes = rdp_modes(r);
    h->old = false;
    h->split = true;
    h->now_tile = tile;
    h->nearest = nearest;

    hle_draw d = {.kind = HLE_TRIANGLES, .image = image_id(h), .blend = HLE_OPAQUE};
    hle_pipeline p = {.color = {{0}}};
    if (m->cycle == CYCLE_COPY) {
        p.color[1][3] = p.alpha[1][3] = HLE_TEXEL;
        p.test = m->alpha_test;
    } else {
        for (unsigned c = m->cycle != CYCLE_2; c < 2; ++c) {
            combiner(h, m->rgb[c], c, false, p.color[c]);
            combiner(h, m->alpha[c], c, true, p.alpha[c]);
        }
        p.test = !m->alpha_test ? 0 : m->alpha_dither ? 2 : r->blend & 0xff ? 1 : 0;
        if (m->cycle == CYCLE_2 && !passes(m->blend[0])) {
            if (m->blend[0][0] == 1 || m->blend[0][2] == 1) unknown(h, 0xef000001);  /* shortcut: the image in the first step */
            else memcpy(p.mix, m->blend[0], 4), p.mixes = true;
        }
        d.blend = blending(h, m, &p);
        p.cut = !m->cvg_alpha ? 0 : d.blend == HLE_OPAQUE ? 4 : 1;
        const bool alpha = p.test || p.cut || (p.mixes && !p.mix[1]) || d.blend != HLE_OPAQUE;
        bool combined = alpha;
        for (unsigned k = 0; k < 4; ++k) combined |= p.color[1][k] == (HLE_COMBINED | HLE_ALPHA);
        if (!combined) memset(p.alpha, 0, sizeof p.alpha);       /* nobody asks: fewer pipelines */
        const bool z = h->geometry & GEO_Z || r->mode[1] & 4;
        if (z) d.depth = (m->z_compare ? HLE_Z_TEST : 0) | (m->z_update ? HLE_Z_WRITE : 0) | (m->z_compare && m->z_mode == 3 ? HLE_Z_DECAL : 0);
    }
    d.pipeline = pipeline_id(h, &p);
    const image *to = &h->image[d.image];
    const uint32_t right = least((float)((r->sxhi + 3) >> 2), (float)to->width), bottom = least((float)((r->syhi + 3) >> 2), (float)to->height);
    d.x = (uint32_t)r->sxlo >> 2;
    d.y = (uint32_t)r->sylo >> 2;
    d.width = right > d.x ? right - d.x : 0;
    d.height = bottom > d.y ? bottom - d.y : 0;
    h->now = d;

    unsigned inputs = 0;                                         /* a bit for each that is used */
    for (unsigned c = 0; c < 2; ++c)
        for (unsigned k = 0; k < 4; ++k) inputs |= 1u << (p.color[c][k] & 7) | 1u << p.alpha[c][k];
    if (tile < NO_TILE && inputs & (1 << HLE_TEXEL | 1 << HLE_TEXEL1)) use_tile(h, &r->tile[tile], m->quad && !nearest, &h->now.texture, &h->now.sampling, h->st);
    if (tile < NO_TILE && inputs & 1 << HLE_TEXEL1) {
        float st[2][2];
        use_tile(h, &r->tile[(tile + 1) & 7], m->quad && !nearest, &h->now.texture1, &h->now.sampling1, st);
        for (unsigned i = 0; i < 2; ++i) h->now.st1[i] = st[i][0] / h->st[i][0], h->now.st1[2 + i] = st[i][1] - h->st[i][1] * h->now.st1[i];
    }

    h->prim_z = r->mode[1] & 4 ? (float)r->prim_z / 2147483648.0f : -1;
    rgba(h->same.prim, r->prim);
    rgba(h->same.env, r->env);
    rgba(h->same.fog, r->fog);
    h->same.test = m->cycle == CYCLE_COPY ? 128 : r->blend & 0xff;
}

/* -- primitives ---------------------------------------------------------------- */

static void drawn(hle *h, float lines, float pixels)
{
    ++h->primitives;
    h->lines += (uint32_t)lines + 1;
    h->pixels += (uint32_t)pixels;
}

/* The part of a triangle in front of the eye, on the image: its corners, up to 4 */
static unsigned in_front(const hle *h, const point *const p[3], float x[4], float y[4])
{
    const float near_plane = h->view[5] - h->view[2];            /* the depth there */
    unsigned count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        const float *a = p[i]->at, *b = p[(i + 1) % 3]->at;
        const float from = a[2] - a[3] * near_plane, to = b[2] - b[3] * near_plane;
        if (!(p[i]->out & OUT_NEAR)) x[count] = p[i]->x, y[count++] = p[i]->y;
        if (!(p[i]->out & OUT_NEAR) == !(p[(i + 1) % 3]->out & OUT_NEAR) || from == to) continue;
        const float part = from / (from - to), w = a[3] + part * (b[3] - a[3]);
        if (w > 0) x[count] = (a[0] + part * (b[0] - a[0])) / w, y[count++] = (a[1] + part * (b[1] - a[1])) / w;
    }
    return count;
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
    const float lines = bottom - top, pixels = least(fabsf(turn) / 2, (right - left) * lines);
    const bool behind = (p[0]->out | p[1]->out | p[2]->out) & OUT_NEAR;
    prepare(h, h->tile, false);
    drawn(h, lines, pixels);
    hle_vertex *v = append(h, 3);
    for (unsigned i = 0; i < 3; ++i, ++v) {
        *v = h->same;
        memcpy(v->at, p[i]->at, sizeof v->at);
        if (h->prim_z >= 0) v->at[2] = h->prim_z * v->at[3];
        v->st[0] = p[i]->s * h->st[0][0] + h->st[0][1];
        v->st[1] = p[i]->t * h->st[1][0] + h->st[1][1];
        if (h->geometry & GEO_SHADE) memcpy(v->shade, p[h->geometry & GEO_SMOOTH ? i : 0]->shade, 4);
        v->behind = behind ? 255 : 0;
    }
}

/* A rectangle of `now`; st at its left, top, right and bottom, in 32nds of a texel. flipped: s goes down. */
static void quad(hle *h, const float at[4], const float st[4], bool flipped)
{
    const rdp *r = h->r;
    const float x0 = most(at[0], (float)r->sxlo / 4), y0 = most(at[1], (float)r->sylo / 4);
    const float x1 = least(at[2], (float)r->sxhi / 4), y1 = least(at[3], (float)r->syhi / 4);
    if (!(x0 < x1 && y0 < y1)) return;
    drawn(h, y1 - y0, (x1 - x0) * (y1 - y0));
    hle_vertex *v = append(h, 6);
    for (unsigned i = 0; i < 6; ++i, ++v) {
        const unsigned x = i % 2 ? 2 : 0, y = (i + 1) / 3 % 2 ? 3 : 1;  /* left top, right top, left bottom; right bottom... */
        *v = h->same;
        v->at[0] = at[x];
        v->at[1] = at[y];
        v->at[2] = h->prim_z >= 0 ? h->prim_z : 0;
        v->at[3] = 1;
        v->st[0] = st[flipped ? y - 1 : x] * h->st[0][0] + h->st[0][1];
        v->st[1] = st[flipped ? x + 1 : y] * h->st[1][0] + h->st[1][1];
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
    h->rcp += ((uint64_t)(d.width * d.height) << r->color_size >> 4) + 12 * d.height;
}

/* Rectangle commands: w the first two words; the texture's coordinates and steps, if it has one */
static void rectangle(hle *h, const uint32_t w[2], uint32_t st, uint32_t steps, bool textured)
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
    prepare(h, textured ? w[1] >> 24 & 7 : NO_TILE, same);
    float s = (float)((int32_t)st >> 16), t = (float)(int16_t)st;
    if (h->now.sampling & HLE_SMOOTH) s -= ds / 2, t -= dt / 2;  /* the RDP samples at a pixel's corner */
    const float across = at[2] - at[0], down = at[3] - at[1];
    quad(h, at, (float[4]){s, t, s + ds * (flipped ? down : across), t + dt * (flipped ? across : down)}, flipped);
}

/* S2DEX2's backgrounds, a picture of any size in RDRAM: uObjBg, or uObjScaleBg */
static void background(hle *h, uint32_t a, bool scaled)
{
    const rdp *r = h->r;
    const uint8_t *bg = ram(h, a, 40);
    if (!bg) return;
    const unsigned width = be16(bg + 2) >> 2, height = be16(bg + 10) >> 2, size = bg[23] & 3;
    const uint32_t row = width << size >> 1;
    const uint8_t *from = ram(h, address(h, be32(bg + 16)), row * height);
    const bool tlut = r->mode[0] >> 15 & 1;
    if (!from || width - 1 > 1023 || height - 1 > 1023 || size == 3 || row > (tlut ? 0x800 : 0x1000)) {
        unknown(h, 0x09000000 | size);                           /* shortcut: 32 bits a texel, larger ones, when a game has them */
        return;
    }
    prepare(h, NO_TILE, false);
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
        h->card->texture(h->card, h->now.texture, h->rgba, width, height);
    }
    h->now.sampling = smooth ? HLE_SMOOTH : 0;                   /* it starts again after its end */
    h->st[0][0] = 1 / (float)width, h->st[1][0] = 1 / (float)height, h->st[0][1] = h->st[1][1] = 0;
    const float x = s16(bg + 4) / 4, y = s16(bg + 12) / 4;
    float across = (float)be16(bg + 6) / 4, down = (float)be16(bg + 14) / 4;
    if (scaled) across = least(across, (float)(width - 1) / du), down = least(down, (float)(height - 1) / dv);  /* its last ones only for the filter */
    float u = (float)be16(bg) / 32, v = (float)be16(bg + 8) / 32;
    if (smooth) u += (1 - du) / 2, v += (1 - dv) / 2;
    const bool turned = be16(bg + 26) & 1;
    quad(h, (float[4]){x, y, x + across, y + down}, (float[4]){turned ? u + du * across : u, v, turned ? u : u + du * across, v + dv * down}, false);
    h->old = true;                                               /* `now` has this texture, which no register says */
}

/* S2DEX2's uObjTxtr: only palettes */
static void load_object(hle *h, uint32_t a)
{
    const uint8_t *p = ram(h, a, 24);
    if (!p) return;
    if (be32(p) != 0x30) {
        unknown(h, 0x05000000);                                  /* shortcut: sprites' textures, with the sprites */
        return;
    }
    const uint32_t commands[3][2] = {{0xfd100000, address(h, be32(p + 4))}, {0xf5000000 | (be16(p + 8) & 0x1ff), 0x07000000},
                                     {0xf0000000, 0x07000000 | (be16(p + 10) & 0x3ff) << 14}};
    for (unsigned i = 0; i < 3; ++i) set(h, commands[i]);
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
        p->out = (uint8_t)((c[0] < -w) | (c[0] > w) << 1 | (c[1] < -w) << 2 | (c[1] > w) << 3 | (c[2] < -w || w <= 0) << 4 | (c[2] > w) << 5);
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
    case 0x04: case 0x0e: break;                                 /* clipping and 1/w: only the RSP's own precision */
    case 0x06: h->segment[offset / 4 % 16] = v & 0xffffff; break;
    case 0x08: h->fog[0] = (float)((int32_t)v >> 16), h->fog[1] = (float)(int16_t)v; break;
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
    switch (which >> 16 & 0xff) {
    case 0x10: rgba(p->shade, v); break;
    case 0x14: p->s = (float)((int32_t)v >> 16), p->t = (float)(int16_t)v; break;
    default: unknown(h, 0x02000000 | which);                     /* shortcut: its place on the screen, when a game needs it */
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
    return p->out & OUT_NEAR || p->at[2] / p->at[3] * (1024 * 65536.0f) < (float)(int32_t)z;
}

static int ucode_at(const hle *h, uint32_t data)
{
    static const char names[2][38] = {"RSP Gfx ucode F3DEX       fifo 2.04H ", "RSP Gfx ucode S2DEX       fifo 2.04  "};
    const uint8_t *p = ram(h, data & 0xffffff, 0x800);
    for (unsigned i = 0; p && i < 0x800 - 37; ++i)
        for (unsigned k = 0; k < 2; ++k) if (p[i] == 'R' && !memcmp(p + i, names[k], 37)) return k ? S2DEX2 : F3DEX2;
    return UNKNOWN;
}

static void other_mode(hle *h, unsigned which, uint32_t w0, uint32_t w1)
{
    const unsigned bits = (w0 & 31) + 1, at = 32 - (w0 >> 8 & 31) - bits;
    const uint32_t mask = at < 32 ? (uint32_t)((1ull << bits) - 1) << at : 0;
    h->r->mode[which] = (h->r->mode[which] & ~mask) | (w1 & mask);
}

static void run_list(hle *h, uint32_t pc)
{
    uint32_t back[LISTS];
    unsigned deep = 0;
    for (; h->work < MOST_WORK; ++h->work, ++h->commands) {
        const uint8_t *at = ram(h, pc, 8);
        if (!at) return;
        uint32_t w[2] = {be32(at), be32(at + 4)};
        unsigned c = w[0] >> 24;
        pc += 8;
        if (h->ucode == S2DEX2 && c < 0x10) c |= 0x100;
        bool ends = false;
        switch (c) {
        case 0x00: case 0x100: case 0xe0: case 0xe6: case 0xe7: case 0xe8: h->rcp += c < 0xe1 ? 0 : 36; break;  /* nothing; the RDP's waits */
        case 0x01: load_points(h, address(h, w[1]), (w[0] >> 1 & 127) - (w[0] >> 12 & 255), w[0] >> 12 & 255); break;
        case 0x02: modify_point(h, w[0], w[1]); break;
        case 0x03: ends = unseen(h, (w[0] & 0xffff) / 2, (w[1] & 0xffff) / 2); break;
        case 0x04: if (nearer(h, (w[0] & 0xfff) / 2, w[1])) pc = address(h, h->half); break;
        case 0x05: triangle(h, w[0]); break;
        case 0x06: case 0x07: triangle(h, w[0]), triangle(h, w[1]); break;
        case 0x105: load_object(h, address(h, w[1])); break;
        case 0x109: case 0x10a: background(h, address(h, w[1]), c == 0x109); break;
        case 0x10b: break;                                       /* how sprites' edges are drawn */
        case 0xd5: h->mvp_old = true; break;
        case 0xd7:
            h->scale[0] = (float)(w[1] >> 16) / 65536, h->scale[1] = (float)(w[1] & 0xffff) / 65536;
            h->tile = w[0] >> 8 & 7;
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
        case 0xde:
            if (!(w[0] >> 16 & 255)) {
                if (deep == LISTS) return;
                back[deep++] = pc;
            }
            pc = address(h, w[1]);
            break;
        case 0xdf: ends = true; break;
        case 0xe1: h->half = w[1]; break;
        case 0xe2: case 0xe3: other_mode(h, c == 0xe2, w[0], w[1]), h->old = true; break;
        case 0xe4: case 0xe5: h->rect[0] = w[0], h->rect[1] = w[1]; break;  /* the rest comes in 0xe1 and 0xf1 */
        case 0xf1: if (h->rect[0]) rectangle(h, h->rect, h->half, w[1], true), h->rect[0] = 0; break;
        case 0xf6: rectangle(h, w, 0, 0, false); break;
        case 0xe9: h->synced = true; break;
        case 0xfd: case 0xfe: case 0xff: w[1] = address(h, w[1]);  /* fallthrough */
        case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: case 0xf0: case 0xf2: case 0xf3: case 0xf4: case 0xf5:
        case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc:
            set(h, w);
            break;
        default: unknown(h, w[0]);
        }
        if (ends) {
            if (!deep) return;
            pc = back[--deep];
        }
    }
}

/* -- the machine's side ------------------------------------------------------------- */

void hle_start(N64 *n)
{
    hle *h = n->hle;
    const uint8_t *task = n->sp_mem + 0xfc0;                     /* libultra's OSTask: type, flags; +18 the microcode's data, +30 the list */
    if (n->rsp.pc || be32(task) != 1 || be32(task + 4) & 1 || ucode_at(h, be32(task + 0x18)) != F3DEX2) return;  /* flags & 1: goes on after a yield */
    rdp_flush(n);                                                /* what the RDP itself still has to draw goes by the registers before */
    if (h->beside) h->own = n->rdp;
    h->r = h->beside ? &h->own : &n->rdp;
    h->ucode = F3DEX2;
    memset(h->segment, 0, sizeof h->segment);
    memset(&h->same, 0, sizeof h->same);
    h->geometry = h->deep = h->lights = h->tile = h->half = h->rect[0] = 0;
    h->mvp_old = h->lights_old = h->old = true;
    h->synced = false;
    h->primitives = h->triangles = h->commands = h->work = 0;
    h->rcp = 0;
    ++h->time;
    run_list(h, be32(task + 0x30) & 0xffffff);
    count_time(h);
    flush(h);
    ++h->counts.tasks;
    h->counts.commands += h->commands;
    h->counts.triangles += h->triangles;
    h->counts.drawn += h->primitives;
    if (h->beside) return;
    /* About as long as the RSP and the RDP would take, so that the game goes on as fast. The RSP's is fitted to 1,322
     * tasks of Kirby 64: 8,000 cycles off on average, of 158,000. shortcut: other games' tasks may be further off */
    const uint64_t rsp = 150ull * h->commands + 7ull * h->triangles + 210ull * h->primitives + 1000;
    const uint64_t rdp = (h->rcp + 12ull * h->primitives) * 3 / 2;
    n->hle_due = n->cpu.cycles + rsp;
    if (!h->synced) return;
    n->rdp.busy = (n->cpu.cycles + (rdp > rsp ? rdp : rsp)) * 2;
    n64_rdp_sync(n);
}

bool hle_show(N64 *n, const scan *c, int start, unsigned height)
{
    hle *h = n->hle;
    h->shown = true;
    if (!c->lines) return h->card->show(h->card, 0, NULL), !h->beside;
    const uint32_t origin = (uint32_t)c->from.line, size = c->from.size;
    unsigned id = HLE_IMAGES;                                    /* the image it starts in: two may lie closer than one is high */
    for (unsigned i = 0; i < HLE_IMAGES; ++i) {
        const image *m = &h->image[i];
        if (m->width && origin >= m->addr && origin < m->addr + m->width * m->height * size && (id == HLE_IMAGES || m->addr > h->image[id].addr)) id = i;
    }
    if (id == HLE_IMAGES) return h->shown = false;
    const image *m = &h->image[id];
    const uint32_t pixel = (origin - m->addr) / size;
    const float x = (float)(pixel % m->width), y = (float)(pixel / m->width), across = (float)m->width * 1024, down = (float)m->height * 1024;
    const float rows = (float)c->from.step / (float)size / (float)m->width;  /* of the image, a row of the VI's */
    h->card->show(h->card, id, &(hle_view){
        {(x * 1024 + (float)((c->first - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)c->ys * rows) / down,
         (x * 1024 + (float)((c->last - c->hstart) * c->xadd + c->xs)) / across, (y * 1024 + (float)(c->ys + c->lines * c->yadd) * rows) / down},
        {(float)c->first / WIDTH, (float)start / (float)height, (float)c->last / WIDTH, (float)(start + c->lines) / (float)height}});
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
