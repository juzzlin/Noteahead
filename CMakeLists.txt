cmake_minimum_required(VERSION 3.24)

project(Noteahead LANGUAGES CXX)

# Global version
set(VERSION_MAJOR 14)
set(VERSION_MINOR 0)
set(VERSION_PATCH 0)
set(VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}")

message("\n${CMAKE_PROJECT_NAME} ${VERSION}\n")
message(STATUS "System name       : ${CMAKE_HOST_SYSTEM_NAME}")
message(STATUS "System version    : ${CMAKE_SYSTEM_VERSION}")
message(STATUS "System processor  : ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "Compiler identity : ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "Compiler version  : ${CMAKE_CXX_COMPILER_VERSION}")

string(TOLOWER ${CMAKE_PROJECT_NAME} BINARY_NAME)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_TESTS "Build unit tests." ON)
option(ENABLE_MIDI_DEBUG "Enable MIDI debug messages." OFF)
option(ENABLE_JACK_SUPPORT "Enable JACK support." ON)
option(ENABLE_NATIVE_ARCH "Optimize release builds for the host CPU (-march=native)." OFF)
option(ENABLE_FAST_LINKER "Use mold or lld linker when available." ON)
option(ENABLE_GROUPED_TESTS "Link unit tests into grouped runner executables." ON)
option(EXCLUDE_TESTS_FROM_ALL "Exclude unit tests from the default build target." OFF)

if(CMAKE_COMPILER_IS_GNUCXX OR MINGW OR ${CMAKE_CXX_COMPILER_ID} MATCHES "Clang")
   set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
   # Base release flags common to both x86 and ARM
   # -fno-finite-math-only keeps std::isnan() and std::isfinite() working: the DSP relies on them
   # to reset a filter that has blown up, and -ffast-math alone compiles them to constants.
   set(RELEASE_FLAGS "-O3 -ffast-math -fno-finite-math-only -fno-math-errno")
   # Check architecture and append the correct optimization flags
   if(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86_64|i386|AMD64)")
       if(ENABLE_NATIVE_ARCH)
           set(RELEASE_FLAGS "${RELEASE_FLAGS} -march=native")
       else()
           set(RELEASE_FLAGS "${RELEASE_FLAGS} -march=x86-64-v2")
       endif()
   elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "(arm|aarch64)")
       # -march=native optimizes for the specific host ARM CPU you are building on.
       # Alternatively, use "-mcpu=native" or omit micro-architecture flags entirely for generic ARM.
       set(RELEASE_FLAGS "${RELEASE_FLAGS} -march=native")
   endif()
   set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${RELEASE_FLAGS}")
   # The debug info level comes from CMake's own default (-g), so that a build can ask for less:
   # CI passes -DCMAKE_CXX_FLAGS_DEBUG=-g1, line tables only, to keep its test binaries small.
   set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0")
   find_program(CCACHE_PROGRAM ccache)
   if(CCACHE_PROGRAM)
       set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
       message(STATUS "Compiler cache    : ${CCACHE_PROGRAM}")
   endif()

   if(ENABLE_FAST_LINKER AND UNIX AND NOT APPLE AND (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang"))
       find_program(MOLD_LINKER mold)
       find_program(LLD_LINKER NAMES ld.lld lld)
       set(FAST_LINKER_FLAG "")
       set(FAST_LINKER_NAME "")
       if(MOLD_LINKER)
           set(FAST_LINKER_FLAG "-fuse-ld=mold")
           set(FAST_LINKER_NAME "mold (${MOLD_LINKER})")
       elseif(LLD_LINKER)
           set(FAST_LINKER_FLAG "-fuse-ld=lld")
           set(FAST_LINKER_NAME "lld (${LLD_LINKER})")
       endif()
       if(FAST_LINKER_FLAG)
           include(CheckLinkerFlag)
           check_linker_flag(CXX "${FAST_LINKER_FLAG}" HAVE_FAST_LINKER)
           if(HAVE_FAST_LINKER)
               add_link_options("${FAST_LINKER_FLAG}")
               message(STATUS "Linker            : ${FAST_LINKER_NAME}")
           endif()
       endif()
   endif()
endif()

# Default to release C++ flags if CMAKE_BUILD_TYPE not set
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING
        "Choose the type of build, options are: None Debug Release RelWithDebInfo
MinSizeRel." FORCE)
endif()
message(STATUS "CMake build type  : ${CMAKE_BUILD_TYPE}")

# Find pkg-config
find_package(PkgConfig REQUIRED)

# Use pkg-config to find RtMidi
pkg_check_modules(RTMIDI REQUIRED rtmidi IMPORTED_TARGET)

# Use pkg-config to find RtAudio
pkg_check_modules(RTAUDIO REQUIRED rtaudio IMPORTED_TARGET)

# Use pkg-config to find JACK
if(ENABLE_JACK_SUPPORT)
    pkg_check_modules(JACK REQUIRED jack IMPORTED_TARGET)
    add_definitions(-DHAVE_JACK)
endif()

# Use pkg-config to find libsndfile
pkg_check_modules(SNDFILE REQUIRED sndfile IMPORTED_TARGET)

# Sadly Ubuntu 24.04 LTS has only Qt 6.4.2
find_package(QT NAMES Qt6 COMPONENTS Core REQUIRED)
find_package(Qt6 6.4 COMPONENTS Core Network Quick Xml LinguistTools Test REQUIRED)
if(QT_VERSION_MAJOR EQUAL 6 AND QT_VERSION_MINOR GREATER_EQUAL 5)
    qt_standard_project_setup(REQUIRES 6.5)
    qt_policy(SET QTP0001 NEW)
    if(QT_KNOWN_POLICY_QTP0004)
        qt_policy(SET QTP0004 NEW)
    endif()
else()
    qt_standard_project_setup(REQUIRES 6.4)
endif()
message(STATUS "Qt version found  : ${QT_VERSION_MAJOR}.${QT_VERSION_MINOR}.${QT_VERSION_PATCH}\n")

add_definitions(-DVERSION="${VERSION}")

# Enable CMake's unit test framework. Before src/, because the plugins there add the tests in their
# own unit_tests/ folders as they are read.
if(BUILD_TESTS)
    enable_testing()
    set(UNIT_TEST_BASE_DIR ${CMAKE_BINARY_DIR}/unit_tests)
    include(${CMAKE_SOURCE_DIR}/cmake/UnitTests.cmake)
endif()

add_subdirectory(src)

if(BUILD_TESTS)
    add_subdirectory(src/unit_tests)
    noteahead_finalize_unit_tests()
endif()

