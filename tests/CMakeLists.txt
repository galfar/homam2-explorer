add_executable(test_core test_core.cpp)
target_link_libraries(test_core PRIVATE h2core h2export h2_warnings)
add_test(NAME core COMMAND test_core)

# Needs an installed game. Skipped unless the HOMM2_DIR environment variable is set.
add_executable(test_game_data test_game_data.cpp)
target_link_libraries(test_game_data PRIVATE h2core h2_warnings)
add_test(NAME game_data COMMAND test_game_data)
set_tests_properties(game_data PROPERTIES SKIP_RETURN_CODE 77)

add_test(NAME cli_unit COMMAND h2x unit phoenix)
set_tests_properties(cli_unit PROPERTIES PASS_REGULAR_EXPRESSION "Phoenix \\(sorceress, level 6\\)")
add_test(NAME cli_unknown_unit COMMAND h2x unit nonsense)
set_tests_properties(cli_unknown_unit PROPERTIES WILL_FAIL TRUE)

# Drives the main window without showing it. Saves pictures of it to test_app_images in the build folder.
if(TARGET h2app)
  add_executable(test_app test_app.cpp)
  target_link_libraries(test_app PRIVATE h2app h2_warnings)
  h2_deploy_qt(test_app)
  add_test(NAME app COMMAND test_app)
  set_tests_properties(app PROPERTIES SKIP_RETURN_CODE 77)
  if(NOT WIN32)
    set_tests_properties(app PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
  endif()
endif()
