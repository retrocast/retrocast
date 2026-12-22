cmake_minimum_required(VERSION 3.20)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(retrocast_vr4300 C)
    include(CTest)
endif()

# The CPU, and recompiled code at run time (vr4300_code.h)
add_library(vr4300 STATIC vr4300.c vr4300_code.c vr4300_regions.c)
target_compile_features(vr4300 PUBLIC c_std_11)
target_include_directories(vr4300 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(NOT WIN32 AND NOT EMSCRIPTEN)
    target_link_libraries(vr4300 PUBLIC m)
endif()

# The recompiler's emitter, for the systems' recompilers
if(TARGET recomp_template)
    add_library(vr4300_recomp STATIC vr4300_recomp.c)
    target_link_libraries(vr4300_recomp PUBLIC vr4300 recomp_template)
endif()

if(TESTS OR BUILD_TESTING)
    add_executable(vr4300_tests vr4300_tests.c)
    target_link_libraries(vr4300_tests PRIVATE vr4300)
    add_test(NAME vr4300 COMMAND vr4300_tests)
    # tests/fetch_test_roms.py --n64; skipped without it (failed when SST_REQUIRED is set)
    add_test(NAME vr4300_dillon
        COMMAND vr4300_tests dillon ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/roms/n64/dillon)
    set_tests_properties(vr4300_dillon PROPERTIES SKIP_RETURN_CODE 77)
endif()
