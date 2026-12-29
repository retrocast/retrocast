/* LZMA, FLAC and Zstandard decoders (unpack.h), written from their descriptions: Igor Pavlov's LZMA specification
 * (public domain), RFC 9639 and RFC 8878. Small parts of a disc are unpacked one at a time, so they favour size. */
#include "unpack.h"

#include <stdlib.h>
#include <string.h>

/* ---- LZMA ---- */

typedef struct {
    const uint8_t *in, *end;
    uint32_t range, code;
    int bad;
} Range;

static void normalize(Range *r) {
    if (r->range >> 24) return;
    r->range <<= 8;
    if (r->in == r->end) r->bad = 1;
    r->code = r->code << 8 | (r->in < r->end ? *r->in++ : 0);
}

static unsigned rc_bit(Range *r, uint16_t *p) {
    normalize(r);
    const uint32_t bound = (r->range >> 11) * *p;
    if (r->code < bound) return r->range = bound, *p = (uint16_t)(*p + ((2048 - *p) >> 5)), 0;
    r->range -= bound, r->code -= bound;
    *p = (uint16_t)(*p - (*p >> 5));
    return 1;
}

static uint32_t rc_plain(Range *r, int bits) {  /* bits of even odds */
    uint32_t v = 0;
    while (bits--) {
        normalize(r);
        r->range >>= 1;
        const uint32_t one = r->code >= r->range;
        if (one) r->code -= r->range;
        v = v << 1 | one;
    }
    return v;
}

static unsigned rc_tree(Range *r, uint16_t *p, int bits) {
    unsigned m = 1;
    for (int i = 0; i < bits; i++) m = m << 1 | rc_bit(r, &p[m]);
    return m - (1u << bits);
}

static uint32_t rc_reverse(Range *r, uint16_t *p, int bits) {  /* the lowest bit first */
    uint32_t v = 0;
    for (unsigned m = 1, i = 0; i < (unsigned)bits; i++) {
        const unsigned b = rc_bit(r, &p[m]);
        m = m << 1 | b, v |= b << i;
    }
    return v;
}

typedef struct { uint16_t choice, choice2, low[4][8], mid[4][8], high[256]; } Lengths;

typedef struct {
    uint16_t literal[8][0x300], match[12][4], rep[12], rep0[12], rep1[12], rep2[12], rep0_long[12][4];
    uint16_t slot[4][64], special[115], align[16];
    Lengths length, rep_length;
} Odds;

static unsigned length_of(Range *r, Lengths *l, unsigned where) {
    if (!rc_bit(r, &l->choice)) return rc_tree(r, l->low[where], 3);
    if (!rc_bit(r, &l->choice2)) return 8 + rc_tree(r, l->mid[where], 3);
    return 16 + rc_tree(r, l->high, 8);
}

