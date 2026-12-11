/* The Game Boy's sound, ported from SameBoy (apu.c): the state is
 * SameBoy's GB_apu_t from Core/apu.h, plus our output stage.
 *
 * SameBoy Copyright (c) 2015-2026 Lior Halphon, Expat (MIT) License; see apu.c. */
#ifndef GB_APU_H
#define GB_APU_H

#include <stdbool.h>
#include <stdint.h>

enum { GB_SAMPLE_RATE = 48000, GB_APU_BUF = 4096 };
typedef enum { GB_SQUARE_1, GB_SQUARE_2, GB_WAVE, GB_NOISE, GB_N_CHANNELS } GB_channel_t;
enum { GB_SKIP_DIV_EVENT_INACTIVE, GB_SKIP_DIV_EVENT_SKIPPED, GB_SKIP_DIV_EVENT_SKIP };

typedef struct
{
    /* 0 or 1 each; bytes, not bit-fields, so a save state is laid out alike by every compiler */
    uint8_t locked; // Represents FYNO's output on channel 4
    uint8_t clock; // Represents FOSY on channel 4
    uint8_t should_lock;  // Represents FYNO's input on channel 4
} GB_envelope_clock_t;

typedef struct GbApu
{
    bool global_enable;
    uint16_t apu_cycles;

    uint8_t samples[GB_N_CHANNELS];
    bool is_active[GB_N_CHANNELS];

    uint8_t div_divider; // The DIV register ticks the APU at 512Hz, but is then divided
                         // once more to generate 128Hz and 64Hz clocks

    uint8_t lf_div; // The APU runs in 2MHz, but channels 1, 2 and 4 run in 1MHZ so we divide
                    // need to divide the signal.

    uint8_t square_sweep_countdown; // In 128Hz
    uint8_t square_sweep_calculate_countdown; // In 1 MHz
    uint8_t square_sweep_calculate_countdown_reload_timer; // In 1 Mhz, for glitches related to reloading square_sweep_calculate_countdown
    uint16_t sweep_length_addend;
    uint16_t shadow_sweep_sample_length;
    bool unshifted_sweep;
    bool square_sweep_instant_calculation_done;

    uint8_t channel_1_restart_hold;
    uint16_t channel1_completed_addend;
    struct {
        uint16_t pulse_length; // Reloaded from NRX1 (xorred), in 256Hz DIV ticks
        uint8_t current_volume; // Reloaded from NRX2
        uint8_t volume_countdown; // Reloaded from NRX2
        uint8_t current_sample_index;
        bool sample_surpressed;

        uint16_t sample_countdown; // in APU ticks (Reloaded from sample_length, xorred $7FF)
        uint16_t sample_length; // From NRX3, NRX4, in APU ticks
        bool length_enabled; // NRX4
        GB_envelope_clock_t envelope_clock;
        uint8_t delay; // Hack for CGB D/E phantom step due to how sample_countdown is implemented in SameBoy
        uint8_t did_tick;  /* 0 or 1 */
        uint8_t just_reloaded;
    } square_channels[2];

    struct {
        bool enable; // NR30
        uint16_t pulse_length; // Reloaded from NR31 (xorred), in 256Hz DIV ticks
        uint8_t shift; // NR32
        uint16_t sample_length; // NR33, NR34, in APU ticks
        bool length_enabled; // NR34

        uint16_t sample_countdown; // in APU ticks (Reloaded from sample_length, xorred $7FF)
        uint8_t current_sample_index;
        uint8_t current_sample_byte; // Current sample byte.
        bool wave_form_just_read;
        bool pulsed;
        uint8_t bugged_read_countdown;
    } wave_channel;

    struct {
        uint16_t pulse_length; // Reloaded from NR41 (xorred), in 256Hz DIV ticks
        uint8_t current_volume; // Reloaded from NR42
        uint8_t volume_countdown; // Reloaded from NR42
        uint16_t lfsr;
        bool narrow;

        uint8_t counter_countdown; // Counts from 0-7 to 0 to tick counter (Scaled from 512KHz to 2MHz)
        uint16_t counter; // A bit from this 14-bit register ticks LFSR
        bool length_enabled; // NR44

        uint8_t alignment; // If (NR43 & 7) != 0, samples are aligned to 512KHz clock instead of
                           // 1MHz. This variable keeps track of the alignment.
        bool current_lfsr_sample;
        bool did_step_counter;
        bool countdown_reloaded;
        uint8_t dmg_delayed_start;
        GB_envelope_clock_t envelope_clock;
    } noise_channel;

    uint8_t skip_div_event;  /* GB_SKIP_DIV_EVENT_* */
    uint8_t pcm_mask[2]; // For CGB-0 to CGB-C PCM read glitch
    
    bool apu_cycles_in_2mhz; // For compatibility with 0.16.x save states
    bool pending_envelope_tick;
    
    // Move to noise struct when breaking compat
    bool noise_counter_active;
    bool noise_background_counter_active;
    bool lfsr_stepped_in_narrow;
    bool lfsr_bit_7_before_step; // Used by some corruptions?
    bool noise_started_with_dac_disabled; // TODO: Background counting behaves slightly different this way?
    bool noise_feedback_latch; // DMG JOTO, clocked opposite the shift stages
    /* DMG pulse frequency gates survive length/sweep expiry until DAC or APU off. */
    bool square_clock_active[2];
    /* DMG DUWO/DOME hold the duty bit independently of the envelope volume. */
    bool square_duty_output[2];

    struct {  /* what SameBoy's output stage keeps that the core touches */
        bool edge_triggered[GB_N_CHANNELS];
        uint8_t dac_discharge[GB_N_CHANNELS];
        bool square_sweep_disable_stepping;
    } out;
    /* ours: after a switch into double speed with the APU on, every other
     * switch delays DIV's APU event by an M-cycle (AGE and Gambatte
     * speedchange; #88) */
    uint8_t ds_delay, div_event_pending;
    /* ours: the mix, a box filter to 48 kHz and the console's high-pass capacitors */
    float acc[2], cap[2];
    int acc_n;
    uint32_t frac;
    float buf[GB_APU_BUF * 2];  /* stereo sample frames, left first */
    int buf_len;               /* in sample frames */
} GbApu;

struct Gb;
void apu_cycle(struct Gb *g);
void apu_state_fix(GbApu *p);  /* a loaded save state's APU made safe to run */
void apu_speed_switched(struct Gb *g);  /* after KEY1's switch took effect */          /* one M-cycle: the APU's 2 MHz clock advances */
void apu_tick(struct Gb *g);           /* one 1 MHz output sample into the mix */
void apu_div_changed(struct Gb *g, uint16_t old_div, uint16_t new_div);  /* DIV's internal counter moved */
uint8_t apu_read(struct Gb *g, uint16_t a);
void gb_apu_write(struct Gb *g, uint16_t a, uint8_t v);
void apu_boot(struct Gb *g);           /* the state the boot ROM leaves */
int gb_apu_take_samples(struct Gb *g, float *out, int max);  /* drain up to max 48 kHz stereo sample frames */

#endif
