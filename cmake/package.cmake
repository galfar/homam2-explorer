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
install(DIRECTORY packaging/licenses DESTINATION .)
install(FILES ${FHEROES2_ROOT}/LICENSE DESTINATION licenses RENAME fheroes2.txt)
install(FILES ${FHEROES2_ROOT}/LICENSE-ART DESTINATION licenses RENAME fheroes2-artwork.txt)
install(FILES ${FHEROES2_SRC}/thirdparty/libsmacker/COPYING DESTINATION licenses RENAME libsmacker.txt)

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

  # Qt lists what it contains in these files, but not all versions have them.
  if(TARGET h2explorer)
    get_target_property(qmake Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(qt_dir ${qmake} DIRECTORY)
    get_filename_component(qt_dir ${qt_dir} DIRECTORY)
    install(FILES ${qt_dir}/sbom/qtbase-${Qt6_VERSION}.spdx ${qt_dir}/sbom/qtsvg-${Qt6_VERSION}.spdx DESTINATION licenses OPTIONAL)
  endif()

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
set(CPACK_PACKAGE_FILE_NAME ${PROJECT_NAME}-${PROJECT_VERSION}-${system}-x64)
set(CPACK_STRIP_FILES ON)
include(CPack)
