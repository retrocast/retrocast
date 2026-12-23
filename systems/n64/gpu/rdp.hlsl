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
    uint lines, unused;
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
    const int xfrac = xh >> 7 & 0xff;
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
    spans_out.Store4(at, uint4(valid ? start << 16 | end : 0xffff0000u, xh >> 15, 0, 0));
    spans_out.Store4(at + 16, asuint(left << 16 | right));
    spans_out.Store4(at + 32, asuint(c));
    spans_out.Store4(at + 48, asuint(t));
}

// -- the pixels

READS(1) ByteAddressBuffer spans_in : register(t1, space0);
READS(2) ByteAddressBuffer bins : register(t2, space0);      // where each tile's list starts (and the last ends), then the lists
READS(3) ByteAddressBuffer tmem : register(t3, space0);      // each register state's, its bytes in order
READS(4) ByteAddressBuffer tables : register(t4, space0);    // rcp_base, then blend_divide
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

int2 divide_st(bool perspective, int s, int t, int w)
{
    int2 st = int2(s, t) >> 16;
    if (!perspective) return st;
    w >>= 16;
    const bool carry = w <= 0;
    w &= 0x7fff;
    const int shift = min(14 - msb(w), 14), norm = (w << shift) & 0x3fff, i = norm >> 8;
    const int2 base = asint(tables.Load2(i * 4));
    const int rcp = ((base.y - base.x) * (norm & 0xff) >> 8) + base.x, mask = 0x3fffffff & -(int(1 << 29) >> shift);
    const int2 prod = st * rcp, cut = prod & mask;
    int2 v = shift == 14 ? prod << 1 : prod >> (13 - shift);
    const int2 sign = shift == 14 ? prod : v;  // tested after the shift, as the reference does
    v = select(and(cut != mask, cut != 0), select((sign & 1 << 29) != 0, -0x8000, 0x7fff), v);
    if (carry) v = 0x7fff;
    return clamp(v, -0x10000, 0xffff);
}

struct tile { uint fmt, size, addr, row, palette, state; bool tlut, ia; };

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

