# Builds the fheroes2 submodule as one static library: engine + whole game layer, minus its main().
#
# Upstream's own CMake is not used: it assumes it is the top-level project and only builds the
# game as an executable. See docs/ARCHITECTURE.md for why the whole game layer is linked.

set(FHEROES2_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/external/fheroes2)
set(FHEROES2_SRC ${FHEROES2_ROOT}/src)

if(NOT EXISTS ${FHEROES2_SRC}/engine/agg_file.h)
  message(FATAL_ERROR "The fheroes2 submodule is missing. Run: git submodule update --init")
endif()

# Older distributions (such as Ubuntu 22.04) ship SDL2_mixer without CMake files, only with pkg-config ones.
function(h2_find_sdl_library name pkgconfig_name)
  find_package(${name} CONFIG QUIET)
  if(NOT TARGET ${name}::${name})
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(${name} REQUIRED IMPORTED_TARGET GLOBAL ${pkgconfig_name})
    add_library(${name}::${name} ALIAS PkgConfig::${name})
  endif()
endfunction()

h2_find_sdl_library(SDL2 sdl2)
h2_find_sdl_library(SDL2_mixer SDL2_mixer)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

file(GLOB FHEROES2_ENGINE_SOURCES CONFIGURE_DEPENDS ${FHEROES2_SRC}/engine/*.cpp)
file(GLOB_RECURSE FHEROES2_GAME_SOURCES CONFIGURE_DEPENDS ${FHEROES2_SRC}/fheroes2/*.cpp)
list(REMOVE_ITEM FHEROES2_GAME_SOURCES ${FHEROES2_SRC}/fheroes2/game/fheroes2.cpp)

# libsmacker also ships demo programs, so its source is named explicitly.
add_library(fheroes2 STATIC
  ${FHEROES2_ENGINE_SOURCES}
  ${FHEROES2_GAME_SOURCES}
  ${FHEROES2_SRC}/thirdparty/libsmacker/smacker.c)

# Its assertions end debug builds when it cleans up after a damaged file, although it goes on correctly without them.
set_source_files_properties(${FHEROES2_SRC}/thirdparty/libsmacker/smacker.c PROPERTIES COMPILE_DEFINITIONS NDEBUG)

file(GLOB FHEROES2_GAME_DIRS LIST_DIRECTORIES true ${FHEROES2_SRC}/fheroes2/*)
list(FILTER FHEROES2_GAME_DIRS EXCLUDE REGEX "\\.[a-z]+$")

# These folders hold very generic header names (image.h, system.h, ...).
# Only h2core may link this target, and it must do so PRIVATE.
target_include_directories(fheroes2 SYSTEM PUBLIC
  ${FHEROES2_SRC}/engine
  ${FHEROES2_SRC}/thirdparty/libsmacker
  ${FHEROES2_GAME_DIRS})

target_compile_definitions(fheroes2 PRIVATE
  $<$<BOOL:${WIN32}>:_CRT_SECURE_NO_WARNINGS NOMINMAX>)

# Upstream code: its warnings are not ours to fix.
target_compile_options(fheroes2 PRIVATE
  $<$<C_COMPILER_ID:MSVC>:/w /MP>
  $<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>)

target_link_libraries(fheroes2 PUBLIC
  SDL2::SDL2
  SDL2_mixer::SDL2_mixer
  ZLIB::ZLIB
  Threads::Threads)

# fheroes2 needs its own artwork for some corrected sprites. This puts it, and the maps that come with fheroes2,
# where h2core looks for them, next to a program.
function(h2_deploy_assets target)
  get_target_property(is_bundle ${target} MACOSX_BUNDLE)
  if(APPLE AND is_bundle)
    set(dir $<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources/files)
  else()
    set(dir $<TARGET_FILE_DIR:${target}>/files)
  endif()
  file(GLOB maps ${FHEROES2_ROOT}/maps/*.fh2m)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${dir}/data ${dir}/maps
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FHEROES2_ROOT}/files/data/resurrection.h2d ${dir}/data
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${maps} ${dir}/maps
    VERBATIM)
endfunction()
