/* The VR4300: the step, exceptions, address translation and the TLB,
 * COP0, the FPU (COP1) and COP2's latch. The instructions are in
 * vr4300_ops.h. Rules not in NEC's manual (which COP0 bits are kept, the
 * FPU's unimplemented-operation cases, MULT with operands not
 * sign-extended, reverse endian) follow ares; a branch in a delay slot
 * and the upper address bits in 32-bit mode follow n64-systemtest
 * (docs/sources.md). */
#include "vr4300.h"
#include "vr4300_code.h"
#include "vr4300_ops.h"

#include <fenv.h>
#include <math.h>
#include <string.h>
#ifdef __x86_64__
#include <xmmintrin.h>
#endif

enum {
    ST_IE = 1, ST_EXL = 2, ST_ERL = 4, ST_UX = 0x20, ST_SX = 0x40, ST_KX = 0x80,
    ST_BEV = 1 << 22, ST_RE = 1 << 25, ST_CU0 = 1 << 28, ST_CU1 = 1 << 29, ST_CU2 = 1 << 30,
    CAUSE_BD = 1u << 31, CAUSE_TIMER = 1 << 15,
};

enum { R_INDEX, R_RANDOM, R_LO0, R_LO1, R_CONTEXT, R_PAGEMASK, R_WIRED, R_BADVADDR = 8, R_COUNT,
       R_ENTRYHI, R_COMPARE, R_STATUS, R_CAUSE, R_EPC, R_PRID, R_CONFIG, R_LLADDR, R_WATCHLO,
       R_WATCHHI, R_XCONTEXT, R_PARITY = 26, R_CACHEERR, R_TAGLO, R_TAGHI, R_ERROREPC };

/* -- modes ----------------------------------------------------------- */

/* 0 kernel, 1 supervisor, 2 user */
static unsigned mode(const vr4300 *c)
{
    uint64_t s = c->cop0[R_STATUS];
    if (s & (ST_EXL | ST_ERL)) return 0;
    unsigned ksu = (s >> 3) & 3;
    return ksu > 2 ? 2 : ksu;
}

static bool addressing64(const vr4300 *c)
{
    uint64_t s = c->cop0[R_STATUS];
    switch (mode(c)) {
    case 0: return s & ST_KX;
    case 1: return s & ST_SX;
    default: return s & ST_UX;
    }
}

bool vr4300_kernel64_ok(vr4300 *c)
{
    return mode(c) == 0 || addressing64(c);
}

/* -- exceptions ------------------------------------------------------ */

/* Taking one empties the pipeline (n64-systemtest; an interrupt's time was not measured). */
static void exception_at(vr4300 *c, unsigned code, unsigned coprocessor, unsigned offset)
{
    uint64_t *status = &c->cop0[R_STATUS], *cause = &c->cop0[R_CAUSE];
    uint64_t base = *status & ST_BEV ? 0xffffffffbfc00200ull : 0xffffffff80000000ull;
    if (!(*status & ST_EXL)) {
        c->cop0[R_EPC] = c->in_delay ? c->branch_pc : c->pc;
        *cause = (*cause & ~(uint64_t)CAUSE_BD) | (c->in_delay ? CAUSE_BD : 0);
        *status |= ST_EXL;
    } else {
        offset = 0x180;
    }
    *cause = (*cause & ~0x3000007cull) | (code << 2) | ((uint64_t)coprocessor << 28);
    c->next = base + offset;
    c->after = c->next + 4;
    c->delay = false;
    c->pending = 0;
    vr4300_advance(c, code == VR4300_EXC_SYS || code == VR4300_EXC_BP || code == VR4300_EXC_CPU || code == VR4300_EXC_RI ? 3 : 4);
}

void vr4300_exception(vr4300 *c, unsigned code, unsigned coprocessor)
{
    exception_at(c, code, coprocessor, 0x180);
}

static bool user32(const vr4300 *c) { return mode(c) == 2 && !addressing64(c); }

/* Reverse endian (Status.RE, user mode only): an access of size bytes
 * reaches the mirrored place in its doubleword, as in ares. */
static bool reversed(const vr4300 *c) { return mode(c) == 2 && (c->cop0[R_STATUS] & ST_RE); }
static uint32_t endian(const vr4300 *c, uint32_t physical, unsigned size)
{
    return reversed(c) && size < 8 ? physical ^ (8 - size) : physical;
}

/* BadVAddr, Context, XContext and EntryHi's VPN2 take the failing address;
 * 32-bit user mode keeps only bits 61:40 and 31:0 of it in BadVAddr, and
 * its low half for the rest (n64-systemtest's privilege tests). */
static void bad_address(vr4300 *c, uint64_t address)
{
    c->cop0[R_BADVADDR] = address;
    if (user32(c)) {
        c->cop0[R_BADVADDR] = address & 0x3fffff00ffffffffull;
        address = (uint32_t)address;
    }
    c->cop0[R_CONTEXT] = (c->cop0[R_CONTEXT] & ~0x7ffff0ull) | ((address >> 13) & 0x7ffff) << 4;
    c->cop0[R_XCONTEXT] = (c->cop0[R_XCONTEXT] & ~0x1fffffff0ull) | ((address >> 13) & 0x7ffffff) << 4 |
                          (address >> 62) << 31;
    c->cop0[R_ENTRYHI] = (c->cop0[R_ENTRYHI] & 0xff) | (address & 0xffffffe000ull) | (address >> 62) << 62;
}

static bool address_error(vr4300 *c, uint64_t address, bool write)
{
    bad_address(c, address);
    vr4300_exception(c, write ? VR4300_EXC_ADES : VR4300_EXC_ADEL, 0);
    return false;
}

/* -- the TLB --------------------------------------------------------- */

/* Pages found lately, of the CPU that looked last: code and data in mapped
 * memory would search the TLB for every access. Not part of the machine. */
static struct {
    const vr4300 *cpu;
    unsigned asid;
    struct { uint32_t page, frame; bool writable, cached; } at[64];      /* page: its number + 1; 0: none */
} found;

void vr4300_tlb_changed(void) { found.cpu = NULL; }

static bool found_page(const vr4300 *c, uint64_t address, bool write, uint32_t *physical, bool *cached)
{
    uint32_t page = (uint32_t)address >> 12;
    if (found.cpu != c || found.asid != (c->cop0[R_ENTRYHI] & 0xff) || found.at[page % 64].page != page + 1 ||
        (uint64_t)(int64_t)(int32_t)address != address || (write && !found.at[page % 64].writable)) return false;
    *physical = found.at[page % 64].frame | ((uint32_t)address & 0xfff);
    *cached = found.at[page % 64].cached;
    return true;
}

static void keep_page(const vr4300 *c, uint64_t address, uint32_t physical, bool writable, bool cached)
{
    if ((uint64_t)(int64_t)(int32_t)address != address) return;
    unsigned asid = c->cop0[R_ENTRYHI] & 0xff;
    if (found.cpu != c || found.asid != asid) {
        memset(&found, 0, sizeof found);
        found.cpu = c;
        found.asid = asid;
    }
    uint32_t page = (uint32_t)address >> 12;
    found.at[page % 64].page = page + 1;
    found.at[page % 64].frame = physical & ~0xfffu;
    found.at[page % 64].writable = writable;
    found.at[page % 64].cached = cached;
}

/* 32-bit user mode matches the sign-extended low half of the address;
 * the other modes match all of it, bits 61:40 aside. */
