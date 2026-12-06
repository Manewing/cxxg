cmake_minimum_required(VERSION 3.20)
project(cxxg)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
include(cmake/AddCxxgTest.cmake)
include(cmake/AddCxxgUnitTest.cmake)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CXXG_WERROR "Treat compiler warnings as errors" OFF)

# Build with debug information and without optimization if nothing else is
# requested
get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT IS_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(WIN32)
  # Make sure runtime libraries are included in the install for Windows
  include(InstallRequiredSystemLibraries)
else()
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
  if(CXXG_WERROR)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror")
  endif()
endif()

option(CXXG_CCACHE "Compile through ccache if it is installed" ON)
if(CXXG_CCACHE AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
  find_program(CCACHE_PROGRAM ccache)
  if(CCACHE_PROGRAM)
    # Ignored by the Visual Studio generators, use Ninja there
    message(STATUS "Compiling through ccache: ${CCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
  endif()
endif()

option(CXXG_COVERAGE"Instrument the build for coverage reports (Clang only)" OFF)
if(CXXG_COVERAGE)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "CXXG_COVERAGE needs Clang, not ${CMAKE_CXX_COMPILER_ID}")
  endif()
  # Source-based coverage, read with llvm-profdata and llvm-cov, see
  # tools/coverage.py
  add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
  add_link_options(-fprofile-instr-generate)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT PYTHON_EXECUTABLE)
  find_package(Python3 COMPONENTS Interpreter)
  set(PYTHON_EXECUTABLE ${Python3_EXECUTABLE})
endif()
message(STATUS "Python executable: ${PYTHON_EXECUTABLE}")

add_subdirectory(third-party)

option(BUILD_TESTS "If to build unit tests (need google-test)" OFF)
if (BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(games)
add_subdirectory(lib)

if (BUILD_TESTS)
  add_subdirectory(test)
endif()