#ifndef SNES_SDSP_H
#define SNES_SDSP_H

#include <stdbool.h>
#include <stdint.h>

typedef void (*snes_audio_sample)(void *context, int16_t left, int16_t right);

typedef struct {
    int16_t decoded[12];
    unsigned write_index, position;
    uint16_t brr_address;
    unsigned brr_offset, key_delay, envelope, envelope_mode;
    uint8_t envelope_readback;
    int previous_envelope;
    bool end, looped;
} sdsp_voice;

typedef struct {
    uint8_t registers[128];
    sdsp_voice voice[8];
    unsigned phase, counter, noise;
    bool key_sample;
    uint8_t key_pending, key_on, key_off, modulation, noise_enable, echo_enable;
    unsigned directory, source, pitch, adsr;
    uint16_t directory_entry, next_block;
    uint8_t header, brr_byte, envx, outx;
    int voice_output, main_mix[2], echo_mix[2];
    int16_t echo_history[2][8];
    unsigned echo_history_index, echo_page, echo_offset, echo_length;
    uint16_t echo_address;
    int echo_input[2];
    bool echo_readonly;
} snes_sdsp;

void snes_sdsp_reset(snes_sdsp *dsp);
uint8_t snes_sdsp_read(const snes_sdsp *dsp, uint8_t address);
void snes_sdsp_write(snes_sdsp *dsp, uint8_t address, uint8_t value);
/* Advance one phase, using the same physical RAM as the SPC700. */
void snes_sdsp_tick(snes_sdsp *dsp, uint8_t *ram, snes_audio_sample emit, void *context);

#endif
