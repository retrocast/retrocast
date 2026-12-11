/* The Game Boy's sound: ported from SameBoy's Core/apu.c (ea667ad), whose
 * channels run on the APU's 2 MHz clock with the hardware's quirks (SameSuite,
 * blargg dmg_sound and cgb_sound). Our changes: the bus, model and DIV hooks
 * map onto Gb; SameBoy's band-limited output stage is replaced by our mix
 * (apu_tick). The rest is SameBoy's code as written.
 *
 * SameBoy Copyright (c) 2015-2026 Lior Halphon

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
  
  The files contained under the iOS directory in this repository are subject to
  this addition condition:
  
  A written permission from Lior Halphon is required to distribute copies or
  substantial portions of the Software in a digital marketplace, such as
  Apple's App Store.
 */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "gb.h"

typedef Gb GB_gameboy_t;
#define likely(x) (x)
#define unlikely(x) (x)
enum { SB_MODEL_DMG_B = 0x002, SB_MODEL_MGB = 0x100, SB_MODEL_CGB_0 = 0x200, SB_MODEL_CGB_A, SB_MODEL_CGB_B,
       SB_MODEL_CGB_C, SB_MODEL_CGB_D, SB_MODEL_CGB_E };
/* ours: DMG (and its variants), the Color as CGB-C, or CGB-E */
#define SB_MODEL(gb) ((gb)->cgb == 2 ? SB_MODEL_CGB_E : (gb)->cgb ? SB_MODEL_CGB_C : SB_MODEL_DMG_B)
enum {
    GB_IO_NR10 = 0x10,
    GB_IO_NR11 = 0x11,
    GB_IO_NR12 = 0x12,
    GB_IO_NR13 = 0x13,
    GB_IO_NR14 = 0x14,
    GB_IO_NR21 = 0x16,
    GB_IO_NR22 = 0x17,
    GB_IO_NR23 = 0x18,
    GB_IO_NR24 = 0x19,
    GB_IO_NR30 = 0x1A,
    GB_IO_NR31 = 0x1B,
    GB_IO_NR32 = 0x1C,
    GB_IO_NR33 = 0x1D,
    GB_IO_NR34 = 0x1E,
    GB_IO_NR41 = 0x20,
    GB_IO_NR42 = 0x21,
    GB_IO_NR43 = 0x22,
    GB_IO_NR44 = 0x23,
    GB_IO_NR50 = 0x24,
    GB_IO_NR51 = 0x25,
    GB_IO_NR52 = 0x26,
    GB_IO_WAV_END = 0x3F,
    GB_IO_WAV_START = 0x30,
};

void GB_apu_run(GB_gameboy_t *gb, bool force);
void GB_apu_init(GB_gameboy_t *gb);
uint8_t GB_apu_read(GB_gameboy_t *gb, uint8_t reg);
void GB_apu_write(GB_gameboy_t *gb, uint8_t reg, uint8_t value);
void GB_apu_div_event(GB_gameboy_t *gb);
void GB_apu_div_secondary_event(GB_gameboy_t *gb);
void GB_apu_delayed_envelope_tick(GB_gameboy_t *gb);
bool GB_apu_is_DAC_enabled(GB_gameboy_t *gb, GB_channel_t index);

static const uint8_t duties[] = {
    0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 1, 1, 1,
    0, 1, 1, 1, 1, 1, 1, 0,
};

bool GB_apu_is_DAC_enabled(GB_gameboy_t *gb, GB_channel_t index)
{
    if (SB_MODEL(gb) > SB_MODEL_CGB_E) {
        /* On the AGB, mixing is done digitally, so there are no per-channel
           DACs. Instead, all channels are summed digital regardless of
           whatever the DAC state would be on a CGB or earlier model. */
        return true;
    }
    
    switch (index) {
        case GB_SQUARE_1:
            return gb->io[GB_IO_NR12] & 0xF8;

        case GB_SQUARE_2:
            return gb->io[GB_IO_NR22] & 0xF8;

        case GB_WAVE:
            return gb->apu.wave_channel.enable;

        case GB_NOISE:
            return gb->io[GB_IO_NR42] & 0xF8;
            
        default: break;
    }

    return false;
}



static void update_sample_internal(GB_gameboy_t *gb, GB_channel_t index, int8_t value, unsigned cycles_offset, bool force_update)
{
    (void)cycles_offset;
    if (!force_update && value == 0 && gb->apu.samples[index] == 0) return;
    if (GB_apu_is_DAC_enabled(gb, index)) gb->apu.samples[index] = value;
}

static void update_sample(GB_gameboy_t *gb, GB_channel_t index, int8_t value, unsigned cycles_offset)
{
    update_sample_internal(gb, index, value, cycles_offset, false);
}



static void update_square_sample(GB_gameboy_t *gb, GB_channel_t index, unsigned cycles)
{
    if (gb->apu.square_channels[index].sample_surpressed) {
        if (SB_MODEL(gb) > SB_MODEL_CGB_E) {
            update_sample(gb, index, gb->apu.samples[index], 0);
        }
        return;
    }

    uint8_t duty = gb->io[index == GB_SQUARE_1? GB_IO_NR11 :GB_IO_NR21] >> 6;
    /* DUWO/DOME sample duty on the frequency clock, not envelope writes or
       retriggers. Volume still changes immediately against the retained bit.
       TODO: only measured on one DMG (CPU revision unconfirmed);
       assumed shared by all pre-CGB models. */
    bool output = !(gb->cgb != 0) ? gb->apu.square_duty_output[index] :
                  duties[gb->apu.square_channels[index].current_sample_index + duty * 8];
    update_sample(gb, index,
                  output?
                  gb->apu.square_channels[index].current_volume : 0,
                  cycles);
}

static inline void update_wave_sample(GB_gameboy_t *gb, unsigned cycles)
{
    if (gb->apu.wave_channel.current_sample_index & 1) {
        update_sample(gb, GB_WAVE,
                      (gb->apu.wave_channel.current_sample_byte & 0xF) >> gb->apu.wave_channel.shift,
                      cycles);
    }
    else {
        update_sample(gb, GB_WAVE,
                      (gb->apu.wave_channel.current_sample_byte >> 4) >> gb->apu.wave_channel.shift,
                      cycles);
    }
}

static inline void set_envelope_clock(GB_envelope_clock_t *clock, bool value, bool direction, uint8_t volume)
{
    if (clock->clock == value) return;
    if (value) {
        clock->clock = true;
        clock->should_lock = (volume == 0xF && direction) || (volume == 0x0 && !direction);
    }
    else {
        clock->clock = false;
        clock->locked |= clock->should_lock;
    }
}

static void _nrx2_glitch(uint8_t *volume, uint8_t value, uint8_t old_value, uint8_t *countdown, GB_envelope_clock_t *lock)
{
    if (lock->clock) {
        *countdown = value & 7;
    }
    bool should_tick = (value & 7) && !(old_value & 7) && !lock->locked;
    bool should_invert = (value & 8) ^ (old_value & 8);
    
    if ((value & 0xF) == 8 && (old_value & 0xF) == 8 && !lock->locked) {
        should_tick = true;
    }
    
    if (should_invert) {
        // The weird and over-the-top way clocks for this counter are connected cause
        // some weird ways for it to invert
        if (value & 8) {
            if (!(old_value & 7) && !lock->locked) {
                *volume ^= 0xF;
            }
            else {
                *volume = 0xE - *volume;
                *volume &= 0xF;
            }
            should_tick = false; // Somehow prevents ticking?
        }
        else {
            *volume = 0x10 - *volume;
            *volume &= 0xF;
        }
    }
    if (should_tick) {
        if (value & 8) {
            (*volume)++;
        }
        else {
            (*volume)--;
        }
        *volume &= 0xF;
    }
    else if (!(value & 7) && lock->clock) {
        set_envelope_clock(lock, false, 0, 0);
    }
}

static void nrx2_glitch(GB_gameboy_t *gb, uint8_t *volume, uint8_t value, uint8_t old_value, uint8_t *countdown, GB_envelope_clock_t *lock)
{
    /* Note: on pre-CGB models *some* of these are non-deterministic. Specifically,
       $x0 writes seem to be  non-deterministic while  $x8 always work as expected.
       TODO: Might be useful  to find which cases are  non-deterministic, and allow
       the debugger to issue  warnings when they're used.  I suspect writes to/from
       $xF are guaranteed to be deterministic. */
    if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
        _nrx2_glitch(volume, 0xFF, old_value, countdown, lock);
        _nrx2_glitch(volume, value, 0xFF, countdown, lock);
    }
    else {
        _nrx2_glitch(volume, value, old_value, countdown, lock);
    }
}

static void tick_square_envelope(GB_gameboy_t *gb, GB_channel_t index)
{
    set_envelope_clock(&gb->apu.square_channels[index].envelope_clock, false, 0, 0);
    if (gb->apu.square_channels[index].envelope_clock.locked) return;
    uint8_t nrx2 = gb->io[index == GB_SQUARE_1? GB_IO_NR12 : GB_IO_NR22];
    
    if (!(nrx2 & 7)) return;
    if (gb->double_speed) {
        if (index == GB_SQUARE_1) {
            gb->apu.pcm_mask[0] &= gb->apu.square_channels[GB_SQUARE_1].current_volume | 0xF1;
        }
        else {
            /* Note: CGB-0 behavior is instance specific and non-deterministic. Emulated behavior follows my CGB-0,
                     except that my CGB-0 sometimes yields "1" for 8->7 and 4->3 transitions. */
            uint8_t mask;
            if (unlikely(SB_MODEL(gb) == SB_MODEL_CGB_0)) {
                if (gb->apu.square_channels[GB_SQUARE_2].current_volume == 1 && (gb->io[GB_IO_NR22] & 8)) {
                    mask = 0x1F;
                }
                else {
                    mask = 0x3F;
                }
            }
            else {
                mask = 0x3F;
            }
            gb->apu.pcm_mask[0] &= (gb->apu.square_channels[GB_SQUARE_2].current_volume << 4) | mask;
        }
    }
    
    set_envelope_clock(&gb->apu.square_channels[index].envelope_clock, false, 0, 0);
    
    if (nrx2 & 8) {
            gb->apu.square_channels[index].current_volume++;
        }
        else {
            gb->apu.square_channels[index].current_volume--;
        }

    if (gb->apu.is_active[index]) {
        update_square_sample(gb, index, 0);
    }
}

static void tick_noise_envelope(GB_gameboy_t *gb)
{
    set_envelope_clock(&gb->apu.noise_channel.envelope_clock, false, 0, 0);
    if (gb->apu.noise_channel.envelope_clock.locked) return;
    
    uint8_t nr42 = gb->io[GB_IO_NR42];
    if (!(nr42 & 7)) return;

    if (gb->double_speed) {
        gb->apu.pcm_mask[1] &= (gb->apu.noise_channel.current_volume << 4) | 0x1F;
    }
    
    if (nr42 & 8) {
            gb->apu.noise_channel.current_volume++;
        }
        else {
            gb->apu.noise_channel.current_volume--;
        }

    if (gb->apu.is_active[GB_NOISE]) {
        update_sample(gb, GB_NOISE,
                      (gb->apu.noise_channel.lfsr & 1) ?
                      gb->apu.noise_channel.current_volume : 0,
                      0);
    }
}

static void sweep_calculation_done(GB_gameboy_t *gb, unsigned cycles)
{
    /* APU bug: sweep frequency is checked after adding the sweep delta twice */
    if (gb->apu.channel_1_restart_hold == 0) {
        gb->apu.shadow_sweep_sample_length = gb->apu.square_channels[GB_SQUARE_1].sample_length;
    }
    if (gb->io[GB_IO_NR10] & 8) {
        gb->apu.sweep_length_addend ^= 0x7FF;
    }
    if (gb->apu.shadow_sweep_sample_length + gb->apu.sweep_length_addend > 0x7FF && !(gb->io[GB_IO_NR10] & 8)) {
        gb->apu.is_active[GB_SQUARE_1] = false;
        update_sample(gb, GB_SQUARE_1, 0, gb->apu.square_sweep_calculate_countdown * 2 - cycles);
    }
    gb->apu.channel1_completed_addend = gb->apu.sweep_length_addend;
}

