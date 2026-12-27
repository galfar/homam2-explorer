# Runs at every build: cmake -DOUTPUT=build_date.h -P build_date.cmake
# The file only changes when the date does, so there is nothing to compile again on the same day.
string(TIMESTAMP date "%Y-%m-%d")
file(CONFIGURE OUTPUT ${OUTPUT} CONTENT "#pragma once\n\n#define H2_BUILD_DATE \"@date@\"\n" @ONLY)