int lzma_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size) {
    if (n < 5 || in[0]) return -1;
    Range r = {in + 5, in + n, 0xFFFFFFFF, (uint32_t)in[1] << 24 | (uint32_t)in[2] << 16 | (uint32_t)in[3] << 8 | in[4], 0};
    Odds o;
    for (size_t i = 0; i < sizeof o / 2; i++) ((uint16_t *)&o)[i] = 1024;
    uint32_t rep[4] = {0};  /* the last distances, less one */
    unsigned state = 0;     /* below 7: the last was a literal */
    size_t at = 0;
    while (at < size && !r.bad) {
        const unsigned where = at & 3;
        if (!rc_bit(&r, &o.match[state][where])) {
            uint16_t *p = o.literal[at ? out[at - 1] >> 5 : 0];
            unsigned m = 1;
            if (state >= 7) {
                if (rep[0] >= at) return -1;
                unsigned was = out[at - rep[0] - 1];
                do {
                    const unsigned expected = was >> 7 & 1, b = rc_bit(&r, &p[(1 + expected) << 8 | m]);
                    was <<= 1, m = m << 1 | b;
                    if (b != expected) break;
                } while (m < 0x100);
            }
            while (m < 0x100) m = m << 1 | rc_bit(&r, &p[m]);
            out[at++] = (uint8_t)m;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        size_t length;
        if (!rc_bit(&r, &o.rep[state])) {
            rep[3] = rep[2], rep[2] = rep[1], rep[1] = rep[0];
            length = length_of(&r, &o.length, where);
            const unsigned slot = rc_tree(&r, o.slot[length < 4 ? length : 3], 6);
            rep[0] = slot;
            if (slot >= 4) {
                const int bits = (int)(slot >> 1) - 1;
                rep[0] = (2 | (slot & 1)) << bits;
                if (slot < 14) rep[0] += rc_reverse(&r, o.special + rep[0] - slot, bits);
                else rep[0] += rc_plain(&r, bits - 4) << 4, rep[0] += rc_reverse(&r, o.align, 4);
            }
            state = state < 7 ? 7 : 10;
        } else {
            if (!rc_bit(&r, &o.rep0[state])) {
                if (!rc_bit(&r, &o.rep0_long[state][where])) {
                    if (rep[0] >= at) return -1;
                    out[at] = out[at - rep[0] - 1], at++;
                    state = state < 7 ? 9 : 11;
                    continue;
                }
            } else {
                const int which = !rc_bit(&r, &o.rep1[state]) ? 1 : !rc_bit(&r, &o.rep2[state]) ? 2 : 3;
                const uint32_t distance = rep[which];
                for (int i = which; i; i--) rep[i] = rep[i - 1];
                rep[0] = distance;
            }
            length = length_of(&r, &o.rep_length, where);
            state = state < 7 ? 8 : 11;
        }
        length += 2;
        if (rep[0] >= at || length > size - at) return -1;
        for (; length; length--, at++) out[at] = out[at - rep[0] - 1];
    }
    return r.bad ? -1 : 0;
}

/* ---- FLAC ---- */

typedef struct {
    const uint8_t *in;
    size_t bits, at;  /* in bits */
    int bad;
} Bits;

static uint32_t get(Bits *b, int n) {  /* up to 32, the highest first */
    if (b->bits - b->at < (size_t)n) return b->bad = 1, 0;
    uint64_t v = 0;
    const size_t first = b->at >> 3, last = (b->at + (size_t)n + 7) >> 3;
    for (size_t i = first; i < last; i++) v = v << 8 | b->in[i];
    b->at += (size_t)n;
    return (uint32_t)(v >> (last * 8 - b->at) & ((1ull << n) - 1));
}
static int32_t get_signed(Bits *b, int n) {
    const uint32_t v = get(b, n);
    return n && v >> (n - 1) ? (int32_t)((int64_t)v - ((int64_t)1 << n)) : (int32_t)v;
}

enum { FLAC_BLOCK = 65536 };

static void residual(Bits *b, int32_t *s, uint32_t n, int order) {
    const uint32_t kind = get(b, 2), parts = 1u << get(b, 4);
    if (kind > 1 || n % parts || n / parts < (uint32_t)order) { b->bad = 1; return; }
    uint32_t i = (uint32_t)order;
    for (uint32_t p = 1; p <= parts && !b->bad; p++) {
        const uint32_t end = n / parts * p, k = get(b, 4 + (int)kind);
        if (k == (kind ? 31 : 15)) {  /* as they are */
            const int width = (int)get(b, 5);
            while (i < end && !b->bad) s[i++] = get_signed(b, width);
            continue;
        }
        while (i < end && !b->bad) {
            uint32_t high = 0;
            while (!get(b, 1) && !b->bad) high++;
            const uint32_t v = high << k | get(b, (int)k);
            s[i++] = (int32_t)(v >> 1) ^ -(int32_t)(v & 1);
        }
    }
}

static void subframe(Bits *b, int32_t *s, uint32_t n, int width) {
    static const int8_t FIXED[5][4] = {{0}, {1}, {2, -1}, {3, -3, 1}, {4, -6, 4, -1}};
    if (get(b, 1)) { b->bad = 1; return; }
    const unsigned kind = get(b, 6);
    int wasted = 0;
    if (get(b, 1)) for (wasted = 1; !get(b, 1) && !b->bad;) wasted++;
    if (b->bad || wasted >= width) { b->bad = 1; return; }
    width -= wasted;
    if (kind == 0) {
        const int32_t v = get_signed(b, width);
        for (uint32_t i = 0; i < n; i++) s[i] = v;
    } else if (kind == 1) {
        for (uint32_t i = 0; i < n && !b->bad; i++) s[i] = get_signed(b, width);
    } else if ((kind >= 8 && kind <= 12) || kind >= 32) {
        const int order = (int)(kind >= 32 ? kind - 31 : kind - 8);
        int32_t by[32] = {0};
        int shift = 0;
        if ((uint32_t)order > n) { b->bad = 1; return; }
        for (int i = 0; i < order; i++) s[i] = get_signed(b, width);
        if (kind >= 32) {
            const int precision = (int)get(b, 4) + 1;
            shift = get_signed(b, 5);
            if (precision == 16 || shift < 0) { b->bad = 1; return; }
            for (int i = 0; i < order; i++) by[i] = get_signed(b, precision);
        } else {
            for (int i = 0; i < order; i++) by[i] = FIXED[order][i];
        }
        residual(b, s, n, order);
        if (b->bad) return;
        for (uint32_t i = (uint32_t)order; i < n; i++) {
            int64_t sum = 0;
            for (int k = 0; k < order; k++) sum += (int64_t)by[k] * s[i - 1 - (uint32_t)k];
            s[i] = (int32_t)(uint32_t)((uint64_t)(sum >> shift) + (uint64_t)(int64_t)s[i]);
        }
    } else {
        b->bad = 1;
    }
    for (uint32_t i = 0; wasted && i < n; i++) s[i] = (int32_t)((uint32_t)s[i] << wasted);
}

int flac_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size, size_t *used) {
    int32_t *s = malloc(2 * FLAC_BLOCK * sizeof *s);
    Bits b = {in, n * 8, 0, !s || size % 4};
    for (size_t left = size / 4; left && !b.bad;) {
        const uint32_t head = get(&b, 32), block = head >> 12 & 15, rate = head >> 8 & 15, channels = head >> 4 & 15, depth = head >> 1 & 7;
        if (head >> 17 != 0x7FFC || !block || rate == 15 || (depth && depth != 4) || (channels != 1 && (channels < 8 || channels > 10))) break;
        const uint32_t first = get(&b, 8);  /* the frame's number, as UTF-8 writes one: not needed */
        for (uint32_t bit = 0x40; first & 0x80 && first & bit; bit >>= 1) get(&b, 8);
        const uint32_t count = block == 1 ? 192 : block < 6 ? 144u << block : block == 6 ? get(&b, 8) + 1 : block == 7 ? get(&b, 16) + 1 : 1u << block;
        if (rate >= 12) get(&b, rate == 12 ? 8 : 16);
        get(&b, 8);  /* the CRCs are not looked at: the CHD has its own */
        if (b.bad || count > left) break;
        subframe(&b, s, count, 16 + (channels == 9));
        if (!b.bad) subframe(&b, s + FLAC_BLOCK, count, 16 + (channels == 8 || channels == 10));
        b.at = (b.at + 7) & ~(size_t)7;
        get(&b, 16);
        if (b.bad) break;
        for (uint32_t i = 0; i < count; i++, out += 4) {
            uint32_t l = (uint32_t)s[i], r = (uint32_t)s[FLAC_BLOCK + i];
            if (channels == 8) r = l - r;
            else if (channels == 9) l += r;
            else if (channels == 10) {
                const uint32_t mid = l << 1 | (r & 1);
                l = (uint32_t)((int32_t)(mid + r) >> 1), r = (uint32_t)((int32_t)(mid - r) >> 1);
            }
            out[0] = (uint8_t)(l >> 8), out[1] = (uint8_t)l, out[2] = (uint8_t)(r >> 8), out[3] = (uint8_t)r;
        }
        left -= count;
        if (!left) return free(s), *used = b.at >> 3, 0;
    }
    free(s);
    return -1;
}

