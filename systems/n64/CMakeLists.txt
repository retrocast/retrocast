# Nintendo 64 (included from ../../CMakeLists.txt). Its CPU is cpu/vr4300.

# The machine (P3): memory map, the RCP's interfaces, the PIF, the boot.
add_library(n64core STATIC runtime/detect.c runtime/hle.c runtime/n64.c runtime/pif.c runtime/pool.c runtime/rdp.c runtime/rsp.c runtime/rsp_code.c runtime/rsp_kinds.c runtime/rsp_time.c runtime/save.c runtime/scaled.c runtime/state.c runtime/vi.c)
set_source_files_properties(runtime/rdp.c PROPERTIES COMPILE_OPTIONS -fwrapv)  # its interpolators wrap
target_include_directories(n64core PUBLIC runtime)
if(EMSCRIPTEN)
    target_compile_options(n64core PRIVATE -msimd128 -msse2)  # rsp_ops.h's vectors; every browser since 2023
endif()
find_package(Threads REQUIRED)  # the RDP draws on several
target_link_libraries(n64core PUBLIC vr4300 core Threads::Threads)

# Programs without recompiled code link this (n64_recomp_program = NULL).
add_library(n64_recomp_none STATIC runtime/recomp_none.c)
target_include_directories(n64_recomp_none PRIVATE runtime)
target_link_libraries(n64_recomp_none PUBLIC vr4300)  # not n64core: that needs this one, so it links after it

# The scaled pass and fast graphics on a graphics card, for the window: docs/renderer.md, docs/approach.md
if(COMMAND embed_file)
    set(shaders "")
    foreach(entry spans draw cells filters scan)
        foreach(format spv dxil msl)
            embed_file(${CMAKE_CURRENT_SOURCE_DIR}/gpu/${entry}.${format} rdp_${entry}_${format})
            list(APPEND shaders ${GEN_DIR}/rdp_${entry}_${format}.c)
        endforeach()
    endforeach()
    foreach(entry corner place pixel paint plain shown deep)  # fast graphics'
        foreach(format spv dxil msl)
            embed_file(${CMAKE_CURRENT_SOURCE_DIR}/gpu/hle_${entry}.${format} hle_${entry}_${format})
            list(APPEND shaders ${GEN_DIR}/hle_${entry}_${format}.c)
        endforeach()
    endforeach()
    add_library(n64_gpu STATIC gpu/hle_gpu.c gpu/rdp_gpu.c gpu/rdp_pack.c ${shaders})
    target_include_directories(n64_gpu PUBLIC gpu)
    target_compile_definitions(n64_gpu PUBLIC N64_GPU)  # frontend.c asks it for a card
    target_link_libraries(n64_gpu PUBLIC n64core SDL3::SDL3-static)
elseif(EMSCRIPTEN)  # the page's, with WebGPU
    add_library(n64_gpu STATIC gpu/rdp_web.c gpu/rdp_pack.c web/hle_web.c web/rsp_web.c)
    set_source_files_properties(web/rsp_web.c PROPERTIES COMPILE_OPTIONS "-msimd128;-msse2")  # as n64core
    target_include_directories(n64_gpu PUBLIC gpu web)
    target_compile_definitions(n64_gpu PUBLIC N64_GPU)
    target_link_libraries(n64_gpu PUBLIC n64core)
    target_link_options(n64_gpu INTERFACE "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/gpu/rdp_web.js"
        "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/web/rsp_web.js" "SHELL:--pre-js ${CMAKE_CURRENT_SOURCE_DIR}/web/hle_web.js" -sALLOW_TABLE_GROWTH=1 -Wl,--build-id)
    set_property(GLOBAL APPEND PROPERTY web_glue ${CMAKE_CURRENT_SOURCE_DIR}/gpu/rdp_web.js ${CMAKE_CURRENT_SOURCE_DIR}/web/rsp_web.js
        ${CMAKE_CURRENT_SOURCE_DIR}/web/hle_web.js)
    # web/test.js runs it in Node: random microcode, compiled as the page does, beside the interpreter
    add_executable(n64_web_test tests/n64_random.c)
    target_link_options(n64_web_test PRIVATE --no-entry -sNODERAWFS=0 -sMODULARIZE=1 -sENVIRONMENT=web,node
        -sINITIAL_MEMORY=64MB -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=2GB)
    target_link_libraries(n64_web_test PRIVATE n64_gpu n64core n64_recomp_none)
    get_property(glue GLOBAL PROPERTY web_glue)
    set_target_properties(n64_web_test PROPERTIES EXCLUDE_FROM_ALL ON LINK_DEPENDS "${glue}")
    if(NOT TARGET web_tests)
        add_custom_target(web_tests)  # every system's; .github/actions/web-build runs them
    endif()
    add_dependencies(web_tests n64_web_test)
    foreach(entry spans draw cells filters scan)
        set_property(GLOBAL APPEND PROPERTY n64_web_shaders ${CMAKE_CURRENT_SOURCE_DIR}/gpu/${entry}.wgsl)
    endforeach()
endif()

if(COMMAND frontend_system)
    if(TARGET n64_gpu)
        frontend_system(n64 n64_gpu n64core n64_recomp_none)  # in retrocast
    else()
        frontend_system(n64 n64core n64_recomp_none)
    endif()
endif()

