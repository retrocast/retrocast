cmake_minimum_required(VERSION 3.20)
# Release unless asked otherwise: tests, timings and playable speed assume it. Set before
# project(), which makes MSVC with a single-config generator (Ninja) default to Debug.
# (Multi-config generators such as Visual Studio ignore it: cmake --build build --config Release;
# without it, cmake --build always asks MSBuild for Debug.)
if(NOT DEFINED CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
endif()
project(retrocast C)

# Programs in build/ with every generator (the $<> stops Visual Studio adding
# Release/ or Debug/): NAME.misses is written next to the program and read
# from here, and the tests look for build/NAME.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY $<1:${CMAKE_BINARY_DIR}>)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra)
endif()

if(EMSCRIPTEN)  # the web page (core/frontend/web); the 68000 calls setjmp for every instruction: much slower without this
    add_compile_options(-sSUPPORT_LONGJMP=wasm)
    add_link_options(-sSUPPORT_LONGJMP=wasm -sNODERAWFS=1)  # the code generators run in Node, on the disk's files
    if(WEB_THREADS)  # set by the web target below, for its second program
        add_compile_options(-pthread)
        add_link_options(-pthread -Wno-pthreads-mem-growth)
    endif()
endif()

set(GEN_DIR ${CMAKE_BINARY_DIR}/gen)
include(cmake/detect_system.cmake)  # detect_system(): which system a ROM is for
set(NES_DIR ${CMAKE_SOURCE_DIR}/systems/nes)

# -DSANITIZE=ON (CI's clang-asan job), before the first target: AddressSanitizer and UndefinedBehaviorSanitizer on our code,
# stopping at the first error (a test then fails with the file and line); GCC and Clang only.
# -DSANITIZE=thread (the nightly run, threads.yml): ThreadSanitizer, which cannot be combined with them.
set(SANITIZE OFF CACHE STRING "ON: AddressSanitizer and UndefinedBehaviorSanitizer; thread: ThreadSanitizer")
option(FUZZ "With SANITIZE: the fuzz targets in tests/fuzz, with libFuzzer coverage under Clang (the nightly fuzz run)" OFF)
if(SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "SANITIZE: GCC or Clang (MSVC has no UndefinedBehaviorSanitizer)")
    endif()
    if(SANITIZE STREQUAL "thread")
        set(sanitize -fsanitize=thread -fno-omit-frame-pointer)
    else()
        set(sanitize -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    endif()
    add_compile_options(${sanitize})
    add_link_options(${sanitize})
    if(FUZZ AND TESTS AND CMAKE_C_COMPILER_ID MATCHES "Clang")  # coverage for libFuzzer's fuzz targets (tests/fuzz); makes the tests about 3x slower
        add_compile_options(-fsanitize=fuzzer-no-link)
    endif()
endif()

# SDL3 frontend (zlib license), linked statically: retrocast, its --headless
# mode included; -DFRONTEND=OFF builds the systems' libraries and programs only. A prebuilt SDL3 in
# SDL3_PREFIX (the release kit ships one in sdl3/) is used when present;
# otherwise SDL3 is fetched and built (cmake/sdl3_options.cmake).
# A system in retrocast: its frontend.c (settings in <sys>.ini) with its
# libraries; no SDL in it (retrocast --headless runs it without SDL starting).
function(frontend_system sys)
    add_library(${sys}_window OBJECT ${CMAKE_SOURCE_DIR}/systems/${sys}/frontend.c)
    target_include_directories(${sys}_window PRIVATE ${CMAKE_SOURCE_DIR}/core/frontend)
    target_link_libraries(${sys}_window PUBLIC ${ARGN} core)
    set_property(GLOBAL APPEND PROPERTY RETROCAST_SYSTEMS ${sys})
endfunction()
# system_list (core/frontend/system.h) for a program with the systems given: a C file, its path into out
function(system_list_file out target)
    set(list ${GEN_DIR}/system_list_${target}.c)
    set(text "#include \"system.h\"\n")
    set(items "")
    foreach(sys IN LISTS ARGN)
        string(APPEND text "extern const System ${sys}_system;\n")
        string(APPEND items "&${sys}_system, ")
    endforeach()
    string(APPEND text "const System *const system_list[] = {${items}NULL};\n")
    file(CONFIGURE OUTPUT ${list} CONTENT "${text}")
    set(${out} ${list} PARENT_SCOPE)
endfunction()
if(EMSCRIPTEN)
    set(FRONTEND OFF)  # the page is the window: no SDL
endif()
option(FRONTEND "Build the SDL3 frontend" ON)
set(SDL3_PREFIX "${CMAKE_SOURCE_DIR}/sdl3" CACHE PATH "Prebuilt static SDL3 (install prefix)")
if(FRONTEND)
    # only this prefix: a system SDL3 (often shared-only) is never picked up
    find_package(SDL3 3.4.22 CONFIG QUIET COMPONENTS SDL3-static PATHS "${SDL3_PREFIX}" NO_DEFAULT_PATH)  # as GIT_TAG below: an older prefix is skipped
    if(NOT SDL3_FOUND)
        include(FetchContent)
        include(cmake/sdl3_options.cmake)
        FetchContent_Declare(SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-3.4.22
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(SDL3)
    endif()
    # A game window (no console window on Windows) for the systems listed
    # (core/frontend/system.h: each systems/<sys>/frontend.c exports
    # <sys>_system; system_list is written here).
    # The menu's font (core/frontend/font, tools/gen/menu_font.py) and the
    # window's icon (core/frontend/icon, tools/gen/icon.py) as C arrays
    function(embed_file path name)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${path})
        file(READ ${path} hex HEX)
        file(SIZE ${path} size)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
        string(REGEX REPLACE "((0x..,){32})" "\\1\n" hex "${hex}")
        file(CONFIGURE OUTPUT ${GEN_DIR}/${name}.c
             CONTENT "const unsigned char ${name}[] = {\n${hex}};\nconst unsigned ${name}_size = ${size};\n")
    endfunction()
    embed_file(${CMAKE_SOURCE_DIR}/core/frontend/font/Roboto-Menu.ttf menu_font)
    embed_file(${CMAKE_SOURCE_DIR}/core/frontend/icon/retrocast-64.png window_icon)
    # the display shaders, compiled for each GPU API (core/frontend/shaders, tools/gen/shaders.py)
    set(shader_code "")
    set(shader_test_code "")  # their own checks, shaders/<name>/test.c where there is one
    set(shader_externs "")
    set(shader_items "")
    foreach(shader sharp crt lcd crt_lottes crt_geom zfast_crt omniscale)  # as SHADER_LIST in core/frontend/shaders.h
        foreach(format spv dxil msl)
            embed_file(${CMAKE_SOURCE_DIR}/core/frontend/shaders/${shader}/shader.${format} shader_${shader}_${format})
            list(APPEND shader_code ${GEN_DIR}/shader_${shader}_${format}.c)
        endforeach()
        if(EXISTS ${CMAKE_SOURCE_DIR}/core/frontend/shaders/${shader}/test.c)
            list(APPEND shader_test_code core/frontend/shaders/${shader}/test.c)
            string(APPEND shader_externs "extern const ShaderTest shader_test_${shader};\n")
            string(APPEND shader_items "&shader_test_${shader}, ")
        else()
            string(APPEND shader_items "NULL, ")
        endif()
    endforeach()
    if(WIN32)
        enable_language(RC)  # the programs' icon in Explorer and the taskbar
        set(program_icon ${CMAKE_SOURCE_DIR}/core/frontend/icon/retrocast.rc)
    endif()
    function(frontend_window target)
        system_list_file(list ${target} ${ARGN})
        add_executable(${target} WIN32 ${CMAKE_SOURCE_DIR}/core/frontend/sdl3_main.c ${CMAKE_SOURCE_DIR}/core/frontend/headless_main.c
            ${CMAKE_SOURCE_DIR}/core/frontend/settings.c
            ${CMAKE_SOURCE_DIR}/core/frontend/menu.c ${CMAKE_SOURCE_DIR}/core/frontend/shaders.c ${CMAKE_SOURCE_DIR}/core/frontend/pixel_grid.c ${GEN_DIR}/menu_font.c ${GEN_DIR}/window_icon.c
            ${shader_code} ${program_icon} ${list})
        target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/core/frontend)
        target_compile_definitions(${target} PRIVATE APP_NAME="${target}")
        target_link_libraries(${target} PRIVATE core SDL3::SDL3-static)
    endfunction()
    # A recompiled game's window: its one system (the caller links the
    # system's libraries and the game's code); settings in TARGET.ini.
    function(frontend target sys)
        frontend_window(${target} ${sys})
        target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/systems/${sys}/frontend.c)
    endfunction()
    if(TESTS)  # the menu's Controls tab, driven as the window drives it
        add_executable(menu_test core/frontend/menu_test.c core/frontend/menu.c core/frontend/settings.c ${GEN_DIR}/menu_font.c)
        target_include_directories(menu_test PRIVATE core/frontend)
        target_link_libraries(menu_test PRIVATE core SDL3::SDL3-static)
        add_test(NAME menu COMMAND menu_test ${CMAKE_CURRENT_BINARY_DIR})
        add_executable(shaders_test core/frontend/shaders_test.c core/frontend/shaders.c core/frontend/pixel_grid.c ${shader_code})
        target_include_directories(shaders_test PRIVATE core/frontend)
        target_link_libraries(shaders_test PRIVATE core SDL3::SDL3-static)
        add_test(NAME shaders COMMAND shaders_test)
        file(CONFIGURE OUTPUT ${GEN_DIR}/shader_tests.c
             CONTENT "#include \"shaders_gpu_test.h\"\n${shader_externs}const ShaderTest *const shader_tests[] = {${shader_items}NULL};\n")
        # each shader drawn on the GPU API here, no window
        add_executable(shaders_gpu_test core/frontend/shaders_gpu_test.c core/frontend/shaders.c ${shader_code} ${shader_test_code} ${GEN_DIR}/shader_tests.c)
        target_include_directories(shaders_gpu_test PRIVATE core/frontend)
        target_link_libraries(shaders_gpu_test PRIVATE core SDL3::SDL3-static)
        add_test(NAME shaders_gpu COMMAND shaders_gpu_test)
        set_tests_properties(shaders_gpu PROPERTIES SKIP_RETURN_CODE 77)
    endif()
