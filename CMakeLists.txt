cmake_minimum_required(VERSION 3.24)

# For the macOS package. Libraries from Homebrew only work on the version they are made for.
if(VCPKG_TARGET_TRIPLET MATCHES "-osx-app$")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "The oldest macOS that the programs run on")
endif()

project(homam2-explorer VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(cmake/fheroes2.cmake)
include(cmake/version_resource.cmake)

# Warnings for our own code only.
add_library(h2_warnings INTERFACE)
target_compile_options(h2_warnings INTERFACE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /utf-8>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wshadow>)

# std::getenv is standard C++, MSVC's advice to avoid it does not apply.
target_compile_definitions(h2_warnings INTERFACE $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)

add_subdirectory(src/core)
add_subdirectory(src/export)
add_subdirectory(src/cli)

# The GUI needs Qt 6. AUTO builds it if Qt is found, ON makes Qt mandatory.
set(H2_BUILD_GUI AUTO CACHE STRING "Build the Qt GUI: AUTO, ON or OFF")
set_property(CACHE H2_BUILD_GUI PROPERTY STRINGS AUTO ON OFF)
if(H2_BUILD_GUI STREQUAL "AUTO")
  find_package(Qt6 COMPONENTS Widgets Sql QUIET)
elseif(H2_BUILD_GUI)
  find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)
endif()
if(H2_BUILD_GUI AND Qt6Widgets_FOUND AND Qt6Sql_FOUND)
  add_subdirectory(src/app)
elseif(H2_BUILD_GUI)
  message(STATUS "Qt 6 not found, the GUI will not be built. Set CMAKE_PREFIX_PATH to the Qt folder to build it.")
endif()

include(cmake/package.cmake)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
