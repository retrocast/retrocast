# The SG-1000 and the ColecoVision, built a phase at a time (#70): so far the
# machine (runtime/), its headless program, the recompiler (recomp/) and
# the window (frontend.c).
# The TMS9918A (core/devices) and the SN76489 (core/audio) are shared; the
# Z80 is its own copy, as for every system.
z80_library(sg_z80 sg_)
# the detector alone: system_detect links it without the machine
add_library(sg_detect STATIC runtime/detect.c)
target_link_libraries(sg_detect PUBLIC core)
add_library(sgcore STATIC runtime/sg1000.c)
target_include_directories(sgcore PUBLIC runtime)
target_link_libraries(sgcore PUBLIC sg_z80 sg_detect core)

add_library(sg_recomp_none STATIC runtime/recomp_none.c)
target_link_libraries(sg_recomp_none PUBLIC sgcore)

add_executable(sgrecomp recomp/main.c)
target_link_libraries(sgrecomp PRIVATE sgcore sg_recomp_none z80_templates)

add_executable(sg_headless tests/sg_headless.c)
target_link_libraries(sg_headless PRIVATE sgcore sg_recomp_none)

# sg_recompile(NAME ROM [MACHINE]): generates ${GEN_DIR}/NAME.c with sgrecomp
# and builds NAME_headless, and with FRONTEND the program NAME. MACHINE is
# sg1000 (the default) or colecovision. AUTO_HINTS traces the ROM in the
# interpreter first (a ColecoVision game only with COLECO_BIOS, the BIOS it
# runs on); a NAME.misses file next to the program is always read.
function(sg_recompile name rom)
    set(machine sg1000)
    if(ARGC GREATER 2)
        set(machine ${ARGV2})
    endif()
    set(args "")
    set(deps "${rom}" sgrecomp)
    set(bios "")
    if(machine STREQUAL "colecovision")
        set(bios --bios "${COLECO_BIOS}")
    endif()
    if(AUTO_HINTS AND (machine STREQUAL "sg1000" OR COLECO_BIOS))
        set(trace ${GEN_DIR}/${name}.trace)
        add_custom_command(OUTPUT ${trace}
            COMMAND sg_headless "${rom}" ${bios} --frames ${AUTO_HINTS_FRAMES} --play --misses ${trace}
            DEPENDS "${rom}" sg_headless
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
        COMMAND sgrecomp "${rom}" -o ${out} ${args}
        DEPENDS ${deps}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM
        COMMENT "Recompiling ${name}")
    add_library(${name}_code STATIC ${out} ${parts})
    target_link_libraries(${name}_code PUBLIC sgcore)
    add_executable(${name}_headless ${CMAKE_SOURCE_DIR}/systems/sg1000/tests/sg_headless.c)
    target_link_libraries(${name}_headless PRIVATE sgcore ${name}_code)
    if(FRONTEND)
        frontend_window(${name} ${machine})  # the one system its ROM opens in
        target_sources(${name} PRIVATE ${CMAKE_SOURCE_DIR}/systems/sg1000/frontend.c)
        target_compile_definitions(${name} PRIVATE CV_APP=APP_NAME)
        target_link_libraries(${name} PRIVATE sgcore ${name}_code)
    endif()
endfunction()

if(TESTS)
    add_executable(sg_tests tests/sg_tests.c)
    target_link_libraries(sg_tests PRIVATE sgcore sg_recomp_none)
    add_test(NAME sg1000_machine COMMAND sg_tests)

    # The Master System's ROM of random legal Z80 instructions runs as an
    # SG-1000 cartridge too (16 KB at $0000, writes into RAM at $C000-$DFFF,
    # mirrored here): recompiled for the lockstep test (tests/sg1000/test_recomp.py).
    add_executable(sg_random_rom ${CMAKE_SOURCE_DIR}/systems/mastersystem/tests/random_rom.c)
    target_link_libraries(sg_random_rom PRIVATE z80_templates)
    set(random ${GEN_DIR}/sgtest_random.sg)
    add_custom_command(OUTPUT ${random}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND sg_random_rom ${random}
        DEPENDS sg_random_rom VERBATIM)
    set(AUTO_HINTS OFF)  # a synthetic ROM has no play trace
    sg_recompile(sgtest_random ${random})
endif()

frontend_system(sg1000 sgcore sg_recomp_none)
# the ColecoVision: colecovision_system is in the same frontend.c
set_property(GLOBAL APPEND PROPERTY RETROCAST_SYSTEMS colecovision)
add_library(colecovision_window INTERFACE)
