function(snes_add_recompiled target)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(recomp "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}-generated")
    add_custom_command(OUTPUT "${generated}/blocks.inc"
        COMMAND "${Python3_EXECUTABLE}" "${recomp}/generate.py" "${generated}/blocks.inc" ${ARGN}
        DEPENDS "${recomp}/generate.py" ${ARGN}
        VERBATIM)
    add_executable(${target} "${recomp}/compile.c" "${recomp}/../tests/headless.c"
        "${generated}/blocks.inc")
    target_include_directories(${target} PRIVATE "${generated}")
    target_compile_definitions(${target} PRIVATE SNES_RECOMPILED_HEADLESS)
    target_link_libraries(${target} PRIVATE snes_machine)
endfunction()
