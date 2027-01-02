# "cpack -G ZIP" in the build folder makes a ZIP file with one folder that has everything next to the programs.
# On Windows and macOS all needed libraries are included. On Linux they come from the package manager.

set(main_target h2x)
if(TARGET h2explorer)
  set(main_target h2explorer)
  if(NOT APPLE)
    install(TARGETS h2explorer RUNTIME DESTINATION .)
  endif()
endif()
install(TARGETS h2x RUNTIME DESTINATION .)
install(DIRECTORY $<TARGET_FILE_DIR:h2x>/files DESTINATION .)
install(FILES README.md LICENSE DESTINATION .)
install(DIRECTORY packaging/licenses DESTINATION .)
install(FILES ${FHEROES2_ROOT}/LICENSE DESTINATION licenses RENAME fheroes2.txt)
install(FILES ${FHEROES2_ROOT}/LICENSE-ART DESTINATION licenses RENAME fheroes2-artwork.txt)
install(FILES ${FHEROES2_SRC}/thirdparty/libsmacker/COPYING DESTINATION licenses RENAME libsmacker.txt)

if(APPLE AND TARGET h2explorer)
  # Not as a target, because then it would forget where the libraries are before they are copied.
  set(app "HoMaM2 Explorer.app")
  install(DIRECTORY $<TARGET_BUNDLE_DIR:h2explorer>/ DESTINATION ${app} USE_SOURCE_PERMISSIONS)
  set(sound_fonts ${FHEROES2_ROOT}/files/soundfonts)
  install(FILES ${sound_fonts}/fheroes2.sf3 DESTINATION ${app}/Contents/Resources/soundfonts)
  install(FILES ${sound_fonts}/GeneralUser-GS-LICENSE.txt DESTINATION licenses RENAME GeneralUser-GS.txt)
  get_target_property(qmake Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(qt_bin ${qmake} DIRECTORY)
  install(CODE "
    set(APP \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${app}\")
    set(MACDEPLOYQT \"${qt_bin}/macdeployqt\")
    set(LIBRARY_DIR \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib\")
    include(\"${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy_macos.cmake\")")
endif()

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
endif()

if(WIN32 OR APPLE)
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
set(architecture x64)
if(APPLE)
  set(system macos)
  if("${CMAKE_OSX_ARCHITECTURES};${CMAKE_SYSTEM_PROCESSOR}" MATCHES "^(arm64;|;arm64)")
    set(architecture arm64)
  endif()
endif()
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_FILE_NAME ${PROJECT_NAME}-${PROJECT_VERSION}-${system}-${architecture})
set(CPACK_STRIP_FILES ON)
include(CPack)
