cmake_minimum_required(VERSION 3.25)

project(pricing_risk_engine
  VERSION 1.0.0
  DESCRIPTION "C++20 derivatives pricing and risk engine"
  LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  endif()
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(PRE_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(PRE_BUILD_EXAMPLES "Build the example programs" ${PROJECT_IS_TOP_LEVEL})
option(PRE_BUILD_BENCH "Build the micro-benchmarks" OFF)
option(PRE_BUILD_PYTHON "Build the Python module" OFF)
option(PRE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(PRE_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(Sanitizers)
include(FetchContent)

add_subdirectory(src)

if(PRE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(PRE_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
if(PRE_BUILD_BENCH)
  add_subdirectory(bench)
endif()
if(PRE_BUILD_PYTHON)
  add_subdirectory(python)
endif()
