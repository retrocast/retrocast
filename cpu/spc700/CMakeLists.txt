add_library(spc700 STATIC spc700.c)
target_compile_features(spc700 PUBLIC c_std_11)
target_include_directories(spc700 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(TESTS OR BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_library(spc700_test_bus SHARED spc700.c)
    target_compile_features(spc700_test_bus PRIVATE c_std_11)
    target_compile_definitions(spc700_test_bus PRIVATE SPC700_TEST_DLL)
    add_test(NAME spc700_single_step
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_single_step.py
                $<TARGET_FILE:spc700_test_bus>)
endif()
