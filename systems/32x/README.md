# Sega 32X

The 32X machine shares Retrocast's Genesis runtime. It runs two independent
SH-2 interpreters, the 32X video and PWM hardware, and the cartridge and
communication buses. The headless build is opt-in while the machine is
under verification.

```sh
cmake -S . -B build-32x -G Ninja -DSYSTEMS=32x -DFRONTEND=OFF -DTESTS=ON
cmake --build build-32x
build-32x/32x_headless cart.32x m68k.bin master.bin slave.bin --frames 120 --ppm out.ppm
```

Provide the adapter's 256-byte 68000, 2,048-byte master SH-2, and 1,024-byte
slave SH-2 firmware images. Pass `--replay` for a pad recording or `--wav`
for a stereo audio capture. The files are read as raw images.

[Tests](docs/tests.md) · [Verification log](docs/verification-log.md)
