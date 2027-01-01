#include "mars_internal.h"

static void select_frame(Mars *m)
{
    if (m->vblank || !(m->mode & 3)) m->displayed = m->selected;
}

uint16_t mars_video_read(Mars *m, unsigned reg)
{
    switch (reg) {
    case 0: return m->mode | (m->md.pal ? 0 : 0x8000);
    case 2: return m->shift;
    case 4: return m->fill_len;
    case 6: return m->fill_addr;
    case 8: return m->fill_data;
    case 10:
        return (uint16_t)((m->vblank << 15) | (m->hblank << 14) |
                          ((m->vblank || m->hblank || !(m->mode & 1)) ? 0x2000 : 0) |
                          ((m->fill_until > m->clock) ? 2 : 0) |
                          m->displayed);
    default: return 0;
    }
}

void mars_video_write(Mars *m, unsigned reg, unsigned strobe, uint16_t value)
{
    switch (reg) {
    case 0:
        if (strobe & 1) m->mode = value & 0xc3, select_frame(m);
        break;
    case 2: if (strobe & 1) m->shift = value & 1; break;
    case 4: if (strobe & 1) m->fill_len = value & 0xff; break;
    case 6: m->fill_addr = mars_merge(m->fill_addr, value, strobe); break;
    case 8:
        m->fill_data = mars_merge(m->fill_data, value, strobe);
        if ((strobe & 1) && m->fill_until <= m->clock) {
            unsigned words = m->fill_len + 1;
            uint16_t *back = m->fb[m->displayed ^ 1];
            unsigned page = m->fill_addr & 0xff00, offset = m->fill_addr & 0xff;
            for (unsigned i = 0; i < words; ++i) back[page | ((offset + i) & 255)] = m->fill_data;
            m->fill_addr = (uint16_t)(page | ((offset + words) & 255));
            m->fill_until = m->clock + MARS_SH_TICKS * (7 + 3 * words);
        }
        break;
    case 10: if (strobe & 1) m->selected = value & 1, select_frame(m); break;
    }
}

void mars_frame_write(Mars *m, unsigned word, int overwrite, unsigned strobe, uint16_t value)
{
    if (m->fill_until > m->clock) return;
    if (overwrite || strobe != 3) {
        if (!(value & 0xff00)) strobe &= ~2u;
        if (!(value & 0x00ff)) strobe &= ~1u;
    }
    /* A queued FS change takes effect at vertical blank. Until then the
     * CPU continues to access the bank opposite the displayed bank. */
    uint16_t *pixel = &m->fb[m->displayed ^ 1][word];
    *pixel = mars_merge(*pixel, value, strobe);
}

static void scanline(Mars *m, unsigned line)
{
    unsigned mode = m->mode & 3;
    m->scan_enabled = (m->control & 1) && mode && line < (m->mode & 0x40 ? 240u : 224u);
    m->scan_priority = !!(m->mode & 0x80);
    if (!m->scan_enabled) return;
    const uint16_t *front = m->fb[m->displayed];
    uint16_t address = front[line];
    if (mode == 3) {
        for (unsigned x = 0; x < 320;) {
            uint16_t run = front[address++];
            unsigned end = x + (run >> 8) + 1;
            if (end > 320) end = 320;
            while (x < end) m->scan[x++] = m->palette[run & 255];
        }
    } else {
        for (unsigned x = 0; x < 320; ++x) {
            unsigned pixel = x + m->shift;
            if (mode == 2) m->scan[x] = front[(uint16_t)(address + x)];
            else {
                uint16_t word = front[(uint16_t)(address + pixel / 2)];
                m->scan[x] = m->palette[(word >> (pixel & 1 ? 0 : 8)) & 255];
            }
        }
    }
}

void mars_raster(void *context, int line, int hblank, uint64_t now)
{
    Mars *m = context;
    mars_run(m, now);
    m->hblank = (uint8_t)hblank;
    if (!hblank) {
        if (!m->h_counter) m->h_counter = (uint16_t)m->h_period + 1;
        unsigned previous = m->vblank;
        m->vblank = line >= (m->mode & 0x40 ? 240 : 224);
        if (m->vblank && !previous) {
            select_frame(m);
            for (unsigned i = 0; i < 2; ++i) m->sh[i].pending |= m->sh[i].mask & MARS_V_IRQ;
        }
        scanline(m, (unsigned)line);
    } else if ((!m->vblank || m->h_vblank) && m->h_counter && !--m->h_counter) {
        for (unsigned i = 0; i < 2; ++i) m->sh[i].pending |= m->sh[i].mask & MARS_H_IRQ;
    }
}