static bool tlb_lookup(vr4300 *c, uint64_t address, bool write, uint32_t *physical, bool *cached)
{
    if (found_page(c, address, write, physical, cached)) return true;
    unsigned asid = c->cop0[R_ENTRYHI] & 0xff;
    uint64_t key = user32(c) ? (uint64_t)(int64_t)(int32_t)address : address;
    for (unsigned i = 0; i < 32; ++i) {
        const vr4300_tlb *e = &c->tlb[i];
        uint64_t high = ~((uint64_t)e->mask | 0x1fff) & 0xffffffffffull;
        if ((key & high) != (e->hi & high) || (key >> 62) != (e->hi >> 62)) continue;
        if (!(e->hi & 0x1000) && (e->hi & 0xff) != asid) continue;
        uint64_t low = ((uint64_t)e->mask | 0x1fff) >> 1;
        uint32_t lo = e->lo[(address & (low + 1)) != 0];
        if (!(lo & 2)) {
            bad_address(c, address);
            vr4300_exception(c, write ? VR4300_EXC_TLBS : VR4300_EXC_TLBL, 0);
            return false;
        }
        if (write && !(lo & 4)) {
            bad_address(c, address);
            vr4300_exception(c, VR4300_EXC_MOD, 0);
            return false;
        }
        *physical = (uint32_t)((((uint64_t)lo & 0x3fffffc0) << 6) + (address & low));
        *cached = (lo >> 3 & 7) != 2;
        keep_page(c, address, *physical, lo & 4, *cached);
        return true;
    }
    bad_address(c, address);
    exception_at(c, write ? VR4300_EXC_TLBS : VR4300_EXC_TLBL, 0, addressing64(c) ? 0x080 : 0x000);
    return false;
}

/* The entry a kseg2 or kuseg address maps to, for a read. */
bool vr4300_probe(vr4300 *c, uint64_t a, uint32_t *physical, bool *cached)
{
    if (!vr4300_direct(c) || (uint64_t)(int64_t)(int32_t)a != a) return false;
    if ((uint32_t)a >= 0x80000000u && (uint32_t)a < 0xc0000000u) {
        *physical = (uint32_t)a & 0x1fffffff;
        *cached = !(a & 0x20000000) && vr4300_k0_cached(c);
        return true;
    }
    if (found_page(c, a, false, physical, cached)) return true;
    unsigned asid = c->cop0[R_ENTRYHI] & 0xff;
    for (unsigned i = 0; i < 32; ++i) {
        const vr4300_tlb *e = &c->tlb[i];
        uint64_t high = ~((uint64_t)e->mask | 0x1fff) & 0xffffffffffull;
        if ((a & high) != (e->hi & high) || (a >> 62) != (e->hi >> 62)) continue;
        if (!(e->hi & 0x1000) && (e->hi & 0xff) != asid) continue;
        uint64_t low = ((uint64_t)e->mask | 0x1fff) >> 1;
        uint32_t lo = e->lo[(a & (low + 1)) != 0];
        *physical = (uint32_t)((((uint64_t)lo & 0x3fffffc0) << 6) + (a & low));
        *cached = (lo >> 3 & 7) != 2;
        return lo & 2;
    }
    return false;
}

static bool translate64(vr4300 *c, uint64_t a, bool write, uint32_t *physical, bool *cached)
{
    unsigned m = mode(c);
    if (a <= 0x000000ffffffffffull) return tlb_lookup(c, a, write, physical, cached);                /* xuseg */
    if (m < 2 && a >= 0x4000000000000000ull && a <= 0x400000ffffffffffull)
        return tlb_lookup(c, a, write, physical, cached);                                            /* xsseg */
    if (m == 0) {
        if (a >= 0x8000000000000000ull && a <= 0xbfffffffffffffffull) {                     /* xkphys */
            if (a & 0x07ffffff00000000ull) return address_error(c, a, write);  /* only the cache bits above 32 */
            *physical = (uint32_t)a;
            *cached = (a >> 59 & 7) != 2;
            return true;
        }
        if (a >= 0xc000000000000000ull && a <= 0xc00000ff7fffffffull) return tlb_lookup(c, a, write, physical, cached);
        if (a >= 0xffffffff80000000ull && a <= 0xffffffffbfffffffull) {                     /* ckseg0, ckseg1 */
            *physical = (uint32_t)a & 0x1fffffff;
            *cached = !(a & 0x20000000) && vr4300_k0_cached(c);
            return true;
        }
        if (a >= 0xffffffffc0000000ull) return tlb_lookup(c, a, write, physical, cached);           /* ckseg2, ckseg3 */
    } else if (m == 1 && a >= 0xffffffffc0000000ull && a <= 0xffffffffdfffffffull) {
        return tlb_lookup(c, a, write, physical, cached);                                            /* csseg */
    }
    return address_error(c, a, write);
}

static bool translate(vr4300 *c, uint64_t a, bool write, uint32_t *physical, bool *cached)
{
    if (addressing64(c)) return translate64(c, a, write, physical, cached);
    /* The segment comes from the low half. Its upper half is checked only
     * above 0x80000000; below, the TLB matches it (n64-systemtest). */
    uint32_t v = (uint32_t)a;
    if ((v & 0x80000000u) && (uint64_t)(int64_t)(int32_t)v != a) return address_error(c, a, write);
    switch (mode(c)) {
    case 0:
        if (v >= 0x80000000u && v < 0xc0000000u) {
            *physical = v & 0x1fffffff;
            *cached = !(v & 0x20000000) && vr4300_k0_cached(c);
            return true;
        }
        return tlb_lookup(c, a, write, physical, cached);
    case 1:
        if (v < 0x80000000u || (v >= 0xc0000000u && v < 0xe0000000u)) return tlb_lookup(c, a, write, physical, cached);
        return address_error(c, a, write);
    default:
        if (v < 0x80000000u) return tlb_lookup(c, a, write, physical, cached);
        return address_error(c, a, write);
    }
}

/* -- the caches ------------------------------------------------------- */

/* Cycles beyond the instruction's own. A load that misses and one from
 * uncached RDRAM: a console's, as n64-systemtest measured them; the rest ares's. */
enum { DATA_MISS = 41, WRITE_BACK = 40, CODE_MISS = 48, UNCACHED = 32 };

void vr4300_ram_written(vr4300 *c, uint32_t from, uint32_t bytes)
{
    if (!bytes) return;
    const uint32_t last = from + bytes - 1;
    for (uint32_t page = from >> 12; page <= last >> 12; ++page) ++c->written[page];
    vr4300_caches *k = &c->cache;
    if (bytes >= 0x1000) {
        for (unsigned i = 0; i < VR4300_LINES; ++i) {
            uint32_t a = (k->same[i] & ~0xfffu) | (i << 5 & 0xfff);
            if (k->same[i] && a <= last && a + 31 >= from) k->same[i] = 0;
        }
        return;
    }
    for (uint32_t a = from & ~31u; a <= last; a += 32)
        for (unsigned i = a >> 5 & 127; i < VR4300_LINES; i += 128)  /* where its page may be mapped */
            if (k->same[i] == vr4300_tag(a)) k->same[i] = 0;
}

static uint32_t code_address(const vr4300_caches *k, unsigned i) { return (k->itag[i] & ~0xfffu) | (i << 5 & 0xfff); }
static uint32_t data_address(const vr4300_caches *k, unsigned i) { return (k->dtag[i] & ~0xfffu) | (i << 4 & 0xfff); }

static void write_back(vr4300 *c, unsigned i)
{
    uint32_t a = data_address(&c->cache, i);
    vr4300_advance(c, WRITE_BACK);
    if (a >= VR4300_RAM) return;
    memcpy(c->bus.ram + a, c->cache.data[i], 16);
    vr4300_ram_written(c, a, 16);
}

/* A valid and dirty line about to be replaced */
static void evict(vr4300 *c, unsigned i)
{
    if ((c->cache.dtag[i] & VR4300_VALID) && c->cache.dirty[i]) write_back(c, i);
}

/* The line with this address, filled if it was not there; NULL outside RAM.
 * shortcut: a cached access elsewhere goes to the bus; a console hangs */
static uint8_t *data_line(vr4300 *c, uint64_t address, uint32_t physical)
{
    vr4300_caches *k = &c->cache;
    unsigned i = address >> 4 & (VR4300_LINES - 1);
    if (k->dtag[i] == vr4300_tag(physical)) return k->data[i];
    if (physical >= VR4300_RAM) return NULL;
    evict(c, i);
    k->dtag[i] = vr4300_tag(physical);
    k->dirty[i] = false;
    memcpy(k->data[i], c->bus.ram + data_address(k, i), 16);
    vr4300_advance(c, DATA_MISS);
    return k->data[i];
}

