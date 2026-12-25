cmake_minimum_required(VERSION 3.24)

project(homam2-explorer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(cmake/fheroes2.cmake)

# Warnings for our own code only.
add_library(h2_warnings INTERFACE)
target_compile_options(h2_warnings INTERFACE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /utf-8>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wshadow>)

# std::getenv is standard C++, MSVC's advice to avoid it does not apply.
target_compile_definitions(h2_warnings INTERFACE $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)

add_subdirectory(src/core)
add_subdirectory(src/cli)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
