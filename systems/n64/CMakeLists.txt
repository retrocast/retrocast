# Nintendo 64 (#75; included from ../../CMakeLists.txt). Its CPU is cpu/vr4300.
# Not in the default SYSTEMS until #75 is done.

# The machine (P3): memory map, the RCP's interfaces, the PIF, the boot.
add_library(n64core STATIC runtime/detect.c runtime/n64.c runtime/pif.c runtime/rdp.c runtime/rsp.c runtime/save.c runtime/state.c runtime/vi.c)
set_source_files_properties(runtime/rdp.c PROPERTIES COMPILE_OPTIONS -fwrapv)  # its interpolators wrap
target_include_directories(n64core PUBLIC runtime)
target_link_libraries(n64core PUBLIC vr4300 core)

# Programs without recompiled code link this (n64_recomp_program = NULL).
add_library(n64_recomp_none STATIC runtime/recomp_none.c)
target_include_directories(n64_recomp_none PRIVATE runtime)
target_link_libraries(n64_recomp_none PUBLIC vr4300)  # not n64core: that needs this one, so it links after it

if(COMMAND frontend_system)
    frontend_system(n64 n64core n64_recomp_none)  # in retrocast
endif()

# Boots a ROM without a window
add_executable(n64_headless tests/n64_headless.c)
target_link_libraries(n64_headless PRIVATE n64core n64_recomp_none)

# n64recomp: the recompiler. It reads traces, not the ROM: a game's code is
# what was in RAM when it ran (docs/approach.md).
add_executable(n64recomp recomp/main.c)
target_link_libraries(n64recomp PRIVATE vr4300_recomp)

# n64_recompile_trace(NAME TRACE...) builds the library NAME_code from trace files.
function(n64_recompile_trace name)
    set(out ${GEN_DIR}/${name}.c)
    set(args "")
    foreach(trace ${ARGN})
        list(APPEND args --misses ${trace})
    endforeach()
    recomp_parts(parts ${out})
    add_custom_command(
        OUTPUT ${out} BYPRODUCTS ${parts}
        COMMAND n64recomp -o ${out} ${args}
        DEPENDS ${ARGN} n64recomp
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Recompiling ${name}" VERBATIM)
    add_library(${name}_code STATIC ${out} ${parts})
    target_link_libraries(${name}_code PUBLIC n64core)
endfunction()

# n64_recompile(NAME ROM) builds NAME_headless. AUTO_HINTS: it is first run in
# the interpreter with buttons pressed now and then (--play --misses), so the
# code that session ran is recompiled; once per ROM. NAME.misses: more of it,
# from your own sessions (NAME_headless ROM --misses NAME.misses).
function(n64_recompile name rom)
    set(traces "")
    if(AUTO_HINTS)
        set(traces ${GEN_DIR}/${name}.trace)
        add_custom_command(
            OUTPUT ${traces}
            COMMAND n64_headless "${rom}" --frames ${AUTO_HINTS_FRAMES} --play --misses ${traces}
            DEPENDS "${rom}"  # not n64_headless: runtime changes do not re-trace every game
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Tracing ${name} in the interpreter (${AUTO_HINTS_FRAMES} frames)" VERBATIM)
    endif()
    set(played ${CMAKE_BINARY_DIR}/${name}.misses)
    if(NOT EXISTS ${played})
        file(TOUCH ${played})
    endif()
    n64_recompile_trace(${name} ${traces} ${played})
    add_executable(${name}_headless ${CMAKE_SOURCE_DIR}/systems/n64/tests/n64_headless.c)
    target_link_libraries(${name}_headless PRIVATE n64core ${name}_code)
endfunction()

if(TESTS OR BUILD_TESTING)
    # The machine's self-checks: byte orders, refusals, the joybus
    add_executable(n64_tests tests/n64_tests.c)
    target_link_libraries(n64_tests PRIVATE n64core n64_recomp_none)
    add_test(NAME n64_machine COMMAND n64_tests)

    # Random code, recompiled from its trace and run beside the interpreter
    # (CI has no game ROMs)
    add_executable(n64_random_trace tests/n64_random.c)
    target_link_libraries(n64_random_trace PRIVATE n64core n64_recomp_none)
    add_custom_command(
        OUTPUT ${GEN_DIR}/n64_random.trace
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND n64_random_trace --trace ${GEN_DIR}/n64_random.trace
        DEPENDS n64_random_trace
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Tracing random VR4300 code")
    n64_recompile_trace(n64_random ${GEN_DIR}/n64_random.trace)
    add_executable(n64_random_tests tests/n64_random.c)
    target_link_libraries(n64_random_tests PRIVATE n64core n64_random_code)
    add_test(NAME n64_recomp COMMAND n64_random_tests)
endif()
