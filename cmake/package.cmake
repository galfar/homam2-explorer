# "cpack -G ZIP" in the build folder makes a ZIP file with one folder that has everything next to the programs.
# On Windows all needed libraries are included. On Linux they come from the package manager.

set(main_target h2x)
if(TARGET h2explorer)
  set(main_target h2explorer)
  install(TARGETS h2explorer RUNTIME DESTINATION . BUNDLE DESTINATION .)
endif()
install(TARGETS h2x RUNTIME DESTINATION .)
install(DIRECTORY $<TARGET_FILE_DIR:h2x>/files DESTINATION .)
install(FILES README.md LICENSE DESTINATION .)

if(WIN32)
  # The build has already put the libraries and Qt plugins next to the program. The DirectX compiler is only for 3D.
  # Of the database drivers only the one for SQLite is used.
  install(DIRECTORY $<TARGET_FILE_DIR:${main_target}>/ DESTINATION .
    FILES_MATCHING PATTERN "*.dll"
    PATTERN "files" EXCLUDE
    REGEX "/qsql(ibase|mimer|oci|odbc|psql)\\.dll$" EXCLUDE
    PATTERN "dxcompiler.dll" EXCLUDE
    PATTERN "dxil.dll" EXCLUDE)

  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
  include(InstallRequiredSystemLibraries)

  # Their licenses ask for a copy of the text.
  file(GLOB licenses "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
  foreach(license IN LISTS licenses)
    get_filename_component(library ${license} DIRECTORY)
    get_filename_component(library ${library} NAME)
    if(NOT library MATCHES "^vcpkg-")
      install(FILES ${license} DESTINATION licenses RENAME ${library}.txt)
    endif()
  endforeach()
endif()

string(TOLOWER "${CMAKE_SYSTEM_NAME}" system)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_FILE_NAME ${PROJECT_NAME}-${system}-x64)
set(CPACK_STRIP_FILES ON)
include(CPack)
