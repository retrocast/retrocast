"""Build one release archive for the platform this runs on.

    python tools/release/make_release.py --name retrocast-v0.1.0-windows-x64 [--work DIR] [--out DIR]

1. SDL3 (release-3.4.22), static, with the frontend's options (cmake/sdl3_options.cmake),
   installed into the staged kit/sdl3.
2. retrocast (the window program for every system, --headless for scripts) and
   the recompilers, Release, linked against that SDL3.
3. Stage: retrocast, the recompilers in recompilers/, the recompile kit (this project's CMakeLists.txt, cmake/,
   core/, cpu/, the released systems/ and the prebuilt SDL3), README.txt, portable.txt, licenses.
4. Kit check: recompile tiny generated ROMs with the staged kit, as a user
   would, and run the result headless.
5. Archive: NAME.zip on Windows, NAME.tar.gz elsewhere, in --out.
Used by .github/workflows/release.yml; needs git, CMake >= 3.20, a C compiler.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SDL_TAG = "release-3.4.22"  # as in CMakeLists.txt
WIN = os.name == "nt"
EXE = ".exe" if WIN else ""


def released_systems():
    """The default SYSTEMS of CMakeLists.txt: what a release builds and its kit holds
    (an opt-in system, not in it yet, stays out of both)."""
    with open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8") as f:
        return re.search(r'set\(SYSTEMS "([^"]+)" CACHE', f.read()).group(1).split(";")


SYSTEMS = released_systems()
NAMES = {"mastersystem": "sms", "sg1000": "sg"}  # a program's name, where it is not the system's
# The archive holds PROGRAMS at its top and each system's recompiler, NAMErecomp, in
# RECOMPILERS_DIR (the kit builds its own; these are for running by hand); the systems'
# NAME_headless programs are for development only. dist/README.txt and
# .github/release-notes.md name each (tests/test_release_docs.py).
PROGRAMS = ("retrocast",)
RECOMPILERS = tuple(NAMES.get(s, s) + "recomp" for s in SYSTEMS)
RECOMPILERS_DIR = "recompilers"
KIT_FILES = ["CMakeLists.txt", "cmake", "core", "cpu"] + ["systems/" + s for s in SYSTEMS]


def run(*cmd, cwd=None):
    print("+", " ".join(cmd), flush=True)
    subprocess.run(cmd, check=True, cwd=cwd)


def cmake_build(src, build, *defs):
    """Configure and build Release (single- or multi-config generators)."""
    run("cmake", "-S", src, "-B", build, "-DCMAKE_BUILD_TYPE=Release", *defs)
    run("cmake", "--build", build, "--config", "Release", "--parallel")


def tiny_rom(path):
    """NROM-128 that loops forever: enough to build and boot a recompiled program."""
    prg = bytearray(0x4000)
    prg[0:3] = bytes([0x4C, 0x00, 0xC0])  # $C000: JMP $C000
    prg[-6:] = bytes([0x00, 0xC0, 0x00, 0xC0, 0x00, 0xC0])  # NMI, RESET, IRQ = $C000
    with open(path, "wb") as f:
        f.write(b"NES\x1a\x01\x01\x00\x00" + bytes(8) + prg + bytes(0x2000))


GB_LOGO = bytes.fromhex("CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDDDD999"
                        "BBBB67636E0EECCCDDDC999FBBB9333E")


def tiny_gb_rom(path):
    """A 32 KB Game Boy cartridge: the logo and header checksum the boot ROM
    checks (and detection reads), then "Passed" sent on the serial port, the
    way test ROMs report (gb_headless exits 0 on it), then a loop."""
    rom = bytearray(0x8000)
    rom[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01])  # NOP; JP $0150
    rom[0x104:0x134] = GB_LOGO
    rom[0x134:0x13C] = b"KITCHECK"
    x = 0
    for b in rom[0x134:0x14D]:
        x = (x - b - 1) & 0xFF
    rom[0x14D] = x
    rom[0x150:0x167] = bytes([0x21, 0x70, 0x01,  # LD HL,$0170
                              0x2A, 0xB7, 0x28, 0x0E,  # next: LD A,(HL+); OR A; JR Z,done
                              0xE0, 0x01, 0x3E, 0x81, 0xE0, 0x02,  # LDH (SB),A; LD A,$81; LDH (SC),A
                              0xF0, 0x02, 0xCB, 0x7F, 0x20, 0xFA,  # wait: LDH A,(SC); BIT 7,A; JR NZ,wait
                              0x18, 0xEE,  # JR next
                              0x18, 0xFE])  # done: JR done
    rom[0x170:0x176] = b"Passed"  # then 0: the ROM is zeroed
    with open(path, "wb") as f:
        f.write(rom)


def tiny_sms_rom(path):
    """A 32 KB Master System cartridge: "TMR SEGA" with an export region at
    $7FF0, then a loop that counts in RAM and writes a VDP register."""
    rom = bytearray(0x8000)
    rom[0:15] = bytes([0xF3, 0x31, 0xF0, 0xDF,  # DI; LD SP,$DFF0
                       0x21, 0x00, 0xC0,  # LD HL,$C000
                       0x34,  # loop: INC (HL)
                       0x3E, 0x81, 0xD3, 0xBF,  # LD A,$81; OUT ($BF),A
                       0xD3, 0xBF,  # OUT ($BF),A
                       0x18])  # JR loop
    rom[15] = (7 - 16) & 0xFF
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    rom[0x7FFF] = 0x4C  # export Master System, 32 KB
    with open(path, "wb") as f:
        f.write(rom)


def tiny_gg_rom(path):
    """A 32 KB Game Gear cartridge: "TMR SEGA" with a GG export region at
    $7FF0, then the same count-and-write-VDP loop as the Master System one."""
    rom = bytearray(0x8000)
    rom[0:15] = bytes([0xF3, 0x31, 0xF0, 0xDF,  # DI; LD SP,$DFF0
                       0x21, 0x00, 0xC0,  # LD HL,$C000
                       0x34,  # loop: INC (HL)
                       0x3E, 0x81, 0xD3, 0xBF,  # LD A,$81; OUT ($BF),A
                       0xD3, 0xBF,  # OUT ($BF),A
                       0x18])  # JR loop
    rom[15] = (7 - 16) & 0xFF
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    rom[0x7FFF] = 0x6C  # export Game Gear, 32 KB
    with open(path, "wb") as f:
        f.write(rom)


def tiny_md_rom(path):
    """A Genesis cartridge: vectors, the "SEGA" header, the TMSS unlock, one VDP
    register write (the headless program and the build's trace count a game
    as running from its first VDP write), then a loop."""
    rom = bytearray(0x400)
    rom[0:8] = bytes([0x00, 0xFF, 0xFE, 0x00, 0x00, 0x00, 0x02, 0x00])  # SSP $FFFE00, PC $200
    rom[0x100:0x110] = b"SEGA MEGA DRIVE "
    rom[0x200:0x212] = bytes([0x23, 0xFC, 0x53, 0x45, 0x47, 0x41, 0x00, 0xA1, 0x40, 0x00,  # MOVE.L #'SEGA',$A14000
                              0x33, 0xFC, 0x81, 0x04, 0x00, 0xC0, 0x00, 0x04,  # MOVE.W #$8104,$C00004
                              0x60, 0xFE])  # BRA.S to itself
    with open(path, "wb") as f:
        f.write(rom)


def tiny_atari_rom(path):
    rom = bytearray(2048)
    rom[:3] = bytes([0x4C, 0x00, 0xF0])  # JMP $F000
    rom[-4:-2] = bytes([0x00, 0xF0])
    with open(path, "wb") as f:
        f.write(rom)


def tiny_pce_rom(path):
    """An 8 KB HuCard: fast, RAM at $2000 and a loop that counts in it."""
    rom = bytearray(0x2000)
    code = bytes([0x78, 0xD4, 0xA9, 0xF8, 0x53, 0x02, 0xEE, 0x00, 0x20, 0x80, 0xFB])  # SEI; CSH; LDA #$F8; TAM #2; loop: INC $2000; BRA loop
    rom[:len(code)] = code
    for vector in range(0x1FF6, 0x2000, 2):
        rom[vector:vector + 2] = bytes([0x00, 0xE0])
    with open(path, "wb") as f:
        f.write(rom)


def tiny_a78_rom(path):
    """A 16 KB Atari 7800 cartridge with its header: a loop that counts in RAM."""
    rom = bytearray(0x4000)
    rom[:6] = bytes([0xEE, 0x00, 0x18, 0x4C, 0x00, 0xC0])  # loop: INC $1800; JMP loop
    for vector in range(0x3FFA, 0x4000, 2):
        rom[vector:vector + 2] = bytes([0x00, 0xC0])
    header = bytearray(128)
    header[0] = 1
    header[1:10] = b"ATARI7800"
    header[49:53] = len(rom).to_bytes(4, "big")
    with open(path, "wb") as f:
        f.write(header + rom)


def tiny_a52_rom(path, bios):
    """A 32 KB Atari 5200 cartridge that counts in RAM, and a BIOS that starts it."""
    rom = bytearray(0x8000)
    rom[:6] = bytes([0xEE, 0x00, 0x10, 0x4C, 0x00, 0x40])  # loop: INC $1000; JMP loop
    rom[0x7FFE:] = bytes([0x00, 0x40])
    with open(path, "wb") as f:
        f.write(rom)
    boot = bytearray(0x800)
    boot[:3] = bytes([0x6C, 0xFE, 0xBF])  # JMP ($BFFE)
    boot[0x7FA:] = bytes([0x00, 0xF8] * 3)
    with open(bios, "wb") as f:
        f.write(boot)


def tiny_z80_roms(work):
    """An SG-1000, a ColecoVision and an MSX cartridge that loop, and the stand-in BIOSes the last two
    run on, named as retrocast looks for them beside a game. Returns (sg, col, msx, msx_bios)."""
    paths = [os.path.join(work, n) for n in ("kit_check_sg.sg", "kit_check_col.col", "kit_check_msx.rom",
                                             "coleco.rom", "msx.rom")]
    col = bytearray(0x2000)
    col[:2], col[10:12], col[0x24:0x26] = b"\x55\xaa", b"\x24\x80", b"\x18\xfe"  # its start at $8024: JR -2
    msx = bytearray(0x4000)
    msx[:4], msx[16:18] = b"AB\x10\x40", b"\x18\xfe"  # INIT at $4010: JR -2
    for path, data in zip(paths, (b"\xf3\x18\xfe" + bytes(0x2000 - 3), col, msx,  # the SG-1000's at 0: DI; JR -2
                                  b"\xf3\x18\xfe" + bytes(0x2000 - 3), b"\xf3\x18\xfe" + bytes(0x8000 - 3))):
        with open(path, "wb") as f:
            f.write(data)
    return paths[0], paths[1], paths[2], paths[4]


def tiny_snes_rom(work):
    """A LoROM cartridge that loops. Returns its path."""
    rom = bytearray(0x8000)
    rom[0:3] = b"\x78\x80\xfe"  # at $8000: SEI; BRA -2
    rom[0x7FC0:0x7FD5] = b"KIT CHECK            "
    rom[0x7FD5], rom[0x7FD7], rom[0x7FD9] = 0x20, 5, 1  # LoROM, 32 KB, USA
    rom[0x7FFC:0x7FFE] = b"\x00\x80"
    total = (sum(rom) + 0x1FE) & 0xFFFF  # the checksum and its complement add 0x1FE
    rom[0x7FDC:0x7FE0] = (total ^ 0xFFFF).to_bytes(2, "little") + total.to_bytes(2, "little")
    path = os.path.join(work, "kit_check_snes.sfc")
    with open(path, "wb") as f:
        f.write(rom)
    return path


def n64_rom(work):
    """One of dillonb's n64-tests, downloaded: a cartridge starts through its own boot code, whose
    checksum the console knows, so none can be made up here. Returns its path."""
    sys.path.insert(0, ROOT)
    from tests.fetch_test_roms import fetch_n64
    return shutil.copy(os.path.join(fetch_n64(), "basic.z64"), os.path.join(work, "kit_check_n64.z64"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--name", required=True, help="archive and folder name")
    ap.add_argument("--work", default=os.path.join(ROOT, "out", "release"))
    ap.add_argument("--out", default=os.path.join(ROOT, "out", "dist"))
    a = ap.parse_args()
    work, stage = os.path.abspath(a.work), os.path.join(os.path.abspath(a.work), a.name)
    if os.path.exists(work):
        shutil.rmtree(work)
    os.makedirs(stage)
    kit = os.path.join(stage, "kit")

    # 1. SDL3, installed into the kit
    sdl_src = os.path.join(work, "SDL")
    run("git", "clone", "--depth", "1", "--branch", SDL_TAG, "https://github.com/libsdl-org/SDL.git", sdl_src)
    sdl_build = os.path.join(work, "sdl-build")
    cmake_build(sdl_src, sdl_build, "-C", os.path.join(ROOT, "cmake", "sdl3_options.cmake"),
                "-DCMAKE_INSTALL_PREFIX=" + os.path.join(kit, "sdl3"))
    run("cmake", "--install", sdl_build, "--config", "Release")

    # 2. the programs, against that SDL3
    build = os.path.join(work, "build")
    cmake_build(ROOT, build, "-DSDL3_PREFIX=" + os.path.join(kit, "sdl3"))

    # 3. stage
    for prog in PROGRAMS:  # no CPS-1 kit check: a game is a real zip, matched by CRC
        shutil.copy2(os.path.join(build, prog + EXE), stage)
    recompilers = os.path.join(stage, RECOMPILERS_DIR)
    os.makedirs(recompilers)
    for prog in RECOMPILERS:
        shutil.copy2(os.path.join(build, prog + EXE), recompilers)
    for item in KIT_FILES:
        src = os.path.join(ROOT, item)
        if os.path.isdir(src):
            shutil.copytree(src, os.path.join(kit, item))
        else:
            shutil.copy2(src, kit)
    shutil.copy2(os.path.join(ROOT, "dist", "README.txt"), stage)
    shutil.copy2(os.path.join(ROOT, "dist", "portable.txt"), stage)  # settings beside retrocast until it is deleted
    shutil.copy2(os.path.join(ROOT, "LICENSE"), stage)
    shutil.copy2(os.path.join(sdl_src, "LICENSE.txt"), os.path.join(stage, "LICENSE-SDL3.txt"))
    shutil.copy2(os.path.join(ROOT, "core", "frontend", "font", "OFL.txt"), os.path.join(stage, "LICENSE-Roboto.txt"))

    # 4. kit check: recompile a ROM with the staged kit, then run it
    rom = os.path.join(work, "kit_check.nes")
    tiny_rom(rom)
    gb_rom = os.path.join(work, "kit_check_gb.gb")
    tiny_gb_rom(gb_rom)
    sms_rom = os.path.join(work, "kit_check_sms.sms")
    tiny_sms_rom(sms_rom)
    gg_rom = os.path.join(work, "kit_check_gg.gg")
    tiny_gg_rom(gg_rom)
    md_rom = os.path.join(work, "kit_check_md.md")
    tiny_md_rom(md_rom)
    atari_rom = os.path.join(work, "kit_check_atari.a26")
    tiny_atari_rom(atari_rom)
    pce_rom = os.path.join(work, "kit_check_pce.pce")
    tiny_pce_rom(pce_rom)
    a78_rom = os.path.join(work, "kit_check_a78.a78")
    tiny_a78_rom(a78_rom)
    a52_rom, a52_bios = os.path.join(work, "kit_check_a52.a52"), os.path.join(work, "kit_check_a52.bios")
    tiny_a52_rom(a52_rom, a52_bios)
    kit_build = os.path.join(work, "kit-build")
    cps2_image = os.path.join(work, "kit_check_cps2.op")
    cps2_source = os.path.join(work, "kit_check_cps2.c")
    vectors = bytes.fromhex("00fffffc00000100").ljust(256, b"\0")
    with open(cps2_image, "wb") as f:
        f.write(vectors + vectors + bytes.fromhex("702a60fe"))
    run(os.path.join(recompilers, "cps2recomp" + EXE), cps2_image, cps2_source)
    neogeo_code = os.path.join(work, "kit_check_neogeo.p1")  # the fixed P ROM: vectors, then code at $100
    with open(neogeo_code, "wb") as f:
        f.write(bytes.fromhex("0010f30000000100").ljust(0x100, bytes(1)) + bytes.fromhex("702a60fe").ljust(0x100, bytes(1)))
    run(os.path.join(recompilers, "neogeorecomp" + EXE), neogeo_code, os.path.join(work, "kit_check_neogeo.c"))
    sg_rom, col_rom, msx_rom, msx_bios = tiny_z80_roms(work)
    snes_rom = tiny_snes_rom(work)
    n64_test = n64_rom(work)
    cmake_build(kit, kit_build, "-DROMS=" + ";".join((rom, gb_rom, md_rom, atari_rom, sms_rom, gg_rom, pce_rom, a78_rom, a52_rom,
                                                     sg_rom, col_rom, msx_rom, snes_rom, n64_test)), "-DMSX_BIOS=" + msx_bios)
    run(os.path.join(kit_build, "kit_check_headless" + EXE), "--frames", "30")
    retrocast = os.path.join(stage, "retrocast" + EXE)  # the staged program plays each tiny ROM too, headless
    run(retrocast, "--headless", rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_gb_headless" + EXE), gb_rom, "--frames", "30", "--diff")
    run(retrocast, "--headless", gb_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_sms_headless" + EXE), sms_rom, "--frames", "30", "--diff")
    run(retrocast, "--headless", sms_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_gg_headless" + EXE), gg_rom, "--frames", "30", "--diff")
    run(retrocast, "--headless", gg_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_md_headless" + EXE), md_rom, "--frames", "30", "--diff")
    run(retrocast, "--headless", md_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_atari_headless" + EXE), "--frames", "2", "--diff")
    run(retrocast, "--headless", atari_rom, "--frames", "2")
    run(os.path.join(kit_build, "kit_check_pce_headless" + EXE), "-", "30", "-", "--diff")
    run(retrocast, "--headless", pce_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_a78_headless" + EXE), "--embedded", "--frames", "30", "--diff")
    run(retrocast, "--headless", a78_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_a52_headless" + EXE), "--embedded", a52_bios, "30", "--diff")
    run(os.path.join(kit_build, "kit_check_sg_headless" + EXE), sg_rom, "--frames", "30", "--diff")
    run(retrocast, "--headless", sg_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_col_headless" + EXE), col_rom, "--bios", os.path.join(work, "coleco.rom"), "--frames", "30", "--diff")
    run(retrocast, "--headless", col_rom, "--frames", "30")  # its BIOS beside it
    run(os.path.join(kit_build, "kit_check_msx_headless" + EXE), msx_rom, "--bios", msx_bios, "--frames", "30", "--diff")
    run(retrocast, "--headless", msx_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_snes_headless" + EXE), "--diff", "--frames", "30")
    run(retrocast, "--headless", snes_rom, "--frames", "30")
    run(os.path.join(kit_build, "kit_check_n64_headless" + EXE), "--diff", "--frames", "30")
    run(retrocast, "--headless", n64_test, "--frames", "30")

    # 5. archive
    os.makedirs(a.out, exist_ok=True)
    archive = os.path.join(os.path.abspath(a.out), a.name + (".zip" if WIN else ".tar.gz"))
    fmt = ["--format=zip"] if WIN else []
    run("cmake", "-E", "tar", "cf" if WIN else "czf", archive, *fmt, a.name, cwd=work)
    print("archive:", archive)
    return 0


if __name__ == "__main__":
    sys.exit(main())