static void trigger_sweep_calculation(GB_gameboy_t *gb)
{
    if ((gb->io[GB_IO_NR10] & 0x70) && gb->apu.square_sweep_countdown == 7) {
        if (gb->io[GB_IO_NR10] & 0x07) {
            gb->apu.square_channels[GB_SQUARE_1].sample_length =
            gb->apu.sweep_length_addend + gb->apu.shadow_sweep_sample_length + !!(gb->io[GB_IO_NR10] & 0x8);
            gb->apu.square_channels[GB_SQUARE_1].sample_length &= 0x7FF;
        }
        if (gb->apu.channel_1_restart_hold == 0) {
            gb->apu.sweep_length_addend = gb->apu.square_channels[GB_SQUARE_1].sample_length;
            gb->apu.sweep_length_addend >>= (gb->io[GB_IO_NR10] & 7);
        }
        
        /* Recalculation and overflow check only occurs after a delay */
        gb->apu.square_sweep_calculate_countdown = gb->io[GB_IO_NR10] & 0x7;
        // TODO: this is a hack because DIV write timing is inaccurate. Will probably break on odd mode.
        gb->apu.square_sweep_calculate_countdown_reload_timer = 1 + gb->apu.lf_div;
        if (!gb->double_speed && gb->during_div_write) {
            gb->apu.square_sweep_calculate_countdown_reload_timer = 1;
        }
        gb->apu.unshifted_sweep = !(gb->io[GB_IO_NR10] & 0x7);
        gb->apu.square_sweep_countdown = ((gb->io[GB_IO_NR10] >> 4) & 7) ^ 7;
        if (gb->apu.square_sweep_calculate_countdown == 0) {
            gb->apu.square_sweep_instant_calculation_done = true;
        }
    }
}

void GB_apu_delayed_envelope_tick(GB_gameboy_t *gb)
{
    gb->apu.pending_envelope_tick = false;
    if (!gb->apu.global_enable) return;
    
    GB_apu_run(gb, true);
    gb->apu.pcm_mask[0] = gb->apu.pcm_mask[1] = 0xFF;


    for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
        if (gb->apu.square_channels[i].envelope_clock.clock) {
            tick_square_envelope(gb, i);
        }
    }
    
    if (gb->apu.noise_channel.envelope_clock.clock) {
        tick_noise_envelope(gb);
    }
}

void GB_apu_div_event(GB_gameboy_t *gb)
{
    GB_apu_run(gb, true);
    gb->apu.pcm_mask[0] = gb->apu.pcm_mask[1] = 0xFF;

    if (!gb->apu.global_enable) return;
    if (gb->apu.skip_div_event == GB_SKIP_DIV_EVENT_SKIP) {
        gb->apu.skip_div_event = GB_SKIP_DIV_EVENT_SKIPPED;
        return;
    }
    if (gb->apu.skip_div_event == GB_SKIP_DIV_EVENT_SKIPPED) {
        gb->apu.skip_div_event = GB_SKIP_DIV_EVENT_INACTIVE;
    }
    else {
        gb->apu.div_divider++;
    }

    if ((gb->apu.div_divider & 7) == 7) {
        for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
            if (!gb->apu.square_channels[i].envelope_clock.clock) {
                gb->apu.square_channels[i].volume_countdown--;
                gb->apu.square_channels[i].volume_countdown &= 7;
            }
        }
        if (!gb->apu.noise_channel.envelope_clock.clock) {
            gb->apu.noise_channel.volume_countdown--;
            gb->apu.noise_channel.volume_countdown &= 7;
        }
    }

    if (gb->double_speed && (SB_MODEL(gb) == SB_MODEL_CGB_D || SB_MODEL(gb) == SB_MODEL_CGB_E)) {
        gb->apu.pending_envelope_tick = true;
    }
    else {
        for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
            if (gb->apu.square_channels[i].envelope_clock.clock) {
                tick_square_envelope(gb, i);
            }
        }
        
        if (gb->apu.noise_channel.envelope_clock.clock) {
            tick_noise_envelope(gb);
        }
    }
    
    if ((gb->apu.div_divider & 1) == 1) {
        for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
            if (gb->apu.square_channels[i].length_enabled) {
                if (gb->apu.square_channels[i].pulse_length) {
                    if (!--gb->apu.square_channels[i].pulse_length) {
                        gb->apu.is_active[i] = false;
                        update_sample(gb, i, 0, 0);
                    }
                }
            }
        }

        if (gb->apu.wave_channel.length_enabled) {
            if (gb->apu.wave_channel.pulse_length) {
                if (!--gb->apu.wave_channel.pulse_length) {
                    if (gb->apu.is_active[GB_WAVE] && SB_MODEL(gb) > SB_MODEL_CGB_E) {
                        if (gb->apu.wave_channel.sample_countdown == 0) {
                            gb->apu.wave_channel.current_sample_byte =
                                gb->io[GB_IO_WAV_START + (((gb->apu.wave_channel.current_sample_index + 1) & 0xF) >> 1)];
                        }
                        else if (gb->apu.wave_channel.sample_countdown == 9) {
                            // TODO: wtf?
                            gb->apu.wave_channel.current_sample_byte = gb->io[GB_IO_WAV_START];
                        }
                    }
                    gb->apu.is_active[GB_WAVE] = false;
                    update_sample(gb, GB_WAVE, 0, 0);
                }
            }
        }

        if (gb->apu.noise_channel.length_enabled) {
            if (gb->apu.noise_channel.pulse_length) {
                if (!--gb->apu.noise_channel.pulse_length) {
                    gb->apu.is_active[GB_NOISE] = false;
                    update_sample(gb, GB_NOISE, 0, 0);
                }
            }
        }
    }

    if ((gb->apu.div_divider & 3) == 3) {
        gb->apu.square_sweep_countdown++;
        gb->apu.square_sweep_countdown &= 7;
        trigger_sweep_calculation(gb);
    }
}

void GB_apu_div_secondary_event(GB_gameboy_t *gb)
{
    GB_apu_run(gb, true);
    gb->apu.pcm_mask[0] = gb->apu.pcm_mask[1] = 0xFF;

    if (!gb->apu.global_enable) return;
    for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
        uint8_t nrx2 = gb->io[i == GB_SQUARE_1? GB_IO_NR12 : GB_IO_NR22];
        if (gb->apu.is_active[i] && gb->apu.square_channels[i].volume_countdown == 0) {
            set_envelope_clock(&gb->apu.square_channels[i].envelope_clock,
                               (gb->apu.square_channels[i].volume_countdown = nrx2 & 7),
                               nrx2 & 8,
                               gb->apu.square_channels[i].current_volume);

        }
    }
    
    if (gb->apu.is_active[GB_NOISE] && gb->apu.noise_channel.volume_countdown == 0) {
        set_envelope_clock(&gb->apu.noise_channel.envelope_clock,
                           (gb->apu.noise_channel.volume_countdown = gb->io[GB_IO_NR42] & 7),
                           gb->io[GB_IO_NR42] & 8,
                           gb->apu.noise_channel.current_volume);
    }
}

static void update_lfsr(GB_gameboy_t *gb, unsigned cycles_offset)
{
    gb->apu.noise_channel.current_lfsr_sample = gb->apu.noise_channel.lfsr & 1;
    if (gb->apu.is_active[GB_NOISE]) {
        update_sample(gb, GB_NOISE,
                      gb->apu.noise_channel.current_lfsr_sample ?
                      gb->apu.noise_channel.current_volume : 0,
                      cycles_offset);
    }
}

static bool lfsr_feedback(GB_gameboy_t *gb)
{
    return (gb->apu.noise_channel.lfsr ^ (gb->apu.noise_channel.lfsr >> 1) ^ 1) & 1;
}

static void shift_lfsr_with_feedback(GB_gameboy_t *gb, unsigned cycles_offset, bool new_high_bit)
{
    gb->apu.lfsr_bit_7_before_step = gb->apu.noise_channel.lfsr & 0x80;
    unsigned high_bit_mask = gb->apu.noise_channel.narrow ? 0x4040 : 0x4000;
    gb->apu.noise_channel.lfsr >>= 1;
    
    if (new_high_bit) {
        gb->apu.noise_channel.lfsr |= high_bit_mask;
    }
    else {
        /* This code is not redundent, it's relevant when switching LFSR widths */
        gb->apu.noise_channel.lfsr &= ~high_bit_mask;
    }
    
    update_lfsr(gb, cycles_offset);
    gb->apu.lfsr_stepped_in_narrow = gb->apu.noise_channel.narrow;
}

static void step_lfsr(GB_gameboy_t *gb, unsigned cycles_offset)
{
    /* Some NR43 corruptions model partial/subcycle shifts, rather than a normal
       clock edge. Retain their instantaneous-feedback approximation. */
    shift_lfsr_with_feedback(gb, cycles_offset, lfsr_feedback(gb));
}

static void clock_lfsr(GB_gameboy_t *gb, unsigned cycles_offset)
{
    /* TODO: only measured on one DMG (CPU revision unconfirmed); feedback latching,
       including its reset and NR43 edges, is assumed shared by all pre-CGB models. */
    shift_lfsr_with_feedback(gb, cycles_offset,
                            !(gb->cgb != 0) ? gb->apu.noise_feedback_latch : lfsr_feedback(gb));
}

static uint8_t read_wave_sample_bus(GB_gameboy_t *gb)
{
    /* Model the inactive DMG wave bus as pulled high. The held sample changes
       on a sample clock, not immediately on length expiry or retrigger.
       Preserve the existing pending-read behavior if its gate has stopped. */
    if (!(gb->cgb != 0) && !gb->apu.is_active[GB_WAVE] &&
        gb->apu.wave_channel.enable && gb->apu.wave_channel.pulsed) {
        return 0xFF;
    }
    return gb->io[GB_IO_WAV_START + (gb->address_bus & 0xF)];
}

