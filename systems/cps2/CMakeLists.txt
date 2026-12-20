m68k_library(cps2_m68k cps2_)
z80_library(cps2_z80 cps2_)
add_library(cps2_catalog STATIC runtime/detect.c runtime/games.c)
target_include_directories(cps2_catalog PUBLIC runtime)
target_link_libraries(cps2_catalog PUBLIC core)
add_library(cps2core STATIC runtime/machine.c runtime/video.c runtime/sound.c runtime/state.c runtime/cps2crypt.c)
target_link_libraries(cps2core PUBLIC cps2_m68k cps2_z80 cps2_catalog)
frontend_system(cps2)
target_link_libraries(cps2_window PRIVATE cps2core)
target_link_libraries(cps2_window INTERFACE "$<LINK_ONLY:cps2core>")

add_executable(cps2_headless tests/rom_check.c)
target_compile_definitions(cps2_headless PRIVATE CPS2_CHECK_MACHINE)
target_link_libraries(cps2_headless PRIVATE cps2core)
add_executable(cps2recomp recompile.c)
target_link_libraries(cps2recomp PRIVATE core m68k_templates)

if(TESTS)
    add_executable(cps2_machine_test tests/machine_test.c)
    target_link_libraries(cps2_machine_test PRIVATE cps2core)
    add_test(NAME cps2_machine COMMAND cps2_machine_test ${CMAKE_CURRENT_BINARY_DIR}/cps2_machine_test.state)
    # the standalone opcode decryption checker (a key and program bytes on stdin)
    add_executable(cps2_decrypt runtime/decrypt_main.c runtime/cps2crypt.c)
    target_include_directories(cps2_decrypt PRIVATE runtime)
    # the recompiler's output for a made-up program compiles, warnings as errors
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(check_op "${CMAKE_CURRENT_BINARY_DIR}/recomp_check.op")
    set(check_c "${CMAKE_CURRENT_BINARY_DIR}/recomp_check_cps2.c")
    add_custom_command(OUTPUT "${check_c}"
        COMMAND "${Python3_EXECUTABLE}" -c "import sys; c = bytes.fromhex('00fffffc00000100702a60fe'); open(sys.argv[1], 'wb').write(c[:8].ljust(256, bytes(1)) * 2 + c[8:])" "${check_op}"
        COMMAND cps2recomp "${check_op}" "${check_c}"
        DEPENDS cps2recomp VERBATIM)
    add_library(cps2_recomp_check OBJECT "${check_c}")
    target_link_libraries(cps2_recomp_check PRIVATE cps2core)
endif()

function(cps2_recompile name rom)
    get_filename_component(path "${rom}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    get_filename_component(folder "${path}" DIRECTORY)
    get_filename_component(set_id "${path}" NAME_WE)
    set(image "${GEN_DIR}/${name}.op")
    set(source "${GEN_DIR}/${name}_cps2.c")
    set(embed_env --unset=CPS2_EMBED_OUTPUT)
    set(embedded)
    if(EMBED_ROM)
        set(embedded "${GEN_DIR}/${name}_cps2_rom.c")
        set(embed_env "CPS2_EMBED_OUTPUT=${embedded}")
    endif()
    set(clocks 1)
    set(trace_env --unset=CPS2_EXECUTED_PCS --unset=CPS2_PLAY)
    set(trace_arg)
    if(AUTO_HINTS)
        math(EXPR clocks "${AUTO_HINTS_FRAMES} * 262 * 1024")
        set(trace "${GEN_DIR}/${name}.pcs")
        set(trace_env "CPS2_EXECUTED_PCS=${trace}" "CPS2_PLAY=fight")
        set(trace_arg "${trace}")
    endif()
    file(GLOB archives CONFIGURE_DEPENDS "${folder}/*.zip")
    add_custom_command(OUTPUT "${image}" ${embedded} ${trace_arg}
        COMMAND ${CMAKE_COMMAND} -E env "CPS2_OPCODE_IMAGE=${image}" ${trace_env} ${embed_env}
                --unset=CPS2_BOOT_PROBE
                --unset=CPS2_FRAME --unset=CPS2_PCM
                $<TARGET_FILE:cps2_headless> "${folder}" "${set_id}" "${clocks}"
        DEPENDS cps2_headless "${path}" ${archives}
        VERBATIM)
    set(played "${CMAKE_BINARY_DIR}/${name}.misses")
    if(NOT EXISTS "${played}")
        file(TOUCH "${played}")
    endif()
    recomp_parts(parts "${source}")
    add_custom_command(OUTPUT "${source}" BYPRODUCTS ${parts}
        COMMAND cps2recomp "${image}" "${source}" ${trace_arg} --misses "${played}"
        DEPENDS cps2recomp "${image}" ${trace_arg} "${played}"
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}  # else Visual Studio runs it by bare name, which NoDefaultCurrentDirectoryInExePath refuses
        VERBATIM)
    add_library(${name}_cps2_code STATIC "${source}" ${parts} ${embedded})
    target_link_libraries(${name}_cps2_code PUBLIC cps2core)
    if(EMBED_ROM)
        target_compile_definitions(${name}_cps2_code INTERFACE CPS2_EMBEDDED)
    endif()
    add_executable(${name}_headless "${CMAKE_SOURCE_DIR}/systems/cps2/tests/rom_check.c")
    target_compile_definitions(${name}_headless PRIVATE CPS2_CHECK_MACHINE CPS2_HAS_RECOMP)
    target_link_libraries(${name}_headless PRIVATE ${name}_cps2_code)
    if(FRONTEND)
        frontend(${name} cps2)
        target_compile_definitions(${name} PRIVATE CPS2_HAS_RECOMP)
        target_link_libraries(${name} PRIVATE ${name}_cps2_code m68k_misses)
    endif()
endfunction()
