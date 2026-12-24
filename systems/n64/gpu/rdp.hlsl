// The RDP's scaled pass on the GPU (docs/renderer.md): the same integers as
// runtime/rdp.c, which it is checked against, so any change there comes here
// too. `spans` works out each line of each primitive; `draw` runs a tile's
// primitives in order over each of its pixels. Adapted, as rdp.c is, from
// ParaLLEl-RDP's shaders:
//
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// "Software"), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
// IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
// CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
// TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
// SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#include "layout.h"

// AMD's Vulkan driver (2026-12) goes wrong after a return or continue on `a || (b && c)`: it takes what was tested for
// other than it is. Two conditions, one after the other, are safe; the test on such a card tells.

// Where SDL wants the resources; Metal numbers all buffers in one row.
#ifndef __spirv__
#define READS(n)
#define WRITES(reads)
#define UNIFORMS
#elif defined(METAL)
#define READS(n) [[vk::binding(1 + n, 0)]]
#define WRITES(reads) [[vk::binding(1 + reads, 0)]]
#define UNIFORMS [[vk::binding(0, 0)]]
#else
#define READS(n) [[vk::binding(n, 0)]]
#define WRITES(reads) [[vk::binding(0, 1)]]
#define UNIFORMS [[vk::binding(0, 2)]]
#endif

UNIFORMS cbuffer Context : register(b0, space2) {
    uint color_at, depth_at;  // the images' first pixels, in halves of the scaled copy
    uint width, log2;         // the console's; the scale
    uint size, format;        // the colour image's
    uint2 origin;             // the first tile
    uint2 tiles;              // how many tiles are drawn
    uint lines, color_first;  // the console's first pixel, in halves: which half of a fill it takes
};

READS(0) ByteAddressBuffer jobs : register(t0, space0);

int job(uint j, uint word) { return asint(jobs.Load((j * JOB_WORDS + word) * 4)); }
int4 job4(uint j, uint word) { return asint(jobs.Load4((j * JOB_WORDS + word) * 4)); }

int sext(int v, uint bits) { return v << (32 - bits) >> (32 - bits); }
int shl(int v, int by) { return v << by; }  // DXC: a literal shifted by a variable has no certain width
int msb(uint v) { return v ? int(firstbithigh(v)) : -1; }

// What a value has grown by after so many of the 2^log2 steps in a pixel of the console's
int4 steps(int4 slope, int count, uint log2) { return (count >> log2) * slope + (count & (shl(1, log2) - 1)) * (slope >> log2); }

// -- the spans

READS(1) ByteAddressBuffer lines_in : register(t1, space0);  // of each: the job << 16 | its line's number
WRITES(2) RWByteAddressBuffer spans_out : register(u0, space1);

int4 attribute(int4 v, int4 dx, int4 de, int4 dy, int lines, int xfrac, bool offset, uint log2)
{
    int4 diff = 0;
    if (offset) {
        const int4 e = de & ~0x1ff, y = dy & ~0x1ff;
        diff = e - (e >> 2) - y + (y >> 2);
    }
    return (((v + steps(de, lines, log2)) & ~0x1ff) + diff - steps((dx >> 8) & ~1, xfrac, log2)) & ~0x3ff;
}

[numthreads(64, 1, 1)]
void spans(uint id : SV_DispatchThreadID)
{
    if (id >= lines) return;
    const uint which = lines_in.Load(id * 4), j = which >> 16;
    const int y = which & 0xffff;
    const int4 edge = job4(j, JOB_XH), slope = job4(j, JOB_DXHDY), scissor = job4(j, JOB_SCISSOR);  // xh xm xl yh; dxhdy dxmdy dxldy ym
    const int yh = edge.w, ym = slope.w, yl = job(j, JOB_YL), flags = job(j, JOB_FLAGS);
    const uint log2 = job(j, JOB_LOG2);
    const bool flip = flags & FLAG_FLIP, offset = flags & FLAG_OFFSET;

    const int top = (yh & ~3) << log2, past = y - (top >> 2);
    int xh = (edge.x << log2) + past * (slope.x << 2);
    if (offset) xh += shl(3, log2) * slope.x;
    const int xfrac = job(j, JOB_MORE) & MORE_COPY ? 0 : xh >> 7 & 0xff;
    const int4 c = attribute(job4(j, JOB_C), job4(j, JOB_CDX), job4(j, JOB_CDE), job4(j, JOB_CDY), past, xfrac, offset, log2);
    const int4 t = attribute(job4(j, JOB_T), job4(j, JOB_TDX), job4(j, JOB_TDE), job4(j, JOB_TDY), past, xfrac, offset, log2);

    const int lo = scissor.x << (1 + log2), hi = scissor.z << (1 + log2);
    const int ylo = max(yh, scissor.y) << log2, yhi = min(yl, scissor.w) << log2;
    const int4 sub = y * 4 + int4(0, 1, 2, 3);
    int4 h = (edge.x << log2) + (sub - top) * slope.x;
    int4 l = select(sub < ym << log2, (edge.y << log2) + (sub - top) * slope.y, (edge.z << log2) + (sub - (ym << log2)) * slope.z);
    const uint high = 32 - (27 + log2);
    h = h << high >> high;
    l = l << high >> high;
    h = h >> 12 | int4((h & 0xfff) != 0);
    l = l >> 12 | int4((l & 0xfff) != 0);
    int4 left = flip ? h : l, right = flip ? l : h;
    const bool4 invalid = or(or(left >> 1 > right >> 1, sub < ylo), sub >= yhi);
    const bool over = all(min(left, right) >= hi), under = all(max(left, right) < lo);
    left = select(invalid, 0xffff, min(max(left, lo), hi));
    right = select(invalid, 0, min(max(right, lo), hi));
    const int start = min(min(left.x, left.y), min(left.z, left.w)) >> 3, end = max(max(right.x, right.y), max(right.z, right.w)) >> 3;
    const bool valid = !all(invalid) && !over && !under && !((flags & FLAG_INTERLACE) && (y >> log2 & 1) != int((flags & FLAG_KEEP_ODD) != 0));

    const uint at = id * SPAN_WORDS * 4;
    spans_out.Store4(at, uint4(valid ? start << 16 | end : 0xffff0000u, xh >> 15, valid, flip ? end - (xh >> 15) : (xh >> 15) - start));
    spans_out.Store4(at + 16, asuint(left << 16 | right));
    spans_out.Store4(at + 32, asuint(c));
    spans_out.Store4(at + 48, asuint(t));
}