void GB_apu_run(GB_gameboy_t *gb, bool force)
{
    (void)force;
    uint16_t cycles = gb->apu.apu_cycles;
    gb->apu.apu_cycles = 0;
    if (!cycles) return;

    if (unlikely(gb->apu.wave_channel.bugged_read_countdown)) {
        uint16_t cycles_left = cycles;
        while (cycles_left) {
            cycles_left--;
            if (--gb->apu.wave_channel.bugged_read_countdown == 0) {
                gb->apu.wave_channel.current_sample_byte = read_wave_sample_bus(gb);
                if (gb->apu.is_active[GB_WAVE]) {
                    update_wave_sample(gb, 0);
                }
                break;
            }
        }
    }
    
    bool start_ch4 = false;
    if (likely(!gb->cpu.stopped || (gb->cgb != 0))) {
        if (gb->apu.noise_channel.dmg_delayed_start) {
            if (gb->apu.noise_channel.dmg_delayed_start == cycles) {
                gb->apu.noise_channel.dmg_delayed_start = 0;
                start_ch4 = true;
            }
            else if (gb->apu.noise_channel.dmg_delayed_start > cycles) {
                gb->apu.noise_channel.dmg_delayed_start -= cycles;
            }
            else {
                /* Split it into two */
                cycles -= gb->apu.noise_channel.dmg_delayed_start;
                gb->apu.apu_cycles = gb->apu.noise_channel.dmg_delayed_start;
                GB_apu_run(gb, true);
            }
        }
        /* To align the square signal to 1MHz */
        gb->apu.lf_div ^= cycles & 1;
        gb->apu.noise_channel.alignment += cycles;
        
        unsigned sweep_cycles = cycles / 2;
        if ((cycles & 1) && !gb->apu.lf_div) {
            sweep_cycles++;
        }

        if (gb->apu.square_sweep_calculate_countdown_reload_timer > sweep_cycles) {
            gb->apu.square_sweep_calculate_countdown_reload_timer -= sweep_cycles;
            sweep_cycles = 0;
        }
        else {
            if (gb->apu.square_sweep_calculate_countdown_reload_timer && !gb->apu.square_sweep_calculate_countdown && gb->apu.square_sweep_instant_calculation_done) {
                sweep_calculation_done(gb, cycles);
            }
            gb->apu.square_sweep_instant_calculation_done = false;
            sweep_cycles -= gb->apu.square_sweep_calculate_countdown_reload_timer;
            gb->apu.square_sweep_calculate_countdown_reload_timer = 0;
        }
        
        if (gb->apu.square_sweep_calculate_countdown &&
            (((gb->io[GB_IO_NR10] & 7) || gb->apu.unshifted_sweep))) { // Calculation is paused if the lower bits are 0
            if (gb->apu.square_sweep_calculate_countdown > sweep_cycles) {
                gb->apu.square_sweep_calculate_countdown -= sweep_cycles;
            }
            else {
                gb->apu.square_sweep_calculate_countdown = 0;
                sweep_calculation_done(gb, cycles);
            }
        }
        
        if (gb->apu.channel_1_restart_hold) {
            if (gb->apu.channel_1_restart_hold > cycles) {
                gb->apu.channel_1_restart_hold -= cycles;
            }
            else {
                gb->apu.channel_1_restart_hold = 0;
            }
        }

        for (unsigned i = GB_SQUARE_1; i <= GB_SQUARE_2; i++) {
            /* On pre-CGB models, length/sweep expiry gates output, not the frequency
               clock. GEXU/BUTA keep the duty sequencer running until DAC off.
               TODO: only measured on one DMG (CPU revision unconfirmed);
               assumed shared by all pre-CGB models. */
            if (gb->apu.is_active[i] || (!(gb->cgb != 0) && gb->apu.square_clock_active[i])) {
                uint16_t cycles_left = cycles;
                if (unlikely(gb->apu.square_channels[i].delay)) {
                    if (gb->apu.square_channels[i].delay < cycles_left) {
                        gb->apu.square_channels[i].delay = 0;
                    }
                    else {
                        gb->apu.square_channels[i].delay -= cycles_left;
                    }
                }
                while (unlikely(cycles_left > gb->apu.square_channels[i].sample_countdown)) {
                    cycles_left -= gb->apu.square_channels[i].sample_countdown + 1;
                    gb->apu.square_channels[i].sample_countdown = (gb->apu.square_channels[i].sample_length ^ 0x7FF) * 2 + 1;
                    gb->apu.square_channels[i].current_sample_index++;
                    gb->apu.square_channels[i].current_sample_index &= 0x7;
                    uint8_t duty = gb->io[i == GB_SQUARE_1? GB_IO_NR11 :GB_IO_NR21] >> 6;
                    gb->apu.square_duty_output[i] = duties[gb->apu.square_channels[i].current_sample_index + duty * 8];
                    gb->apu.square_channels[i].sample_surpressed = false;
                    if (cycles_left == 0 && gb->apu.samples[i] == 0) {
                        gb->apu.pcm_mask[0] &= i == GB_SQUARE_1? 0xF0 : 0x0F;
                    }
                    gb->apu.square_channels[i].did_tick = true;
                    if (gb->apu.is_active[i]) {
                        update_square_sample(gb, i, cycles - cycles_left);
                    }

                    uint8_t edge_sample_index = ((const uint8_t[]){7, 7, 5, 1})[duty];
                    if (gb->apu.square_channels[i].current_sample_index == edge_sample_index) {
                        gb->apu.out.edge_triggered[i] = true;
                    }
                }
                gb->apu.square_channels[i].just_reloaded = cycles_left == 0;
                if (cycles_left) {
                    gb->apu.square_channels[i].sample_countdown -= cycles_left;
                }
            }
        }

        gb->apu.wave_channel.wave_form_just_read = false;
        if (gb->apu.is_active[GB_WAVE]) {
            uint16_t cycles_left = cycles;
            while (unlikely(cycles_left > gb->apu.wave_channel.sample_countdown)) {
                cycles_left -= gb->apu.wave_channel.sample_countdown + 1;
                gb->apu.wave_channel.sample_countdown = gb->apu.wave_channel.sample_length ^ 0x7FF;
                gb->apu.wave_channel.current_sample_index++;
                gb->apu.wave_channel.current_sample_index &= 0x1F;
                gb->apu.wave_channel.current_sample_byte =
                    gb->io[GB_IO_WAV_START + (gb->apu.wave_channel.current_sample_index >> 1)];
                update_wave_sample(gb, cycles - cycles_left);
                gb->apu.wave_channel.wave_form_just_read = true;
                if (gb->apu.wave_channel.current_sample_index == 0) {
                    gb->apu.out.edge_triggered[GB_WAVE] = true;
                }
            }
            if (cycles_left) {
                gb->apu.wave_channel.sample_countdown -= cycles_left;
                gb->apu.wave_channel.wave_form_just_read = false;
            }
        }
        else if (gb->apu.wave_channel.enable && gb->apu.wave_channel.pulsed && SB_MODEL(gb) <= SB_MODEL_CGB_E) {
            uint16_t cycles_left = cycles;
            while (unlikely(cycles_left > gb->apu.wave_channel.sample_countdown)) {
                cycles_left -= gb->apu.wave_channel.sample_countdown + 1;
                gb->apu.wave_channel.sample_countdown = gb->apu.wave_channel.sample_length ^ 0x7FF;
                if (cycles_left) {
                    gb->apu.wave_channel.current_sample_byte = read_wave_sample_bus(gb);
                }
                else {
                    gb->apu.wave_channel.bugged_read_countdown = 1;
                }
            }
            if (cycles_left) {
                gb->apu.wave_channel.sample_countdown -= cycles_left;
            }
            if (gb->apu.wave_channel.sample_countdown == 0) {
                gb->apu.wave_channel.bugged_read_countdown = 2;
            }
        }
        
        // TODO: verify these conditions one a DMG somehow
        if (gb->apu.noise_counter_active || gb->apu.noise_background_counter_active) {
            uint16_t cycles_left = cycles;
            unsigned divisor = (gb->io[GB_IO_NR43] & 0x07) << 2;
            if (!divisor) divisor = 2;
            if (gb->apu.noise_channel.counter_countdown == 0) {
                gb->apu.noise_channel.counter_countdown = divisor;
            }
            // This while doesn't get an unlikely because the noise channel steps frequently enough
            while (cycles_left >= gb->apu.noise_channel.counter_countdown) {
                cycles_left -= gb->apu.noise_channel.counter_countdown;
                gb->apu.noise_channel.counter_countdown = divisor;
                uint16_t mask = 1 << (gb->io[GB_IO_NR43] >> 4);
                bool old_bit = gb->apu.noise_channel.counter & mask;
                gb->apu.noise_channel.counter++;
                gb->apu.noise_channel.counter &= 0x3FFF;
                gb->apu.noise_channel.did_step_counter = true;
                bool new_bit = gb->apu.noise_channel.counter & mask;

                /* DMG's JOTO feedback latch clocks on the falling edge; the
                   shift stages clock on the rising edge. Reset clears both, so
                   a rising edge before the first falling edge shifts in zero. */
                if (!(gb->cgb != 0) && old_bit && !new_bit && gb->apu.is_active[GB_NOISE]) {
                    gb->apu.noise_feedback_latch = lfsr_feedback(gb);
                }

                /* Step LFSR */
                if (new_bit && !old_bit && gb->apu.is_active[GB_NOISE]) {
                    if (cycles_left == 0 && gb->apu.samples[GB_NOISE] == 0 && !gb->double_speed) {
                        gb->apu.pcm_mask[1] &= 0x0F;
                    }
                    clock_lfsr(gb, cycles - cycles_left);
                }
            }
            if (cycles_left) {
                if (likely(gb->apu.noise_counter_active || gb->apu.noise_background_counter_active)) {
                    gb->apu.noise_channel.counter_countdown -= cycles_left;
                    gb->apu.noise_channel.countdown_reloaded = false;
                }
            }
            else {
                gb->apu.noise_channel.countdown_reloaded = true;
                gb->apu.out.edge_triggered[GB_NOISE] = true;
            }
        }
    }

    if (start_ch4) {
        GB_apu_write(gb, GB_IO_NR44, gb->io[GB_IO_NR44] | 0x80);
    }
}

void GB_apu_init(GB_gameboy_t *gb)
{
    memset(&gb->apu, 0, sizeof(gb->apu));
    gb->apu.apu_cycles_in_2mhz = true;
    gb->apu.lf_div = 1;
    gb->apu.wave_channel.shift = 4;
    /* APU glitch: When turning the APU on while DIV's bit 4 (or 5 in double speed mode) is on,
       the first DIV/APU event is skipped. */
    if (gb->div & (gb->double_speed? 0x2000 : 0x1000)) {
        gb->apu.skip_div_event = GB_SKIP_DIV_EVENT_SKIP;
        gb->apu.div_divider = 1;
    }
    gb->apu.square_channels[GB_SQUARE_1].sample_countdown = -1;
    gb->apu.square_channels[GB_SQUARE_2].sample_countdown = -1;
}

uint8_t GB_apu_read(GB_gameboy_t *gb, uint8_t reg)
{
    GB_apu_run(gb, true);
    if (reg == GB_IO_NR52) {
        uint8_t value = 0;
        for (unsigned i = 0; i < GB_N_CHANNELS; i++) {
            value >>= 1;
            if (gb->apu.is_active[i]) {
                value |= 0x8;
            }
        }
        if (gb->apu.global_enable) {
            value |= 0x80;
        }
        value |= 0x70;
        return value;
    }

    static const char read_mask[GB_IO_WAV_END - GB_IO_NR10 + 1] = {
     /* NRX0  NRX1  NRX2  NRX3  NRX4 */
        0x80, 0x3F, 0x00, 0xFF, 0xBF, // NR1X
        0xFF, 0x3F, 0x00, 0xFF, 0xBF, // NR2X
        0x7F, 0xFF, 0x9F, 0xFF, 0xBF, // NR3X
        0xFF, 0xFF, 0x00, 0x00, 0xBF, // NR4X
        0x00, 0x00, 0x70, 0xFF, 0xFF, // NR5X

        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // Unused
        // Wave RAM
        0, /* ... */
    };

    if (reg >= GB_IO_WAV_START && reg <= GB_IO_WAV_END && gb->apu.is_active[GB_WAVE]) {
        if (!(gb->cgb != 0) && !gb->apu.wave_channel.wave_form_just_read) {
            return 0xFF;
        }
        if (SB_MODEL(gb) > SB_MODEL_CGB_E) {
            return 0xFF;
        }
        reg = GB_IO_WAV_START + gb->apu.wave_channel.current_sample_index / 2;
    }

    return gb->io[reg] | read_mask[reg - GB_IO_NR10];
}