uint32_t mars_pixel(void *context, unsigned x, unsigned width, uint32_t base, int backdrop)
{
    Mars *m = context;
    if (!m->scan_enabled) return base;
    uint16_t color = m->scan[x + (320 - width) / 2];
    if (!backdrop && ((color >> 15) == m->scan_priority)) return base;
    unsigned r = color & 31, g = (color >> 5) & 31, b = (color >> 10) & 31;
    return ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (b << 3 | b >> 2);
}

static unsigned period(const Mars *m)
{
    unsigned clocks = (m->pwm_cycle - 1u) & 0xfff;
    return clocks ? clocks : 1;
}

static unsigned route(const Mars *m, unsigned side)
{
    return (m->pwm_control >> (side * 2)) & 3;
}

static int pwm_running(const Mars *m)
{
    unsigned left = route(m, 0), right = route(m, 1);
    return m->pwm_cycle != 1 && ((left == 1 || left == 2) || (right == 1 || right == 2));
}

uint16_t mars_pwm_read(Mars *m, unsigned reg)
{
    if (reg == 0x30) return m->pwm_control;
    if (reg == 0x32) return m->pwm_cycle;
    unsigned i = (reg - 0x34) >> 1;
    unsigned full = i == 2 ? m->pwm[0].count == 3 || m->pwm[1].count == 3 : m->pwm[i].count == 3;
    unsigned empty = i == 2 ? !m->pwm[0].count && !m->pwm[1].count : !m->pwm[i].count;
    return (uint16_t)(m->pwm_latch[i] | full << 15 | empty << 14);
}

static void push(MarsPwmFifo *fifo, uint16_t value)
{
    if (fifo->count == 3) {
        fifo->head = (fifo->head + 1) % 3;
        --fifo->count;
    }
    fifo->data[(fifo->head + fifo->count) % 3] = value;
    ++fifo->count;
}

void mars_pwm_write(Mars *m, unsigned reg, unsigned strobe, uint16_t value, int sh2)
{
    if (reg == 0x30) {
        unsigned mask = sh2 ? 0x0f9f : 0x001f;
        m->pwm_control = (uint16_t)((m->pwm_control & ~mask) |
                                   (mars_merge(m->pwm_control, value, strobe) & mask));
        if (sh2 && (strobe & 2)) m->pwm_periods = 0;
        if (!pwm_running(m)) m->pwm_next = UINT64_MAX;
        else if (m->pwm_next == UINT64_MAX) m->pwm_next = m->clock + period(m) * MARS_SH_TICKS;
    } else if (reg == 0x32) {
        m->pwm_cycle = mars_merge(m->pwm_cycle, value, strobe) & 0xfff;
        m->pwm_next = pwm_running(m) ? m->clock + period(m) * MARS_SH_TICKS : UINT64_MAX;
    } else {
        unsigned i = (reg - 0x34) >> 1;
        m->pwm_latch[i] = mars_merge(m->pwm_latch[i], value, strobe) & 0xfff;
        if (strobe & 1) {
            if (i != 1) push(&m->pwm[0], m->pwm_latch[i]);
            if (i != 0) push(&m->pwm[1], m->pwm_latch[i]);
        }
    }
}

void mars_pwm_tick(Mars *m)
{
    for (unsigned i = 0; i < 2; ++i) {
        MarsPwmFifo *fifo = &m->pwm[i];
        if (fifo->count) {
            fifo->sample = fifo->data[fifo->head];
            fifo->head = (fifo->head + 1) % 3;
            --fifo->count;
        }
    }
    if (m->pwm_periods++ == (((m->pwm_control >> 8) - 1u) & 15u)) {
        m->pwm_periods = 0;
        for (unsigned i = 0; i < 2; ++i) m->sh[i].pending |= m->sh[i].mask & MARS_PWM_IRQ;
        m->pwm_dreq = m->pwm_control & 0x80 ? 3 : 0;
    }
    m->pwm_next += period(m) * MARS_SH_TICKS;
}

void mars_mix(void *context, uint64_t now, float *left, float *right)
{
    Mars *m = context;
    mars_run(m, now);
    float *out[2] = {left, right};
    for (unsigned side = 0; side < 2; ++side) {
        unsigned mode = route(m, side);
        float sample = 0;
        if (pwm_running(m) && (mode == 1 || mode == 2)) {
            unsigned ticks = m->pwm[side ^ (mode == 2)].sample;
            unsigned clocks = period(m);
            if (ticks > clocks) ticks = clocks;
            sample = 2.0f * ticks / clocks - 1.0f;
        }
        float filtered = sample - m->pwm_in[side] + 0.999f * m->pwm_out[side];
        m->pwm_in[side] = sample;
        m->pwm_out[side] = filtered;
        *out[side] += 0.25f * filtered;
    }
}
