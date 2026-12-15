cmake_minimum_required(VERSION 3.20)
project(retrocast_snes_recompiled C)

set(TRACE "" CACHE STRING "Semicolon-separated paths to SNES headless traces")
if(NOT TRACE)
    message(FATAL_ERROR "Pass -DTRACE=<path to snes_headless --trace output>")
endif()

add_subdirectory(../../../cpu/65816 cpu65816)
add_subdirectory(../../../cpu/spc700 spc700)
add_subdirectory(.. snes)
include(target.cmake)

set(traces)
foreach(path IN LISTS TRACE)
    get_filename_component(path "${path}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
    list(APPEND traces "${path}")
endforeach()
snes_add_recompiled(snes_recompiled_headless ${traces})
