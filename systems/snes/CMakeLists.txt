cmake_minimum_required(VERSION 3.20)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(retrocast_snes C)
    include(CTest)
    add_subdirectory(../../cpu/spc700 spc700)
    add_subdirectory(../../cpu/65816 cpu65816)
endif()

add_library(snes_apu STATIC runtime/apu.c runtime/sdsp.c)
target_include_directories(snes_apu PUBLIC runtime)
target_link_libraries(snes_apu PUBLIC spc700)

add_library(snes_machine STATIC runtime/snes.c runtime/ppu.c runtime/dsp1.c)
target_link_libraries(snes_machine PUBLIC snes_apu cpu65816)
add_executable(snes_headless tests/headless.c)
target_link_libraries(snes_headless PRIVATE snes_machine)

if(TESTS OR BUILD_TESTING)
    add_executable(snes_apu_tests tests/apu_tests.c)
    target_link_libraries(snes_apu_tests PRIVATE snes_apu)
    add_test(NAME snes_apu COMMAND snes_apu_tests)
    add_executable(snes_machine_tests tests/machine_tests.c)
    target_link_libraries(snes_machine_tests PRIVATE snes_machine)
    add_test(NAME snes_machine COMMAND snes_machine_tests)

    add_executable(snes_dsp1_firmware_tests tests/dsp1_firmware_tests.c)
    target_link_libraries(snes_dsp1_firmware_tests PRIVATE snes_machine)
    add_test(NAME snes_dsp1_firmware COMMAND snes_dsp1_firmware_tests)
    set_tests_properties(snes_dsp1_firmware PROPERTIES SKIP_RETURN_CODE 77)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    include(recomp/target.cmake)
    set(recomp_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/recomp_test.py")
    set(test_rom "${CMAKE_CURRENT_BINARY_DIR}/snes-recomp-test.sfc")
    set(test_trace "${CMAKE_CURRENT_BINARY_DIR}/snes-recomp-test.trace")
    add_custom_command(OUTPUT "${test_trace}" "${test_rom}"
        COMMAND "${Python3_EXECUTABLE}" "${recomp_test}" make
            $<TARGET_FILE:snes_headless> "${test_rom}" "${test_trace}"
        DEPENDS snes_headless "${recomp_test}"
        VERBATIM)
    snes_add_recompiled(snes_recomp_tests "${test_trace}")
    add_test(NAME snes_recompiler COMMAND "${Python3_EXECUTABLE}" "${recomp_test}" check
        $<TARGET_FILE:snes_headless> $<TARGET_FILE:snes_recomp_tests> "${test_rom}" "${test_trace}")
endif()

if(TARGET core)
    add_library(snes_detect STATIC runtime/detect.c)
    target_link_libraries(snes_detect PUBLIC snes_machine core)
    if(FRONTEND)
        frontend_system(snes snes_detect)
        if(TESTS)
            add_executable(snes_frontend_tests tests/frontend_tests.c)
            target_include_directories(snes_frontend_tests PRIVATE ${CMAKE_SOURCE_DIR}/core/frontend)
            target_link_libraries(snes_frontend_tests PRIVATE snes_window)
            add_test(NAME snes_frontend COMMAND snes_frontend_tests "${CMAKE_CURRENT_BINARY_DIR}")
            add_test(NAME snes_frontend_cli COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/frontend_cli_test.py" $<TARGET_FILE:retrocast> "${test_rom}")
        endif()
    endif()
endif()