// -- the pixels

READS(1) ByteAddressBuffer spans_in : register(t1, space0);
READS(2) ByteAddressBuffer bins : register(t2, space0);      // where each tile's list starts (and the last ends), then the lists
READS(3) ByteAddressBuffer tmem : register(t3, space0);      // the register states: TMEM's bytes in order, the tiles
READS(4) ByteAddressBuffer tables : register(t4, space0);    // TABLE_
WRITES(5) RWByteAddressBuffer ram : register(u0, space1);    // the scaled copy: 16 bits in each word, their ninth bits above

uint tmem8(uint a) { return tmem.Load(a & ~3u) >> 8 * (a & 3) & 0xff; }
uint tmem16(uint a) { const uint v = tmem.Load(a & ~3u) >> 8 * (a & 2); return (v & 0xff) << 8 | (v >> 8 & 0xff); }

int clamp9(int v) { return clamp(sext(v - 0x80, 9) + 0x80, 0, 0xff); }
int4 clamp9(int4 v) { return clamp(((v - 0x80) << 23 >> 23) + 0x80, 0, 0xff); }

uint coverage_mask(uint4 edges, int x)
{
    const int4 left = int4(edges >> 16), right = int4(edges & 0xffff), a = x * 8 + int4(0, 2, 0, 2), b = a + 4;
    const uint4 first = uint4(a >= left) & uint4(a < right), second = uint4(b >= left) & uint4(b < right);
    return dot(first, uint4(1, 4, 16, 64)) + dot(second, uint4(2, 8, 32, 128));
}

// s and t at a point: 17 bits, still to be clamped to 16
int2 divide_st(int flags, int4 a, inout bool overflow)
{
    int2 st = a.xy >> 16;
    if (!(flags & FLAG_PERSPECTIVE)) return st;
    int w = a.w >> 16;
    const bool carry = w <= 0;
    w &= 0x7fff;
    const int shift = min(14 - msb(w), 14), norm = (w << shift) & 0x3fff, i = norm >> 8;
    const int2 base = asint(tables.Load2(i * 4));
    const int rcp = ((base.y - base.x) * (norm & 0xff) >> 8) + base.x, mask = 0x3fffffff & -(int(1 << 29) >> shift);
    const int2 prod = st * rcp, cut = prod & mask;
    int2 v = shift == 14 ? prod << 1 : prod >> (13 - shift);
    const int2 sign = shift == 14 ? prod : v;  // tested after the shift, as the reference does
    const bool2 over = and(cut != mask, cut != 0);
    v = select(over, select((sign & 1 << 29) != 0, -0x8000, 0x7fff), v);
    if (carry) v = 0x7fff;
    overflow = overflow || carry || any(over);
    return clamp(v, -0x10000, 0xffff);
}

// The LOD's fraction, and which tiles it picks
int select_lod(uint j, int more, int2 st, int2 dx, int2 dy, bool overflow, inout uint2 tiles)
{
    const uint k = job(j, JOB_LOD), max_level = k >> 4 & 15;
    const bool sharpen = more & MORE_SHARPEN, detail = more & MORE_DETAIL;
    bool magnify = false, distant = overflow;
    uint offset = 0;
    int frac = 0xff;
    if (!overflow) {
        const int2 a = dx - st, b = dy - st, c = max(a ^ a >> 31, b ^ b >> 31);
        const int d = max(c.x, c.y);
        if (d >= 0x4000) {
            distant = true;
            offset = max_level;
        } else if (d < 32) {
            distant = max_level == 0;
            magnify = true;
            if (!sharpen && !detail) frac = distant ? 0xff : 0;
            else frac = (max(int(k >> 8), d) << 3) + (sharpen ? -0x100 : 0);
        } else {
            const int level = max(msb(uint(d) >> 5), 0);
            distant = uint(level) >= max_level;
            if (!distant || sharpen || detail) {
                frac = (d << 3 >> level) & 0xff;
                offset = level;
            }
        }
    }
    if (more & MORE_TEX_LOD) {
        if (distant) offset = max_level;
        if (!detail) {
            tiles.x = (tiles.x + offset) & 7;
            tiles.y = distant || (!sharpen && magnify) ? tiles.x : (tiles.x + 1) & 7;
        } else {
            tiles.y = (tiles.x + offset + (distant || magnify ? 1 : 2)) & 7;
            tiles.x = (tiles.x + offset + (magnify ? 0 : 1)) & 7;
        }
    }
    return frac;
}

// In two cycles the LOD comes from the pixels beside and below this one
int lod_two_cycles(uint j, int flags, int more, int4 a, int4 step, int2 st, bool overflow, inout uint2 tiles)
{
    const int2 dx = divide_st(flags, a + step, overflow), dy = divide_st(flags, a + (job4(j, JOB_TDY) & ~0x7fff), overflow);
    return select_lod(j, more, st, dx, dy, overflow, tiles);
}

struct tile { uint fmt, size, addr, row, palette, state, wraps; int4 box; bool tlut, ia; };

int4 grey(uint v, uint alpha) { return int4(v, v, v, alpha); }
int4 ia16(uint v) { return grey(v >> 8, v & 0xff); }
int4 rgba16(uint v)
{
    const int3 c = int3(v >> 11, v >> 6, v >> 1) & 31;
    return int4(c << 3 | c >> 2, v & 1 ? 0xff : 0);
}

int4 texel(tile t, uint s, uint row, uint bank)
{
    uint a = t.addr + t.row * row, swap = (row & 1) << 2, v;
    if (t.tlut) {
        if (t.size == 0) v = (tmem8(t.state + (((a + (s >> 1)) & 0x7ff) ^ swap)) >> (~s & 1) * 4 & 15) | t.palette << 4;
        else if (t.size == 1) v = tmem8(t.state + (((a + s) & 0x7ff) ^ swap));
        else v = tmem8(t.state + (((a + s * 2) & 0x7fe) ^ swap));
        v = tmem16(t.state + 0x800 + v * 8 + bank * 2);
        return t.ia ? ia16(v) : rgba16(v);
    }
    if (t.size == 0) {
        v = tmem8(t.state + (((a + (s >> 1)) & 0xfff) ^ swap)) >> (~s & 1) * 4 & 15;
        if (t.fmt == 3) {
            const uint i = v & 14;
            return grey(i << 4 | i << 1 | i >> 2, v & 1 ? 0xff : 0);
        }
        v |= t.fmt == 2 ? t.palette << 4 : v << 4;
        return grey(v, v);
    }
    if (t.size == 1) {
        v = tmem8(t.state + (((a + s) & 0xfff) ^ swap));
        return t.fmt == 3 ? grey((v >> 4) * 0x11, (v & 15) * 0x11) : grey(v, v);
    }
    if (t.size == 3 && t.fmt == 0) {
        a = ((a + s * 2) & 0x7ff) ^ swap;
        const uint rg = tmem16(t.state + a), ba = tmem16(t.state + (a | 0x800));
        return int4(rg >> 8, rg & 0xff, ba >> 8, ba & 0xff);
    }
    v = tmem16(t.state + (((a + s * 2) & 0xfff) ^ swap));
    if (t.size == 2 && t.fmt == 0) return rgba16(v);
    if (t.size == 2 && t.fmt == 3) return ia16(v);
    return int4(v >> 8, v & 0xff, v >> 8, v & 0xff);
}