static void code_fill(vr4300 *c, unsigned i, uint32_t physical)
{
    vr4300_caches *k = &c->cache;
    vr4300_advance(c, CODE_MISS);
    k->itag[i] = vr4300_tag(physical);
    k->same[i] = 0;
    if (physical >= VR4300_RAM) return;
    memcpy(k->code[i], c->bus.ram + code_address(k, i), 32);
    k->same[i] = k->itag[i];
}

static uint32_t code_fetch(vr4300 *c, uint64_t address, uint32_t physical)
{
    vr4300_caches *k = &c->cache;
    unsigned i = address >> 5 & (VR4300_LINES - 1);
    if (k->itag[i] != vr4300_tag(physical)) {
        if (physical >= VR4300_RAM) return (uint32_t)c->bus.read(c->bus.context, physical, 4);  /* as data_line */
        code_fill(c, i, physical);
    } else if (!k->same[i] && code_address(k, i) < VR4300_RAM && !memcmp(k->code[i], c->bus.ram + code_address(k, i), 32)) {
        k->same[i] = k->itag[i];
    }
    return (uint32_t)vr4300_be_read(k->code[i] + (physical & 31), 4);
}

bool vr4300_data_miss(vr4300 *c, uint32_t physical, unsigned more)
{
    const unsigned i = physical >> 4 & (VR4300_LINES - 1);
    const bool dirty = (c->cache.dtag[i] & VR4300_VALID) && c->cache.dirty[i];
    if (physical >= VR4300_RAM || c->cycles + DATA_MISS + (dirty ? WRITE_BACK : 0) + more > c->until) return false;
    data_line(c, physical, physical);
    return true;
}

bool vr4300_code_miss(vr4300 *c, uint32_t address, uint32_t page, unsigned more)
{
    const unsigned i = address >> 5 & (VR4300_LINES - 1);
    const uint32_t physical = page << 12 | (address & 0xfff);
    if (c->cache.itag[i] == vr4300_tag(physical) || c->cycles + CODE_MISS + more > c->until) return false;
    code_fill(c, i, physical);
    return true;
}

/* The common case at once: kseg0, and the line is there (tag: of lines of 1 << bits bytes) */
static inline bool hit(const vr4300 *c, uint64_t address, unsigned size, const uint32_t *tag, unsigned bits, uint32_t *physical)
{
    return vr4300_kseg0(address, size, physical) && tag[address >> bits & (VR4300_LINES - 1)] == vr4300_tag(*physical) &&
        vr4300_direct(c) && vr4300_k0_cached(c);
}

/* An aligned access, translated */
static uint64_t memory_read(vr4300 *c, uint64_t address, uint32_t physical, bool cached, unsigned size)
{
    physical = endian(c, physical, size);
    const uint8_t *line = cached ? data_line(c, address, physical) : NULL;
    if (line) return vr4300_be_read(line + (physical & 15), size);
    if (physical < VR4300_RAM) vr4300_advance(c, UNCACHED);
    return c->bus.read(c->bus.context, physical, size);
}

/* shortcut: an uncached write takes no time, as while the CPU's write buffer has room */
static void memory_write(vr4300 *c, uint64_t address, uint32_t physical, bool cached, unsigned size, uint64_t value)
{
    uint8_t *line = cached ? data_line(c, address, physical) : NULL;
    if (line) {
        vr4300_be_write(line + (physical & 15), size, value);
        c->cache.dirty[address >> 4 & (VR4300_LINES - 1)] = true;
    } else {
        c->bus.write(c->bus.context, physical, value, size);  /* the whole register: narrow writes to the RCP keep it all */
    }
}

bool vr4300_load(vr4300 *c, uint64_t address, unsigned size, uint64_t *value)
{
    uint32_t physical;
    bool cached;
    if (hit(c, address, size, c->cache.dtag, 4, &physical)) {
        *value = vr4300_be_read(c->cache.data[address >> 4 & (VR4300_LINES - 1)] + (physical & 15), size);
        return true;
    }
    if (address & (size - 1)) return address_error(c, address, false);
    if (!translate(c, address, false, &physical, &cached)) return false;
    *value = memory_read(c, address, physical, cached, size);
    return true;
}

bool vr4300_store(vr4300 *c, uint64_t address, unsigned size, uint64_t value)
{
    uint32_t physical;
    bool cached;
    if (hit(c, address, size, c->cache.dtag, 4, &physical)) {
        const unsigned i = address >> 4 & (VR4300_LINES - 1);
        vr4300_be_write(c->cache.data[i] + (physical & 15), size, value);
        c->cache.dirty[i] = true;
        return true;
    }
    if (address & (size - 1)) return address_error(c, address, true);
    if (!translate(c, address, true, &physical, &cached)) return false;
    memory_write(c, address, endian(c, physical, size), cached, size, value);
    return true;
}

/* LWL, LWR, LDL, LDR: the aligned word or doubleword, merged into rt. */
void vr4300_load_left_right(vr4300 *c, uint32_t w)
{
    unsigned op = w >> 26;
    bool doubleword = op == 0x1a || op == 0x1b;
    if (doubleword && !vr4300_kernel64_ok(c)) {
        vr4300_exception(c, VR4300_EXC_RI, 0);
        return;
    }
    unsigned size = doubleword ? 8 : 4;
    uint64_t address = VR_RS + VR_IMM, memory, rt = VR_RT;
    uint32_t physical;
    bool cached;
    if (!translate(c, address, false, &physical, &cached)) return;  /* a fault names the address itself */
    memory = memory_read(c, address, physical & ~(size - 1), cached, size);
    unsigned k = (address ^ (reversed(c) ? size - 1 : 0)) & (size - 1), shift;  /* reverse endian: mirrored */
    switch (op) {
    case 0x22: {                                                                             /* LWL */
        shift = 8 * k;
        uint32_t keep = k ? (uint32_t)rt & ((1u << shift) - 1) : 0;
        VR_RT = vr4300_sx32(keep | (uint32_t)(memory << shift));
        break;
    }
    case 0x26: {                                                                             /* LWR */
        shift = 8 * (3 - k);
        uint32_t data = (k == 3 ? 0 : (uint32_t)rt & ~(0xffffffffu >> shift)) | (uint32_t)(memory >> shift);
        VR_RT = k == 3 ? vr4300_sx32(data) : (rt & 0xffffffff00000000ull) | data;
        break;
    }
    case 0x1a:                                                                               /* LDL */
        shift = 8 * k;
        VR_RT = (k ? rt & ((1ull << shift) - 1) : 0) | (memory << shift);
        break;
    default:                                                                                 /* LDR */
        shift = 8 * (7 - k);
        VR_RT = (k == 7 ? 0 : rt & ~(UINT64_MAX >> shift)) | (memory >> shift);
        break;
    }
    c->r[0] = 0;
}

/* SWL, SWR, SDL, SDR: the bytes they cover, after one translation. */
void vr4300_store_left_right(vr4300 *c, uint32_t w)
{
    unsigned op = w >> 26;
    bool doubleword = op == 0x2c || op == 0x2d;
    if (doubleword && !vr4300_kernel64_ok(c)) {
        vr4300_exception(c, VR4300_EXC_RI, 0);
        return;
    }
    unsigned size = doubleword ? 8 : 4;
    uint64_t address = VR_RS + VR_IMM, rt = VR_RT;
    uint32_t physical;
    bool cached;
    if (!translate(c, address, true, &physical, &cached)) return;
    physical &= ~(size - 1);
    unsigned k = address & (size - 1);
    if (reversed(c)) {  /* the mirrored bytes, written big-endian */
        k ^= size - 1;
        physical = endian(c, physical, size);
    }
    bool left = op == 0x2a || op == 0x2c;
    unsigned first = left ? k : 0, last = left ? size - 1 : k;
    if (first == 0 && last == size - 1) {
        memory_write(c, address, physical, cached, size, size == 8 ? rt : (uint32_t)rt);
        return;
    }
    for (unsigned i = first; i <= last; ++i) {
        /* left: the register's top bytes from the address down; right: its low bytes up to it */
        unsigned from = left ? i - k : size - 1 - (k - i);
        memory_write(c, address, physical + i, cached, 1, (rt >> (8 * (size - 1 - from))) & 0xff);
    }
}

