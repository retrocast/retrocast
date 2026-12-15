cmake_minimum_required(VERSION 3.20)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(retrocast_cpu65816 C)
    include(CTest)
endif()

add_library(cpu65816 STATIC cpu65816.c)
target_compile_features(cpu65816 PUBLIC c_std_11)
target_include_directories(cpu65816 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(TESTS OR BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_library(cpu65816_test_bus SHARED cpu65816.c)
    target_compile_features(cpu65816_test_bus PRIVATE c_std_11)
    target_compile_definitions(cpu65816_test_bus PRIVATE CPU65816_TEST_DLL)
    add_test(NAME cpu65816
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_single_step.py
                $<TARGET_FILE:cpu65816_test_bus>)
endif()
