# The MSX1, built a phase at a time (#70): so far the machine (runtime/),
# its headless program, the recompiler (recomp/) and the window
# (frontend.c). The TMS9918A
# (core/devices) and the AY-3-8910 (core/audio) are shared; the Z80 is its
# own copy, as for every system.
z80_library(msx_z80 msx_)
# the detector alone: system_detect links it without the machine
add_library(msx_detect STATIC runtime/detect.c)
target_link_libraries(msx_detect PUBLIC core)
add_library(msxcore STATIC runtime/msx.c)
target_include_directories(msxcore PUBLIC runtime)
target_link_libraries(msxcore PUBLIC msx_z80 msx_detect core)

add_library(msx_recomp_none STATIC runtime/recomp_none.c)
target_link_libraries(msx_recomp_none PUBLIC msxcore)

add_executable(msxrecomp recomp/main.c)
target_link_libraries(msxrecomp PRIVATE msxcore msx_recomp_none z80_templates)

add_executable(msx_headless tests/msx_headless.c)
target_link_libraries(msx_headless PRIVATE msxcore msx_recomp_none)

# msx_recompile(NAME ROM): generates ${GEN_DIR}/NAME.c with msxrecomp and
# builds NAME_headless, and with FRONTEND the program NAME. AUTO_HINTS traces the ROM in the interpreter first
# (MSX_BIOS: the BIOS it runs on); a NAME.misses file next to the program is
# always read.
function(msx_recompile name rom)
    set(args "")
    set(deps "${rom}" msxrecomp)
    if(AUTO_HINTS AND MSX_BIOS)
        set(trace ${GEN_DIR}/${name}.trace)
        add_custom_command(OUTPUT ${trace}
            COMMAND msx_headless "${rom}" --bios "${MSX_BIOS}" --frames ${AUTO_HINTS_FRAMES} --play --misses ${trace}
            DEPENDS "${rom}" msx_headless
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM
            COMMENT "Tracing ${name} in the interpreter")
        list(APPEND args --misses ${trace})
        list(APPEND deps ${trace})
    endif()
    set(played ${CMAKE_BINARY_DIR}/${name}.misses)
    if(NOT EXISTS ${played})
        file(TOUCH ${played})
    endif()
    list(APPEND args --misses ${played})
    list(APPEND deps ${played})
    if(NOT EMBED_ROM)
        list(APPEND args --no-rom)
    endif()
    set(out ${GEN_DIR}/${name}.c)
    recomp_parts(parts ${out})
    add_custom_command(OUTPUT ${out} BYPRODUCTS ${parts}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND msxrecomp "${rom}" -o ${out} ${args}
        DEPENDS ${deps}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM
        COMMENT "Recompiling ${name}")
    add_library(${name}_code STATIC ${out} ${parts})
    target_link_libraries(${name}_code PUBLIC msxcore)
    add_executable(${name}_headless ${CMAKE_SOURCE_DIR}/systems/msx/tests/msx_headless.c)
    target_link_libraries(${name}_headless PRIVATE msxcore ${name}_code)
    if(FRONTEND)
        frontend(${name} msx)
        target_link_libraries(${name} PRIVATE msxcore ${name}_code)
    endif()
endfunction()

if(TESTS)
    add_executable(msx_tests tests/msx_tests.c)
    target_link_libraries(msx_tests PRIVATE msxcore msx_recomp_none)
    add_test(NAME msx_machine COMMAND msx_tests)

    # The lockstep test (tests/msx/test_recomp.py): the Master System's ROM
    # of random legal Z80 instructions as a plain 16 KB cartridge, started
    # at $0100 by a stand-in BIOS (tests/boot_bios.c).
    add_executable(msx_random_rom ${CMAKE_SOURCE_DIR}/systems/mastersystem/tests/random_rom.c)
    target_link_libraries(msx_random_rom PRIVATE z80_templates)
    add_executable(msx_boot_bios tests/boot_bios.c)
    set(random ${GEN_DIR}/msxtest_random.rom)
    add_custom_command(OUTPUT ${random} ${GEN_DIR}/msx_boot.rom
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND msx_random_rom ${random}
        COMMAND msx_boot_bios ${GEN_DIR}/msx_boot.rom
        DEPENDS msx_random_rom msx_boot_bios VERBATIM)
    file(WRITE ${CMAKE_BINARY_DIR}/msxtest_random.misses "MISS $0100 bank 0\n")  # no header: its entry
    set(AUTO_HINTS OFF)  # a synthetic ROM has no play trace
    msx_recompile(msxtest_random ${random})
endif()

frontend_system(msx msxcore msx_recomp_none)
