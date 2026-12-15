#ifndef SNES_PLAY_H
#define SNES_PLAY_H

/* A reproducible set of inputs to reach menus and exercise gameplay. */
static inline unsigned snes_play_pad(unsigned frame)
{
    unsigned phase = frame % 120;
    if (phase < 6) return 0x1000;  /* Start */
    if (phase < 45) return 0;
    return 0x0100 | (phase % 30 < 12 ? 0x8080 : 0);  /* Right, B and A */
}

#endif
