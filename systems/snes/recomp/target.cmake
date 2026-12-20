function(snes_add_recompiled target)
    set(recomp "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/${target}-generated")
    set(traces)
    foreach(trace IN LISTS ARGN)
        list(APPEND traces --trace "${trace}")
    endforeach()
    recomp_parts(parts "${generated}/blocks.inc")
    add_custom_command(OUTPUT "${generated}/blocks.inc" BYPRODUCTS ${parts}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${generated}"
        COMMAND snesrecomp -o "${generated}/blocks.inc" ${traces}
        DEPENDS snesrecomp ${ARGN}
        VERBATIM)
    add_executable(${target} "${recomp}/compile.c" "${recomp}/../tests/headless.c"
        "${generated}/blocks.inc" ${parts})
    target_include_directories(${target} PRIVATE "${generated}")
    target_compile_definitions(${target} PRIVATE SNES_RECOMPILED_HEADLESS)
    target_link_libraries(${target} PRIVATE snes_machine)
endfunction()
