set(CMAKE_AUTOMOC ON)

# The CMake files of SDL2_mixer may have found it already, and those of FluidSynth fail then.
if(NOT TARGET FluidSynth::libfluidsynth)
  find_package(FluidSynth CONFIG QUIET)
endif()
# Older distributions have it without CMake files.
if(NOT TARGET FluidSynth::libfluidsynth)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FluidSynth REQUIRED IMPORTED_TARGET GLOBAL fluidsynth)
  add_library(FluidSynth::libfluidsynth ALIAS PkgConfig::FluidSynth)
endif()

# A library, so that tests can use the widgets too.
add_library(h2app STATIC
  about_dialog.cpp
  about_dialog.h
  asset_browser.cpp
  asset_browser.h
  asset_view.cpp
  asset_view.h
  browser.cpp
  browser.h
  elided_label.cpp
  elided_label.h
  export_dialog.cpp
  export_dialog.h
  export_names.cpp
  export_names.h
  file_cache.cpp
  file_cache.h
  gallery.cpp
  gallery.h
  image_browser.cpp
  image_browser.h
  image_store.cpp
  image_store.h
  image_view.cpp
  image_view.h
  log_file.cpp
  log_file.h
  logger.h
  main_window.cpp
  main_window.h
  map_browser.cpp
  map_browser.h
  map_view.cpp
  map_view.h
  media_browser.cpp
  media_browser.h
  media_picture.cpp
  media_picture.h
  media_view.cpp
  media_view.h
  midi_player.cpp
  midi_player.h
  music_player.cpp
  music_player.h
  options.cpp
  options.h
  options_dialog.cpp
  options_dialog.h
  problem_log.cpp
  problem_log.h
  property_form.cpp
  property_form.h
  sound_player.cpp
  sound_player.h
  timing.cpp
  timing.h
  tree_filter.cpp
  tree_filter.h
  unit_browser.cpp
  unit_browser.h
  unit_view.cpp
  unit_view.h
  volume.h
  zoom_slider.cpp
  zoom_slider.h)

target_include_directories(h2app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(h2app PUBLIC h2core h2export Qt6::Widgets PRIVATE Qt6::Sql FluidSynth::libfluidsynth SDL2::SDL2 SDL2_mixer::SDL2_mixer h2_warnings)

# __DATE__ would be the day on which the file that uses it was last compiled.
set(build_date_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_target(h2_build_date
  COMMAND ${CMAKE_COMMAND} -DOUTPUT=${build_date_dir}/build_date.h -P ${CMAKE_SOURCE_DIR}/cmake/build_date.cmake
  BYPRODUCTS ${build_date_dir}/build_date.h
  VERBATIM)
add_dependencies(h2app h2_build_date)
target_include_directories(h2app PRIVATE ${build_date_dir})

add_executable(h2explorer WIN32 MACOSX_BUNDLE main.cpp)
target_link_libraries(h2explorer PRIVATE h2app h2_warnings)
target_compile_definitions(h2explorer PRIVATE H2_VERSION="${PROJECT_VERSION}")
h2_add_version_resource(h2explorer "HoMaM2 Explorer")
if(APPLE)
  target_sources(h2explorer PRIVATE icon.icns)
  set_source_files_properties(icon.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(h2explorer PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_NAME "HoMaM2 Explorer"
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.galfar.homam2-explorer
    MACOSX_BUNDLE_ICON_FILE icon.icns
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
endif()
qt_add_resources(h2explorer icon PREFIX "/" FILES icon.png)

# Copies the Qt DLLs and plugins next to a program so that it starts without Qt in PATH.
function(h2_deploy_qt target)
  if(WIN32)
    get_target_property(qmake Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(qt_bin ${qmake} DIRECTORY)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${qt_bin}/windeployqt.exe --verbose 0 --no-translations --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw $<TARGET_FILE:${target}>
      VERBATIM)
  endif()
endfunction()

h2_deploy_qt(h2explorer)
h2_deploy_assets(h2explorer)
