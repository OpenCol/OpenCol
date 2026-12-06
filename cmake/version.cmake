# cmake -DSOURCE_DIR=... -DOUT=... [-DVERSION=...] -P cmake/version.cmake
#
# Writes OUT, the header of OpenCol's version (src/port/opencol_version.cpp): VERSION when
# given (the releases, tools/release.sh), else `git describe` of SOURCE_DIR ("0.5.1-57-g8332b94"
# between releases, "-dirty" with changes not committed), else "unknown". A leading "v" is
# dropped. OUT is written only when the version changed, so only opencol_version.cpp recompiles.
if(NOT VERSION)
  execute_process(COMMAND git describe --tags --always --dirty WORKING_DIRECTORY ${SOURCE_DIR}
                  OUTPUT_VARIABLE VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET
                  RESULT_VARIABLE rv)
  if(NOT rv EQUAL 0 OR NOT VERSION)
    set(VERSION unknown)
  endif()
endif()
string(REGEX REPLACE "^v" "" VERSION "${VERSION}")
set(text "#define OPENCOL_VERSION \"${VERSION}\"\n")
set(old "")
if(EXISTS ${OUT})
  file(READ ${OUT} old)
endif()
if(NOT old STREQUAL text)
  file(WRITE ${OUT} "${text}")
endif()
