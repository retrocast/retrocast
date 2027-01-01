add_library(marscore STATIC runtime/mars.c runtime/sh_bus.c runtime/av.c)
target_include_directories(marscore PUBLIC runtime)
target_link_libraries(marscore PUBLIC mdcore sh2)

add_executable(32x_headless tests/mars_headless.c)
target_link_libraries(32x_headless PRIVATE marscore mdcore md_recomp_none)

if(TESTS)
    add_executable(32x_machine_tests tests/mars_tests.c)
    target_link_libraries(32x_machine_tests PRIVATE marscore mdcore md_recomp_none)
    add_test(NAME 32x_machine COMMAND 32x_machine_tests)
endif()