static void nr10_write_glitch(GB_gameboy_t *gb, uint8_t value)
{
    // TODO: Check all of these in APU odd mode
    if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
        if (gb->apu.square_sweep_calculate_countdown_reload_timer == 1 && !gb->apu.lf_div) {
            if (gb->double_speed) {
                /* This is some instance-specific data corruption. It might also be affect by revision.
                 At least for my CGB-0 (haven't tested any other CGB-0s), the '3' case is non-deterministic. */
                static const uint8_t corruption[8] =    {7, 7, 5, 7, 3, 3, 5, 7}; // Two of my CGB-Cs, CGB-A
                // static const uint8_t corruption[8] = {7, 7, 1, 3, 3, 3, 5, 7}; // My other CGB-C, Coffee Bat's CGB-C
                // static const uint8_t corruption[8] = {7, 1, 1, 3, 3, 5, 5, 7}; // My CGB-B
                // static const uint8_t corruption[8] = {7, 7, 1, *, 3, 3, 5, 7}; // My CGB-0
                                
                // static const uint8_t corruption[8] = {7, 5, 1, 3, 3, 1, 5, 7}; // PinoBatch's CGB-B
                // static const uint8_t corruption[8] = {7, 5, 1, 3, 3, *, 5, 7}; // GenericHeroGuy CGB-C
                

                // TODO: How does this affect actual frequency calculation?
                
                gb->apu.square_sweep_calculate_countdown = corruption[gb->apu.square_sweep_calculate_countdown & 7];
                /* TODO: the value of 1 needs special handling, but it doesn't occur with the instance I'm emulating here */
            }
        }
        else if (gb->apu.square_sweep_calculate_countdown_reload_timer > 1) {
            if (gb->double_speed) {
                // TODO: How does this affect actual frequency calculation?
                gb->apu.square_sweep_calculate_countdown = value & 7;
            }
        }
        else if (gb->apu.square_sweep_calculate_countdown) {
            // No clue why 1 is a special case here
            bool should_zombie_step = false;
            if (!(gb->io[GB_IO_NR10] & 7)) {
                should_zombie_step = gb->apu.lf_div ^ gb->double_speed;
            }
            else if (gb->double_speed && gb->apu.square_sweep_calculate_countdown == 1) {
                should_zombie_step = true;
            }
            
            if (should_zombie_step) {
                gb->apu.square_sweep_calculate_countdown--;
                if (gb->apu.square_sweep_calculate_countdown <= 1) {
                    gb->apu.square_sweep_calculate_countdown = 0;
                    sweep_calculation_done(gb, 0);
                }
            }
        }
    }
    else {
        if (gb->apu.square_sweep_calculate_countdown_reload_timer == 2) {
            // Countdown just reloaded, re-reload it
            gb->apu.square_sweep_calculate_countdown = value & 0x7;
            if (!gb->apu.square_sweep_calculate_countdown) {
                gb->apu.square_sweep_calculate_countdown_reload_timer = 0;
            }
            else {
                // TODO: How does this affect actual frequency calculation?
            }
        }
        if ((value & 7) && !(gb->io[GB_IO_NR10] & 7) && !gb->apu.lf_div && gb->apu.square_sweep_calculate_countdown > 1) {
            // TODO: Another odd glitch? Ditto
            gb->apu.square_sweep_calculate_countdown--;
            if (!gb->apu.square_sweep_calculate_countdown) {
                sweep_calculation_done(gb, 0);
            }
        }
    }

}

static void prepare_noise_start(GB_gameboy_t *gb)
{
    if (!(gb->cgb != 0)) {
        gb->apu.noise_feedback_latch = false;
    }
    /*
     TODO: When restarting a channel right after starting it, before it has the chance to tick the counter, things
     behave differently. Only certain behaviors of this edge case are emulated.
    */
    
    /*
     TODO: Restarting a channel in double speed mode under CGB-C and older is not accurate if the divisor is 0 or 1.
           Specifically in the 0 case, the initial LFSR value seems to be deterministic, but dependant on various
           parameters. It is neither 0 or the equaly unexplained 0x0055.
    */
    gb->apu.noise_counter_active = gb->io[GB_IO_NR42] & 0xF8; // Resets on APU off and DAC disable
    bool was_started_with_dac_disabled = gb->apu.noise_started_with_dac_disabled;
    gb->apu.noise_started_with_dac_disabled = !gb->apu.noise_counter_active;
    unsigned divisor = (gb->io[GB_IO_NR43] & 0x07);
    bool was_background_counting = gb->apu.noise_background_counter_active;
    gb->apu.noise_background_counter_active = true;
    bool instant_step = false;
    bool div_1_glitch = false;
    
    if (divisor > 1 && gb->apu.noise_channel.counter_countdown == 1) {
        gb->apu.noise_channel.counter++;
        gb->apu.noise_channel.counter &= 0x3FFF;
    }
    else if (divisor > 1 && gb->apu.noise_channel.counter_countdown == 2 && gb->apu.is_active[GB_NOISE] && SB_MODEL(gb) <= SB_MODEL_CGB_C && gb->double_speed) {
        gb->apu.noise_channel.counter++;
        gb->apu.noise_channel.counter &= 0x3FFF;
    }
    else if (gb->apu.noise_channel.counter_countdown == 2 &&
        (gb->apu.noise_channel.alignment & 3) == 0 &&
        gb->apu.is_active[GB_NOISE]) {
        if (divisor == 0) {
            divisor = 8;
        }
        else if (divisor == 1) {
            if (!gb->apu.noise_channel.did_step_counter) {
                div_1_glitch = true;
            }
            
            uint16_t mask = 1 << (gb->io[GB_IO_NR43] >> 4);
            bool old_bit = gb->apu.noise_channel.counter & mask;
            gb->apu.noise_channel.counter++;
            gb->apu.noise_channel.counter &= 0x3FFF;
            bool new_bit = gb->apu.noise_channel.counter & mask;
            
            if ((new_bit && !old_bit)) {
                instant_step = true;
            }
        }
    }
    gb->apu.noise_channel.counter_countdown = divisor == 0? 6 : divisor * 4 + 6;
    if  (gb->apu.noise_channel.alignment & 1) {
        if (!divisor) {
            if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
                gb->apu.noise_channel.counter_countdown++;
            }
            else if (was_background_counting) {
                gb->apu.noise_channel.counter_countdown--;
            }
            else {
                gb->apu.noise_channel.counter_countdown++;
            }
        }
        else {
            if (gb->apu.noise_channel.alignment & 2) {
                if (divisor == 1 && !gb->apu.is_active[GB_NOISE]) {
                    gb->apu.noise_channel.counter_countdown++;
                }
                else {
                    gb->apu.noise_channel.counter_countdown -= 3;
                }
            }
            else {
                gb->apu.noise_channel.counter_countdown--;
                if (divisor == 1 && gb->apu.is_active[GB_NOISE]) {
                    gb->apu.noise_channel.counter_countdown -= 4;
                }
            }
        }
    }
    else {
        if (divisor) {
            if (gb->apu.noise_channel.alignment & 2) {
                if (gb->double_speed && SB_MODEL(gb) <= SB_MODEL_CGB_C && divisor == 1) {
                    gb->apu.noise_channel.counter_countdown += 2;
                }
                else {
                    gb->apu.noise_channel.counter_countdown -= 2;
                }
            }
            else if (divisor > 1 && (!gb->double_speed || SB_MODEL(gb) > SB_MODEL_CGB_C)) {
                gb->apu.noise_channel.counter_countdown -= 4;
            }
            /* TODO: This quirk seems way too specific */
            else if (divisor == 1 && gb->apu.is_active[GB_NOISE] && !(gb->io[GB_IO_NR43] & 0xf0)) {
                gb->apu.noise_channel.counter_countdown -= 4;
            }
        }
        else if (gb->double_speed && SB_MODEL(gb) <= SB_MODEL_CGB_C) {
            gb->apu.noise_channel.counter_countdown += 2;
        }
    }
    
    /* Background counting glitches */
    /* TODO: Double speed mode not tested */
    if (divisor > 1) {
        if (!gb->apu.noise_counter_active && !(gb->apu.noise_channel.alignment & 3)) {
            gb->apu.noise_channel.counter_countdown += 4;
        }
    }
    else {
        if (was_background_counting && !gb->apu.is_active[GB_NOISE] && !(gb->apu.noise_channel.alignment & 3)) {
            if (divisor == 0) {
                if (was_started_with_dac_disabled) { // TODO: Why is it different?
                    gb->apu.noise_channel.counter_countdown += 28;
                }
            }
            else {
                gb->apu.noise_channel.counter_countdown -= 4;
            }
        }
    }
    
    /* TODO: This is weird, is the clock going out of sync? */
    if (!divisor && SB_MODEL(gb) <= SB_MODEL_CGB_C && was_background_counting && !gb->apu.is_active[GB_NOISE] && gb->double_speed) {
        gb->apu.noise_channel.counter_countdown--;
    }
    if (div_1_glitch) {
        gb->apu.noise_channel.counter_countdown -= 4;
    }
    
    if (!divisor && gb->apu.is_active[GB_NOISE] && (gb->apu.noise_channel.alignment & 3) == 3) {
        /* TODO: I have no clue where this number comes from, but this number is confirmed for this edge case even for
                 side LFSR, despite being seemingly arbitrary. */
        gb->apu.noise_channel.lfsr = 0x0055;
    }
    else {
        gb->apu.noise_channel.lfsr = 0;
    }
    if (instant_step) {
        step_lfsr(gb, 0);
    }
}

