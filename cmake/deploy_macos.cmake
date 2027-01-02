# Completes the app in the package: adds Qt and the other libraries, then signs it.
# Needs APP, MACDEPLOYQT and LIBRARY_DIR.

# The tool complains about the database drivers whose libraries are missing. They are removed below.
execute_process(COMMAND ${MACDEPLOYQT} ${APP} -verbose=1 -libpath=${LIBRARY_DIR} RESULT_VARIABLE result ERROR_VARIABLE messages)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "macdeployqt failed: ${messages}")
endif()
file(GLOB drivers ${APP}/Contents/PlugIns/sqldrivers/*)
list(FILTER drivers EXCLUDE REGEX "/libqsqlite\\.dylib$")
if(drivers)
  file(REMOVE_RECURSE ${drivers})
endif()

# The folders of this computer are of no use on others, and could hide that something is missing.
file(GLOB program ${APP}/Contents/MacOS/*)
execute_process(COMMAND otool -l ${program} OUTPUT_VARIABLE commands COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "path /[^\n]+ \\(offset" rpaths "${commands}")
foreach(rpath IN LISTS rpaths)
  string(REGEX REPLACE "^path (.+) \\(offset$" "\\1" rpath "${rpath}")
  execute_process(COMMAND install_name_tool -delete_rpath ${rpath} ${program} COMMAND_ERROR_IS_FATAL ANY)
endforeach()

# Without a certificate ("-"). ARM Macs do not start programs without any signature.
execute_process(COMMAND codesign --force --deep --sign - ${APP} COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND codesign --verify --deep --strict ${APP} COMMAND_ERROR_IS_FATAL ANY)