void vr4300_load_linked(vr4300 *c, uint32_t w)
{
    bool doubleword = (w >> 26) == 0x34;
    if (doubleword && !vr4300_kernel64_ok(c)) {
        vr4300_exception(c, VR4300_EXC_RI, 0);
        return;
    }
    unsigned size = doubleword ? 8 : 4;
    uint64_t address = VR_RS + VR_IMM;
    uint32_t physical;
    if (address & (size - 1)) {
        address_error(c, address, false);
        return;
    }
    bool cached;
    if (!translate(c, address, false, &physical, &cached)) return;
    uint64_t v = memory_read(c, address, physical, cached, size);
    VR_RT = doubleword ? v : vr4300_sx32(v);
    c->cop0[R_LLADDR] = physical >> 4;
    c->llbit = true;
    c->r[0] = 0;
}

void vr4300_store_conditional(vr4300 *c, uint32_t w)
{
    bool doubleword = (w >> 26) == 0x3c;
    if (doubleword && !vr4300_kernel64_ok(c)) {
        vr4300_exception(c, VR4300_EXC_RI, 0);
        return;
    }
    if (!c->llbit) {
        VR_RT = 0;
    } else if (vr4300_store(c, VR_RS + VR_IMM, doubleword ? 8 : 4, VR_RT)) {
        VR_RT = 1;
    }
    c->r[0] = 0;
}

/* TagLo: the physical page's number from bit 8, the state in bits 7:6 (2: valid; data: 3) */
static void load_tag(vr4300 *c, uint32_t tag, unsigned valid)
{
    c->cop0[R_TAGLO] = (tag & 0xfffff000u) >> 4 | (tag & VR4300_VALID ? valid << 6 : 0);
}

static uint32_t stored_tag(const vr4300 *c)
{
    uint32_t lo = (uint32_t)c->cop0[R_TAGLO];
    return (lo & 0x0fffff00) << 4 | (lo & 0x80 ? VR4300_VALID : 0);
}

/* What each operation does to a line follows ares and n64-systemtest: an
 * invalid line keeps its page, its data and whether it was dirty. */
void vr4300_cache(vr4300 *c, uint32_t w)
{
    if (mode(c) != 0 && !(c->cop0[R_STATUS] & ST_CU0)) {
        vr4300_exception(c, VR4300_EXC_CPU, 0);
        return;
    }
    uint32_t physical;
    uint64_t a = VR_RS + VR_IMM;
    bool cached;
    if (a & 3) {
        address_error(c, a, false);                              /* a word's alignment, as a load */
        return;
    }
    if (!translate(c, a, false, &physical, &cached)) return;
    vr4300_caches *k = &c->cache;
    const unsigned op = w >> 16 & 31, i = (op & 1 ? a >> 4 : a >> 5) & (VR4300_LINES - 1);
    const uint32_t page = physical & 0xfffff000u, tag = page | VR4300_VALID;
    static const uint8_t cycles[32] = {[0x00] = 5, [0x04] = 6, [0x08] = 6, [0x10] = 5, [0x18] = 5,
                                       [0x01] = 4, [0x05] = 5, [0x09] = 5, [0x0d] = 6, [0x11] = 4, [0x15] = 4, [0x19] = 4};
    vr4300_advance(c, cycles[op]);                               /* a console's (n64-systemtest) */
    switch (op) {
    case 0x00: k->itag[i] = page; break;                         /* code: index invalidate */
    case 0x04: load_tag(c, k->itag[i], 2); break;
    case 0x08: k->itag[i] = stored_tag(c); break;
    case 0x10: if (k->itag[i] == tag) k->itag[i] = page; break;  /* hit invalidate */
    case 0x14: code_fill(c, i, physical); break;
    case 0x18:                                                   /* hit write back */
        if (k->itag[i] != tag) break;
        vr4300_advance(c, CODE_MISS);
        if (code_address(k, i) >= VR4300_RAM) break;
        memcpy(c->bus.ram + code_address(k, i), k->code[i], 32);
        vr4300_ram_written(c, code_address(k, i), 32);
        break;
    case 0x01:                                                   /* data: index write back invalidate */
        evict(c, i);
        if (k->dtag[i] & VR4300_VALID) k->dtag[i] = page;
        break;
    case 0x05: load_tag(c, k->dtag[i], 3); break;
    case 0x09: k->dtag[i] = stored_tag(c); break;
    case 0x0d:                                                   /* create dirty exclusive */
        if (k->dtag[i] != tag) {
            evict(c, i);
            k->dirty[i] = false;
        }
        k->dtag[i] = tag;
        break;
    case 0x11: if (k->dtag[i] == tag) k->dtag[i] = page; break;  /* hit invalidate */
    case 0x15: case 0x19:                                        /* hit write back, 0x15: and invalidate */
        if (k->dtag[i] != tag) break;
        if (k->dirty[i]) write_back(c, i);
        if (op == 0x15) k->dtag[i] = page;
        else k->dirty[i] = false;
        break;
    }
    if (!(op & 1) && k->same[i] != k->itag[i]) k->same[i] = 0;   /* code_fetch looks again */
}

/* -- COP0 ------------------------------------------------------------ */

/* Random counts down to Wired, then wraps to 31; with Wired above 31 it
 * runs on through 0 and 63 down to Wired (n64-systemtest; ares uses a random number) */
static unsigned random_now(const vr4300 *c)
{
    unsigned wired = c->cop0[R_WIRED] & 63;
    uint64_t n = c->steps > c->random_from ? c->steps - c->random_from : 0;
    return wired > 31 ? (31 - n % (96 - wired)) & 63 : 31 - n % (32 - wired);
}

/* After a change of Count or Compare, or once it has come: when Count next
 * reaches Compare, and Cause shows it, a cycle later (n64-systemtest). */
static void timer_set(vr4300 *c)
{
    uint64_t count = (c->cycles + c->count_offset) >> 1;
    uint32_t left = (uint32_t)c->cop0[R_COMPARE] - (uint32_t)count;
    c->timer_at = ((count + (left ? left : 1ull << 32)) << 1) - c->count_offset + 1;
    c->until = 0;
}

static uint64_t cop0_read(vr4300 *c, unsigned n)
{
    switch (n) {
    case R_INDEX: return c->cop0[R_INDEX] & 0x8000003f;
    case R_RANDOM: return random_now(c);
    case R_LO0: case R_LO1: case R_CONTEXT: case R_PAGEMASK: case R_WIRED: case R_BADVADDR:
    case R_ENTRYHI: case R_COMPARE: case R_STATUS: case R_CAUSE: case R_EPC: case R_LLADDR:
    case R_WATCHLO: case R_WATCHHI: case R_XCONTEXT: case R_PARITY: case R_TAGLO: case R_ERROREPC:
        return c->cop0[n];
    case R_COUNT: return (uint32_t)((c->cycles + c->count_offset) >> 1);
    case R_PRID: return 0x0b22;
    case R_CONFIG: return 0x70066460 | c->cop0[R_CONFIG];
    case R_CACHEERR: case R_TAGHI: return 0;
    default: return c->latch;
    }
}