int tile_coord(bool clamped, int v, int lo, int hi, uint shift)
{
    v = clamp(v, -0x8000, 0x7fff);
    v = shift < 11 ? v >> shift : v << (32 - shift) >> 16;
    if (!clamped) return v - (lo << 3);
    return v >> 3 >= hi ? (((hi >> 2) - (lo >> 2)) & 0x3ff) << 5 : max(v - (lo << 3), 0);
}

int wrap(int v, uint bits, bool mirror)
{
    if (!bits) return v;
    const int size = shl(1, bits);
    if (mirror) v ^= max((v & size) - 1, 0);
    return v & (size - 1);
}

tile tile_of(uint state, uint which, int flags)
{
    const uint at = state + STATE_TILES + which * 32;
    const uint3 k = tmem.Load3(at);
    tile t;
    t.fmt = k.x & 7;
    t.size = k.x >> 3 & 3;
    t.palette = k.x >> 5 & 15;
    t.addr = k.y & 0xffff;
    t.row = k.y >> 16;
    t.wraps = k.z;
    t.box = asint(tmem.Load4(at + 16));
    t.state = state;
    t.tlut = (flags & FLAG_TLUT) != 0;
    t.ia = (flags & FLAG_TLUT_IA) != 0;
    return t;
}

// YUV: chroma in the low half, luma in the high
int4 texel_yuv(tile t, uint s, uint row)
{
    const uint a = t.addr + t.row * row, swap = (row & 1) << 2, c = tmem16(t.state + (((a + (s & ~1u)) & 0x7fe) ^ swap));
    return int4(int(c >> 8) - 0x80, int(c & 0xff) - 0x80, tmem8(t.state + ((((a + s) & 0x7ff) ^ swap) | 0x800)).xx);
}

int4 sext9(int4 v) { return v << 23 >> 23; }

// YUV to RGB, or whatever else the K factors make of it
int4 convert(uint j, int4 v)
{
    const int4 k = job4(j, JOB_CONVERT), c = sext9(v);
    return c.z + int4((k.x * c.y + 0x80) >> 8, (k.y * c.x + k.z * c.y + 0x80) >> 8, (k.w * c.x + 0x80) >> 8, 0);
}

// A filtered texel: three of the quad's four, the corner nearest and its two neighbours, or all four at its exact centre
int4 sample(uint j, tile t, int flags, int2 st, bool bilerp, bool convert_one, int4 prev)
{
    const bool quad = flags & FLAG_QUAD, yuv = t.fmt == 1 && !t.tlut;
    int s = tile_coord((t.wraps & 1) != 0, st.x, t.box.x, t.box.y, t.wraps >> 4 & 15), v = tile_coord((t.wraps & 2) != 0, st.y, t.box.z, t.box.w, t.wraps >> 8 & 15);
    const int fs = quad || t.tlut ? s & 31 : 0, ft = quad || t.tlut ? v & 31 : 0;
    s >>= 5;
    v >>= 5;
    const uint mask_s = t.wraps >> 12 & 15, mask_t = t.wraps >> 16 & 15;
    const bool mirror_s = (t.wraps & 4) != 0, mirror_t = (t.wraps & 8) != 0;
    int s0 = wrap(s, mask_s, mirror_s), s1 = wrap(s + 1, mask_s, mirror_s);
    int t0 = wrap(v, mask_t, mirror_t), t1 = wrap(v + 1, mask_t, mirror_t);
    t1 = (t0 & 0xff) + max(t1 - t0, -255);
    t0 &= 0xff;
    const bool mid = (flags & FLAG_MID) && bilerp && fs == 16 && ft == 16, upper = fs + ft >= 32, far = upper && !mid;
    const bool four = quad || (t.tlut && bilerp);                // else one texel is all there is
    int4 p = 0;
    if (convert_one) {
        p = sext9(prev);
        if (!quad) return p.zzzz;
    }

    int4 q0, q1, q2, q3 = 0;                                     // the base, s+1, t+1, both
    int4 f = fs;
    bool4 centre = mid;
    if (yuv) {                                                   // chroma has half the resolution: its own fraction and neighbours
        q0 = q1 = q2 = texel_yuv(t, s0, t0);
        if (quad) {
            const int next = s1 + (s1 - s0);
            q1 = int4(texel_yuv(t, next, t0).xy, texel_yuv(t, s1, t0).zw);
            q2 = texel_yuv(t, s0, t1);
            q3 = int4(texel_yuv(t, next, t1).xy, texel_yuv(t, s1, t1).zw);
        }
        f.xy = (s0 & 1) << 4 | fs >> 1;
        centre.xy = (flags & FLAG_MID) && (convert_one || bilerp) && f.x == 16 && ft == 16;
    } else {
        if (!quad) s1 = s0, t1 = t0;                             // from the TLUT's four banks
        const uint turn = upper ? 3 : 0;
        q0 = q1 = q2 = texel(t, far ? s1 : s0, far ? t1 : t0, far ? 0 : turn);
        if (four && (bilerp || !t.tlut)) {
            q1 = texel(t, s1, t0, 1 ^ turn);
            q2 = texel(t, s0, t1, 2 ^ turn);
        }
        if (mid) q3 = texel(t, s1, t1, 3 ^ turn);
    }
    const bool4 up = and(f + ft >= 32, !centre);
    const int4 base = select(and(up, yuv && four), q3, q0);
    if (convert_one) {
        const int4 fa = select(up, p.y, p.x), fb = select(up, p.x, p.y);
        const int4 v1 = select(centre, fa * (q2 - q3) + fb * (q1 - q3) + ((q0 - q3) << 6), fa * (q1 - base) + fb * (q2 - base));
        return ((v1 + 0x80) >> 8) + p.z;
    }
    int4 c = base;
    if (four) {
        if (bilerp) c = (((q1 - base) * select(up, 32 - ft, f) + (q2 - base) * select(up, 32 - f, ft) + 0x10) >> 5) + base;
        c = select(centre, (q0 + q1 + q2 + q3 + 2) >> 2, c);
    }
    return bilerp ? c : convert(j, c);
}

