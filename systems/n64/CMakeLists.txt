# Nintendo 64 (#75; included from ../../CMakeLists.txt). Its CPU is cpu/vr4300.
# Not in the default SYSTEMS until #75 is done.

# The machine (P3): memory map, the RCP's interfaces, the PIF, the boot.
add_library(n64core STATIC runtime/n64.c runtime/pif.c runtime/rdp.c runtime/rsp.c runtime/vi.c)
set_source_files_properties(runtime/rdp.c PROPERTIES COMPILE_OPTIONS -fwrapv)  # its interpolators wrap
target_include_directories(n64core PUBLIC runtime)
target_link_libraries(n64core PUBLIC vr4300 core)

# Boots a ROM without a window
add_executable(n64_headless tests/n64_headless.c)
target_link_libraries(n64_headless PRIVATE n64core)

if(TESTS OR BUILD_TESTING)
    # The machine's self-checks: byte orders, refusals, the joybus
    add_executable(n64_tests tests/n64_tests.c)
    target_link_libraries(n64_tests PRIVATE n64core)
    add_test(NAME n64_machine COMMAND n64_tests)
endif()