/* ---- Zstandard ---- */

typedef struct { uint8_t symbol, bits; uint16_t base; } Cell;
typedef struct { int log; Cell cell[512]; } Fse;  /* log -1: none yet */

enum { ZSTD_BLOCK = 128 << 10 };

typedef struct {
    Fse table[3];                  /* literal lengths, offsets, match lengths */
    int huff_log;                  /* 0: none yet */
    struct { uint8_t symbol, bits; } huff[2048];
    uint32_t rep[3];
    uint8_t literal[ZSTD_BLOCK];
} Zstd;

static int top_bit(uint32_t v) {
    int n = -1;
    while (v) v >>= 1, n++;
    return n;
}

/* n bits (up to 32) at bit `at` of in, the lowest first; those before its start are zeroes. */
static uint32_t bits_at(const uint8_t *in, long at, int n) {
    if (at < 0) return at + n <= 0 ? 0 : (uint32_t)((uint64_t)bits_at(in, 0, (int)(at + n)) << -at);
    if (!n) return 0;
    uint64_t v = 0;
    const long first = at >> 3, last = (at + n - 1) >> 3;
    for (long i = last; i >= first; i--) v = v << 8 | in[i];
    return (uint32_t)(v >> (at & 7) & ((1ull << n) - 1));
}