# Boots a ROM without a window
add_executable(n64_headless tests/n64_headless.c)
target_link_libraries(n64_headless PRIVATE n64core n64_recomp_none)

# n64recomp: the recompiler. The code comes from traces, not from the ROM: a
# game's code is what was in RAM when it ran (docs/approach.md).
add_executable(n64recomp recomp/main.c recomp/rsp_recomp.c)
target_link_libraries(n64recomp PRIVATE vr4300_recomp n64core n64_recomp_none)

# n64_code(NAME ROM TRACE...) builds the library NAME_code from trace files;
# ROM: the game, or "" (the tests' code of no game).
function(n64_code name rom)
    set(out ${GEN_DIR}/${name}.c)
    set(args "")
    foreach(trace ${ARGN})
        list(APPEND args --misses ${trace})
    endforeach()
    if(rom)
        list(APPEND args "${rom}")
        if(NOT EMBED_ROM)
            list(APPEND args --no-rom)
        endif()
    endif()
    recomp_parts(parts ${out})
    add_custom_command(
        OUTPUT ${out} BYPRODUCTS ${parts}
        COMMAND n64recomp -o ${out} ${args}
        DEPENDS "${rom}" ${ARGN} n64recomp
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Recompiling ${name}" VERBATIM)
    add_library(${name}_code STATIC ${out} ${parts})
    target_link_libraries(${name}_code PUBLIC n64core)
endfunction()

# n64_recompile(NAME ROM) builds NAME_headless (and NAME with the frontend).
# AUTO_HINTS: the game is first run in the interpreter with buttons pressed
# now and then (--play --misses), so the code that session ran is recompiled;
# once per ROM. NAME.misses next to the program: code your own sessions
# interpreted (the frontend writes it, setting record_misses); always passed
# to n64recomp, so playing and rebuilding recompiles what you reached.
# EMBED_ROM=OFF: the program needs the ROM file at start.
function(n64_recompile name rom)
    set(traces "")
    if(AUTO_HINTS)
        set(traces ${GEN_DIR}/${name}.trace)
        add_custom_command(
            OUTPUT ${traces}
            COMMAND ${CMAKE_COMMAND} -E rm -f ${traces}  # --misses adds to a file: not to another ROM's
            COMMAND n64_headless "${rom}" --frames ${AUTO_HINTS_FRAMES} --play --misses ${traces}
            DEPENDS "${rom}"  # not n64_headless: runtime changes do not re-trace every game
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Tracing ${name} in the interpreter (${AUTO_HINTS_FRAMES} frames)" VERBATIM)
    endif()
    set(played ${CMAKE_BINARY_DIR}/${name}.misses)
    if(NOT EXISTS ${played})
        file(TOUCH ${played})
    endif()
    n64_code(${name} "${rom}" ${traces} ${played})
    add_executable(${name}_headless ${CMAKE_SOURCE_DIR}/systems/n64/tests/n64_headless.c)
    target_link_libraries(${name}_headless PRIVATE n64core ${name}_code)
    if(FRONTEND)
        frontend(${name} n64)
        target_link_libraries(${name} PRIVATE n64_gpu n64core ${name}_code)
    endif()
endfunction()

if(TESTS OR BUILD_TESTING)
    # The machine's self-checks: byte orders, refusals, the joybus
    add_executable(n64_tests tests/n64_tests.c)
    target_link_libraries(n64_tests PRIVATE n64core n64_recomp_none)
    add_test(NAME n64_machine COMMAND n64_tests)

    # The scaled pass on the GPU gives the processor's bytes; no window (docs/renderer.md)
    if(TARGET n64_gpu)
        add_executable(n64_rdp_gpu_test tests/rdp_gpu_test.c)
        target_link_libraries(n64_rdp_gpu_test PRIVATE n64_gpu n64core n64_recomp_none)
        add_test(NAME n64_rdp_gpu COMMAND n64_rdp_gpu_test)
        set_tests_properties(n64_rdp_gpu PROPERTIES SKIP_RETURN_CODE 77)
        # and fast graphics' card for the window
        add_executable(n64_hle_gpu_test tests/hle_gpu_test.c)
        target_link_libraries(n64_hle_gpu_test PRIVATE n64_gpu n64core n64_recomp_none)
        add_test(NAME n64_hle_gpu COMMAND n64_hle_gpu_test)
        set_tests_properties(n64_hle_gpu PROPERTIES SKIP_RETURN_CODE 77)
    endif()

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
    n64_code(n64_random "" ${GEN_DIR}/n64_random.trace)
    add_executable(n64_random_tests tests/n64_random.c)
    target_link_libraries(n64_random_tests PRIVATE n64core n64_random_code)
    add_test(NAME n64_recomp COMMAND n64_random_tests)

    # A whole ROM as -DROMS builds it, once tests/fetch_test_roms.py --n64 has
    # fetched it: tests/n64/test_recomp.py
    set(test_rom ${CMAKE_SOURCE_DIR}/tests/roms/n64/dillon/basic.z64)
    if(EXISTS ${test_rom})
        set(AUTO_HINTS ON)
        set(AUTO_HINTS_FRAMES 60)
        set(EMBED_ROM ON)
        n64_recompile(n64test_basic ${test_rom})
        unset(AUTO_HINTS)  # the cache values again, for the games
        unset(AUTO_HINTS_FRAMES)
        unset(EMBED_ROM)
    endif()
endif()
