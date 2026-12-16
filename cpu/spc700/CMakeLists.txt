add_library(spc700 STATIC spc700.c)
target_compile_features(spc700 PUBLIC c_std_11)
target_include_directories(spc700 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(TESTS OR BUILD_TESTING)
    add_executable(spc700_tests spc700_tests.c)
    target_link_libraries(spc700_tests PRIVATE spc700)
    # tests/fetch_test_roms.py --sst-snes; skipped without it
    add_test(NAME spc700_single_step
        COMMAND spc700_tests sst ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/roms/sst_spc700)
    set_tests_properties(spc700_single_step PROPERTIES SKIP_RETURN_CODE 77)
endif()