/* A stream read from its end: *at is the bits left, and goes below 0 when more are taken than there are. */
static uint32_t back(const uint8_t *in, long *at, int n) {
    *at -= n;
    return *at < -64 ? 0 : bits_at(in, *at, n);
}
static long back_start(const uint8_t *in, size_t n) { return n && in[n - 1] ? (long)(n - 1) * 8 + top_bit(in[n - 1]) : -1; }

static int fse_build(Fse *t, const int16_t *odds, int symbols, int log) {
    const int size = 1 << log, step = (size >> 1) + (size >> 3) + 3;
    uint16_t next[256];
    int high = size, at = 0;
    for (int s = 0; s < symbols; s++)
        if (odds[s] == -1) t->cell[--high].symbol = (uint8_t)s, next[s] = 1;
    for (int s = 0; s < symbols; s++) {
        if (odds[s] <= 0) continue;
        next[s] = (uint16_t)odds[s];
        for (int i = 0; i < odds[s]; i++) {
            t->cell[at].symbol = (uint8_t)s;
            do at = (at + step) & (size - 1); while (at >= high);
        }
    }
    if (at) return -1;
    for (int i = 0; i < size; i++) {
        const int n = next[t->cell[i].symbol]++, bits = log - top_bit((uint32_t)n);
        t->cell[i].bits = (uint8_t)bits, t->cell[i].base = (uint16_t)((n << bits) - size);
    }
    return t->log = log, 0;
}

/* A table's description at in: the bytes it takes, or -1. */
static long fse_read(Fse *t, const uint8_t *in, size_t n, int most_log, int most_symbols) {
    int16_t odds[256];
    long at = 4;
    const long end = (long)n * 8;
    if (!n) return -1;
    const int log = (in[0] & 15) + 5;
    int left = 1 << log, symbols = 0;
    if (log > most_log) return -1;
    while (left > 0) {
        const int bits = top_bit((uint32_t)left + 1) + 1;
        if (symbols >= most_symbols || at >= end) return -1;
        uint32_t v = bits_at(in, at, at + bits <= end ? bits : (int)(end - at));
        const uint32_t low = (1u << (bits - 1)) - 1, spare = (1u << bits) - 1 - ((uint32_t)left + 1);
        at += bits;
        if ((v & low) < spare) at--, v &= low;  /* a small value takes a bit less */
        else if (v > low) v -= spare;
        const int p = (int)v - 1;
        left -= p < 0 ? 1 : p;
        odds[symbols++] = (int16_t)p;
        if (!p)
            for (uint32_t zeroes = 3; zeroes == 3;) {
                if (at + 2 > end) return -1;
                zeroes = bits_at(in, at, 2), at += 2;
                for (uint32_t i = 0; i < zeroes; i++) {
                    if (symbols >= most_symbols) return -1;
                    odds[symbols++] = 0;
                }
            }
    }
    if (left || at > end || fse_build(t, odds, symbols, log)) return -1;
    return (at + 7) >> 3;
}

