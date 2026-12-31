add_library(sh2 STATIC sh2.c)
target_include_directories(sh2 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(TESTS)
    add_executable(sh2_sst sh2_sst.c)
    target_link_libraries(sh2_sst PRIVATE sh2)
    add_test(NAME sh2_sst COMMAND sh2_sst "${CMAKE_SOURCE_DIR}/tests/roms/sh2-sst-87ead1705571.bin")
    set_tests_properties(sh2_sst PROPERTIES SKIP_RETURN_CODE 77)
endif()