static void cop0_write(vr4300 *c, unsigned n, uint64_t v)
{
    vr4300_advance(c, 1);                                        /* a write takes two cycles; Count starts after them */
    c->latch = v;
    uint64_t *r = c->cop0;
    switch (n) {
    case R_INDEX: r[n] = v & 0x8000003f; break;
    case R_LO0: case R_LO1: r[n] = v & 0x3fffffff; break;
    case R_CONTEXT: r[n] = (r[n] & 0x7ffff0) | (v & ~0x7fffffull); break;
    case R_PAGEMASK: r[n] = v & 0x01ffe000; break;
    case R_WIRED: r[n] = v & 0x3f; c->random_from = c->steps + 2; break;  /* it has fallen by one two instructions on */
    case R_COUNT: c->count_offset = ((uint64_t)(uint32_t)v << 1) - c->cycles; timer_set(c); break;
    case R_ENTRYHI: r[n] = v & 0xc00000ffffffe0ffull; break;
    case R_COMPARE: r[n] = (uint32_t)v; r[R_CAUSE] &= ~(uint64_t)CAUSE_TIMER; timer_set(c); break;
    case R_STATUS: r[n] = (v & 0xff57ffff) | (r[n] & 0x200000); break;
    case R_CAUSE: r[n] = (r[n] & ~0x300ull) | (v & 0x300); break;
    case R_EPC: case R_ERROREPC: r[n] = v; break;
    case R_CONFIG: r[n] = v & 0x0f00800f; break;
    case R_LLADDR: case R_TAGLO: r[n] = (uint32_t)v; break;
    case R_WATCHLO: r[n] = v & 0xfffffffb; break;
    case R_WATCHHI: r[n] = v & 15; break;
    case R_XCONTEXT: r[n] = (r[n] & 0x1ffffffffull) | (v & ~0x1ffffffffull); break;
    case R_PARITY: r[n] = v & 0xff; break;
    default: break;
    }
}

static void tlb_write(vr4300 *c, unsigned i)
{
    if (i >= 32) return;
    vr4300_tlb_changed();
    vr4300_tlb *e = &c->tlb[i];
    uint32_t mask = c->cop0[R_PAGEMASK] & (0xaaau << 13);
    mask |= mask >> 1;
    bool global = c->cop0[R_LO0] & c->cop0[R_LO1] & 1;
    e->mask = mask;
    e->hi = (c->cop0[R_ENTRYHI] & 0xc0000000000000ffull) |
            (c->cop0[R_ENTRYHI] & 0xffffffe000ull & ~(uint64_t)mask) | (global ? 0x1000 : 0);
    for (unsigned j = 0; j < 2; ++j)
        e->lo[j] = ((uint32_t)c->cop0[R_LO0 + j] & 0x03fffffe) | global;  /* a 20-bit PFN */
}

void vr4300_cop0(vr4300 *c, uint32_t w)
{
    if (mode(c) != 0 && !(c->cop0[R_STATUS] & ST_CU0)) {
        vr4300_exception(c, VR4300_EXC_CPU, 0);
        return;
    }
    unsigned rd = (w >> 11) & 31;
    switch ((w >> 21) & 31) {
    case 0x00: VR_RT = vr4300_sx32(cop0_read(c, rd)); break;                                 /* MFC0 */
    case 0x04: cop0_write(c, rd, VR_RT); break;                                              /* MTC0 */
    case 0x01: case 0x05:                                                                    /* DMFC0, DMTC0 */
        if (mode(c) != 0 && !addressing64(c)) vr4300_exception(c, VR4300_EXC_RI, 0);
        else if (w & (4 << 21)) cop0_write(c, rd, VR_RT);
        else VR_RT = cop0_read(c, rd);
        break;
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
    case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
        switch (w & 63) {
        case 0x01: {                                                                         /* TLBR */
            unsigned i = c->cop0[R_INDEX] & 63;
            if (i >= 32) break;
            const vr4300_tlb *e = &c->tlb[i];
            c->cop0[R_PAGEMASK] = e->mask;
            c->cop0[R_ENTRYHI] = e->hi & ~0x1000ull;
            c->cop0[R_LO0] = e->lo[0];
            c->cop0[R_LO1] = e->lo[1];
            break;
        }
        case 0x02: tlb_write(c, c->cop0[R_INDEX] & 63); break;                               /* TLBWI */
        case 0x06: tlb_write(c, random_now(c)); break;                                           /* TLBWR */
        case 0x08: {                                                                         /* TLBP */
            uint64_t hi = c->cop0[R_ENTRYHI];
            c->cop0[R_INDEX] = 0x80000000;
            for (unsigned i = 0; i < 32; ++i) {
                const vr4300_tlb *e = &c->tlb[i];
                uint64_t m = ~((uint64_t)e->mask | 0x1fff) & 0xffffffffffull;
                if ((e->hi & m) != (hi & m) || (e->hi >> 62) != (hi >> 62)) continue;
                if (!(e->hi & 0x1000) && (e->hi & 0xff) != (hi & 0xff)) continue;
                c->cop0[R_INDEX] = i;
                break;
            }
            break;
        }
        case 0x18:                                                                           /* ERET */
            if (c->cop0[R_STATUS] & ST_ERL) {
                c->next = c->cop0[R_ERROREPC];
                c->cop0[R_STATUS] &= ~(uint64_t)ST_ERL;
            } else {
                c->next = c->cop0[R_EPC];
                c->cop0[R_STATUS] &= ~(uint64_t)ST_EXL;
            }
            c->after = c->next + 4;
            c->llbit = false;
            vr4300_advance(c, 1);
            break;
        case 0x10: vr4300_exception(c, VR4300_EXC_RI, 0); break;                             /* RFE */
        default: break;  /* the other functions do nothing, as in ares */
        }
        break;
    case 0x02: case 0x06: case 0x08: break;                                                  /* CFC0, CTC0, BC0 */
    default: vr4300_exception(c, VR4300_EXC_RI, 0); break;
    }
    c->r[0] = 0;
}

/* -- COP2: no coprocessor, only a latch ------------------------------ */

void vr4300_cop2(vr4300 *c, uint32_t w)
{
    if (!(c->cop0[R_STATUS] & ST_CU2)) {
        vr4300_exception(c, VR4300_EXC_CPU, 2);
        return;
    }
    switch ((w >> 21) & 31) {
    case 0x00: case 0x02: VR_RT = vr4300_sx32(c->cop2_latch); break;                         /* MFC2, CFC2 */
    case 0x01: VR_RT = c->cop2_latch; break;                                                 /* DMFC2 */
    case 0x04: case 0x05: case 0x06: c->cop2_latch = VR_RT; break;                           /* MTC2, DMTC2, CTC2 */
    default: vr4300_exception(c, VR4300_EXC_RI, 2); break;
    }
    c->r[0] = 0;
}

/* -- the FPU (COP1) -------------------------------------------------- */

enum { F_I, F_U, F_O, F_Z, F_V };  /* the order of FCR31's flag, enable and cause fields */
enum { FCR_E = 1 << 17, FCR_C = 1 << 23, FCR_FS = 1 << 24 };

static uint32_t fs32(const vr4300 *c, unsigned n) { return (uint32_t)c->fpr[vr4300_fr(c) ? n : n & ~1u]; }
static uint64_t fs64(const vr4300 *c, unsigned n) { return c->fpr[vr4300_fr(c) ? n : n & ~1u]; }