static int fse_next(const Fse *t, unsigned *state, const uint8_t *in, long *at) {
    const Cell c = t->cell[*state];
    *state = c.base + back(in, at, c.bits);
    return c.symbol;
}

/* The literals' Huffman code at in: the bytes it takes, or -1. */
static long huff_read(Zstd *z, const uint8_t *in, size_t n) {
    uint8_t weight[256] = {0};
    int count = 0;
    if (!n) return -1;
    size_t used = 1 + (size_t)in[0];
    if (in[0] >= 128) {
        const int given = in[0] - 127;
        used = 1 + (size_t)(given + 1) / 2;
        if (used > n) return -1;
        for (; count < given; count++) weight[count] = count & 1 ? in[1 + count / 2] & 15 : in[1 + count / 2] >> 4;
    } else {
        Fse t;
        if (used > n) return -1;
        const long head = fse_read(&t, in + 1, used - 1, 6, 256);
        if (head < 0) return -1;
        const uint8_t *s = in + 1 + head;
        long at = back_start(s, used - 1 - (size_t)head);
        unsigned state[2];
        if (at < 0) return -1;
        state[0] = back(s, &at, t.log), state[1] = back(s, &at, t.log);
        if (at < 0) return -1;
        for (int k = 0;; k ^= 1) {  /* two states take turns; when the bits end, the other has the last weight */
            if (count >= 254) return -1;
            weight[count++] = (uint8_t)fse_next(&t, &state[k], s, &at);
            if (at < 0) {
                weight[count++] = t.cell[state[k ^ 1]].symbol;
                break;
            }
        }
    }
    uint32_t sum = 0;
    for (int i = 0; i < count; i++) {
        if (weight[i] > 11) return -1;
        sum += weight[i] ? 1u << (weight[i] - 1) : 0;
    }
    const int log = top_bit(sum) + 1;
    const uint32_t rest = (1u << log) - sum;  /* the last symbol's share is what is left */
    if (!sum || log > 11 || rest & (rest - 1)) return -1;
    weight[count++] = (uint8_t)(top_bit(rest) + 1);
    int at = 0;
    for (int w = 1; w <= log; w++)
        for (int s = 0; s < count; s++)
            for (int i = 0; weight[s] == w && i < 1 << (w - 1); i++, at++)
                z->huff[at].symbol = (uint8_t)s, z->huff[at].bits = (uint8_t)(log + 1 - w);
    z->huff_log = log;
    return (long)used;
}

static int huff_stream(const Zstd *z, const uint8_t *in, size_t n, uint8_t *out, size_t size) {
    long at = back_start(in, n);
    if (at < 0) return -1;
    while (size--) {
        const unsigned i = bits_at(in, at - z->huff_log, z->huff_log);
        *out++ = z->huff[i].symbol;
        if ((at -= z->huff[i].bits) < 0) return -1;
    }
    return at ? -1 : 0;
}

static uint32_t le(const uint8_t *p, int n) {
    uint32_t v = 0;
    while (n--) v = v << 8 | p[n];
    return v;
}

