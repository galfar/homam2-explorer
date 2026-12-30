add_executable(h2x main.cpp)
target_link_libraries(h2x PRIVATE h2core h2export h2_warnings)
h2_add_version_resource(h2x "HoMaM2 Explorer, command line program")
h2_deploy_assets(h2x)