static void nr43_write(GB_gameboy_t *gb, uint8_t new)
{
    /*
        NR43 writes cause glitch signals to the LFSR. They are often non-deterministic, and
        they're revision and instance specific.  This implementation is trying to emulate a
        simplified and deterministic "variant" of specific instances of revisions I own.
     
        For more details:
        https://github.com/LIJI32/SameBoy/issues/397#issuecomment-3733625631
    */
    
    /*
        TODO: Non-determinism aside, this is currently only 100% accurate in CGB-E mode, where
        my specific CGB-E is currently emulated.  My CGB-D, under rare cases, samples a second
        intermediate value,  and this is not  currently emulated.  AGB revisions are extremely
        glitchy, and are hard to research.
     
        Due to FF-write glitches in pre-CGB-D revisions, all writes (even no-change writes) go
        through 3 intermediate values by definition. Also, the effective counter value used is
        ORed with the next (or previous, timing needs to be verified) value.
    */
    bool old_narrow = gb->apu.noise_channel.narrow;
    gb->apu.noise_channel.narrow = new & 8;
    uint8_t old = gb->io[GB_IO_NR43];
    gb->io[GB_IO_NR43] = new;
    
    if ((old & 0xF0) == (new & 0xF0)) return;
    
    uint16_t effective_counter = gb->apu.noise_channel.counter;
    if (SB_MODEL(gb) <= SB_MODEL_CGB_C && gb->apu.noise_channel.countdown_reloaded) {
        effective_counter |= (effective_counter - 1) & 0x3FFF;
    }
    bool old_bit = (effective_counter >> (old >> 4)) & 1;

    uint8_t glitch_value = (old & 0x7F) | (new & 0x80);
    bool glitch_bit = (effective_counter >> (glitch_value >> 4)) & 1;
    bool new_bit = (effective_counter >> (new >> 4)) & 1;
    bool force_glitch = false;

    /* The selector follows old -> glitch -> new (including the pre-CGB-D FF
       write). Capture feedback in clock order around the existing mutations.
       Subcycle corruption/extra-step paths below remain approximations. */
    if (!(gb->cgb != 0) && old_bit && !glitch_bit) {
        gb->apu.noise_feedback_latch = lfsr_feedback(gb);
    }

    if (SB_MODEL(gb) == SB_MODEL_CGB_D) {
        if (new_bit && glitch_bit && old_bit) {
            if ((old ^ new) & 0x70) {
                force_glitch = true;
            }
        }
    }
    
    if (SB_MODEL(gb) > SB_MODEL_CGB_E) {
        /* AGB behavior is very glitchy and incosistent. It can have 2 intermediate values for
           NR43, and sometimes even 3, and the pattern isn't very consistent. This is a *very*
           rough approximation of the behavior.
         
           Due to having so up to 3 intermediate value, glitch behavior is complicated to look
           into, so currently CGB-E behavior is arbitrarily used if a glitch occurs. */
        
        uint8_t glitch_value2 = 0;
        if (new >= 0x80 && old >= 0x80) {
            glitch_value  = (old & 0xCF) | (new & 0x30);
            glitch_value2 = (old & 0x8F) | (new & 0x70);
        }
        else {
            glitch_value = (old & 0xDF) | (new & 0x20);
            glitch_value2 = (old & 0xCF) | (new & 0x30);
        }
        glitch_bit = (gb->apu.noise_channel.counter >> (glitch_value >> 4)) & 1;
        uint8_t glitch_bit2 = (gb->apu.noise_channel.counter >> (glitch_value2 >> 4)) & 1;
        if (glitch_bit != glitch_bit2) {
            if (new_bit == old_bit) {
                glitch_bit = !new_bit;
            }
            else if (!glitch_bit && old_bit) {
                force_glitch = true;
            }
        }
    }
    
    /* Step LFSR */
    
    if ((old_bit == new_bit && new_bit != glitch_bit) || force_glitch) {
        /* Glitching write.  Has two categories,  both have  non-deterministic
           variants. These are the most common variants of the two categories,
           which are deterministic. */
        if (new_bit) {
            /* Category 1 */
            if (SB_MODEL(gb) >= SB_MODEL_CGB_E) {
                if (!(new & 0x80)) {
                    step_lfsr(gb, 0);
                }
                else {
                    /* Only happens under this odd condition */
                    uint8_t t1 = (old >> 4) & 7;
                    uint8_t t2 = (new >> 4) & 7;
                    
                    if ((t1 ^ 7) + t2 > 7 || ((t1 ^ 7) & t2)) {
                        /* Copy bit 8 to bit 7 */
                        gb->apu.noise_channel.lfsr &= ~0x80;
                        gb->apu.noise_channel.lfsr |= (gb->apu.noise_channel.lfsr >> 1) & 0x80;
                        
                        /* All specific cases have non-deterministic behaviors involved */
                        if ((t1 == 0 || t1 == 4) && t2 == 3) {
                            gb->apu.noise_channel.lfsr &= (gb->apu.noise_channel.lfsr >> 1) | 0x545;
                            update_lfsr(gb, 0);
                        }
                        else if (t1 == 2 && t2 == 3) {
                            uint16_t mask = 0x555;
                            if ((gb->apu.noise_channel.lfsr & 0xC) == 0xC) {
                                mask |= 8;
                            }
                            if ((gb->apu.noise_channel.lfsr & 0xC00) == 0xC00) {
                                mask |= 0x800;
                            }
                            
                            gb->apu.noise_channel.lfsr &= (gb->apu.noise_channel.lfsr >> 1) | mask;
                            update_lfsr(gb, 0);
                        }
                        if (!gb->apu.noise_channel.narrow && old_narrow && gb->apu.lfsr_stepped_in_narrow) {
                            /* TODO: Behaves weirder in non-deterministic t1 == 0/4 scenarios? */
                            if (gb->apu.lfsr_bit_7_before_step) {
                                gb->apu.noise_channel.lfsr |= 0x40;
                            }
                            else {
                                gb->apu.noise_channel.lfsr &= ~0x40;
                            }
                        }
                        gb->apu.noise_channel.lfsr |= gb->apu.noise_channel.narrow ? 0x4040 : 0x4000;
                        /* TODO: verify */
                        gb->apu.lfsr_stepped_in_narrow = gb->apu.noise_channel.narrow;
                    }
                }
            }
            else if (SB_MODEL(gb) == SB_MODEL_CGB_D) {
                static const uint8_t glitch_map_l2h[8 * 8] = {
                    [000] = 0x00, 0x01, 0x01, 0x21, 0x02, 0x21,
                    [010] = 0x03, 0x00, 0x21, 0x01, 0x04, 0x04,
                    [020] = 0x05, 0x01, 0x00, 0x01, 0x04, 0x21,
                    [030] = 0x03, 0x05, 0x05, 0x00, 0x01, 0x01,
                    [040] = 0x05, 0x01, 0x01, 0x21, 0x00, 0x01,
                    [050] = 0x05, 0x05, 0x21, 0x01, 0x05, 0x00,
                    [060] = 0x05, 0x01, 0x05, 0x01, 0x05, 0x01,
                    [070] = 0x03, 0x05, 0x05, 0x05, 0x05, 0x05,
                };
                
                /* The following transitions are a bit non-deterministic (except under forced glitched):
                   1 -> c, 2 -> c, 3 -> c, 3 -> d */
                
                static const uint8_t glitch_map_h2l[8 * 8] = {
                    [000] = 0x00, 0x27, 0x26, 0x37, 0x21, 0x38, 0x01, 0x01,
                    [010] = 0x01, 0x00, 0x38, 0x21, 0x21, 0x21, 0x01, 0x01,
                    [020] = 0x01, 0x27, 0x00, 0x28, 0x21, 0x38, 0x01, 0x01,
                    [030] = 0x01, 0x02, 0x01, 0x00, 0x31, 0x21, 0x01, 0x01,
                    [040] = 0x06, 0x28, 0x28, 0x38, 0x00, 0x27, 0x01, 0x01,
                    [050] = 0x01, 0x03, 0x38, 0x21, 0x01, 0x00, 0x01, 0x01,
                };
                /* The following transitions are a bit non-deterministic (except under forced glitched):
                   8 -> 5, 2 -> 9, a -> 3, c -> 3 */
                
                const uint8_t *glitch_map = old & 0x80? &glitch_map_h2l[0] : &glitch_map_l2h[0];
            
                
                unsigned glitch = glitch_map[((old & 0x70) >> 1) | ((new & 0x70) >> 4)];
                if (force_glitch) {
                    if (!((new ^ old) & 0x80)) {
                        glitch = glitch & 0x20? 5 : 0;
                    }
                    else if (!(new & 0x80)) {
                        glitch = glitch & 0x10? 5 : 0;
                    }
                    else if ((glitch & 0xF) == 1 || (glitch & 0xF) == 4) {
                        glitch = 5;
                    }
                    else {
                        glitch = 0;
                    }
                }
                else {
                    glitch &= 0xF;
                }
                uint16_t old_lfsr = gb->apu.noise_channel.lfsr;
                uint16_t lfsr_mask = gb->apu.noise_channel.narrow ? 0x4040 : 0x4000;
                switch (glitch) {
                    case 6: // Like 2, but conditional
                    case 4: // Like 2, but conditional
                        if ((gb->apu.noise_channel.lfsr & (glitch == 4? 0x60 : 0x40)) != 0x40) { // Todo check wide mode
                        case 2: // And bit 1 with bit 0 before doing glitch 1
                            if (!(gb->apu.noise_channel.lfsr & 1)) {
                                gb->apu.noise_channel.lfsr &= ~2;
                            }
                        }
                    /* fall through */
                    case 1: // Step and set the LFSR bit
                    case 8: // Step and set the LFSR bit conditionally
                        step_lfsr(gb, 0);
                    /* fall through */
                    case 5: // Just set LFSR
                        if ((glitch != 8) || (old_lfsr & 3) != 2) {
                            gb->apu.noise_channel.lfsr |= lfsr_mask;
                        }
                        else {
                            gb->apu.noise_channel.lfsr |= old_lfsr & lfsr_mask;
                        }
                        break;
                    
                    case 7: // Step and OR the LFSR bit with its old value
                        step_lfsr(gb, 0);
                        gb->apu.noise_channel.lfsr |= old_lfsr & lfsr_mask;
                        break;
                        
                    case 3: // A bit of a mess
                        step_lfsr(gb, 0);
                        gb->apu.noise_channel.lfsr &= old_lfsr;
                        gb->apu.noise_channel.lfsr |= old_lfsr & 1;
                        gb->apu.noise_channel.lfsr |= lfsr_mask;
                        update_lfsr(gb, 0);
                        break;
                        
                        
                    default: break;
                }
            }
        }
        else {
            /* Category 2 */
            if (SB_MODEL(gb) >= SB_MODEL_CGB_E) {
                static const uint8_t glitch_map[8 * 8] = {
                /*    8          9          A          B          C          D         */
                                          [002] = 4, [003] = 2, [004] = 2, [005] = 2, // 0
                                          [012] = 2, [013] = 4, [014] = 2, [015] = 2, // 1
                    [020] = 1, [021] = 2,            [023] = 1, [024] = 5, [025] = 3, // 2
                                                                [034] = 2, [035] = 2, // 3
                               [041] = 2, [042] = 2, [043] = 2,                       // 4
                    [050] = 6,            [052] = 2, [053] = 2,                       // 5
                };
                
                /* The following transitions are a bit non-deterministic:
                 2 -> 8, 0 -> A, 2 -> C */
                
                unsigned glitch = new & 0x80? glitch_map[((old & 0x70) >> 1) | ((new & 0x70) >> 4)] : 0;
                switch (glitch) {
                    case 1: /* Step, followed by bit 1 &= bit 0 */
                    case 6: /* Variant of type 1: LFSR bit - 1 glitched by LFSR bit, LFSR bit - 2, and bit 0 */
                        step_lfsr(gb, 0);
                        if (glitch == 6) {
                            /* TODO: Verify wide mode */
                            if ((gb->apu.noise_channel.narrow &&
                                ((gb->apu.noise_channel.lfsr & 0x71) == 0x20)) ||
                                (gb->apu.noise_channel.lfsr & 0x71) == 0x61) {
                                gb->apu.noise_channel.lfsr &= ~0x20;
                            }
                            if ((gb->apu.noise_channel.lfsr & 0x7001) == 0x2000 ||
                                (gb->apu.noise_channel.lfsr & 0x7001) == 0x6001) {
                                gb->apu.noise_channel.lfsr &= ~0x2000;
                            }
                        }
                        if ((gb->apu.noise_channel.lfsr & 0x3) == 2) {
                            gb->apu.noise_channel.lfsr &= ~2;
                        }
                        break;
                    case 2: { /* Step, bitwise AND with previous, except for bit 0 */
                        uint16_t prev = gb->apu.noise_channel.lfsr;
                        step_lfsr(gb, 0);
                        gb->apu.noise_channel.lfsr &= prev | 1;
                        break;
                    }
                        
                    case 5:; /* Non deterministic variant of type 3:
                              The LFSR is unset if bit 0 & 1 are 0b10.
                              Bit 3 is complex and non-deterministic (TODO: wide mode) */
                        if ((gb->apu.noise_channel.lfsr & 0x3) == 2) {
                            gb->apu.noise_channel.lfsr &= gb->apu.noise_channel.narrow? ~0x4040 : ~0x4000;
                        }
                        
                        if ((gb->apu.noise_channel.lfsr & 0x19) == 8) {
                            gb->apu.noise_channel.lfsr &= ~8;
                        }
                        
                    /* fall through */
                    case 3: /* No step, bit 0 = bit 1, some other bits have AND glitches with next*/
                        gb->apu.noise_channel.lfsr &= ~1;
                        gb->apu.noise_channel.lfsr |= (gb->apu.noise_channel.lfsr >> 1) & 1;
                        
                        update_lfsr(gb, 0);
                        /* TODO: verify */
                        gb->apu.lfsr_stepped_in_narrow = gb->apu.noise_channel.narrow;
                        break;
                        
                    case 4: { /* Step, bit 1 &= bit 0, LFSR bit -1 &= LFSR bit */
                        uint16_t prev = gb->apu.noise_channel.lfsr;
                        step_lfsr(gb, 0);
                        gb->apu.noise_channel.lfsr &= prev | (gb->apu.noise_channel.narrow? ~0x2022 : ~0x2002);
                        break;
                    }
                        
                    default: /* No glitch, plain step*/
                        step_lfsr(gb, 0);
                        break;
                        
                }
            }
            else {
                clock_lfsr(gb, 0);
            }
        }
    }
    else if (!old_bit && new_bit) {
        if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
            bool previous_narrow = gb->apu.noise_channel.narrow;
            gb->apu.noise_channel.narrow = true;
            clock_lfsr(gb, 0);
            gb->apu.noise_channel.narrow = previous_narrow;
            if ((new & 0xf0) <= 0x20 && glitch_bit && !(effective_counter & 8)) { // No clue why that specific bit is tested
                // Non-deterministic, not fully tested for revision differences and wide mode
                // Step twice?
                step_lfsr(gb, 0);
                gb->apu.noise_channel.lfsr &= ~(gb->apu.noise_channel.narrow? 0x4040 : 0x4000);
                gb->apu.noise_channel.lfsr |= (gb->apu.noise_channel.lfsr & (gb->apu.noise_channel.narrow? 0x2020 : 0x2000)) << 1;
            }
        }
        else {
            step_lfsr(gb, 0);
        }
    }
    else if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
        if ((new & 0xf0) <= 0x20 && !glitch_bit && !new_bit && !old_bit && (effective_counter & 8)) { // No clue why that specific bit is tested
            // Step twice?
            step_lfsr(gb, 0);
        }
    }
    if (!(gb->cgb != 0) && glitch_bit && !new_bit) {
        gb->apu.noise_feedback_latch = lfsr_feedback(gb);
    }
}

