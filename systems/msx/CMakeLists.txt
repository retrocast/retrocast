# The MSX1, built a phase at a time (#70): so far the machine (runtime/)
# and its headless program. The TMS9918A (core/devices) and the AY-3-8910
# (core/audio) are shared; the Z80 is its own copy, as for every system.
z80_library(msx_z80 msx_)
add_library(msxcore STATIC runtime/msx.c)
target_include_directories(msxcore PUBLIC runtime)
target_link_libraries(msxcore PUBLIC msx_z80 core)

add_executable(msx_headless tests/msx_headless.c)
target_link_libraries(msx_headless PRIVATE msxcore)

if(TESTS)
    add_executable(msx_tests tests/msx_tests.c)
    target_link_libraries(msx_tests PRIVATE msxcore)
    add_test(NAME msx_machine COMMAND msx_tests)
endif()
