cpu6502_library(atari5200_cpu a52_)
add_library(atari5200_core STATIC runtime/antic.c runtime/cart.c runtime/gtia.c runtime/detect.c runtime/state.c runtime/machine.c runtime/a52_palette.c)
target_include_directories(atari5200_core PUBLIC runtime)
target_link_libraries(atari5200_core PUBLIC atari5200_cpu cpu6502_profile core)
add_executable(atari5200_headless tests/headless.c)
target_link_libraries(atari5200_headless PRIVATE atari5200_core)


add_executable(atari5200recomp recomp/main.c)
target_link_libraries(atari5200recomp PRIVATE atari5200_core cpu6502_recomp)

frontend_system(atari5200 atari5200_core)  # in retrocast

# atari5200_recompile(NAME ROM): generates ${GEN_DIR}/NAME.c with atari5200recomp and
# builds NAME_headless and, with FRONTEND, NAME. AUTO_HINTS traces the ROM in the
# interpreter first; a NAME.misses file next to the program is always read.
function(atari5200_recompile name rom)
    get_filename_component(rom "${rom}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    set(played "${CMAKE_BINARY_DIR}/${name}.misses")
    if(NOT EXISTS "${played}")
        file(TOUCH "${played}")
    endif()
    set(args --trace "${played}")
    set(deps "${rom}" atari5200recomp "${played}")
    if(AUTO_HINTS)
        set(trace "${GEN_DIR}/${name}.trace")
        # the BIOS (the third argument, or found beside the ROM by its SHA-1); without
        # it the cartridge is started alone, which finds less of its code
        set(firmware "")
        if(ARGC GREATER 2)
            set(firmware "${ARGV2}")
        else()
            get_filename_component(folder "${rom}" DIRECTORY)
            file(GLOB beside LIST_DIRECTORIES false "${folder}/*")
            foreach(f IN LISTS beside)
                file(SIZE "${f}" size)
                if(size EQUAL 2048)
                    file(SHA1 "${f}" sha)
                    if(sha STREQUAL "6ad7a1e8c9fad486fbec9498cb48bf5bc3adc530")
                        set(firmware "${f}")
                    endif()
                endif()
            endforeach()
        endif()
        set(boot "${firmware}")
        if(NOT firmware)
            set(boot --cart-boot)
        endif()
        add_custom_command(OUTPUT "${trace}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
            COMMAND atari5200_headless ${boot} "${rom}" ${AUTO_HINTS_FRAMES} --play --trace "${trace}"
            DEPENDS atari5200_headless "${rom}" ${firmware}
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
        COMMAND atari5200recomp "${rom}" "${out}" ${args}
        DEPENDS ${deps}
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM
        COMMENT "Recompiling ${name}")
    add_library(${name}_code STATIC "${out}" ${parts})
    target_link_libraries(${name}_code PUBLIC atari5200_core)
    target_compile_definitions(${name}_code PUBLIC ATARI_RECOMPILED=1)
    add_executable(${name}_headless "${CMAKE_SOURCE_DIR}/systems/atari5200/tests/headless.c")
    target_link_libraries(${name}_headless PRIVATE ${name}_code)
    if(FRONTEND)
        frontend(${name} atari5200)
        target_link_libraries(${name} PRIVATE ${name}_code)
    endif()
endfunction()

if(TESTS)
    add_executable(atari5200_random_rom tests/random_rom.c)
    set(fixture "${GEN_DIR}/atari5200_fixture.a52")
    set(fixture_bios "${GEN_DIR}/atari5200_fixture.bios")
    add_custom_command(OUTPUT "${fixture}" "${fixture_bios}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${GEN_DIR}"
        COMMAND atari5200_random_rom "${fixture}" "${fixture_bios}"
        DEPENDS atari5200_random_rom WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM)
    function(atari5200_test_recompile)
        set(AUTO_HINTS ON)
        set(AUTO_HINTS_FRAMES 4)
        set(EMBED_ROM ON)
        atari5200_recompile(atari5200_fixture "${fixture}" "${fixture_bios}")
    endfunction()
    atari5200_test_recompile()
    add_test(NAME atari5200_state COMMAND atari5200_fixture_headless --embedded ${fixture_bios} 20 --play --state "${GEN_DIR}/atari5200_test.state")
    add_test(NAME atari5200_recompiler COMMAND ${CMAKE_COMMAND}
        "-DPROGRAM=$<TARGET_FILE:atari5200_fixture_headless>"
        "-DARGS=--embedded;${fixture_bios};20;--diff"
        -P "${CMAKE_SOURCE_DIR}/cmake/check_atari_recompile.cmake")
    add_executable(atari5200_machine_tests tests/machine_tests.c)
    target_link_libraries(atari5200_machine_tests PRIVATE atari5200_core)
    add_test(NAME atari5200_machine COMMAND atari5200_machine_tests)
endif()