void GB_apu_write(GB_gameboy_t *gb, uint8_t reg, uint8_t value)
{
    GB_apu_run(gb, true);
    if (!gb->apu.global_enable && reg != GB_IO_NR52 && reg < GB_IO_WAV_START && ((gb->cgb != 0) ||
                                                                                (
                                                                                reg != GB_IO_NR11 &&
                                                                                reg != GB_IO_NR21 &&
                                                                                reg != GB_IO_NR31 &&
                                                                                reg != GB_IO_NR41
                                                                                )
                                                                                )) {
        return;
    }

    if (reg >= GB_IO_WAV_START && reg <= GB_IO_WAV_END && gb->apu.is_active[GB_WAVE]) {
        if ((!(gb->cgb != 0) && !gb->apu.wave_channel.wave_form_just_read) || SB_MODEL(gb) > SB_MODEL_CGB_E) {
            return;
        }
        reg = GB_IO_WAV_START + gb->apu.wave_channel.current_sample_index / 2;
    }

    bool reconnect_dac = false;
    if (!(gb->cgb != 0) &&
        (reg == GB_IO_NR12 || reg == GB_IO_NR22 || reg == GB_IO_NR30 || reg == GB_IO_NR42)) {
        reconnect_dac = true;
        for (unsigned i = 0; i < GB_N_CHANNELS; i++) {
            reconnect_dac &= !GB_apu_is_DAC_enabled(gb, i);
        }
    }

    /* Todo: this can and should be rewritten with a function table. */
    switch (reg) {
        /* Globals */
        case GB_IO_NR50:
        case GB_IO_NR51:
            gb->io[reg] = value;
            /* These registers affect the output of all 4 channels (but not the output of the PCM registers).*/
            /* We call update_samples with the current value so the APU output is updated with the new outputs */
            for (unsigned i = GB_N_CHANNELS; i--;) {
                /* A disabled DAC retains its sample during discharge. Do not
                   overwrite that value to invalidate the mixer output. */
                update_sample_internal(gb, i, gb->apu.samples[i], 0, true);
            }
            break;
        case GB_IO_NR52: {

            uint8_t old_pulse_lengths[] = {
                gb->apu.square_channels[0].pulse_length,
                gb->apu.square_channels[1].pulse_length,
                gb->apu.wave_channel.pulse_length,
                gb->apu.noise_channel.pulse_length
            };
            if ((value & 0x80) && !gb->apu.global_enable) {
                GB_apu_init(gb);
                gb->apu.global_enable = true;
            }
            else if (!(value & 0x80) && gb->apu.global_enable)  {
                for (unsigned i = GB_N_CHANNELS; i--;) {
                    update_sample(gb, i, 0, 0);
                }
                memset(&gb->apu, 0, sizeof(gb->apu));
                memset(gb->io + GB_IO_NR10, 0, GB_IO_WAV_START - GB_IO_NR10);
                gb->apu.global_enable = false;
                gb->apu.apu_cycles_in_2mhz = true;
            }

            if (!(gb->cgb != 0) && (value & 0x80)) {
                gb->apu.square_channels[0].pulse_length = old_pulse_lengths[0];
                gb->apu.square_channels[1].pulse_length = old_pulse_lengths[1];
                gb->apu.wave_channel.pulse_length = old_pulse_lengths[2];
                gb->apu.noise_channel.pulse_length = old_pulse_lengths[3];
            }
        }
        break;

        /* Square channels */
        case GB_IO_NR10: {
            if (unlikely(gb->apu.square_sweep_calculate_countdown || gb->apu.square_sweep_calculate_countdown_reload_timer)) {
                nr10_write_glitch(gb, value);
            }
            bool old_negate = gb->io[GB_IO_NR10] & 8;
            gb->io[GB_IO_NR10] = value;
            if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
                old_negate = true;
            }
            if (gb->apu.shadow_sweep_sample_length + gb->apu.channel1_completed_addend + old_negate > 0x7FF &&
                !(value & 8)) {
                gb->apu.is_active[GB_SQUARE_1] = false;
                update_sample(gb, GB_SQUARE_1, 0, 0);
            }
            trigger_sweep_calculation(gb);
            break;
        }

        case GB_IO_NR11:
        case GB_IO_NR21: {
            GB_channel_t index = reg == GB_IO_NR21? GB_SQUARE_2: GB_SQUARE_1;
            gb->apu.square_channels[index].pulse_length = (0x40 - (value & 0x3F));
            if (!gb->apu.global_enable) {
                value &= 0x3F;
            }
            break;
        }

        case GB_IO_NR12:
        case GB_IO_NR22: {
            GB_channel_t index = reg == GB_IO_NR22? GB_SQUARE_2: GB_SQUARE_1;
            if ((value & 0xF8) == 0) {
                /* This disables the DAC */
                gb->io[reg] = value;
                gb->apu.is_active[index] = false;
                gb->apu.square_clock_active[index] = false;
                update_sample(gb, index, 0, 0);
            }
            else if (gb->apu.is_active[index]) {
                nrx2_glitch(gb, &gb->apu.square_channels[index].current_volume,
                            value, gb->io[reg], &gb->apu.square_channels[index].volume_countdown,
                            &gb->apu.square_channels[index].envelope_clock);
                update_square_sample(gb, index, 0);
            }

            break;
        }

        case GB_IO_NR13:
        case GB_IO_NR23: {
            GB_channel_t index = reg == GB_IO_NR23? GB_SQUARE_2: GB_SQUARE_1;
            gb->apu.square_channels[index].sample_length &= ~0xFF;
            gb->apu.square_channels[index].sample_length |= value & 0xFF;
            if (gb->apu.square_channels[index].just_reloaded) {
                gb->apu.square_channels[index].sample_countdown = (gb->apu.square_channels[index].sample_length ^ 0x7FF) * 2 + 1;
            }
            break;
        }

        case GB_IO_NR14:
        case GB_IO_NR24: {
            GB_channel_t index = reg == GB_IO_NR24? GB_SQUARE_2: GB_SQUARE_1;
            bool was_active = gb->apu.is_active[index];
            /* TODO: When the sample length changes right before being updated from ≥$700 to <$700, the countdown
                     should change to the old length, but the current sample should not change. Because our write
                     timing isn't accurate to the T-cycle, we hack around it by stepping the sample index backwards. */
            if ((value & 0x80) == 0 && gb->apu.is_active[index] && (gb->io[reg] & 0x7) == 7 && (value & 7) != 7) {
                /* On an AGB, as well as on CGB C and earlier (TODO: Tested: 0, B and C), it behaves slightly different on
                   double speed. */
                if (SB_MODEL(gb) == SB_MODEL_CGB_E || SB_MODEL(gb) == SB_MODEL_CGB_D || gb->apu.square_channels[index].sample_countdown & 1) {
                    if (gb->apu.square_channels[index].did_tick &&
                        gb->apu.square_channels[index].sample_countdown >> 1 == (gb->apu.square_channels[index].sample_length ^ 0x7FF)) {
                        gb->apu.square_channels[index].current_sample_index--;
                        gb->apu.square_channels[index].current_sample_index &= 7;
                        gb->apu.square_channels[index].sample_surpressed = false;
                    }
                }
            }

            uint16_t old_sample_length = gb->apu.square_channels[index].sample_length;
            gb->apu.square_channels[index].sample_length &= 0xFF;
            gb->apu.square_channels[index].sample_length |= (value & 7) << 8;
            if (gb->apu.square_channels[index].just_reloaded) {
                gb->apu.square_channels[index].sample_countdown = (gb->apu.square_channels[index].sample_length ^ 0x7FF) * 2 + 1;
            }
            if (value & 0x80) {
                gb->apu.square_clock_active[index] = (gb->io[index == GB_SQUARE_1 ? GB_IO_NR12 : GB_IO_NR22] & 0xF8) != 0;
                /* Current sample index remains unchanged when restarting channels 1 or 2. It is only reset by
                   turning the APU off. */
                gb->apu.square_channels[index].envelope_clock.locked = false;
                gb->apu.square_channels[index].envelope_clock.clock = false;
                gb->apu.square_channels[index].did_tick = false;
                bool force_unsurpressed = false;
                if (!gb->apu.is_active[index]) {
                    if (SB_MODEL(gb) == SB_MODEL_CGB_E || SB_MODEL(gb) == SB_MODEL_CGB_D) {
                        if (!(value & 4) && !(((gb->apu.square_channels[index].sample_countdown - gb->apu.square_channels[index].delay) / 2) & 0x400)) {
                            gb->apu.square_channels[index].current_sample_index++;
                            gb->apu.square_channels[index].current_sample_index &= 0x7;
                            force_unsurpressed = true;
                        }
                    }
                    gb->apu.square_channels[index].delay = 6 + gb->apu.lf_div * (SB_MODEL(gb) < SB_MODEL_CGB_D && gb->double_speed? 1 : -1);
                    gb->apu.square_channels[index].sample_countdown = (gb->apu.square_channels[index].sample_length ^ 0x7FF) * 2 + gb->apu.square_channels[index].delay;
                }
                else {
                    unsigned extra_delay = 0;
                    if (SB_MODEL(gb) == SB_MODEL_CGB_E || SB_MODEL(gb) == SB_MODEL_CGB_D) {
                        if (!gb->apu.square_channels[index].just_reloaded && !(value & 4) && !(((gb->apu.square_channels[index].sample_countdown - 1 - gb->apu.square_channels[index].delay) / 2) & 0x400)) {
                            gb->apu.square_channels[index].current_sample_index++;
                            gb->apu.square_channels[index].current_sample_index &= 0x7;
                            gb->apu.square_channels[index].sample_surpressed = false;
                        }
                        /* Todo: verify with the schematics what's going on in here */
                        else if (gb->apu.square_channels[index].sample_length == 0x7FF &&
                                 old_sample_length != 0x7FF &&
                                 (gb->apu.square_channels[index].sample_surpressed)) {
                            extra_delay += 2;
                        }
                    }
                    /* Timing quirk: if already active, sound starts 2 (2MHz) ticks earlier.*/
                    gb->apu.square_channels[index].delay = 4 - gb->apu.lf_div + extra_delay;
                    gb->apu.square_channels[index].sample_countdown = (gb->apu.square_channels[index].sample_length ^ 0x7FF) * 2 + gb->apu.square_channels[index].delay;
                }
                gb->apu.square_channels[index].current_volume = gb->io[index == GB_SQUARE_1 ? GB_IO_NR12 : GB_IO_NR22] >> 4;
                /* The volume changes caused by NRx4 sound start takes effect instantly (i.e. the effect the previously
                   started sound). The playback itself is not instant which is why we don't update the sample for other
                   cases. */
                if (gb->apu.is_active[index]) {
                    update_square_sample(gb, index, 0);
                }

                gb->apu.square_channels[index].volume_countdown = gb->io[index == GB_SQUARE_1 ? GB_IO_NR12 : GB_IO_NR22] & 7;

                if ((gb->io[index == GB_SQUARE_1 ? GB_IO_NR12 : GB_IO_NR22] & 0xF8) != 0 && !gb->apu.is_active[index]) {
                    gb->apu.is_active[index] = true;
                    update_sample(gb, index, 0, 0);
                    gb->apu.square_channels[index].sample_surpressed = true && !force_unsurpressed;
                }
                if (gb->apu.square_channels[index].pulse_length == 0) {
                    gb->apu.square_channels[index].pulse_length = 0x40;
                    gb->apu.square_channels[index].length_enabled = false;
                }

                if (index == GB_SQUARE_1) {
                    gb->apu.square_sweep_instant_calculation_done = false;
                    gb->apu.shadow_sweep_sample_length = 0;
                    gb->apu.channel1_completed_addend = 0;
                    if (gb->io[GB_IO_NR10] & 7) {
                        /* APU bug: if shift is nonzero, overflow check also occurs on trigger */
                        gb->apu.square_sweep_calculate_countdown = gb->io[GB_IO_NR10] & 0x7;
                        if ((gb->apu.lf_div ^ !gb->double_speed) && SB_MODEL(gb) <= SB_MODEL_CGB_C) {
                            gb->apu.square_sweep_calculate_countdown_reload_timer = 3;
                        }
                        else {
                            gb->apu.square_sweep_calculate_countdown_reload_timer = 2;
                        }
                        gb->apu.unshifted_sweep = false;
                        if (!was_active) {
                            gb->apu.square_sweep_calculate_countdown_reload_timer++;
                        }
                        gb->apu.sweep_length_addend = gb->apu.square_channels[GB_SQUARE_1].sample_length;
                        gb->apu.sweep_length_addend >>= (gb->io[GB_IO_NR10] & 7);
                    }
                    else {
                        gb->apu.sweep_length_addend = 0;
                    }
                    gb->apu.channel_1_restart_hold = 2 - gb->apu.lf_div + ((gb->cgb != 0) && SB_MODEL(gb) != SB_MODEL_CGB_D) * 2;
                    gb->apu.square_sweep_countdown = ((gb->io[GB_IO_NR10] >> 4) & 7) ^ 7;
                }
            }

            /* APU glitch - if length is enabled while the DIV-divider's LSB is 1, tick the length once. */
            if (((value & 0x40) || ((gb->cgb != 0) && SB_MODEL(gb) <= SB_MODEL_CGB_B)) && // Current value is irrelevant on CGB-B and older
                !gb->apu.square_channels[index].length_enabled &&
                (gb->apu.div_divider & 1) &&
                gb->apu.square_channels[index].pulse_length) {
                gb->apu.square_channels[index].pulse_length--;
                if (gb->apu.square_channels[index].pulse_length == 0) {
                    if (value & 0x80) {
                        gb->apu.square_channels[index].pulse_length = 0x3F;
                    }
                    else {
                        gb->apu.is_active[index] = false;
                        update_sample(gb, index, 0, 0);
                    }
                }
            }
            gb->apu.square_channels[index].length_enabled = value & 0x40;
            break;
        }

        /* Wave channel */
        case GB_IO_NR30:
            gb->apu.wave_channel.enable = value & 0x80;
            if (!gb->apu.wave_channel.enable) {
                gb->apu.wave_channel.pulsed = false;
                if (gb->apu.is_active[GB_WAVE]) {
                    // Todo: I assume this happens on pre-CGB models; test this with an audible test
                    if (gb->apu.wave_channel.sample_countdown == 0 && SB_MODEL(gb) <= SB_MODEL_CGB_E) {
                        gb->apu.wave_channel.current_sample_byte = gb->io[GB_IO_WAV_START + (gb->cpu.pc & 0xF)];
                    }
                    else if (gb->apu.wave_channel.wave_form_just_read && SB_MODEL(gb) <= SB_MODEL_CGB_C) {
                        gb->apu.wave_channel.current_sample_byte = gb->io[GB_IO_WAV_START + (GB_IO_NR30 & 0xF)];
                    }
                }
                gb->apu.is_active[GB_WAVE] = false;
                update_sample(gb, GB_WAVE, 0, 0);
            }
            break;
        case GB_IO_NR31:
            gb->apu.wave_channel.pulse_length = (0x100 - value);
            break;
        case GB_IO_NR32:
            gb->apu.wave_channel.shift = ((const uint8_t[]){4, 0, 1, 2})[(value >> 5) & 3];
            if (gb->apu.is_active[GB_WAVE]) {
                update_wave_sample(gb, 0);
            }
            break;
        case GB_IO_NR33:
            gb->apu.wave_channel.sample_length &= ~0xFF;
            gb->apu.wave_channel.sample_length |= value & 0xFF;
            if (gb->apu.wave_channel.bugged_read_countdown == 1) { // Just reloaded countdown
                /* TODO: not verified with a test ROM yet */
                gb->apu.wave_channel.sample_countdown = gb->apu.wave_channel.sample_length ^ 0x7FF;
            }
            break;
        case GB_IO_NR34:
            gb->apu.wave_channel.sample_length &= 0xFF;
            gb->apu.wave_channel.sample_length |= (value & 7) << 8;
            if (value & 0x80) {
                gb->apu.wave_channel.pulsed = true;
                /* DMG bug: wave RAM gets corrupted if the channel is retriggerred 1 cycle before the APU
                            reads from it. */
                if (!(gb->cgb != 0) &&
                    gb->apu.is_active[GB_WAVE] &&
                    gb->apu.wave_channel.sample_countdown == 0) {
                    unsigned offset = ((gb->apu.wave_channel.current_sample_index + 1) >> 1) & 0xF;

                    /* This glitch varies between models and even specific instances:
                       DMG-B:     Both plain block copy and source-byte corruption have been observed.
                       MGB, SGB2: Most instances behave non-deterministically, a few behave as emulated.
                     
                       The majority variant was measured on DMG and confirmed on MGB.
                       Assume the remaining pre-CGB models share it; individual units may differ.
                       For MGB emulation, I emulate my Game Boy Light, which happens to be deterministic.

                      Additionally, I believe DMGs, including those we behave differently than emulated,
                      are all deterministic. */
                    if (offset < 4 && SB_MODEL(gb) != SB_MODEL_MGB) {
                        gb->io[GB_IO_WAV_START] = gb->io[GB_IO_WAV_START + offset];
                    }
                    else {
                        /* Retriggering also changes the first source byte, before copying the block.
                           Physical RAM readbacks cover all eight input combinations and all three
                           nonzero source blocks. Equal-time NOP and delayed DAC-off controls retain
                           this behavior. The operands follow the existing read address/timing model;
                           this does not claim an internal SRAM mechanism or apply to every instance. */
                        uint8_t a = gb->io[GB_IO_WAV_START];
                        uint8_t b = gb->io[GB_IO_WAV_START + (offset & ~3)];
                        uint8_t c = gb->io[GB_IO_WAV_START + offset];
                        gb->io[GB_IO_WAV_START + (offset & ~3)] = (a & b) | (a & c) | (b & c);
                        memcpy(gb->io + GB_IO_WAV_START,
                               gb->io + GB_IO_WAV_START + (offset & ~3),
                               4);
                    }
                }
                gb->apu.wave_channel.current_sample_index = 0;
                if (gb->apu.is_active[GB_WAVE] && gb->apu.wave_channel.sample_countdown == 0) {
                    gb->apu.wave_channel.current_sample_byte = gb->io[GB_IO_WAV_START];
                }
                if (gb->apu.wave_channel.enable) {
                    gb->apu.is_active[GB_WAVE] = true;
                    update_sample(gb, GB_WAVE,
                                  (gb->apu.wave_channel.current_sample_byte >> 4) >> gb->apu.wave_channel.shift,
                                  0);
                }
                gb->apu.wave_channel.sample_countdown = (gb->apu.wave_channel.sample_length ^ 0x7FF) + 3;
                if (gb->apu.wave_channel.pulse_length == 0) {
                    gb->apu.wave_channel.pulse_length = 0x100;
                    gb->apu.wave_channel.length_enabled = false;
                }
                /* Note that we don't change the sample just yet! This was verified on hardware. */
            }

            /* APU glitch - if length is enabled while the DIV-divider's LSB is 1, tick the length once. */
            if (((value & 0x40) || ((gb->cgb != 0) && SB_MODEL(gb) <= SB_MODEL_CGB_B)) && // Current value is irrelevant on CGB-B and older
                !gb->apu.wave_channel.length_enabled &&
                (gb->apu.div_divider & 1) &&
                gb->apu.wave_channel.pulse_length) {
                gb->apu.wave_channel.pulse_length--;
                if (gb->apu.wave_channel.pulse_length == 0) {
                    if (value & 0x80) {
                        gb->apu.wave_channel.pulse_length = 0xFF;
                    }
                    else {
                        gb->apu.is_active[GB_WAVE] = false;
                        update_sample(gb, GB_WAVE, 0, 0);
                    }
                }
            }
            gb->apu.wave_channel.length_enabled = value & 0x40;

            break;

        /* Noise Channel */

        case GB_IO_NR41: {
            gb->apu.noise_channel.pulse_length = (0x40 - (value & 0x3F));
            break;
        }

        case GB_IO_NR42: {
            if ((value & 0xF8) == 0) {
                /* This disables the DAC */
                if (gb->apu.is_active[GB_NOISE] && gb->io[GB_IO_NR43] & 7) {
                    if (gb->apu.noise_channel.counter_countdown <= 2) {
                        gb->apu.noise_channel.counter++;
                    }
                    gb->apu.noise_background_counter_active = false;
                }
                /* DMG retains its phase but stops counting even after length
                   expiry. Only a trigger, not DAC enable, restarts this gate. */
                if (!(gb->cgb != 0)) {
                    gb->apu.noise_background_counter_active = false;
                }

                gb->io[reg] = value;
                gb->apu.is_active[GB_NOISE] = false;
                update_sample(gb, GB_NOISE, 0, 0);
                gb->apu.noise_counter_active = false;
            }
            else if (gb->apu.is_active[GB_NOISE]) {
                nrx2_glitch(gb, &gb->apu.noise_channel.current_volume,
                            value, gb->io[reg], &gb->apu.noise_channel.volume_countdown,
                            &gb->apu.noise_channel.envelope_clock);
                update_sample(gb, GB_NOISE,
                              gb->apu.noise_channel.current_lfsr_sample ?
                              gb->apu.noise_channel.current_volume : 0,
                              0);
            }
            break;
        }

        case GB_IO_NR43: {
            if (gb->apu.noise_channel.countdown_reloaded) {
                unsigned divisor = (value & 0x07) << 2;
                if (!divisor) divisor = 2;
                if (SB_MODEL(gb) > SB_MODEL_CGB_C) {
                    gb->apu.noise_channel.counter_countdown =
                    divisor + (divisor == 2? 0 : ((const uint8_t[]){2, 1, 0, 3})[(gb->apu.noise_channel.alignment) & 3]);
                }
                else {
                    gb->apu.noise_channel.counter_countdown =
                    divisor + (divisor == 2? 0 : ((const uint8_t[]){2, 1, 4, 3})[(gb->apu.noise_channel.alignment) & 3]);
                }
            }
            if (SB_MODEL(gb) <= SB_MODEL_CGB_C) {
                /* TODO: CGB≤C (and DMG) have various unemulated quirks when you write to NR43 just as the counter reloads */
                if (gb->apu.noise_channel.countdown_reloaded) {
                    bool old_bit = (gb->apu.noise_channel.counter >> (gb->io[GB_IO_NR43] >> 4)) & 1;
                    bool glitch_bit = (gb->apu.noise_channel.counter >> 7) & 1;
                    bool new_bit = (gb->apu.noise_channel.counter >> (value >> 4)) & 1;
                    
                    if (!old_bit && new_bit && glitch_bit) {
                        uint16_t previous_counter = (gb->apu.noise_channel.counter - 1) & 0x3FFF;
                        bool old_bit = (previous_counter >> (gb->io[GB_IO_NR43] >> 4)) & 1;
                        bool glitch_bit = (previous_counter >> 7) & 1;
                        bool new_bit = (previous_counter >> (value >> 4)) & 1;
                        if (old_bit && !new_bit && glitch_bit) {
                            step_lfsr(gb, 0);
                        }
                    }
                }
                nr43_write(gb, 0xff);
            }
            nr43_write(gb, value);
            
            break;
        }

        case GB_IO_NR44: {
            if (value & 0x80) {
                gb->apu.noise_channel.envelope_clock.locked = false;
                gb->apu.noise_channel.envelope_clock.clock = false;
                if (!(gb->cgb != 0) && (gb->apu.noise_channel.alignment & 3) != 0) {
                    gb->apu.noise_channel.dmg_delayed_start = 6;
                }
                else {
                    gb->apu.noise_channel.lfsr = 0;
                    prepare_noise_start(gb);
                    
                    gb->apu.noise_channel.current_volume = gb->io[GB_IO_NR42] >> 4;
                    gb->apu.noise_channel.current_lfsr_sample = false;
                    gb->apu.noise_channel.volume_countdown = gb->io[GB_IO_NR42] & 7;
                    gb->apu.noise_channel.did_step_counter = (gb->apu.noise_channel.alignment & 3) == 2;

                    if (gb->io[GB_IO_NR42] & 0xF8) {
                        gb->apu.is_active[GB_NOISE] = true;
                        update_sample(gb, GB_NOISE, 0, 0);
                    }

                    if (gb->apu.noise_channel.pulse_length == 0) {
                        gb->apu.noise_channel.pulse_length = 0x40;
                        gb->apu.noise_channel.length_enabled = false;
                    }
                }
            }

            /* APU glitch - if length is enabled while the DIV-divider's LSB is 1, tick the length once. */
            if ((value & 0x40) &&
                !gb->apu.noise_channel.length_enabled &&
                (gb->apu.div_divider & 1) &&
                gb->apu.noise_channel.pulse_length) {
                gb->apu.noise_channel.pulse_length--;
                if (gb->apu.noise_channel.pulse_length == 0) {
                    if (value & 0x80) {
                        gb->apu.noise_channel.pulse_length = 0x3F;
                    }
                    else {
                        gb->apu.is_active[GB_NOISE] = false;
                        update_sample(gb, GB_NOISE, 0, 0);
                    }
                }
            }
            gb->apu.noise_channel.length_enabled = value & 0x40;
            break;
        }
    }
    gb->io[reg] = value;
    if (reconnect_dac) {
        /* Reconnect the full DAC level to the held coupling capacitor. Starting
           an attack ramp against its old charge creates a false negative pulse.
           TODO: only measured on one DMG (CPU revision unconfirmed);
           assumed shared by all pre-CGB models. */
        for (unsigned i = 0; i < GB_N_CHANNELS; i++) {
            if (GB_apu_is_DAC_enabled(gb, i)) {
                gb->apu.out.dac_discharge[i] = 1;
            }
        }
    }
}