// The three texels of the quad nearest the point, by weight, or all four at its centre
int4 sample(uint j, int flags, int2 st)
{
    const uint4 k = asuint(job4(j, JOB_TILE));  // format, address and row, how it wraps, the state's TMEM
    const int4 box = job4(j, JOB_TILE + 4);
    tile t;
    t.fmt = k.x & 7;
    t.size = k.x >> 3 & 3;
    t.palette = k.x >> 5 & 15;
    t.addr = k.y & 0xffff;
    t.row = k.y >> 16;
    t.state = k.w;
    t.tlut = flags & FLAG_TLUT;
    t.ia = flags & FLAG_TLUT_IA;
    const bool quad = flags & FLAG_QUAD;
    int s = tile_coord(k.z & 1, st.x, box.x, box.y, k.z >> 4 & 15), v = tile_coord(k.z & 2, st.y, box.z, box.w, k.z >> 8 & 15);
    const int fs = quad || t.tlut ? s & 31 : 0, ft = quad || t.tlut ? v & 31 : 0;
    s >>= 5;
    v >>= 5;
    const uint mask_s = k.z >> 12 & 15, mask_t = k.z >> 16 & 15;
    const bool mirror_s = k.z & 4, mirror_t = k.z & 8;
    const int s0 = wrap(s, mask_s, mirror_s);
    int t0 = wrap(v, mask_t, mirror_t);
    if (!quad && !t.tlut) return texel(t, s0, t0 & 0xff, 0);

    int s1 = wrap(s + 1, mask_s, mirror_s), t1 = wrap(v + 1, mask_t, mirror_t);
    t1 = (t0 & 0xff) + max(t1 - t0, -255);
    t0 &= 0xff;
    if (!quad) s1 = s0, t1 = t0;  // one texel, from the TLUT's four banks
    const bool centre = (flags & FLAG_MID) && fs == 16 && ft == 16, upper = fs + ft >= 32;
    const uint turn = upper ? 3 : 0;
    const bool far = upper && !centre;
    const int4 base = texel(t, far ? s1 : s0, far ? t1 : t0, far ? 3 ^ turn : turn);
    const int4 a = texel(t, s1, t0, 1 ^ turn), b = texel(t, s0, t1, 2 ^ turn);
    if (centre) return (base + a + b + texel(t, s1, t1, 3 ^ turn) + 2) >> 2;
    return (((a - base) * (upper ? 32 - ft : fs) + (b - base) * (upper ? 32 - fs : ft) + 0x10) >> 5) + base;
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

// Primitive j over the pixel x, y of the scaled copy. mem: the colour's two halves (the second at 32 bits), the depth
void draw_pixel(uint j, int2 at, inout uint3 mem)
{
    const uint down = log2 - job(j, JOB_LOG2);  // a rectangle: the console's pixels, repeated
    const int x = at.x >> down, y = at.y >> down, row = y - job(j, JOB_FIRST);
    if (row < 0 || row >= job(j, JOB_LINES)) return;
    const uint from = (job(j, JOB_SPAN) + row) * SPAN_WORDS * 4;
    const uint2 span = spans_in.Load2(from);
    if (x < int(span.x >> 16) || x > int(span.x & 0xffff)) return;
    const int flags = job(j, JOB_FLAGS);
    const uint mask = coverage_mask(spans_in.Load4(from + 16), x), scale = job(j, JOB_LOG2);
    if (!mask) return;  // not one condition with the next: AMD's Vulkan driver then takes mask for 0 below
    if (!(flags & FLAG_AA) && !(mask & 1)) return;

    int4 color;
    if (size == 3) color = int4(mem.x >> 8 & 0xff, mem.x & 0xff, mem.y >> 8 & 0xff, mem.y & 0xe0);
    else if (format) color = int4((mem.x >> 8 & 0xff).xxx, mem.x & 0xe0);
    else color = int4(mem.x >> 8 & 0xf8, mem.x >> 3 & 0xf8, mem.x << 2 & 0xf8, (mem.x & 1) << 7 | (mem.x >> 16) << 5);
    if (!(flags & FLAG_IMAGE_READ)) color.w = 0xe0;
    const int4 depth = job4(j, JOB_DZ);  // dz, its number, the blender's selectors, the least alpha
    int2 shift = int2(0, min(15 - depth.y, 4));
    uint mem_z = 0;
    if (flags & FLAG_Z_COMPARE) {
        mem_z = (mem.z & 0xffff) << 2 | mem.z >> 16;
        const int mem_log = mem_z & 15;
        shift = clamp(int2(depth.y - mem_log, mem_log - depth.y), 0, 4);
    }
    int cvg = countbits(mask);
    const int dx = x - int(span.y), first = firstbitlow(mask), sy = first >> 1, sx = (first & 1) * 2 + (sy & 1), mem_cvg = color.w >> 5;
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
        if (!d.pass || ((flags & FLAG_AA) && !tested)) return;
    }

    int4 shade = 0, texel0 = 0;
    if (flags & FLAG_SHADE) {
        const int4 slope = job4(j, JOB_CDX), c = (asint(spans_in.Load4(from + 32)) + ((slope & ~0x1f) >> scale) * dx) >> 14;
        shade = clamp9((c * shl(4, scale) + sx * (slope >> 14) + sy * (job4(j, JOB_CDY) >> 14)) >> (4 + scale));
    }
    if (flags & FLAG_TEXEL) {
        const int4 a = t + ((tdx & ~0x1f) >> scale) * dx;
        texel0 = sample(j, flags, divide_st(flags & FLAG_PERSPECTIVE, a.x, a.y, a.w));
    }

    // (a - b) * c + d of each channel: what varies, or the primitive's constant
    const uint4 pick = asuint(job4(j, JOB_PICK));
    int4 term[4];
    for (uint k = 0; k < 4; ++k) {
        const uint4 from = pick >> 8 * k & 0xff;
        term[k] = job4(j, JOB_CONST + 4 * k);
        for (uint i = 0; i < 4; ++i) {
            if (from[i] < 4) term[k][i] = texel0[from[i]];
            else if (from[i] < 8) term[k][i] = shade[from[i] - 4];
        }
    }
    int4 c = clamp9((((term[0] - term[1]) * term[2] + 0x80) >> 8) + term[3]);

    const uint cell = ((flags & FLAG_INTERLACE ? y >> 1 : y) & 3) * 4 + (x & 3), rgb_dither = flags >> SHIFT_RGB_DITHER & 3, a_dither = flags >> SHIFT_A_DITHER & 3;
    const int entry = dither_matrix[rgb_dither & 1][cell >> 3] >> 4 * (cell & 7) & 15, adith = a_dither < 2 ? entry ^ (a_dither == 1 ? 7 : 0) : 0;
    const int alpha = c.w + ((c.w + 1) >> 8);
    int scaled = cvg << 5;
    if (flags & FLAG_CVG_ALPHA) {
        scaled = (alpha * cvg + 4) >> 3;
        cvg = scaled >> 5;
    }
    c.w = clamp(flags & FLAG_ALPHA_CVG ? scaled : alpha + adith, 0, 0xff);
    if ((flags & FLAG_AA) && !cvg) return;
    if ((flags & FLAG_ALPHA_TEST) && c.w < depth.w) return;
    if (flags & FLAG_CVG_ALPHA) {
        d = depth_test(flags, depth.x, z, mem_z, cvg, mem_cvg);
        if (!d.pass || ((flags & FLAG_AA) && !cvg)) return;
    } else {
        cvg = tested;
    }

    // the blender
    const uint4 sel = uint4(depth.z, depth.z >> 8, depth.z >> 16, depth.z >> 24) & 3;
    const int4 fog = unpacked(job(j, JOB_FOG)), blend = unpacked(job(j, JOB_BLEND));
    const int3 c0 = sel.x == 0 ? c.rgb : sel.x == 1 ? color.rgb : sel.x == 2 ? blend.rgb : fog.rgb;
    const int3 c1 = sel.z == 0 ? c.rgb : sel.z == 1 ? color.rgb : sel.z == 2 ? blend.rgb : fog.rgb;
    if ((flags & FLAG_COLOR_ON_CVG) && !d.wrap) {
        c.rgb = c1;
    } else if (!d.blend || (sel.y == 0 && sel.w == 0 && c.w == 0xff)) {
        c.rgb = c0;
    } else {
        int a0 = sel.y == 0 ? c.w : sel.y == 1 ? fog.w : sel.y == 2 ? min(shade.w + adith, 0xff) : 0;
        int a1 = sel.w == 0 ? ~a0 & 0xff : sel.w == 1 ? color.w : sel.w == 2 ? 0xff : 0;
        a0 >>= 3;
        a1 >>= 3;
        if (sel.w == 1) {
            a0 = a0 >> shift.x & 0x3c;
            a1 = a1 >> shift.y | 3;
        }
        const int3 v = c0 * a0 + c1 * (a1 + 1);
        if (flags & FLAG_FORCE_BLEND) {
            c.rgb = v >> 5 & 0xff;
        } else {
            const uint divisor = (a0 >> 2) + (a1 >> 2) + 1;
            for (uint i = 0; i < 3; ++i) {
                const uint n = divisor << 11 | (v[i] >> 2 & 0x7ff);
                c[i] = tables.Load(TABLE_DIVIDE * 4 + (n & ~3u)) >> 8 * (n & 3) & 0xff;
            }
        }
    }
    if (rgb_dither < 2) c.rgb = select(entry < (c.rgb & 7), min((c.rgb & 0xf8) + 8, 255), c.rgb);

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