/* A block's literals into z->literal, *size of them: the bytes they take, or -1. */
static long literals(Zstd *z, const uint8_t *in, size_t n, uint32_t *size) {
    if (!n) return -1;
    const int kind = in[0] & 3, form = in[0] >> 2 & 3;
    if (kind < 2) {  /* as they are, or one byte repeated */
        const size_t head = form == 1 ? 2 : form == 3 ? 3 : 1;
        if (n < head) return -1;
        *size = le(in, (int)head) >> (head == 1 ? 3 : 4);
        if (*size > ZSTD_BLOCK || n - head < (kind ? 1 : *size)) return -1;
        if (kind) return memset(z->literal, in[head], *size), (long)head + 1;
        return memcpy(z->literal, in + head, *size), (long)(head + *size);
    }
    const size_t head = form < 2 ? 3 : (size_t)form + 2;
    const int bits = form < 2 ? 10 : form == 2 ? 14 : 18;
    if (n < head) return -1;
    const uint64_t sizes = (le(in, 4 < head ? 4 : (int)head) | (head == 5 ? (uint64_t)in[4] << 32 : 0)) >> 4;
    *size = (uint32_t)(sizes & ((1u << bits) - 1));
    const size_t packed = (size_t)(sizes >> bits);
    if (*size > ZSTD_BLOCK || packed > n - head) return -1;
    const uint8_t *p = in + head;
    size_t left = packed;
    if (kind == 2) {
        const long used = huff_read(z, p, left);
        if (used < 0) return -1;
        p += used, left -= (size_t)used;
    } else if (!z->huff_log) {
        return -1;
    }
    if (!form) return huff_stream(z, p, left, z->literal, *size) ? -1 : (long)(head + packed);
    const uint32_t each = (*size + 3) / 4;
    if (left < 6 || each * 3 > *size) return -1;
    const uint8_t *sizes4 = p;
    p += 6, left -= 6;
    for (int i = 0; i < 4; i++) {
        const size_t part = i < 3 ? le(sizes4 + i * 2, 2) : left;
        if (part > left || huff_stream(z, p, part, z->literal + each * (uint32_t)i, i < 3 ? each : *size - each * 3)) return -1;
        p += part, left -= part;
    }
    return (long)(head + packed);
}

static const int16_t LENGTH_ODDS[36] = {4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 2, 2,
                                        2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1};
static const int16_t OFFSET_ODDS[29] = {1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1};
static const int16_t MATCH_ODDS[53] = {1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                                       1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1};
static const uint8_t LENGTH_BITS[36] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint8_t MATCH_BITS[53] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                       0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint32_t LENGTH_BASE[36] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18,
                                         20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536};
static const uint32_t MATCH_BASE[53] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
                                        30, 31, 32, 33, 34, 35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027, 2051, 4099,
                                        8195, 16387, 32771, 65539};