int z_decompress(uint v)
{
    const int e = v >> 11;
    return (int(v & 0x7ff) << max(6 - e, 0)) + 0x40000 - (int(0x40000) >> e);
}

uint z_compress(int z)
{
    const int e = clamp(17 - msb(max(0x3ffff - z, 1)), 0, 7);
    return e << 11 | (z >> max(6 - e, 0) & 0x7ff);
}

struct depth_result { bool pass, blend, wrap; };

depth_result depth_test(int flags, int prim_dz, int z, uint mem, inout int cvg, int mem_cvg)
{
    depth_result d;
    const bool force = flags & FLAG_FORCE_BLEND, aa = flags & FLAG_AA;
    d.wrap = cvg + mem_cvg >= 8;
    d.pass = true;
    d.blend = force || (!d.wrap && aa);
    if (!(flags & FLAG_Z_COMPARE)) return d;
    const int mem_z = z_decompress(mem >> 4), precision = mem >> 15;
    int mem_dz = shl(1, mem & 15);
    bool coplanar = false;
    if (precision < 3) {
        coplanar = mem_dz == 0x8000;
        mem_dz = coplanar ? 0xffff : max(mem_dz << 1, int(16) >> precision);
    }
    const int dz = shl(1, max(msb(prim_dz | mem_dz), 0));
    const bool farther = coplanar || z + (dz << 3) >= mem_z, nearer = coplanar || z - (dz << 3) <= mem_z;
    const bool front = z < mem_z, far_plane = mem_z == 0x3ffff;
    d.blend = force || (!d.wrap && aa && farther);
    d.pass = far_plane || (d.wrap ? front : nearer);
    const uint mode = flags >> SHIFT_Z_MODE & 3;
    if (mode == 1 && front && farther && d.wrap) {
        const int bits = max(msb(dz & 0xffff), 0);
        cvg = min((((mem_z >> bits) - (z >> bits)) & 15) * cvg >> 3, 8);
        d.pass = true;
    }
    if (mode == 2) d.pass = front || far_plane;
    if (mode == 3) d.pass = farther && nearer && !far_plane;
    return d;
}

int4 unpacked(uint v) { return int4(v & 0xff, v >> 8 & 0xff, v >> 16 & 0xff, v >> 24); }

static const uint dither_matrix[2][2] = {{0x35247160u, 0x06174253u}, {0x15045140u, 0x26376273u}};

// As rdp.c's: from the pixel and the primitive alone
uint noise(uint x, uint y, uint p)
{
    for (uint i = 0; i < 3; ++i) {
        const uint a = (x >> 8 ^ y) * 1103515245u, b = (y >> 8 ^ p) * 1103515245u, c = (p >> 8 ^ x) * 1103515245u;
        x = a;
        y = b;
        p = c;
    }
    return x >> 16;
}

int4 special9(int4 v) { return sext9(v - 0x80) + 0x80; }

struct inputs { int4 combined, texel0, texel1, shade; int lod_frac, noise; };

int4 input(uint from, inputs v, int4 constant)
{
    const uint rgb = from & 15, a = from >> 4;
    int4 c = constant;
    switch (rgb) {
    case FROM_COMBINED: c.rgb = v.combined.rgb; break;
    case FROM_TEXEL0: c.rgb = v.texel0.rgb; break;
    case FROM_TEXEL1: c.rgb = v.texel1.rgb; break;
    case FROM_SHADE: c.rgb = v.shade.rgb; break;
    case FROM_COMBINED + FROM_ALPHA: c.rgb = v.combined.a; break;
    case FROM_TEXEL0 + FROM_ALPHA: c.rgb = v.texel0.a; break;
    case FROM_TEXEL1 + FROM_ALPHA: c.rgb = v.texel1.a; break;
    case FROM_SHADE + FROM_ALPHA: c.rgb = v.shade.a; break;
    case FROM_LOD: c.rgb = v.lod_frac; break;
    case FROM_NOISE: c.rgb = v.noise; break;
    }
    switch (a) {
    case FROM_COMBINED: c.a = v.combined.a; break;
    case FROM_TEXEL0: c.a = v.texel0.a; break;
    case FROM_TEXEL1: c.a = v.texel1.a; break;
    case FROM_SHADE: c.a = v.shade.a; break;
    case FROM_LOD: c.a = v.lod_frac; break;
    }
    return c;
}

// (a - b) * c + d
int4 combine(uint j, uint cycle, inputs v)
{
    const uint pick = job(j, JOB_PICK + cycle), at = JOB_CONST + 16 * cycle;
    const int4 a = special9(input(pick & 0xff, v, job4(j, at))), b = special9(input(pick >> 8 & 0xff, v, job4(j, at + 4)));
    const int4 c = sext9(input(pick >> 16 & 0xff, v, job4(j, at + 8))), d = special9(input(pick >> 24, v, job4(j, at + 12)));
    return (((a - b) * c + 0x80) >> 8) + d;
}

int4 shade_at(uint j, uint from, int dx, uint mask, uint scale)
{
    const int first = mask ? int(firstbitlow(mask)) : 0, sy = first >> 1, sx = (first & 1) * 2 + (sy & 1);
    const int4 slope = job4(j, JOB_CDX), c = (asint(spans_in.Load4(from + 32)) + ((slope & ~0x1f) >> scale) * dx) >> 14;
    return clamp9((c * shl(4, scale) + sx * (slope >> 14) + sy * (job4(j, JOB_CDY) >> 14)) >> (4 + scale));
}

