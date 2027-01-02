add_executable(test_core test_core.cpp)
target_link_libraries(test_core PRIVATE h2core h2export h2_warnings)
add_test(NAME core COMMAND test_core)

# Needs an installed game. Skipped unless the HOMM2_DIR environment variable is set.
add_executable(test_game_data test_game_data.cpp)
target_link_libraries(test_game_data PRIVATE h2core h2_warnings)
h2_deploy_assets(test_game_data)
add_test(NAME game_data COMMAND test_game_data)
set_tests_properties(game_data PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_assets test_assets.cpp)
target_link_libraries(test_assets PRIVATE h2core h2_warnings)
# All tests use the same files next to the programs, and two targets must not copy them at the same time.
add_dependencies(test_assets test_game_data)
add_test(NAME assets COMMAND test_assets)
set_tests_properties(assets PROPERTIES SKIP_RETURN_CODE 77)

# In a folder of its own, because it checks what happens without the file resurrection.h2d.
add_executable(test_missing_artwork test_missing_artwork.cpp)
target_link_libraries(test_missing_artwork PRIVATE h2core h2_warnings)
set_target_properties(test_missing_artwork PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/missing_artwork)
add_test(NAME missing_artwork COMMAND test_missing_artwork)
set_tests_properties(missing_artwork PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_maps test_maps.cpp)
target_link_libraries(test_maps PRIVATE h2core h2export h2_warnings)
target_compile_definitions(test_maps PRIVATE MAPS_DIR="${CMAKE_SOURCE_DIR}/external/fheroes2/maps")
add_dependencies(test_maps test_game_data)
add_test(NAME maps COMMAND test_maps)
# As if fheroes2 was installed there.
set_tests_properties(maps PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "FHEROES2_DATA=${CMAKE_SOURCE_DIR}/external/fheroes2")

# Looks inside of h2export.
add_executable(test_export test_export.cpp)
target_include_directories(test_export PRIVATE ${CMAKE_SOURCE_DIR}/src/export)
target_link_libraries(test_export PRIVATE h2core h2export h2_warnings)
add_dependencies(test_export test_game_data)
add_test(NAME export COMMAND test_export)
set_tests_properties(export PROPERTIES SKIP_RETURN_CODE 77)

add_executable(test_media test_media.cpp)
target_link_libraries(test_media PRIVATE h2core h2export h2_warnings)
add_dependencies(test_media test_game_data)
add_test(NAME media COMMAND test_media)
set_tests_properties(media PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)

add_test(NAME cli_unit COMMAND h2x unit phoenix)
set_tests_properties(cli_unit PROPERTIES PASS_REGULAR_EXPRESSION "Phoenix \\(sorceress, level 6\\)")
add_test(NAME cli_unknown_unit COMMAND h2x unit nonsense)
set_tests_properties(cli_unknown_unit PROPERTIES WILL_FAIL TRUE)

# Drives the main window without showing it. Saves pictures of it to test_app_images in the build folder.
if(TARGET h2app)
  add_executable(test_app test_app.cpp)
  target_link_libraries(test_app PRIVATE h2app h2_warnings)
  if(APPLE AND VCPKG_INSTALLED_DIR)
    # FluidSynth is a separate library there, and only the app gets a copy of it.
    set_target_properties(test_app PROPERTIES BUILD_RPATH "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
  endif()
  target_compile_definitions(test_app PRIVATE FHEROES2_DIR="${CMAKE_SOURCE_DIR}/external/fheroes2")
  h2_deploy_qt(test_app)
  add_dependencies(test_app test_game_data)
  add_test(NAME app COMMAND test_app)
  # The time limit matters if an unexpected message box waits for a click.
  set_tests_properties(app PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
  # Test machines may have neither a sound card nor, except on Windows, a display.
  set(app_environment SDL_AUDIODRIVER=dummy)
  if(NOT WIN32)
    list(APPEND app_environment QT_QPA_PLATFORM=offscreen)
  endif()
  set_tests_properties(app PROPERTIES ENVIRONMENT "${app_environment}")
endif()