/* ---- ours: the bus, DIV and the mix ---- */
void apu_div_changed(Gb *g, uint16_t old_div, uint16_t new_div) {
    /* SameBoy Core/timing.c GB_set_internal_div_counter */
    uint16_t bit = g->double_speed ? 0x2000 : 0x1000;
    if (g->apu.div_event_pending) g->apu.div_event_pending = 0, GB_apu_div_event(g);
    if (old_div & ~new_div & bit) {
        /* a DIV write on the delayed phase's first edge doesn't count */
        if (g->double_speed && g->apu.ds_delay) {
            if (!g->during_div_write) g->apu.div_event_pending = 1;
            else if ((old_div & (bit * 2 - 1)) != bit) GB_apu_div_event(g);
        } else GB_apu_div_event(g);
    } else if (~old_div & new_div & bit) GB_apu_div_secondary_event(g);
}

void apu_speed_switched(Gb *g) {
    if (g->double_speed && g->apu.global_enable) g->apu.ds_delay ^= 1;
}

void apu_cycle(Gb *g) {
    /* SameBoy Core/timing.c timers_run: 2 MHz cycles per M-cycle */
    g->apu.apu_cycles += g->double_speed ? 1 : 2;
    GB_apu_run(g, false);
    if (g->apu.pending_envelope_tick) GB_apu_delayed_envelope_tick(g);
}