/* A packed block; out[*at] on is written, up to size. */
static int block(Zstd *z, const uint8_t *in, size_t n, uint8_t *out, size_t *at, size_t size) {
    static const struct { const int16_t *odds; int symbols, log, most_log, most; } KIND[3] = {
        {LENGTH_ODDS, 36, 6, 9, 36}, {OFFSET_ODDS, 29, 5, 8, 32}, {MATCH_ODDS, 53, 6, 9, 53}};
    uint32_t left, taken = 0;
    const long head = literals(z, in, n, &left);
    if (head < 0 || (size_t)head >= n) return -1;
    in += head, n -= (size_t)head;
    uint32_t count = *in++;
    n--;
    if (count == 255) {
        if (n < 2) return -1;
        count = le(in, 2) + 0x7F00, in += 2, n -= 2;
    } else if (count >= 128) {
        if (!n) return -1;
        count = (count - 128) << 8 | *in++, n--;
    }
    if (count) {
        if (!n) return -1;
        const unsigned modes = *in++;
        n--;
        for (int k = 0; k < 3; k++) {
            Fse *t = &z->table[k];
            const unsigned mode = modes >> (6 - 2 * k) & 3;
            if (mode == 0) {
                if (fse_build(t, KIND[k].odds, KIND[k].symbols, KIND[k].log)) return -1;
            } else if (mode == 1) {
                if (!n || *in >= KIND[k].most) return -1;
                t->log = 0, t->cell[0] = (Cell){*in++, 0, 0}, n--;
            } else if (mode == 2) {
                const long used = fse_read(t, in, n, KIND[k].most_log, KIND[k].most);
                if (used < 0) return t->log = -1, -1;
                in += used, n -= (size_t)used;
            } else if (t->log < 0) {
                return -1;
            }
        }
        long pos = back_start(in, n);
        unsigned state[3];
        if (pos < 0) return -1;
        for (int k = 0; k < 3; k++) state[k] = back(in, &pos, z->table[k].log);
        while (count--) {
            const Cell c[3] = {z->table[0].cell[state[0]], z->table[1].cell[state[1]], z->table[2].cell[state[2]]};
            uint32_t offset = (1u << c[1].symbol) + back(in, &pos, c[1].symbol);
            uint32_t length = MATCH_BASE[c[2].symbol] + back(in, &pos, MATCH_BITS[c[2].symbol]);
            const uint32_t run = LENGTH_BASE[c[0].symbol] + back(in, &pos, LENGTH_BITS[c[0].symbol]);
            if (count) {
                static const int ORDER[3] = {0, 2, 1};
                for (int i = 0; i < 3; i++) state[ORDER[i]] = c[ORDER[i]].base + back(in, &pos, c[ORDER[i]].bits);
            }
            if (pos < 0) return -1;
            if (offset > 3) {
                offset -= 3;
                z->rep[2] = z->rep[1], z->rep[1] = z->rep[0], z->rep[0] = offset;
            } else {
                const unsigned which = offset - 1 + !run;
                offset = which < 3 ? z->rep[which] : z->rep[0] - 1;
                if (which > 1) z->rep[2] = z->rep[1];
                if (which) z->rep[1] = z->rep[0], z->rep[0] = offset;
            }
            if (run > left || run > size - *at) return -1;
            memcpy(out + *at, z->literal + taken, run);
            taken += run, left -= run, *at += run;
            if (!offset || offset > *at || length > size - *at) return -1;
            for (; length; length--, ++*at) out[*at] = out[*at - offset];
        }
        if (pos) return -1;
    }
    if (left > size - *at) return -1;
    memcpy(out + *at, z->literal + taken, left);
    *at += left;
    return 0;
}

int zstd_unpack(const uint8_t *in, size_t n, uint8_t *out, size_t size) {
    static const uint8_t DICTIONARY[4] = {0, 1, 2, 4}, CONTENT[4] = {0, 2, 4, 8};
    if (n < 6 || le(in, 4) != 0xFD2FB528 || in[4] & 8) return -1;
    const int single = in[4] >> 5 & 1, content = in[4] >> 6;
    size_t pos = 5 + (size_t)!single + DICTIONARY[in[4] & 3] + (content ? CONTENT[content] : single), at = 0;
    Zstd *z = malloc(sizeof *z);
    if (!z) return -1;
    z->huff_log = 0, z->rep[0] = 1, z->rep[1] = 4, z->rep[2] = 8;
    for (int k = 0; k < 3; k++) z->table[k].log = -1;
    int bad = in[4] & 3;
    for (int last = 0; !last && !bad;) {
        if (pos > n || n - pos < 3) { bad = 1; break; }
        const uint32_t head = le(in + pos, 3), kind = head >> 1 & 3, length = head >> 3;
        pos += 3, last = head & 1;
        if (n - pos < (kind == 1 ? 1 : length) || (kind < 2 && length > size - at)) { bad = 1; break; }
        if (kind == 0) memcpy(out + at, in + pos, length), at += length;
        else if (kind == 1) memset(out + at, in[pos], length), at += length;
        else bad = kind == 3 || block(z, in + pos, length, out, &at, size);
        pos += kind == 1 ? 1 : length;
    }
    free(z);
    return bad || at != size ? -1 : 0;
}
