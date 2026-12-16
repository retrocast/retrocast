cmake_minimum_required(VERSION 3.20)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(retrocast_cpu65816 C)
    include(CTest)
endif()

add_library(cpu65816 STATIC cpu65816.c)
target_compile_features(cpu65816 PUBLIC c_std_11)
target_include_directories(cpu65816 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(TESTS OR BUILD_TESTING)
    add_executable(cpu65816_tests cpu65816_tests.c)
    target_link_libraries(cpu65816_tests PRIVATE cpu65816)
    add_test(NAME cpu65816 COMMAND cpu65816_tests)
    # tests/fetch_test_roms.py --sst-snes; skipped without it
    add_test(NAME cpu65816_single_step
        COMMAND cpu65816_tests sst ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/roms/sst_65816)
    set_tests_properties(cpu65816_single_step PROPERTIES SKIP_RETURN_CODE 77)
endif()