uint8_t apu_read(Gb *g, uint16_t a) {
    if (a == 0xFF76 || a == 0xFF77) {  /* PCM12, PCM34: the digital channels before NR50/NR51 */
        GB_apu_run(g, true);
        int c = (a - 0xFF76) * 2;
        uint8_t v = (uint8_t)((g->apu.is_active[c + 1] ? g->apu.samples[c + 1] << 4 : 0) | (g->apu.is_active[c] ? g->apu.samples[c] : 0));
        return SB_MODEL(g) <= SB_MODEL_CGB_C ? (uint8_t)(v & g->apu.pcm_mask[c / 2]) : v;
    }
    return GB_apu_read(g, (uint8_t)a);
}

void gb_apu_write(Gb *g, uint16_t a, uint8_t v) { GB_apu_write(g, (uint8_t)a, v); }

void apu_tick(Gb *g) {
    GbApu *p = &g->apu;
    if (p->global_enable) {
        /* each DAC turns 0-15 into +1 .. -1 (off: nothing); NR51 routes, NR50 scales each side */
        float l = 0, r = 0;
        for (int i = 0; i < GB_N_CHANNELS; i++) {
            if (!GB_apu_is_DAC_enabled(g, (GB_channel_t)i)) continue;
            float s = 1.0f - p->samples[i] / 7.5f;
            if (g->io[0x25] & 0x10 << i) l += s;
            if (g->io[0x25] & 1 << i) r += s;
        }
        p->acc[0] += l * ((g->io[0x24] >> 4 & 7) + 1) / 32.0f;
        p->acc[1] += r * ((g->io[0x24] & 7) + 1) / 32.0f;
    }
    p->acc_n++;
    p->frac += GB_SAMPLE_RATE;
    if (p->frac < 1048576) return;
    p->frac -= 1048576;
    for (int c = 0; c < 2; c++) {
        float x = p->acc[c] / (float)p->acc_n;
        float y = x - p->cap[c];  /* the output capacitor (SameBoy's charge factor 0.999958 per clock, at 48 kHz) */
        p->cap[c] = x - y * 0.996336f;
        p->acc[c] = 0;
        if (p->buf_len < GB_APU_BUF) p->buf[p->buf_len * 2 + c] = 0.5f * y;
    }
    p->acc_n = 0;
    if (p->buf_len < GB_APU_BUF) p->buf_len++;
}

/* The boot ROM leaves the APU on, NR50/NR51 set and channel 1 faded to 0
 * (its envelope ran out). */
void apu_boot(Gb *g) {
    GB_apu_write(g, GB_IO_NR52, 0x80);
    GB_apu_write(g, GB_IO_NR11, 0x80);
    GB_apu_write(g, GB_IO_NR12, 0xF3);
    GB_apu_write(g, GB_IO_NR13, 0xC1);
    GB_apu_write(g, GB_IO_NR50, 0x77);
    GB_apu_write(g, GB_IO_NR51, 0xF3);
    GB_apu_write(g, GB_IO_NR14, 0x87);
    g->apu.square_channels[GB_SQUARE_1].current_volume = 0;
    g->apu.samples[GB_SQUARE_1] = 0;
}

int gb_apu_take_samples(Gb *g, float *out, int max) {
    GbApu *p = &g->apu;
    int n = p->buf_len < max ? p->buf_len : max;
    memcpy(out, p->buf, (size_t)n * 2 * sizeof *out);
    memmove(p->buf, p->buf + 2 * n, (size_t)(p->buf_len - n) * 2 * sizeof *out);
    p->buf_len -= n;
    return n;
}

/* A loaded state's APU made safe to run: a crafted state can hold any byte,
 * and a bool holding other than 0 or 1 is undefined in C; counters that
 * index are cut to their range (gb_state_load). */
#define STATE_BOOL(f) (*(uint8_t *)&(f) = *(uint8_t *)&(f) != 0)
void apu_state_fix(GbApu *p) {
    STATE_BOOL(p->global_enable), STATE_BOOL(p->unshifted_sweep), STATE_BOOL(p->square_sweep_instant_calculation_done);
    for (int c = 0; c < GB_N_CHANNELS; c++)
        STATE_BOOL(p->is_active[c]), STATE_BOOL(p->out.edge_triggered[c]), p->samples[c] &= 15;
    for (int i = 0; i < 2; i++) {
        STATE_BOOL(p->square_channels[i].sample_surpressed), STATE_BOOL(p->square_channels[i].length_enabled);
        STATE_BOOL(p->square_clock_active[i]), STATE_BOOL(p->square_duty_output[i]);
        p->square_channels[i].current_sample_index &= 7, p->square_channels[i].current_volume &= 15;
        STATE_BOOL(p->square_channels[i].did_tick), STATE_BOOL(p->square_channels[i].just_reloaded);
        GB_envelope_clock_t *e = &p->square_channels[i].envelope_clock;
        STATE_BOOL(e->locked), STATE_BOOL(e->clock), STATE_BOOL(e->should_lock);
    }
    STATE_BOOL(p->wave_channel.enable), STATE_BOOL(p->wave_channel.length_enabled);
    STATE_BOOL(p->wave_channel.wave_form_just_read), STATE_BOOL(p->wave_channel.pulsed);
    p->wave_channel.current_sample_index &= 31, p->wave_channel.shift &= 3;
    STATE_BOOL(p->noise_channel.narrow), STATE_BOOL(p->noise_channel.length_enabled);
    STATE_BOOL(p->noise_channel.current_lfsr_sample), STATE_BOOL(p->noise_channel.did_step_counter);
    STATE_BOOL(p->noise_channel.countdown_reloaded);
    STATE_BOOL(p->noise_channel.envelope_clock.locked), STATE_BOOL(p->noise_channel.envelope_clock.clock);
    STATE_BOOL(p->noise_channel.envelope_clock.should_lock);
    p->noise_channel.current_volume &= 15, p->noise_channel.counter &= 0x3FFF;
    STATE_BOOL(p->apu_cycles_in_2mhz), STATE_BOOL(p->pending_envelope_tick), STATE_BOOL(p->noise_counter_active);
    STATE_BOOL(p->noise_background_counter_active), STATE_BOOL(p->lfsr_stepped_in_narrow);
    STATE_BOOL(p->lfsr_bit_7_before_step), STATE_BOOL(p->noise_started_with_dac_disabled);
    STATE_BOOL(p->noise_feedback_latch), STATE_BOOL(p->out.square_sweep_disable_stepping);
    if (p->buf_len < 0 || p->buf_len > GB_APU_BUF) p->buf_len = 0;
    if (p->acc_n < 0) p->acc_n = 0;
}