int3 blender(uint j, uint sel, int flags, bool last, depth_result d, int2 shift, int4 c, int4 mem, int shade_alpha)
{
    const int4 fog = unpacked(job(j, JOB_FOG)), blend = unpacked(job(j, JOB_BLEND));
    const uint4 s = uint4(sel, sel >> 2, sel >> 4, sel >> 6) & 3;
    const int3 c0 = s.x == 0 ? c.rgb : s.x == 1 ? mem.rgb : s.x == 2 ? blend.rgb : fog.rgb;
    const int3 c1 = s.z == 0 ? c.rgb : s.z == 1 ? mem.rgb : s.z == 2 ? blend.rgb : fog.rgb;
    if (last) {
        if ((flags & FLAG_COLOR_ON_CVG) && !d.wrap) return c1;
        if (!d.blend) return c0;
        if (s.y == 0 && s.w == 0 && c.w == 0xff) return c0;
    }
    int a0 = s.y == 0 ? c.w : s.y == 1 ? fog.w : s.y == 2 ? shade_alpha : 0;
    int a1 = s.w == 0 ? ~a0 & 0xff : s.w == 1 ? mem.w : s.w == 2 ? 0xff : 0;
    a0 >>= 3;
    a1 >>= 3;
    if (s.w == 1) {
        a0 = a0 >> shift.x & 0x3c;
        a1 = a1 >> shift.y | 3;
    }
    const int3 v = c0 * a0 + c1 * (a1 + 1);
    if (!last || (flags & FLAG_FORCE_BLEND)) return v >> 5 & 0xff;
    const uint divisor = (a0 >> 2) + (a1 >> 2) + 1;
    int3 o;
    for (uint i = 0; i < 3; ++i) {
        const uint n = divisor << 11 | (v[i] >> 2 & 0x7ff);
        o[i] = tables.Load(TABLE_DIVIDE * 4 + (n & ~3u)) >> 8 * (n & 3) & 0xff;
    }
    return o;
}

void fill_pixel(uint j, int2 at, inout uint3 mem)
{
    const uint v = job(j, JOB_FILL), hi = v >> 16, lo = v & 0xffff;
    if (size == 3) {
        mem.xy = uint2(hi | (hi & 1) * 0x30000, lo | (lo & 1) * 0x30000);
    } else {
        const uint c = (color_first + width * (at.y >> log2) + (at.x >> log2)) & 1 ? lo : hi;
        mem.x = c | (c & 1) * 0x30000;
    }
}

// Copy mode: four 16-bit texels a cycle, unfiltered; into 16 bits alone
void copy_pixel(uint j, uint from, int flags, int x, uint2 ends, inout uint3 mem)
{
    if (size != 2 || format) return;
    const uint scale = job(j, JOB_LOG2);
    const bool flip = flags & FLAG_FLIP;
    const int dx = (flip ? x - int(ends.x) : int(ends.y) - x) >> scale, count = (dx >> 2) * (flip ? 1 : -1), k = dx & 3;
    bool overflow = false;
    const int2 st = divide_st(flags, asint(spans_in.Load4(from + 48)) + (job4(j, JOB_TDX) & ~0x1f) * count, overflow);
    const tile t = tile_of(job(j, JOB_STATE), job(j, JOB_LOD) & 7, flags);
    const uint mask_s = t.wraps >> 12 & 15, mask_t = t.wraps >> 16 & 15;
    const bool mirror_s = (t.wraps & 4) != 0, mirror_t = (t.wraps & 8) != 0;
    const int s = tile_coord(false, st.x, t.box.x, 0, t.wraps >> 4 & 15) >> 5, row = wrap(tile_coord(false, st.y, t.box.z, 0, t.wraps >> 8 & 15) >> 5, mask_t, mirror_t);
    uint v = 0;
    if (k < 2 && t.size != 2 && !t.tlut) {                       // the first two hold two decoded texels each
        for (int i = 0; i < 2; ++i) {
            const uint u = wrap(s + 2 * k + i, mask_s, mirror_s);
            v = v << 8 | (uint(t.fmt == 1 ? texel_yuv(t, u, row).x : texel(t, u, row, 0).x) & 0xff);
        }
    } else {
        const uint nibble = (((t.addr + t.row * uint(row)) * 2 + (uint(wrap(s + k, mask_s, mirror_s)) << min(t.size, 2u))) & 0x1fff) ^ (uint(row) & 1) * 8;
        v = tmem16(t.state + (nibble >> 1 & (t.size == 3 || t.tlut ? 0x7fe : 0xffe)));
        if (t.tlut) {
            if (t.size == 0) v = (v >> (12 - 4 * (nibble & 3)) & 15) | t.palette << 4;
            else v = v >> (8 - 4 * (nibble & 2)) & 0xff;
            v = tmem16(t.state + 0x800 + v * 8 + uint(k) * 2);
        }
    }
    if ((flags & FLAG_ALPHA_TEST) && !(v & 1)) return;
    mem.x = v | (v & 1) * 0x30000;
}

