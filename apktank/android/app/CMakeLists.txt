cmake_minimum_required(VERSION 3.22)
project(pocket_tank_android C)

# The repo: apktank/android/app -> ../../..
get_filename_component(PT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(PT_SIM "${PT_ROOT}/sim")

# SDL3 from source (scripts/fetch_sdl3.sh puts it in apktank/third_party/SDL3)
if(NOT SDL3_SRC_DIR)
    set(SDL3_SRC_DIR "${PT_ROOT}/apktank/third_party/SDL3")
endif()
if(NOT EXISTS "${SDL3_SRC_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "SDL3 source not found in ${SDL3_SRC_DIR}: run apktank/scripts/fetch_sdl3.sh")
endif()
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL3_SRC_DIR}" SDL3 EXCLUDE_FROM_ALL)

# The sim's sources, read from sim/Makefile's APP_SRCS lines so the app
# builds exactly what `make` builds (the default board: the 1.8 rectangle).
file(STRINGS "${PT_SIM}/Makefile" _mk REGEX "^APP_SRCS[ \t]*[:+]?=")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PT_SIM}/Makefile")   # a source added there re-runs this
set(SIM_SRCS "")
foreach(_line IN LISTS _mk)
    string(REGEX REPLACE "#.*$" "" _line "${_line}")
    string(REGEX REPLACE "^APP_SRCS[ \t]*[:+]?=" "" _line "${_line}")
    separate_arguments(_files UNIX_COMMAND "${_line}")
    foreach(_f IN LISTS _files)
        get_filename_component(_abs "${PT_SIM}/${_f}" ABSOLUTE)
        list(APPEND SIM_SRCS "${_abs}")
    endforeach()
endforeach()
list(LENGTH SIM_SRCS _n)
message(STATUS "pocket-tank: ${_n} sim sources from sim/Makefile")

find_package(Git QUIET)
set(PT_GIT "android")
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" describe --always --dirty --exclude=*
                    WORKING_DIRECTORY "${PT_ROOT}" OUTPUT_VARIABLE _g OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_g)
        set(PT_GIT "${_g}")
    endif()
endif()

set_source_files_properties("${PT_SIM}/main.c" PROPERTIES COMPILE_DEFINITIONS "main=pt_sim_main"
    INCLUDE_DIRECTORIES "${PT_ROOT}/apktank/platform")   # android_ui.inc
# The phone's world: the Tab5's 720-tall home tank, as wide as the screen's shape
# (1472 x 720 is 2.04:1, the Pixel 3a's 2220 x 1080 at 1.5x). Must be a multiple of 32.
set(PT_TANK_W 1472 CACHE STRING "the tank's width in pixels (TANK_H is 720)")
math(EXPR _pt_w_rem "${PT_TANK_W} % 32")
if(NOT _pt_w_rem EQUAL 0)
    message(FATAL_ERROR "PT_TANK_W (${PT_TANK_W}) must be a multiple of 32")
endif()
# pocket-cage (the default): THE TALL CAGE - the watch's portrait world, 410 wide, the activity held upright (build.gradle).
# ONE LIBRARY A SCREEN SHAPE (2026-12-14: a 16:10 Fire HD6 showed the 880-tall cage with bars down both sides): libmain_<h>.so
# for each height in PT_CAGE_HEIGHTS, and the activity loads the one that covers the most of its screen
# (PocketTankActivity.getLibraries). 656 fills a 16:10 tablet, 720 a 16:9 screen, 880 a 19.5:9 - 20:9 phone.
# -DPT_CAGE=OFF (gradle -PptTank=1): pocket-tank's wide home tank, as upstream, one libmain.so.
option(PT_CAGE "pocket-cage: the tall bird cage" ON)
set(PT_CAGE_HEIGHTS "656;720;880" CACHE STRING "the cage's heights in pixels (410 wide), a library each")
if(PT_CAGE)
    set(_pt_targets "")
    foreach(_h IN LISTS PT_CAGE_HEIGHTS)
        list(APPEND _pt_targets "main_${_h}")
    endforeach()
else()
    set(_pt_targets main)
endif()
foreach(_t IN LISTS _pt_targets)
    add_library(${_t} SHARED "${PT_ROOT}/apktank/platform/android_main.c" ${SIM_SRCS})
    target_include_directories(${_t} PRIVATE "${PT_SIM}" "${PT_ROOT}/common" "${PT_ROOT}/common/llm")
    if(PT_CAGE)
        string(REPLACE "main_" "" _h "${_t}")
        set(_pt_world TANK_WATCH TANK_H=${_h} PT_CAGE)
    else()
        set(_pt_world TANK_P4 TANK_TAB5 TANK_W=${PT_TANK_W})
    endif()
    target_compile_definitions(${_t} PRIVATE
        ${_pt_world}
        PT_SIM_SWITCHES
        SOUNDS_BIN="../assets/sounds/sounds.bin"
        PT_VERSION="${PT_GIT}")
    target_compile_options(${_t} PRIVATE -O2 -std=c11 -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable)
    target_link_libraries(${_t} PRIVATE SDL3::SDL3 log android m)
endforeach()

# sim/Makefile's per-object flags, kept the same
foreach(_f progression notice setup collection shelf)
    set_property(SOURCE "${PT_ROOT}/common/${_f}.c" APPEND PROPERTY COMPILE_OPTIONS -include "${PT_SIM}/seam_sect.h")
    set_property(SOURCE "${PT_ROOT}/common/${_f}.c" APPEND PROPERTY COMPILE_DEFINITIONS PT_SEAM)
endforeach()
set_property(SOURCE "${PT_ROOT}/common/vicons.c" APPEND PROPERTY COMPILE_OPTIONS -ffp-contract=off)
set_property(SOURCE "${PT_SIM}/selftest_audit044.c" APPEND PROPERTY COMPILE_OPTIONS "-I${PT_ROOT}/firmware/main")
set_property(SOURCE "${PT_SIM}/selftest_touch.c" APPEND PROPERTY COMPILE_OPTIONS "-I${PT_SIM}/touchhost" "-I${PT_ROOT}/firmware/main")
