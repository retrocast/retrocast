# PC Engine / TurboGrafx-16 (#69). The machine (runtime/) on the HuC6280 (cpu/huc6280).
add_library(pcecore STATIC runtime/pce.c runtime/video.c runtime/psg.c runtime/cd.c runtime/detect.c runtime/state.c)
target_include_directories(pcecore PUBLIC runtime)
target_link_libraries(pcecore PUBLIC huc6280 core)
if(NOT MSVC)
    target_link_libraries(pcecore PUBLIC m)  # psg.c
endif()

add_library(pce_recomp_none STATIC runtime/recomp_none.c)
target_include_directories(pce_recomp_none PUBLIC $<TARGET_PROPERTY:pcecore,INTERFACE_INCLUDE_DIRECTORIES>)  # not linked: pcecore needs it, so it comes after

add_executable(pce_headless tests/headless.c)
target_link_libraries(pce_headless PRIVATE pcecore pce_recomp_none)

add_executable(pcerecomp recomp/main.c)
target_link_libraries(pcerecomp PRIVATE pcecore pce_recomp_none huc6280_templates)

# pce_recompile(NAME ROM): generates ${GEN_DIR}/NAME.c with pcerecomp and
# builds NAME_headless and, with FRONTEND, NAME. AUTO_HINTS traces the ROM in the interpreter first; a
# NAME.misses file next to the program is always read.
function(pce_recompile name rom)
    set(played ${CMAKE_BINARY_DIR}/${name}.misses)
    if(NOT EXISTS ${played})
        file(TOUCH ${played})
    endif()
    set(args --misses ${played})
    set(deps "${rom}" pcerecomp ${played})
    if(NOT EMBED_ROM)
        list(APPEND args --no-rom)
    endif()
    if(AUTO_HINTS)
        set(trace ${GEN_DIR}/${name}.trace)
        add_custom_command(OUTPUT ${trace}
            COMMAND pce_headless "${rom}" ${AUTO_HINTS_FRAMES} - --play --misses ${trace}
            DEPENDS "${rom}" pce_headless
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM
            COMMENT "Tracing ${name} in the interpreter")
        list(APPEND args --misses ${trace})
        list(APPEND deps ${trace})
    endif()
    set(out ${GEN_DIR}/${name}.c)
    recomp_parts(parts ${out})
    add_custom_command(OUTPUT ${out} BYPRODUCTS ${parts}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND pcerecomp "${rom}" -o ${out} ${args}
        DEPENDS ${deps}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM
        COMMENT "Recompiling ${name}")
    add_library(${name}_code STATIC ${out} ${parts})
    target_link_libraries(${name}_code PUBLIC pcecore)
    add_executable(${name}_headless ${CMAKE_SOURCE_DIR}/systems/pce/tests/headless.c)
    target_link_libraries(${name}_headless PRIVATE pcecore ${name}_code)
    if(FRONTEND)
        frontend(${name} pce)
        target_link_libraries(${name} PRIVATE pcecore ${name}_code)
    endif()
endfunction()

if(TESTS)
    add_executable(pce_machine_test tests/machine_test.c)
    target_link_libraries(pce_machine_test PRIVATE pcecore pce_recomp_none)
    add_test(NAME pce_machine COMMAND pce_machine_test)
    add_executable(pce_psg_test tests/psg_test.c)
    target_link_libraries(pce_psg_test PRIVATE pcecore pce_recomp_none)
    add_test(NAME pce_psg COMMAND pce_psg_test)
    add_executable(pce_cd_test tests/cd_test.c)
    target_link_libraries(pce_cd_test PRIVATE pcecore pce_recomp_none)
    add_test(NAME pce_cd COMMAND pce_cd_test ${CMAKE_CURRENT_BINARY_DIR})
    add_executable(pce_vdc_test tests/vdc_test.c)
    target_link_libraries(pce_vdc_test PRIVATE pcecore pce_recomp_none)
    add_test(NAME pce_vdc COMMAND pce_vdc_test)

    # A HuCard of random instructions, recompiled for the lockstep test.
    add_executable(pce_random_rom tests/random_rom.c)
    target_link_libraries(pce_random_rom PRIVATE huc6280_templates)
    set(random ${GEN_DIR}/pcetest_random.pce)
    add_custom_command(OUTPUT ${random}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN_DIR}
        COMMAND pce_random_rom ${random}
        DEPENDS pce_random_rom
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR} VERBATIM)
    set(AUTO_HINTS ON)  # the trace finds the pages switched in at run time
    set(AUTO_HINTS_FRAMES 300)
    pce_recompile(pcetest_random ${random})
endif()

frontend_system(pce pcecore pce_recomp_none)
