add_executable(h2x main.cpp)
target_link_libraries(h2x PRIVATE h2core h2export h2_warnings)
h2_deploy_assets(h2x)