static float f32_of(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
static double f64_of(uint64_t v) { double f; memcpy(&f, &v, 8); return f; }
static uint32_t bits32(float f) { uint32_t v; memcpy(&v, &f, 4); return v; }
static uint64_t bits64(double f) { uint64_t v; memcpy(&v, &f, 8); return v; }

/* The MIPS (pre-2008) encoding: a signalling NaN has the top fraction bit set. */
static bool snan32(uint32_t v) { return (v & 0x7f800000) == 0x7f800000 && (v & 0x7fffff) && (v & 0x400000); }
static bool snan64(uint64_t v)
{
    return (v & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (v & 0xfffffffffffffull) && (v & 0x8000000000000ull);
}

static bool fpe_raise(vr4300 *c)
{
    vr4300_exception(c, VR4300_EXC_FPE, 0);
    return false;
}

/* A cause bit; true if its exception is enabled (the flag is then not set). */
static bool fpe(vr4300 *c, unsigned f)
{
    c->fcr31 |= 1u << (12 + f);
    if (c->fcr31 & (1u << (7 + f))) return true;
    c->fcr31 |= 1u << (2 + f);
    return false;
}

static bool unimplemented(vr4300 *c)
{
    c->fcr31 |= FCR_E;
    return fpe_raise(c);
}

static bool fpu_usable(vr4300 *c)
{
    if (c->cop0[R_STATUS] & ST_CU1) return true;
    vr4300_exception(c, VR4300_EXC_CPU, 1);
    return false;
}

static bool fpu_start(vr4300 *c)
{
    if (!fpu_usable(c)) return false;
    c->fcr31 &= ~0x3f000u;
    return true;
}

static bool check_input(vr4300 *c, int class, bool signalling)
{
    if (class == FP_SUBNORMAL) return unimplemented(c);
    if (class == FP_NAN) return signalling ? (fpe(c, F_V) ? fpe_raise(c) : true) : unimplemented(c);
    return true;
}

static bool check_inputs(vr4300 *c, int a, bool sa, int b, bool sb)
{
    if ((a == FP_NAN && !sa) || (b == FP_NAN && !sb)) return unimplemented(c);
    if (a == FP_SUBNORMAL || b == FP_SUBNORMAL) return unimplemented(c);
    if ((a == FP_NAN && sa) || (b == FP_NAN && sb)) return fpe(c, F_V) ? fpe_raise(c) : true;
    return true;
}

static const int host_round[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};

/* The host's flags after one operation, mapped to the console's rules. */
static bool check_flags(vr4300 *c, int flags)
{
    if (!flags) return true;
    if ((flags & FE_UNDERFLOW) && (!(c->fcr31 & FCR_FS) || (c->fcr31 & (1u << (7 + F_U))) || (c->fcr31 & (1u << (7 + F_I)))))
        return unimplemented(c);
    bool raise = false;
    if (flags & FE_DIVBYZERO) raise |= fpe(c, F_Z);
    if (flags & FE_INEXACT) raise |= fpe(c, F_I);
    if (flags & FE_UNDERFLOW) raise |= fpe(c, F_U);
    if (flags & FE_OVERFLOW) raise |= fpe(c, F_O);
    if (flags & FE_INVALID) raise |= fpe(c, F_V);
    return raise ? fpe_raise(c) : true;
}

/* A subnormal result: an unimplemented operation, or flushed to zero (or
 * the smallest normal number, by the rounding mode) when FS is set. */
static bool check_output32(vr4300 *c, uint32_t *v)
{
    int class = fpclassify(f32_of(*v));
    if (class == FP_SUBNORMAL) {
        if (!(c->fcr31 & FCR_FS) || (c->fcr31 & (3u << 7))) return unimplemented(c);
        fpe(c, F_U);
        fpe(c, F_I);
        uint32_t sign = *v & 0x80000000u;
        switch (c->fcr31 & 3) {
        case 2: *v = sign ? 0x80000000u : 0x00800000u; break;
        case 3: *v = sign ? 0x80800000u : 0; break;
        default: *v = sign; break;
        }
    } else if (class == FP_NAN) {
        *v = 0x7fbfffff;
    }
    return true;
}

static bool check_output64(vr4300 *c, uint64_t *v)
{
    int class = fpclassify(f64_of(*v));
    if (class == FP_SUBNORMAL) {
        if (!(c->fcr31 & FCR_FS) || (c->fcr31 & (3u << 7))) return unimplemented(c);
        fpe(c, F_U);
        fpe(c, F_I);
        uint64_t sign = *v & 0x8000000000000000ull;
        switch (c->fcr31 & 3) {
        case 2: *v = sign ? sign : 0x0010000000000000ull; break;
        case 3: *v = sign ? 0x8010000000000000ull : 0; break;
        default: *v = sign; break;
        }
    } else if (class == FP_NAN) {
        *v = 0x7ff7ffffffffffffull;
    }
    return true;
}

/* Around one host operation: the console's rounding mode set and the flags
 * cleared, then the flags read and the mode put back. x86-64 has both in one
 * register; fenv.h's functions are several times slower there. */
#ifdef __x86_64__
static void host_begin(const vr4300 *c)
{
    static const unsigned round[4] = {0x0000, 0x6000, 0x4000, 0x2000};
    _mm_setcsr(0x1f80 | round[c->fcr31 & 3]);
}

static int host_end(void)
{
    unsigned f = _mm_getcsr();
    _mm_setcsr(0x1f80);
    return (f & 1 ? FE_INVALID : 0) | (f & 4 ? FE_DIVBYZERO : 0) | (f & 8 ? FE_OVERFLOW : 0) |
           (f & 16 ? FE_UNDERFLOW : 0) | (f & 32 ? FE_INEXACT : 0);  /* MinGW's constants are not these bits */
}
#else
static void host_begin(const vr4300 *c)
{
    fesetround(host_round[c->fcr31 & 3]);
    feclearexcept(FE_ALL_EXCEPT);
}

static int host_end(void)
{
    int flags = fetestexcept(FE_DIVBYZERO | FE_INEXACT | FE_UNDERFLOW | FE_OVERFLOW | FE_INVALID);
    fesetround(FE_TONEAREST);
    return flags;
}
#endif

/* One host operation in the console's rounding mode. The volatile copies
 * keep the compiler from moving the operation past the mode changes. */
enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_SQRT, OP_NEG, OP_TO32, OP_TO64 };

static int host_op32(const vr4300 *c, unsigned op, float a, float b, float *out)
{
    host_begin(c);
    volatile float x = a, y = b, r;
    switch (op) {
    case OP_ADD: r = x + y; break;
    case OP_SUB: r = x - y; break;
    case OP_MUL: r = x * y; break;
    case OP_DIV: r = x / y; break;
    case OP_SQRT: r = sqrtf(x); break;
    default: r = -x; break;
    }
    *out = r;
    return host_end();
}

static int host_op64(const vr4300 *c, unsigned op, double a, double b, double *out)
{
    host_begin(c);
    volatile double x = a, y = b, r;
    switch (op) {
    case OP_ADD: r = x + y; break;
    case OP_SUB: r = x - y; break;
    case OP_MUL: r = x * y; break;
    case OP_DIV: r = x / y; break;
    case OP_SQRT: r = sqrt(x); break;
    default: r = -x; break;
    }
    *out = r;
    return host_end();
}

/* Conversions: to single from double or an integer, to double from an integer. */
static int host_to32(const vr4300 *c, double a, float *out)
{
    host_begin(c);
    volatile double x = a;
    volatile float r = (float)x;
    *out = r;
    return host_end();
}

static int host_int_to32(const vr4300 *c, int64_t a, float *out)
{
    host_begin(c);
    volatile int64_t x = a;
    volatile float r = (float)x;
    *out = r;
    return host_end();
}

static int host_int_to64(const vr4300 *c, int64_t a, double *out)
{
    host_begin(c);
    volatile int64_t x = a;
    volatile double r = (double)x;
    *out = r;
    return host_end();
}

/* Cycles beyond an FPU instruction's own (n64-systemtest): operands whose
 * result needs no arithmetic are quick. */
enum { QUICK = 1 };
static const unsigned op_cycles32[5] = {2, 2, 4, 28, 28};
static const unsigned op_cycles64[5] = {2, 2, 7, 57, 57};

/* ADD to SQRT with these operands; one_bit: a fraction of 0, so MUL has nothing to add */
static bool quick(unsigned op, int a, int b, bool negative, bool one_bit)
{
    if (op == OP_SQRT) return a != FP_NORMAL || negative;
    return a != FP_NORMAL || b != FP_NORMAL || (op == OP_MUL && one_bit);
}

/* ROUND, TRUNC, CEIL, FLOOR and CVT to a 32- or 64-bit integer. */
static void to_integer(vr4300 *c, unsigned fd, double value, int class, unsigned how, bool wide)
{
    const bool number = class == FP_NORMAL || class == FP_ZERO;
    vr4300_advance(c, number && fabs(value) < (wide ? 0x1p53 : 0x1p32) ? 4 : QUICK);
    if (!number) {
        unimplemented(c);
        return;
    }
    if (wide ? (value >= 0x1p53 || value <= -0x1p53) : (value >= 0x1p31 || value < -0x1p31)) {
        unimplemented(c);
        return;
    }
    double r;
    switch (how) {
    case 0: r = nearbyint(value); break;
    case 1: r = trunc(value); break;
    case 2: r = ceil(value); break;
    case 3: r = floor(value); break;
    default:
        if (c->fcr31 & 3) fesetround(host_round[c->fcr31 & 3]);
        r = nearbyint(value);
        if (c->fcr31 & 3) fesetround(FE_TONEAREST);
        break;
    }
    if (!wide && (r >= 0x1p31 || r < -0x1p31)) {
        unimplemented(c);
        return;
    }
    if (r != value && fpe(c, F_I)) {
        fpe_raise(c);
        return;
    }
    c->fpr[fd] = wide ? (uint64_t)(int64_t)r : (uint32_t)(int32_t)r;
}

static void fpu_compare(vr4300 *c, unsigned cond, bool unordered, bool less, bool equal, bool na_signal, bool nb_signal)
{
    if (unordered) {
        if ((na_signal || nb_signal || (cond & 8)) && fpe(c, F_V)) {
            fpe_raise(c);
            return;
        }
        c->fcr31 = (cond & 1) ? c->fcr31 | FCR_C : c->fcr31 & ~(uint32_t)FCR_C;
        return;
    }
    bool r = ((cond & 4) && less) || ((cond & 2) && equal);
    c->fcr31 = r ? c->fcr31 | FCR_C : c->fcr31 & ~(uint32_t)FCR_C;
}

static void fpu_single(vr4300 *c, uint32_t w)
{
    unsigned ft = (w >> 16) & 31, fs = (w >> 11) & 31, fd = (w >> 6) & 31, f = w & 63;
    if (f == 0x06) {                                                                         /* MOV.S */
        if (fpu_usable(c)) c->fpr[fd] = fs64(c, fs);
        return;
    }
    if (!fpu_start(c)) return;
    uint32_t a = fs32(c, fs), b = (uint32_t)c->fpr[ft];
    float fa = f32_of(a), fb = f32_of(b), out;
    int ca = fpclassify(fa), cb = fpclassify(fb);
    if (f <= 0x04) {                                                                         /* ADD SUB MUL DIV SQRT */
        vr4300_advance(c, quick(f, ca, cb, a >> 31, !(a << 9) || !(b << 9)) ? QUICK : op_cycles32[f]);
        bool ok = f == 0x04 ? check_input(c, ca, snan32(a)) : check_inputs(c, ca, snan32(a), cb, snan32(b));
        if (!ok || !check_flags(c, host_op32(c, f, fa, fb, &out))) return;
        uint32_t v = bits32(out);
        if (!check_output32(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f == 0x05 || f == 0x07) {                                                            /* ABS NEG */
        if (!check_input(c, ca, snan32(a))) return;
        uint32_t v = f == 0x05 ? a & 0x7fffffffu : a ^ 0x80000000u;
        if (!check_output32(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f >= 0x08 && f <= 0x0f) {                                                            /* ROUND TRUNC CEIL FLOOR, .L and .W */
        to_integer(c, fd, fa, ca, f & 3, f < 0x0c);
        return;
    }
    if (f == 0x24 || f == 0x25) {                                                            /* CVT.W CVT.L */
        to_integer(c, fd, fa, ca, 4, f == 0x25);
        return;
    }
    if (f == 0x21) {                                                                         /* CVT.D */
        if (!check_input(c, ca, snan32(a))) return;
        double d = fa;
        uint64_t v = bits64(d);
        if (!check_output64(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f >= 0x30) {                                                                         /* C.cond */
        bool un = ca == FP_NAN || cb == FP_NAN;
        fpu_compare(c, f & 15, un, !un && fa < fb, !un && fa == fb, ca == FP_NAN && snan32(a), cb == FP_NAN && snan32(b));
        return;
    }
    unimplemented(c);                                                                        /* CVT.S and the rest */
}

static void fpu_double(vr4300 *c, uint32_t w)
{
    unsigned ft = (w >> 16) & 31, fs = (w >> 11) & 31, fd = (w >> 6) & 31, f = w & 63;
    if (f == 0x06) {                                                                         /* MOV.D */
        if (fpu_usable(c)) c->fpr[fd] = fs64(c, fs);
        return;
    }
    if (!fpu_start(c)) return;
    uint64_t a = fs64(c, fs), b = c->fpr[ft];
    double fa = f64_of(a), fb = f64_of(b), out;
    int ca = fpclassify(fa), cb = fpclassify(fb);
    if (f <= 0x04) {
        vr4300_advance(c, quick(f, ca, cb, a >> 63, !(a << 12) || !(b << 12)) ? QUICK : op_cycles64[f]);
        bool ok = f == 0x04 ? check_input(c, ca, snan64(a)) : check_inputs(c, ca, snan64(a), cb, snan64(b));
        if (!ok || !check_flags(c, host_op64(c, f, fa, fb, &out))) return;
        uint64_t v = bits64(out);
        if (!check_output64(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f == 0x05 || f == 0x07) {
        if (!check_input(c, ca, snan64(a))) return;
        uint64_t v = f == 0x05 ? a & 0x7fffffffffffffffull : a ^ 0x8000000000000000ull;
        if (!check_output64(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f >= 0x08 && f <= 0x0f) {
        to_integer(c, fd, fa, ca, f & 3, f < 0x0c);
        return;
    }
    if (f == 0x24 || f == 0x25) {
        to_integer(c, fd, fa, ca, 4, f == 0x25);
        return;
    }
    if (f == 0x20) {                                                                         /* CVT.S */
        vr4300_advance(c, QUICK);
        if (!check_input(c, ca, snan64(a))) return;
        float r;
        if (!check_flags(c, host_to32(c, fa, &r))) return;
        uint32_t v = bits32(r);
        if (!check_output32(c, &v)) return;
        c->fpr[fd] = v;
        return;
    }
    if (f >= 0x30) {
        bool un = ca == FP_NAN || cb == FP_NAN;
        fpu_compare(c, f & 15, un, !un && fa < fb, !un && fa == fb, ca == FP_NAN && snan64(a), cb == FP_NAN && snan64(b));
        return;
    }
    unimplemented(c);
}

/* CVT.S and CVT.D from a 32-bit (W) or 64-bit (L) integer. */
static void fpu_integer(vr4300 *c, uint32_t w, bool wide)
{
    unsigned fs = (w >> 11) & 31, fd = (w >> 6) & 31, f = w & 63;
    if (!fpu_start(c)) return;
    if (f != 0x20 && f != 0x21) {
        if (f <= 0x04 || (f >= 0x08 && f <= 0x0f) || f == 0x24 || f == 0x25) vr4300_advance(c, QUICK);  /* found out later: they exist for .S */
        unimplemented(c);
        return;
    }
    int64_t v = wide ? (int64_t)fs64(c, fs) : (int32_t)fs32(c, fs);
    const bool large = wide && (v >= 0x0080000000000000ll || v < -0x0080000000000000ll);
    vr4300_advance(c, v && !large ? 4 : QUICK);
    if (large) {
        unimplemented(c);
        return;
    }
    if (f == 0x20) {
        float r;
        if (!check_flags(c, host_int_to32(c, v, &r))) return;
        uint32_t bits = bits32(r);
        if (!check_output32(c, &bits)) return;
        c->fpr[fd] = bits;
    } else {
        double r;
        if (!check_flags(c, host_int_to64(c, v, &r))) return;
        uint64_t bits = bits64(r);
        if (!check_output64(c, &bits)) return;
        c->fpr[fd] = bits;
    }
}

static void ctc1(vr4300 *c, unsigned rd, uint32_t v)
{
    if (rd != 31) return;
    c->fcr31 = v & 0x0183ffff;
    uint32_t cause = (c->fcr31 >> 12) & 0x3f, enable = ((c->fcr31 >> 7) & 0x1f) | 0x20;
    if (cause & enable) fpe_raise(c);
}

void vr4300_cop1(vr4300 *c, uint32_t w)
{
    unsigned fs = (w >> 11) & 31;
    switch ((w >> 21) & 31) {
    case 0x00: case 0x01: case 0x04: case 0x05: if (fpu_usable(c)) vr4300_cop1_move(c, w); break;  /* MFC1 DMFC1 MTC1 DMTC1 */
    case 0x02:                                                                               /* CFC1 */
        if (fpu_usable(c)) VR_RT = vr4300_sx32(fs == 0 ? 0x0a00 : fs == 31 ? c->fcr31 : 0);
        break;
    case 0x06: if (fpu_usable(c)) ctc1(c, fs, (uint32_t)VR_RT); break;                       /* CTC1 */
    case 0x08: {                                                                             /* BC1F BC1T BC1FL BC1TL */
        if (!fpu_start(c)) break;
        if (((w >> 16) & 31) >= 4) { unimplemented(c); break; }
        bool on = (w >> 16) & 1, likely = (w >> 17) & 1;
        vr4300_branch(c, !!(c->fcr31 & FCR_C) == on, likely, vr4300_branch_target(c, w));
        break;
    }
    case 0x10: fpu_single(c, w); break;
    case 0x11: fpu_double(c, w); break;
    case 0x14: fpu_integer(c, w, false); break;
    case 0x15: fpu_integer(c, w, true); break;
    default:                                                                                 /* DCFC1, DCTC1 and the rest */
        if (fpu_start(c)) unimplemented(c);
        break;
    }
    c->r[0] = 0;
}

/* LWC1, LDC1, SWC1, SDC1; COP2's loads and stores are reserved. */
void vr4300_cop_load_store(vr4300 *c, uint32_t w)
{
    unsigned op = w >> 26, ft = (w >> 16) & 31;
    if ((op & 3) == 2) {
        if (!(c->cop0[R_STATUS] & ST_CU2)) vr4300_exception(c, VR4300_EXC_CPU, 2);
        else vr4300_exception(c, VR4300_EXC_RI, 2);
        return;
    }
    if (!fpu_usable(c)) return;
    uint64_t address = VR_RS + VR_IMM, v;
    switch (op) {
    case 0x31: if (vr4300_load(c, address, 4, &v)) vr4300_set_fpr32(c, ft, (uint32_t)v); break;
    case 0x35: if (vr4300_load(c, address, 8, &v)) vr4300_set_fpr64(c, ft, v); break;
    case 0x39: vr4300_store(c, address, 4, vr4300_fpr32(c, ft)); break;
    case 0x3d: vr4300_store(c, address, 8, vr4300_fpr64(c, ft)); break;
    }
}

/* -- the step -------------------------------------------------------- */

void vr4300_set_line(vr4300 *c, unsigned line, bool level)
{
    uint64_t bit = 1ull << (8 + line);
    c->cop0[R_CAUSE] = level ? c->cop0[R_CAUSE] | bit : c->cop0[R_CAUSE] & ~bit;
}

static void timer_due(vr4300 *c)
{
    c->cop0[R_CAUSE] |= CAUSE_TIMER;
    timer_set(c);
}

/* "b self; nop" or "j self; nop", a game's idle loop: nothing changes
 * before `until`, so whole rounds of it pass at once. Both words are in the
 * cache already, or the first round waits for the second. */
static void idle(vr4300 *c, uint32_t w)
{
    if (!vr4300_to_itself(w, (uint32_t)c->pc)) return;
    const uint64_t slot = c->pc + 4;
    const unsigned i = c->pc >> 5 & (VR4300_LINES - 1), j = slot >> 5 & (VR4300_LINES - 1);
    if (c->in_delay || reversed(c) || !(slot & 0xfff) || c->cache.itag[i] != c->cache.itag[j] ||
        vr4300_be_read(c->cache.code[j] + (slot & 31), 4)) return;
    if (c->until <= c->cycles + 2) return;
    uint64_t skip = (c->until - c->cycles - 1) & ~1ull;
    c->cycles += skip;
    c->steps += skip;
    if (c->code) c->code->skipped += skip;
}

static inline void issue(vr4300 *c, uint32_t w)
{
    if (vr4300_waits(w, c->pending)) vr4300_advance(c, 1);
    c->pending = (uint8_t)vr4300_leaves(w);
    vr4300_execute(c, w);
}

void vr4300_step(vr4300 *c)
{
    c->in_delay = c->delay;
    c->delay = false;
    c->after = c->next + 4;
    uint64_t status = c->cop0[R_STATUS];
    uint32_t physical;
    bool cached;
    if ((status & (ST_IE | ST_EXL | ST_ERL)) == ST_IE && (c->cop0[R_CAUSE] & status & 0xff00)) {
        vr4300_exception(c, VR4300_EXC_INT, 0);
    } else if (hit(c, c->pc, 4, c->cache.same, 5, &physical)) {
        uint32_t w = (uint32_t)vr4300_be_read(c->cache.code[c->pc >> 5 & (VR4300_LINES - 1)] + (physical & 31), 4);
        idle(c, w);
        issue(c, w);
    } else if (c->pc & 3) {
        address_error(c, c->pc, false);
    } else if (translate(c, c->pc, false, &physical, &cached)) {
        uint32_t w;
        physical = endian(c, physical, 4);
        if (cached) {
            w = code_fetch(c, c->pc, physical);
            if (physical < VR4300_RAM) idle(c, w);
        } else {
            if (physical < VR4300_RAM) vr4300_advance(c, UNCACHED);
            w = (uint32_t)c->bus.read(c->bus.context, physical, 4);
        }
        issue(c, w);
    }
    ++c->steps;
    ++c->cycles;
    if (c->cycles >= c->timer_at) timer_due(c);
    c->pc = c->next;
    c->next = c->after;
}

void vr4300_run(vr4300 *c)
{
    if (c->until > c->timer_at) c->until = c->timer_at;
    if (!c->code) {
        while (c->cycles < c->until) vr4300_step(c);
        return;
    }
    while (c->cycles < c->until) {
        uint64_t status = c->cop0[R_STATUS];
        bool interrupt = (status & (ST_IE | ST_EXL | ST_ERL)) == ST_IE && (c->cop0[R_CAUSE] & status & 0xff00);
        if (!c->delay && !interrupt) {
            uint32_t page;
            vr4300_block block = vr4300_code_at(c, &page);
            /* true: the next instruction is the interpreter's */
            if (block) {
                bool step = block(c, page);
                if (c->cycles >= c->timer_at) timer_due(c);
                if (!step || c->cycles >= c->until) continue;
            }
        }
        ++c->code->interpreted;
        vr4300_step(c);
    }
}

void vr4300_reset(vr4300 *c, vr4300_bus bus)
{
    memset(c, 0, sizeof *c);
    vr4300_tlb_changed();
    c->bus = bus;
    c->cop0[R_STATUS] = 0x34000000;   /* CU0, CU1 and FR, as the PIF leaves them */
    c->cop0[R_CONFIG] = 0x00008003;   /* big-endian; Config reads 0x7006e463 */
    c->cop0[R_EPC] = c->cop0[R_ERROREPC] = UINT64_MAX;
    c->cop0[R_BADVADDR] = UINT64_MAX;
    c->cop0[R_CONTEXT] = 0x7ffff0;
    c->cop0[R_XCONTEXT] = 0x1fffffff0ull;
    c->pc = 0xffffffffa4000040ull;
    c->next = c->pc + 4;
    timer_set(c);
}
