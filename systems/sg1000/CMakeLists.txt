# The SG-1000 and the ColecoVision, built a phase at a time (#70): so far the machine (runtime/)
# and its headless program. The TMS9918A (core/devices) and the SN76489
# (core/audio) are shared; the Z80 is its own copy, as for every system.
z80_library(sg_z80 sg_)
add_library(sgcore STATIC runtime/sg1000.c)
target_include_directories(sgcore PUBLIC runtime)
target_link_libraries(sgcore PUBLIC sg_z80 core)

add_executable(sg_headless tests/sg_headless.c)
target_link_libraries(sg_headless PRIVATE sgcore)

if(TESTS)
    add_executable(sg_tests tests/sg_tests.c)
    target_link_libraries(sg_tests PRIVATE sgcore)
    add_test(NAME sg1000_machine COMMAND sg_tests)
endif()