// Primitive j over the pixel x, y of the scaled copy. mem: the colour's two halves (the second at 32 bits), the depth
void draw_pixel(uint j, int2 at, inout uint3 mem)
{
    const uint scale = job(j, JOB_LOG2), down = log2 - scale;    // a rectangle: the console's pixels, repeated
    const int x = at.x >> down, y = at.y >> down, row = y - job(j, JOB_FIRST);
    if (row < 0 || row >= job(j, JOB_LINES)) return;
    const uint from = (job(j, JOB_SPAN) + row) * SPAN_WORDS * 4;
    const uint4 span = spans_in.Load4(from);                     // start << 16 | end, base_x, valid, lod_length
    const uint2 ends = uint2(span.x >> 16, span.x & 0xffff);
    if (x < int(ends.x) || x > int(ends.y)) return;
    const int flags = job(j, JOB_FLAGS), more = job(j, JOB_MORE);
    if (more & MORE_FILL) return fill_pixel(j, at, mem);
    if (more & MORE_COPY) return copy_pixel(j, from, flags, x, ends, mem);
    const uint4 edges = spans_in.Load4(from + 16);
    const uint mask = coverage_mask(edges, x);
    if (!mask) return;
    if (!(flags & FLAG_AA) && !(mask & 1)) return;

    int4 color;
    if (size == 3) color = int4(mem.x >> 8 & 0xff, mem.x & 0xff, mem.y >> 8 & 0xff, mem.y & 0xe0);
    else if (format) color = int4((mem.x >> 8 & 0xff).xxx, mem.x & 0xe0);
    else color = int4(mem.x >> 8 & 0xf8, mem.x >> 3 & 0xf8, mem.x << 2 & 0xf8, (mem.x & 1) << 7 | (mem.x >> 16) << 5);
    if (!(flags & FLAG_IMAGE_READ)) color.w = 0xe0;
    const int4 depth = job4(j, JOB_DZ);                          // dz, its number, the blender's selectors, the seed
    int2 shift = int2(0, min(15 - depth.y, 4));
    uint mem_z = 0;
    if (flags & FLAG_Z_COMPARE) {
        mem_z = (mem.z & 0xffff) << 2 | mem.z >> 16;
        const int mem_log = mem_z & 15;
        shift = clamp(int2(depth.y - mem_log, mem_log - depth.y), 0, 4);
    }
    int cvg = countbits(mask);
    const bool two = more & MORE_TWO;
    const int dx = x - int(span.y), dir = flags & FLAG_FLIP ? 1 : -1, first = firstbitlow(mask), sy = first >> 1, sx = (first & 1) * 2 + (sy & 1), mem_cvg = color.w >> 5;
    const int4 t = asint(spans_in.Load4(from + 48)), tdx = job4(j, JOB_TDX);

    int z = 0, tested = cvg;
    if (flags & (FLAG_Z_COMPARE | FLAG_Z_UPDATE)) {
        z = (t.z + steps(tdx.zzzz, dx, scale).x) >> 10;
        z = (z * shl(4, scale) + sx * (tdx.z >> 10) + sy * (job(j, JOB_TDY + 2) >> 10)) >> (5 + scale);
        z = clamp(sext(z - (1 << 17), 19) + (1 << 17), 0, 0x3ffff);
    }
    depth_result d = (depth_result)0;
    if (!(flags & FLAG_CVG_ALPHA)) {
        d = depth_test(flags, depth.x, z, mem_z, tested, mem_cvg);
        if (!d.pass) return;
        if ((flags & FLAG_AA) && !tested) return;
    }

    // in two cycles parts of the pipeline are already at the next pixel: `later`
    inputs now = (inputs)0, later = (inputs)0;
    uint later_mask = 0;
    if (two) later_mask = coverage_mask(edges, x + dir);
    if (flags & FLAG_SHADE) {
        now.shade = later.shade = shade_at(j, from, dx, mask, scale);
        if (two) later.shade = shade_at(j, from, dx + dir, later_mask, scale);
    }
    const int wants = (flags & FLAG_TEXEL0 ? 1 : 0) | (more & MORE_TEXEL1 ? 2 : 0) | (more & (MORE_LATER0 | MORE_LATER1) ? 4 : 0) | (more & MORE_LATER1 ? 8 : 0);
    if (wants || (more & MORE_LOD)) {
        // one cycle: texel 1 is the next pixel's texel 0, and the LOD comes from the two pixels after this one; at
        // the console's resolution a line's last pixels take the next line's first, or the one before (rdp.c)
        const int4 slope = (tdx & ~0x1f) >> scale, a = t + slope * dx, step = dir * (slope << scale);
        const uint4 next = spans_in.Load4(from + SPAN_WORDS * 4);
        const int left = dir * (int(flags & FLAG_FLIP ? ends.y : ends.x) - x), length = asint(span.w);
        const bool next_line = !scale && !two && left == 0 && length >= 8 && next.z;
        int4 ahead = a + step;
        if (next_line) ahead = asint(spans_in.Load4(from + SPAN_WORDS * 4 + 48));
        bool overflow = false;
        int2 st = divide_st(flags, a, overflow), st1 = 0;
        const uint tile0 = job(j, JOB_LOD) & 7;
        uint2 tiles = uint2(tile0, (tile0 + 1) & 7), later_tiles;
        if (more & MORE_LOD) {
            if (two) {
                now.lod_frac = lod_two_cycles(j, flags, more, a, step, st, overflow, tiles);
            } else {
                const bool back = !scale && next.z && ((left == 1 && length >= 8) || (left == 0 && length == 7));
                overflow = false;
                const int2 one = divide_st(flags, ahead, overflow), other = divide_st(flags, back ? a - step : ahead + step, overflow);
                now.lod_frac = select_lod(j, more, one, other, other, overflow, tiles);
            }
        }
        later_tiles = tiles;
        if (wants & 4) {
            overflow = false;
            st1 = divide_st(flags, ahead, overflow);
            if (two) {
                later_tiles = uint2(tile0, (tile0 + 1) & 7);
                if (more & MORE_LOD) later.lod_frac = lod_two_cycles(j, flags, more, ahead, step, st1, overflow, later_tiles);
            }
        }
        const uint state = job(j, JOB_STATE);
        int4 texels[4] = {(int4)0, (int4)0, (int4)0, (int4)0};
        [loop] for (uint i = 0; i < 4; ++i) {                    // one copy of the sampler, for all of them
            if (!(wants >> i & 1)) continue;
            const bool second = i & 1, bilerp = (more & (second ? MORE_BILERP1 : MORE_BILERP0)) != 0, chain = second && (more & MORE_CONVERT_ONE);
            const int4 prev = i == 1 ? texels[0] : texels[2];
            if (chain && !bilerp) texels[i] = convert(j, prev);
            else texels[i] = sample(j, tile_of(state, i < 2 ? tiles[i & 1] : later_tiles[i & 1], flags), flags, i < 2 ? st : st1, bilerp, chain, prev);
        }
        now.texel0 = texels[0];
        now.texel1 = !two && (wants & 4) ? texels[2] : texels[1];
        later.texel0 = texels[2];
        later.texel1 = texels[3];
    }

    const int rgb_dither = flags >> SHIFT_RGB_DITHER & 3, a_dither = flags >> SHIFT_A_DITHER & 3;
    uint random = 0;
    if (more & MORE_NOISE) random = noise(x, y, depth.w);
    now.noise = (random >> 12 & 7) << 6 | 0x20;
    const uint cell = ((flags & FLAG_INTERLACE ? y >> 1 : y) & 3) * 4 + (x & 3);
    const int entry = dither_matrix[rgb_dither & 1][cell >> 3] >> 4 * (cell & 7) & 15;
    const int3 dith = rgb_dither < 2 ? (int3)entry : int3(random & 7, random >> 3 & 7, random >> 6 & 7);
    const int adith = a_dither == 2 ? int(random >> 9 & 7) : a_dither < 2 ? entry ^ (a_dither == 1 ? 7 : 0) : 0;

    int4 c;
    int reference = 0;
    if (two) {
        c = combine(j, 0, now);
        if (flags & FLAG_ALPHA_TEST) {
            const int count = countbits(later_mask);
            int a = clamp9(combine(j, 0, later).w);
            a += (a + 1) >> 8;
            if (flags & FLAG_ALPHA_CVG) a = flags & FLAG_CVG_ALPHA ? (a * count + 4) >> 3 : count << 5;
            else a += adith;
            reference = clamp(a, 0, 0xff);
        }
        now.texel0 = now.texel1;                                 // the pipeline has moved on a texel
        now.texel1 = later.texel0;
        now.combined = c;
    }
    c = clamp9(combine(j, 1, now));
    const int alpha = c.w + ((c.w + 1) >> 8);
    int scaled = cvg << 5;
    if (flags & FLAG_CVG_ALPHA) {
        scaled = (alpha * cvg + 4) >> 3;
        cvg = scaled >> 5;
    }
    c.w = clamp(flags & FLAG_ALPHA_CVG ? scaled : alpha + adith, 0, 0xff);
    if (!two) reference = c.w;
    if ((flags & FLAG_AA) && !cvg) return;
    if (flags & FLAG_ALPHA_TEST) {
        int least = uint(job(j, JOB_BLEND)) >> 24;
        if (more & MORE_ALPHA_DITHER) least = noise(y, x, depth.w) & 0xff;
        if (reference < least) return;
    }
    if (flags & FLAG_CVG_ALPHA) {
        d = depth_test(flags, depth.x, z, mem_z, cvg, mem_cvg);
        if (!d.pass) return;
        if ((flags & FLAG_AA) && !cvg) return;
    } else {
        cvg = tested;
    }

    if (two) c.rgb = blender(j, depth.z & 0xff, flags, false, d, shift, c, color, min(now.shade.w + adith, 0xff));
    c.rgb = blender(j, two ? depth.z >> 8 : depth.z & 0xff, flags, true, d, shift, c, color, min(later.shade.w + adith, 0xff));
    if (rgb_dither != 3) c.rgb = select(dith < (c.rgb & 7), min((c.rgb & 0xf8) + 8, 255), c.rgb);

    const uint dest = flags >> SHIFT_CVG_DEST & 3;
    const uint kept = (dest == 0 ? (d.blend ? min(7, mem_cvg + cvg) : (cvg - 1) & 7) : dest == 1 ? (cvg + mem_cvg) & 7 : dest == 2 ? 7 : mem_cvg) << 5;
    if (size == 3) mem.xy = uint2(c.r << 8 | c.g | (c.g & 1) * 0x30000, c.b << 8 | kept);  // kept is even: no ninth bits
    else if (format) mem.x = c.r << 8 | kept;
    else mem.x = (c.r & 0xf8) << 8 | (c.g & 0xf8) << 3 | (c.b & 0xf8) >> 2 | kept >> 7 | (kept >> 5 & 3) << 16;
    if (flags & FLAG_Z_UPDATE) {
        const uint v = z_compress(z) << 4 | depth.y;
        mem.z = v >> 2 | (v & 3) << 16;
    }
}