endif()

# ---- Recompiled programs ----
# Options for every system's recompile function (systems/nes/CMakeLists.txt:
# nes_recompile): AUTO_HINTS traces each game in the interpreter first,
# EMBED_ROM puts the ROM in the program.
option(AUTO_HINTS "Trace each game in the interpreter before recompiling it" ON)
option(EMBED_ROM "Embed the ROM in recompiled programs" ON)
set(AUTO_HINTS_FRAMES 6000 CACHE STRING "Frames of scripted play traced by AUTO_HINTS")

# Your own games (never committed): -DROMS="a.nes;b.fds;c.gb;d.gbc;e.md" (.fds needs FDS_BIOS).
# Target name = file name without "(...)"/"[...]" tags, lower case,
# non-alphanumerics -> '_' (e.g. "Arkista's Ring (U) [!].nes" -> arkista_s_ring);
# hints are read from systems/nes/games/<name>.toml or systems/gb/games/<name>.toml when present.
set(ROMS "" CACHE STRING "ROM files to recompile (semicolon-separated); the system is read from each file")
# Relative paths are relative to the folder cmake was run from (for the
# release kit that is the archive folder, not kit/), else to this source
# folder. CMake has no variable for the former, but a cmake -P child sees it
# as CMAKE_SOURCE_DIR. The absolute paths go back into the cache, so later
# re-configures (from cmake --build, an IDE) resolve nothing again.
set(FDS_BIOS "" CACHE FILEPATH "FDS BIOS (8 KB) to recompile into fds and fds_headless")
if(ROMS OR FDS_BIOS)
    file(WRITE ${CMAKE_BINARY_DIR}/print_cwd.cmake
        "execute_process(COMMAND \"\${CMAKE_COMMAND}\" -E echo \"\${CMAKE_SOURCE_DIR}\")\n")
    execute_process(COMMAND ${CMAKE_COMMAND} -P ${CMAKE_BINARY_DIR}/print_cwd.cmake
        OUTPUT_VARIABLE cwd OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
if(FDS_BIOS)  # the same resolution as ROMS below
    get_filename_component(from_cwd "${FDS_BIOS}" ABSOLUTE BASE_DIR "${cwd}")
    get_filename_component(from_src "${FDS_BIOS}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    if(EXISTS "${from_cwd}")
        set(FDS_BIOS "${from_cwd}" CACHE FILEPATH "FDS BIOS (8 KB) to recompile into fds and fds_headless" FORCE)
    elseif(EXISTS "${from_src}")
        set(FDS_BIOS "${from_src}" CACHE FILEPATH "FDS BIOS (8 KB) to recompile into fds and fds_headless" FORCE)
    else()
        message(FATAL_ERROR "FDS_BIOS: not found: ${FDS_BIOS} (looked in ${cwd} and ${CMAKE_SOURCE_DIR})")
    endif()
endif()
if(ROMS)
    set(absolute_roms "")
    foreach(rom IN LISTS ROMS)
        get_filename_component(from_cwd "${rom}" ABSOLUTE BASE_DIR "${cwd}")
        get_filename_component(from_src "${rom}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        if(EXISTS "${from_cwd}")
            list(APPEND absolute_roms "${from_cwd}")
        elseif(EXISTS "${from_src}")
            list(APPEND absolute_roms "${from_src}")
        else()
            message(FATAL_ERROR "ROMS: not found: ${rom} (looked in ${cwd} and ${CMAKE_SOURCE_DIR})")
        endif()
    endforeach()
    set(ROMS "${absolute_roms}" CACHE STRING "ROM files to recompile (semicolon-separated); the system is read from each file" FORCE)
endif()

# Warnings as errors (CI): our code only, SDL3 above is not affected.
# -DTESTS=ON (CI, contributors): the test programs and the test ROMs'
# recompiles the Python tests run (tests/); off, a build makes only the
# programs, the recompilers and your games.
option(TESTS "Build the test programs and test recompiles" OFF)

# Float results the same with every compiler: no fused multiply-add where the
# C source has a multiply then an add (gcc fuses by default when its target
# CPU has FMA). Our code only, as for warnings below.
add_compile_options($<$<NOT:$<C_COMPILER_ID:MSVC>>:-ffp-contract=off>)
# A recompiled game's part can still hold tens of thousands of functions,
# past MSVC's default object-file section limit (C1128); gcc and clang have none.
add_compile_options($<$<C_COMPILER_ID:MSVC>:/bigobj>)
# MinGW-w64 (the Windows releases: GCC on x64, llvm-mingw's Clang on Arm64):
# the C runtime support libraries linked in, so the programs need no DLLs
# of the compiler's beside them.
if(MINGW)
    add_link_options(-static)
endif()
# No table of function names in a Release program: 17% of retrocast.exe. The
# sanitizers print those names, and a profiler can use -DCMAKE_BUILD_TYPE=RelWithDebInfo.
if((MINGW OR CMAKE_SYSTEM_NAME STREQUAL "Linux") AND NOT SANITIZE)
    add_link_options($<$<CONFIG:Release>:-s>)
endif()

# The RECOMP_PARTS (core/recomp/template.h) files a recompiler writes beside
# SOURCE (NAME.c or NAME.inc: NAME_00.c ...), into out. A recompiler
# rewrites only those that change, so they are BYPRODUCTS of its rule, and
# the build recompiles only them.
function(recomp_parts out source)
    string(REGEX REPLACE "\\.[^./]*$" "" stem "${source}")
    set(parts)
    foreach(n 00 01 02 03 04 05 06 07 08 09 10 11 12 13 14 15)
        list(APPEND parts "${stem}_${n}.c")
    endforeach()
    set(${out} ${parts} PARENT_SCOPE)
endfunction()

option(WERROR "Treat compiler warnings as errors" OFF)
if(WERROR)
    add_compile_options($<IF:$<C_COMPILER_ID:MSVC>,/WX,-Werror>)
endif()

# After the flags above, which only reach the targets that follow.
# Shared by every system: input recordings and the pad bits (core/).
add_library(core STATIC core/input_log.c core/detect.c core/zip.c core/disc.c core/chd.c core/unpack.c core/romset.c core/capture.c core/file.c core/state_file.c core/devices/eeprom93c46.c core/audio/fm.c core/audio/opn.c core/audio/qsound.c core/audio/pokey.c core/audio/sn76489.c core/audio/ay8910.c core/devices/tms9918.c)
target_include_directories(core PUBLIC core core/audio core/devices)
# Instruction templates for the recompilers (build-time tools).
add_library(recomp_template STATIC core/recomp/template.c)
target_include_directories(recomp_template PUBLIC core/recomp)

# The systems to build (CI builds the ones a change touches).
set(SYSTEMS "nes;gb;genesis;atari2600;mastersystem;cps1;cps2;neogeo;pce;atari7800;atari5200;sg1000;msx;snes;n64" CACHE STRING "Systems to build (semicolon-separated): nes, gb, genesis, atari2600, mastersystem (with the Game Gear), cps1, cps2, neogeo, pce, atari7800, atari5200, sg1000 (with the ColecoVision), msx, snes, n64")
# The CPUs they use (cpu/): added once each, before the systems.
set(CPU_nes 6502)
set(CPU_gb sm83)
set(CPU_genesis "m68k;z80")  # the 68000 and the Z80
set(CPU_32x "m68k;z80;sh2")
set(CPU_atari2600 6502)
set(CPU_atari7800 6502)
set(CPU_atari5200 6502)
set(CPU_mastersystem z80)
set(CPU_cps1 "m68k;z80")
set(CPU_cps2 "m68k;z80")
set(CPU_neogeo "m68k;z80")
set(CPU_pce huc6280)
set(CPU_sg1000 z80)
set(CPU_msx z80)
set(CPU_snes "65816;spc700")
set(CPU_n64 vr4300)
set(cpus "")
foreach(sys IN LISTS SYSTEMS)
    if(NOT sys MATCHES "^(nes|gb|genesis|32x|atari2600|atari7800|atari5200|mastersystem|cps1|cps2|neogeo|pce|sg1000|msx|snes|n64)$")
        message(FATAL_ERROR "SYSTEMS: unknown system ${sys}")
    endif()
    list(APPEND cpus ${CPU_${sys}})
endforeach()
if(TESTS)  # ctest runs the test programs CPUs and systems register with add_test
    enable_testing()
    list(APPEND cpus sh2)  # standalone CPU coverage until a system selects it
endif()
list(REMOVE_DUPLICATES cpus)
foreach(cpu IN LISTS cpus)
    add_subdirectory(cpu/${cpu} ${CMAKE_BINARY_DIR}/cpu_${cpu})
endforeach()
if("32x" IN_LIST SYSTEMS AND NOT "genesis" IN_LIST SYSTEMS)
    add_subdirectory(systems/genesis ${CMAKE_BINARY_DIR}/sys_genesis)
endif()
foreach(sys IN LISTS SYSTEMS)
    add_subdirectory(systems/${sys} ${CMAKE_BINARY_DIR}/sys_${sys})  # not build/<sys>: that is the program (no .exe off Windows)
endforeach()
if(TESTS)
    add_executable(zip_check core/zip_check.c)  # tests/test_zip.py
    add_executable(romset_test core/romset_test.c)  # core/romset.c: wirings, copies, BIOS options
    target_link_libraries(romset_test PRIVATE core)
    add_test(NAME romset COMMAND romset_test)
    add_executable(settings_test core/frontend/settings_test.c core/frontend/settings.c)  # the menu's ini reads and writes
    target_include_directories(settings_test PRIVATE core/frontend)
    add_test(NAME settings COMMAND settings_test ${CMAKE_CURRENT_BINARY_DIR})
    add_executable(disc_test core/disc_test.c)  # core/disc.c: tracks, gaps and sector kinds; sheets it must refuse; CHD images
    target_link_libraries(disc_test PRIVATE core)
    add_test(NAME disc COMMAND disc_test ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_SOURCE_DIR}/tests/discs)
    add_executable(input_log_test core/input_log_test.c)  # recordings: versions 2-4 written and read back
    target_link_libraries(input_log_test PRIVATE core)
    add_test(NAME input_log COMMAND input_log_test ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(zip_check PRIVATE core)
    # system_detect FILE: the system a file is for, from its bytes (core/detect.h;
    # each system's detector and the library it is in)
    set(DETECTOR_nes nes_detector nescore)
    set(DETECTOR_gb gb_detector gbcore)
    set(DETECTOR_genesis md_detector mdcore)
    set(DETECTOR_atari2600 a26_detector atari2600_cart)
    set(DETECTOR_mastersystem sms_detector smscore)
    set(DETECTOR_cps1 cps1_detector cps1core)
    set(DETECTOR_cps2 cps2_detector cps2_catalog)
    set(DETECTOR_neogeo neogeo_detector neogeo_catalog)
    set(DETECTOR_pce pce_detector pcecore)
    set(DETECTOR_atari7800 a78_detector atari7800_core)
    set(DETECTOR_atari5200 a52_detector atari5200_core)
    set(DETECTOR_sg1000 sg_detector sg_detect)
    set(DETECTOR_msx msx_detector msx_detect)
    set(DETECTOR_snes snes_detector snes_detect)
    set(DETECTOR_n64 n64_detector n64core)
    set(text "#include \"detect.h\"\n")
    set(items "")
    set(libs "")
    set(count 0)
    foreach(sys IN LISTS SYSTEMS)
        if(NOT DEFINED DETECTOR_${sys})
            continue()
        endif()
        list(GET DETECTOR_${sys} 0 det)
        list(GET DETECTOR_${sys} 1 lib)
        string(APPEND text "extern const SystemDetector ${det};\n")
        string(APPEND items "&${det}, ")
        list(APPEND libs ${lib})
        math(EXPR count "${count} + 1")
    endforeach()
    if("mastersystem" IN_LIST SYSTEMS)  # the Game Gear is a mode of it, with its own detector
        string(APPEND text "extern const SystemDetector gg_detector;\n")
        string(APPEND items "&gg_detector, ")
        math(EXPR count "${count} + 1")
    endif()
    if("sg1000" IN_LIST SYSTEMS)  # the ColecoVision too
        string(APPEND text "extern const SystemDetector coleco_detector;\n")
        string(APPEND items "&coleco_detector, ")
        math(EXPR count "${count} + 1")
    endif()
    string(APPEND text "const SystemDetector *const detector_list[] = {${items}};\nconst int detector_count = ${count};\n")
    if(count)
        file(CONFIGURE OUTPUT ${GEN_DIR}/detector_list.c CONTENT "${text}")
        add_executable(system_detect core/system_detect.c ${GEN_DIR}/detector_list.c)
        target_link_libraries(system_detect PRIVATE ${libs} core)
        set_target_properties(system_detect PROPERTIES SEVERAL_SYSTEMS ON)
    endif()
endif()

# retrocast: plays a game of any system above, picked from the file's bytes
# (core/detect.h) or --system; with --headless, without a window
get_property(window_systems GLOBAL PROPERTY RETROCAST_SYSTEMS)
if(window_systems AND FRONTEND)
    frontend_window(retrocast ${window_systems})
    set_target_properties(retrocast PROPERTIES SEVERAL_SYSTEMS ON)
    foreach(sys IN LISTS window_systems)
        target_link_libraries(retrocast PRIVATE ${sys}_window)
    endforeach()
endif()

if(window_systems AND EMSCRIPTEN)  # the same for a browser: build/web/, served by any web server
    system_list_file(list web ${window_systems})
    add_executable(web core/frontend/web/web_main.c core/frontend/pixel_grid.c core/frontend/headless_main.c core/frontend/settings.c ${list})
    target_include_directories(web PRIVATE core/frontend)
    set_target_properties(web PROPERTIES SEVERAL_SYSTEMS ON OUTPUT_NAME retrocast$<$<BOOL:${WEB_THREADS}>:-threads> SUFFIX .js
        RUNTIME_OUTPUT_DIRECTORY $<1:${CMAKE_BINARY_DIR}/web>)
    target_link_libraries(web PRIVATE core)
    foreach(sys IN LISTS window_systems)
        target_link_libraries(web PRIVATE ${sys}_window)
    endforeach()
    get_property(glue GLOBAL PROPERTY web_glue)  # the systems' --pre-js files
    set_target_properties(web PROPERTIES LINK_DEPENDS "${glue}")
    target_link_options(web PRIVATE --no-entry -sNODERAWFS=0 -sMODULARIZE=1 -sEXPORT_NAME=retrocast -sENVIRONMENT=web,node
        -sINITIAL_MEMORY=64MB -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=2GB -sSTACK_SIZE=8MB -sFORCE_FILESYSTEM=1
        -sEXPORTED_RUNTIME_METHODS=FS,ccall,HEAPU8,HEAPF32)
    if(WEB_THREADS)
        # made before a game opens, as the page cannot wait for one: the two pools' and the scaled pass's
        # (systems/n64/runtime/pool.c), and two spare while closed ones come back. None left: drawn without
        target_link_options(web PRIVATE -sENVIRONMENT=web,worker,node -sPTHREAD_POOL_SIZE_STRICT=2
            "-sPTHREAD_POOL_SIZE=2*Math.max(1,Math.min(8,navigator.hardwareConcurrency>>1))+1")
    elseif("n64" IN_LIST window_systems)  # a second program with threads, for browsers that allow them (play.js)
        include(ExternalProject)
        string(REPLACE ";" "|" systems "${SYSTEMS}")
        ExternalProject_Add(web_threads SOURCE_DIR ${CMAKE_SOURCE_DIR} BINARY_DIR ${CMAKE_BINARY_DIR}/web-threads
            LIST_SEPARATOR | EXCLUDE_FROM_ALL ON BUILD_ALWAYS ON INSTALL_COMMAND ""
            CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                -DSYSTEMS=${systems} -DWERROR=${WERROR} -DWEB_THREADS=ON
            BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target web --parallel)
        add_dependencies(web web_threads)
        add_custom_command(TARGET web POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_BINARY_DIR}/web-threads/web/retrocast-threads.js ${CMAKE_BINARY_DIR}/web-threads/web/retrocast-threads.wasm
            ${CMAKE_SOURCE_DIR}/core/frontend/web/sw.js ${CMAKE_BINARY_DIR}/web)
    endif()
    add_custom_command(TARGET web POST_BUILD COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/web/shaders
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/core/frontend/web/index.html ${CMAKE_SOURCE_DIR}/core/frontend/web/play.js
        ${CMAKE_SOURCE_DIR}/core/frontend/icon/retrocast-64.png ${CMAKE_BINARY_DIR}/web
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/core/frontend/web/demo ${CMAKE_BINARY_DIR}/web/demo)
    file(GLOB web_shaders CONFIGURE_DEPENDS core/frontend/shaders/*/shader.glsl)
    foreach(glsl IN LISTS web_shaders)
        get_filename_component(dir ${glsl} DIRECTORY)
        get_filename_component(name ${dir} NAME)
        add_custom_command(TARGET web POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${glsl} ${CMAKE_BINARY_DIR}/web/shaders/${name}.glsl)
    endforeach()
    foreach(sys IN LISTS window_systems)  # the shaders a system draws with itself
        get_property(own GLOBAL PROPERTY ${sys}_web_shaders)
        if(own)
            add_custom_command(TARGET web POST_BUILD COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/web/shaders/${sys}
                COMMAND ${CMAKE_COMMAND} -E copy_if_different ${own} ${CMAKE_BINARY_DIR}/web/shaders/${sys})
        endif()
    endforeach()
endif()

# Fuzz targets (tests/fuzz), with -DFUZZ=ON and the sanitizers (the nightly run): libFuzzer under Clang,
# else a main() that replays the files it is given (tests/fuzz/run.sh).
if(TESTS AND SANITIZE AND FUZZ)
    target_compile_definitions(core PRIVATE FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION)  # a CHD's map is read whatever its CRC (chd.c)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        set(fuzz_driver "")
        set(fuzz_link -fsanitize=fuzzer)
    else()
        set(fuzz_driver ${CMAKE_SOURCE_DIR}/tests/fuzz/replay.c)
        set(fuzz_link "")
    endif()
    add_executable(fuzz_zip tests/fuzz/fuzz_zip.c ${fuzz_driver})
    target_link_libraries(fuzz_zip PRIVATE core)
    target_link_options(fuzz_zip PRIVATE ${fuzz_link})
    add_executable(fuzz_disc tests/fuzz/fuzz_disc.c ${fuzz_driver})
    target_link_libraries(fuzz_disc PRIVATE core)
    target_link_options(fuzz_disc PRIVATE ${fuzz_link})
    add_executable(fuzz_unpack tests/fuzz/fuzz_unpack.c ${fuzz_driver})
    target_link_libraries(fuzz_unpack PRIVATE core)
    target_link_options(fuzz_unpack PRIVATE ${fuzz_link})
    add_executable(fuzz_input_log tests/fuzz/fuzz_input_log.c ${fuzz_driver})
    target_link_libraries(fuzz_input_log PRIVATE core)
    target_link_options(fuzz_input_log PRIVATE ${fuzz_link})
    if(count)  # every detector, as system_detect has them
        add_executable(fuzz_detect tests/fuzz/fuzz_detect.c ${GEN_DIR}/detector_list.c ${fuzz_driver})
        target_link_libraries(fuzz_detect PRIVATE ${libs} core)
        target_link_options(fuzz_detect PRIVATE ${fuzz_link})
        set_target_properties(fuzz_detect PROPERTIES SEVERAL_SYSTEMS ON)
    endif()
    foreach(sys IN LISTS window_systems)
        add_executable(fuzz_${sys} tests/fuzz/fuzz_open.c core/frontend/settings.c ${fuzz_driver})
        target_include_directories(fuzz_${sys} PRIVATE core/frontend)
        target_compile_definitions(fuzz_${sys} PRIVATE FUZZ_SYSTEM=${sys}_system)
        set(set_file_cps1 ffight.zip)  # the sets tests/fuzz/seeds.py makes
        set(set_file_cps2 ssf2t.zip)
        set(set_file_neogeo mslug.zip)
        set(set_file_atari5200 game.a52)  # not a set: its BIOS sits in the same folder
        if(DEFINED set_file_${sys})
            target_compile_definitions(fuzz_${sys} PRIVATE FUZZ_FILE="${set_file_${sys}}")
        endif()
        set(window ${sys}_window)
        if(sys STREQUAL "gamegear")
            set(window mastersystem_window)
        elseif(sys STREQUAL "colecovision")
            set(window sg1000_window)  # colecovision_system is in the SG-1000's frontend.c
        endif()
        target_link_libraries(fuzz_${sys} PRIVATE ${window} core)
        target_link_options(fuzz_${sys} PRIVATE ${fuzz_link})
        add_executable(fuzz_state_${sys} tests/fuzz/fuzz_state.c core/frontend/settings.c ${fuzz_driver})
        target_include_directories(fuzz_state_${sys} PRIVATE core/frontend)
        target_compile_definitions(fuzz_state_${sys} PRIVATE FUZZ_SYSTEM=${sys}_system)
        target_link_libraries(fuzz_state_${sys} PRIVATE ${window} core)
        target_link_options(fuzz_state_${sys} PRIVATE ${fuzz_link})
    endforeach()
endif()

foreach(rom IN LISTS ROMS)
    get_filename_component(stem "${rom}" NAME_WLE)
    string(REGEX REPLACE "[ ]*[[(][^])]*[])]" "" stem "${stem}")  # drop (U), [!], ...
    string(TOLOWER "${stem}" name)
    string(REGEX REPLACE "[^a-z0-9]+" "_" name "${name}")
    string(REGEX REPLACE "^_+|_+$" "" name "${name}")
    detect_system("${rom}" sys)  # from the file's bytes, as retrocast does
    set(machine ${sys})
    if(sys STREQUAL "gamegear")
        set(sys mastersystem)  # a mode of the Master System
    elseif(sys STREQUAL "colecovision")
        set(sys sg1000)  # a machine of systems/sg1000
    endif()
    if(NOT sys IN_LIST SYSTEMS)
        message(FATAL_ERROR "ROMS: ${rom} is a ${sys} game, but SYSTEMS is ${SYSTEMS}")
    elseif(sys STREQUAL "genesis")
        genesis_recompile(${name} "${rom}")
    elseif(sys STREQUAL "gb")
        gb_recompile(${name} "${rom}" ${CMAKE_SOURCE_DIR}/systems/gb/games/${name}.toml)
    elseif(sys STREQUAL "atari2600")
        atari2600_recompile(${name} "${rom}" ${CMAKE_SOURCE_DIR}/systems/atari2600/games/${name}.toml)
    elseif(sys STREQUAL "atari5200")
        atari5200_recompile(${name} "${rom}")
    elseif(sys STREQUAL "atari7800")
        atari7800_recompile(${name} "${rom}")
    elseif(sys STREQUAL "mastersystem")
        sms_recompile(${name} "${rom}")
    elseif(sys STREQUAL "cps1")
        cps1_recompile(${name} "${rom}")
    elseif(sys STREQUAL "cps2")
        cps2_recompile(${name} "${rom}")
    elseif(sys STREQUAL "neogeo")
        neogeo_recompile(${name} "${rom}")
    elseif(sys STREQUAL "pce")
        pce_recompile(${name} "${rom}")
    elseif(sys STREQUAL "sg1000")
        sg_recompile(${name} "${rom}" ${machine})
    elseif(sys STREQUAL "msx")
        msx_recompile(${name} "${rom}")
    elseif(sys STREQUAL "snes")
        snes_recompile(${name} "${rom}")
    elseif(sys STREQUAL "n64")
        n64_recompile(${name} "${rom}")
    else()
        nes_recompile(${name} "${rom}" ${NES_DIR}/games/${name}.toml)
        list(APPEND game_names ${name})
    endif()
endforeach()
# for tests/nes/test_regression.py: the games this build recompiles
list(JOIN game_names "\n" game_lines)
file(WRITE ${CMAKE_BINARY_DIR}/nes_games.txt "${game_lines}\n")
