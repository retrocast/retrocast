cpu6502_library(atari7800_cpu a78_)

add_library(atari7800_core STATIC runtime/cart.c runtime/image.c runtime/machine.c runtime/maria.c runtime/detect.c runtime/state.c runtime/a78_palette.c
    ../atari2600/runtime/tia.c ../atari2600/runtime/riot.c)
target_include_directories(atari7800_core PUBLIC runtime ../atari2600/runtime)
target_link_libraries(atari7800_core PUBLIC atari7800_cpu cpu6502_profile core)
add_executable(atari7800_headless tests/headless.c)
target_link_libraries(atari7800_headless PRIVATE atari7800_core)
cpu6502_library(atari7800_compat_cpu a78_compat_)
add_library(atari7800_compat STATIC tests/compat.c ../atari2600/runtime/palette.c
    ../atari2600/runtime/atari.c ../atari2600/runtime/bus.c
    ../atari2600/runtime/cart.c ../atari2600/runtime/recomp_none.c)
target_include_directories(atari7800_compat PRIVATE ../atari2600/runtime)
target_link_libraries(atari7800_compat PRIVATE atari7800_compat_cpu core)
target_link_libraries(atari7800_headless PRIVATE atari7800_compat)


add_executable(atari7800recomp recomp/main.c)
target_link_libraries(atari7800recomp PRIVATE atari7800_core cpu6502_recomp)

frontend_system(atari7800 atari7800_core)  # in retrocast

# atari7800_recompile(NAME ROM): generates ${GEN_DIR}/NAME.c with atari7800recomp and
# builds NAME_headless and, with FRONTEND, NAME. AUTO_HINTS traces the ROM in the
# interpreter first; a NAME.misses file next to the program is always read.
function(atari7800_recompile name rom)
    get_filename_component(rom "${rom}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    set(played "${CMAKE_BINARY_DIR}/${name}.misses")
    if(NOT EXISTS "${played}")
        file(TOUCH "${played}")
    endif()
    set(args --trace "${played}")
    set(deps "${rom}" atari7800recomp "${played}")
    if(AUTO_HINTS)
        set(trace "${GEN_DIR}/${name}.trace")
        add_custom_command(OUTPUT "${trace}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
            COMMAND atari7800_headless "${rom}" --frames ${AUTO_HINTS_FRAMES} --play --trace "${trace}"
            DEPENDS atari7800_headless "${rom}"
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM
            COMMENT "Tracing ${name} in the interpreter")
        list(APPEND args --trace "${trace}")
        list(APPEND deps "${trace}")
    endif()
    if(NOT EMBED_ROM)
        list(APPEND args --no-rom)
    endif()
    set(out "${GEN_DIR}/${name}.c")
    recomp_parts(parts "${out}")
    add_custom_command(OUTPUT "${out}" BYPRODUCTS ${parts}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
        COMMAND atari7800recomp "${rom}" "${out}" ${args}
        DEPENDS ${deps}
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM
        COMMENT "Recompiling ${name}")
    add_library(${name}_code STATIC "${out}" ${parts})
    target_link_libraries(${name}_code PUBLIC atari7800_core)
    target_compile_definitions(${name}_code PUBLIC ATARI_RECOMPILED=1)
    add_executable(${name}_headless "${CMAKE_SOURCE_DIR}/systems/atari7800/tests/headless.c")
    target_link_libraries(${name}_headless PRIVATE ${name}_code atari7800_compat)
    if(FRONTEND)
        frontend(${name} atari7800)
        target_link_libraries(${name} PRIVATE ${name}_code)
    endif()
endfunction()

if(TESTS)
    add_executable(atari7800_random_rom tests/random_rom.c)
    set(fixture "${GEN_DIR}/atari7800_fixture.a78")
    add_custom_command(OUTPUT "${fixture}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
        COMMAND atari7800_random_rom "${fixture}"
        DEPENDS atari7800_random_rom WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM)
    function(atari7800_test_recompile)
        set(AUTO_HINTS ON)
        set(AUTO_HINTS_FRAMES 4)
        set(EMBED_ROM ON)
        atari7800_recompile(atari7800_fixture "${fixture}")
    endfunction()
    atari7800_test_recompile()
    add_test(NAME atari7800_state COMMAND atari7800_fixture_headless --embedded --frames 20 --play --state "${GEN_DIR}/atari7800_test.state")
    add_test(NAME atari7800_recompiler COMMAND ${CMAKE_COMMAND}
        "-DPROGRAM=$<TARGET_FILE:atari7800_fixture_headless>"
        "-DARGS=--embedded;--frames;20;--diff"
        -P "${CMAKE_SOURCE_DIR}/cmake/check_atari_recompile.cmake")
    foreach(test cart machine pokey)
        add_executable(atari7800_${test}_tests tests/${test}_tests.c)
        target_link_libraries(atari7800_${test}_tests PRIVATE atari7800_core)
        add_test(NAME atari7800_${test} COMMAND atari7800_${test}_tests)
    endforeach()
endif()