[numthreads(TILE, TILE, 1)]
void draw(uint3 group : SV_GroupID, uint3 id : SV_DispatchThreadID)
{
    const uint bin = group.y * tiles.x + group.x;
    const uint2 range = bins.Load2(bin * 4), at = origin * TILE + id.xy;
    if (range.x == range.y || at.x >= width << log2) return;
    const uint pixel = at.y * (width << log2) + at.x, halves = size == 3 ? 2 : 1;
    const uint end = RAM_HALVES << 2 * log2;  // a tile may reach past RDRAM's, its primitives do not
    const uint color = min(color_at + pixel * halves, end - halves) * 4, depth = min(depth_at + pixel, end - 1) * 4;
    uint3 mem = uint3(ram.Load(color), halves == 2 ? ram.Load(color + 4) : 0, ram.Load(depth));
    const uint3 before = mem;
    for (uint i = range.x; i < range.y; ++i) draw_pixel(bins.Load(i * 4), int2(at), mem);
    if (mem.x != before.x) ram.Store(color, mem.x);
    if (halves == 2 && mem.y != before.y) ram.Store(color + 4, mem.y);
    if (mem.z != before.z) ram.Store(depth, mem.z);
}

// -- what others wrote to RDRAM (scaled.c's put): each pixel over its square

UNIFORMS cbuffer Cells : register(b0, space2) {
    uint cells_phase, cells_row, cells_size, cells_count, cells_log2, cells_unused0, cells_unused1, cells_unused2;
};
READS(0) ByteAddressBuffer cells_in : register(t0, space0);  // CELL_WORDS each
WRITES(1) RWByteAddressBuffer cells_out : register(u0, space1);

[numthreads(32, 1, 1)]
void cells(uint3 group : SV_GroupID, uint i : SV_GroupIndex)  // half i of a cell
{
    if (group.x >= cells_count) return;
    const uint from = group.x * CELL_WORDS * 4, part = i * 2 & (cells_size - 1), first = i * 2 - part;
    const uint2 head = cells_in.Load2(from);
    if (!(head.y >> first / 2 & 1)) return;
    const uint a = head.x + first, x = (a + cells_row - cells_phase) % cells_row;
    if (x > a) return;                                           // a line that starts before RDRAM
    const uint ram2 = cells_in.Load(from + 8 + (i * 2 & ~3u)) >> 8 * (i * 2 & 2), ninth = cells_in.Load(from + 72 + (i & ~3u)) >> 8 * (i & 3) & 3;
    const uint v = (ram2 & 0xff) << 8 | (ram2 >> 8 & 0xff) | ninth << 16, end = RAM_HALVES * 2 << 2 * cells_log2, side = 1u << cells_log2;
    for (uint row = 0; row < side; ++row) {
        uint to = ((a - x) << 2 * cells_log2) + (row * cells_row << cells_log2) + (x << cells_log2);
        for (uint column = 0; column < side; ++column, to += cells_size)
            if (to + cells_size <= end) cells_out.Store((to + part) * 2, v);
    }
}

// -- the VI's picture: vi.c's filters

UNIFORMS cbuffer Vi : register(b0, space2) {
    uint vi_control, vi_size;                                    // its bytes a pixel
    int vi_row, vi_step, vi_left, vi_line;                       // vi.c's source
    uint vi_log2, vi_field;
    int vi_xs, vi_xadd, vi_ys, vi_yadd, vi_hstart, vi_first, vi_last, vi_count, vi_lines, vi_start;
    uint vi_width, vi_height, vi_repeats, vi_unused0, vi_unused1, vi_unused2;
};
READS(0) ByteAddressBuffer vi_list : register(t0, space0);       // layout.h
READS(1) ByteAddressBuffer vi_ram : register(t1, space0);
WRITES(2) RWByteAddressBuffer filtered_out : register(u0, space1);

int4 fetch(int x, int y)  // a pixel and its coverage
{
    const int part = y & (shl(1, vi_log2) - 1), line_at = vi_line + (y >> vi_log2) * vi_step;
    const uint a = (line_at << 2 * vi_log2) + (part * vi_row << vi_log2) + (x + (vi_left << vi_log2)) * int(vi_size);
    int4 p = int4(0, 0, 0, 7);
    if (a < RAM_HALVES * 2 << 2 * vi_log2) {
        if (vi_size == 4) {
            const uint2 v = vi_ram.Load2(a * 2);
            p = int4(v.x >> 8 & 0xff, v.x & 0xff, v.y >> 8 & 0xff, v.y >> 5 & 7);
        } else {
            const uint v = vi_ram.Load(a * 2);
            p = int4(v >> 8 & 0xf8, v >> 3 & 0xf8, v << 2 & 0xf8, (v & 1) << 2 | v >> 16);
        }
    }
    if ((vi_control >> 8 & 3) >= 2) p.w = 7;
    return p;
}

// A pixel through the filters for edges and dither
int4 smoothed(int x, int y, bool broken)
{
    const int4 p = fetch(x, y);
    const bool dither = vi_control >> 16 & 1;
    if (p.w == 7 && !dither) return p;
    const int below = broken ? y : y + 1;
    if (p.w != 7) {
        int3 lo = p.rgb, hi = p.rgb, second_lo = p.rgb, second_hi = p.rgb;
        for (int i = 0; i < 6; ++i) {
            const int side = i & 1 ? 1 : -1, away = i >> 1 == 1 || (i >> 1 == 2 && broken) ? 2 : 1;
            const int4 c = fetch(x + side * away, i < 2 ? y - 1 : i < 4 ? y : below);
            if (c.w != 7) continue;
            second_lo = min(second_lo, max(c.rgb, lo));
            second_hi = max(second_hi, min(c.rgb, hi));
            lo = min(c.rgb, lo);
            hi = max(c.rgb, hi);
        }
        if (vi_repeats) {
            second_lo = select(p.rgb == lo, lo, second_lo);
            second_hi = select(p.rgb == hi, hi, second_hi);
        }
        return int4((p.rgb + (((second_lo + second_hi - 2 * p.rgb) * (7 - p.w) + 4) >> 3)) & 0xff, p.w);
    }
    const int3 c = p.rgb >> 3;
    int3 sum = 0;
    for (int i = 0; i < 9; ++i) {
        if (i == 4) continue;
        if (i == 7 && broken) continue;
        sum += clamp((fetch(x + i % 3 - 1, i < 3 ? y - 1 : i < 6 ? y : below).rgb >> 3) - c, -1, 1);
    }
    return int4(((p.rgb & 0xf8) + sum) & 0xff, 7);
}

[numthreads(64, 1, 1)]
void filters(uint3 id : SV_DispatchThreadID)
{
    if (int(id.x) >= vi_count) return;
    const uint key = vi_list.Load((VI_ROWS + id.y) * 4);
    const int x = id.x, y = int(key) >> 1;
    const bool broken = key & 1;
    int4 m = smoothed(x, y, broken);
    if (vi_control >> 4 & 1) {                                   // the divot filter: the median of three where an edge passes
        if ((fetch(x - 1, y).w & m.w & fetch(x + 1, y).w) != 7) {
            const int3 l = smoothed(x - 1, y, broken).rgb, r = smoothed(x + 1, y, broken).rgb;
            m.rgb = max(min(l, m.rgb), min(max(l, m.rgb), r));
        }
    }
    filtered_out.Store((id.y * vi_count + id.x) * 4, uint(m.r << 16 | m.g << 8 | m.b));
}

READS(1) ByteAddressBuffer filtered_in : register(t1, space0);
READS(2) ByteAddressBuffer vi_tables : register(t2, space0);
WRITES(3) RWByteAddressBuffer picture : register(u0, space1);

int3 filtered(uint slot, int x)
{
    const uint v = filtered_in.Load((slot * vi_count + x) * 4);
    return int3(v >> 16, v >> 8, v) & 0xff;
}
int3 mixed(int3 a, int3 b, int f) { return (a * (32 - f) + b * f + 16) >> 5; }

[numthreads(8, 8, 1)]
void scan(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= vi_width || id.y >= vi_height) return;
    const int x = id.x, y = int(id.y) - vi_start;
    uint rgb = 0;
    if (y >= 0 && y < vi_lines && x >= vi_first && x < vi_last) {
        const uint slots = vi_list.Load(y * 4), up = slots >> 16, low = slots & 0xffff;
        const int fy = (y * vi_yadd + vi_ys) >> 5 & 31, ax = (x - vi_hstart) * vi_xadd + vi_xs, px = min(ax >> 10, vi_count - 2), fx = ax >> 5 & 31;
        int3 c = filtered(up, px);
        if ((vi_control >> 8 & 3) < 3) {
            int3 right = filtered(up, px + 1);
            if (up != low) {                                     // vi_pack aliases the rows at an exact line
                c = mixed(c, filtered(low, px), fy);
                right = mixed(right, filtered(low, px + 1), fy);
            }
            c = mixed(c, right, fx);
        }
        int3 random = 0;
        if (vi_control & 4) {
            uint h = ((vi_field + 1) * 2654435761u ^ uint(y) * 2246822519u) + uint(x) * 3266489917u;  // vi.c's noise
            h = (h ^ h >> 15) * 2246822519u;
            h = (h ^ h >> 13) * 3266489917u;
            random = int3(h >> 26, h >> 20 & 63, h >> 14 & 63);
        }
        if (vi_control & 8) {
            for (uint i = 0; i < 3; ++i) {
                const uint n = c[i] << 6 | random[i];
                c[i] = vi_tables.Load(TABLE_GAMMA * 4 + (n & ~3u)) >> 8 * (n & 3) & 0xff;
            }
        } else {
            c = min(c + (random & 1), 255);
        }
        rgb = c.r << 16 | c.g << 8 | c.b;
    }
    picture.Store((id.y * vi_width + id.x) * 4, rgb);
}
