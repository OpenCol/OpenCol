# OpenCol: the port of Colonization for DOS (src/), built as a library the tests load and,
# later, the game itself.
cmake_minimum_required(VERSION 3.16)
project(OpenCol C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# The game's C as Microsoft C compiled it: char is signed, memory is read through every type,
# signed arithmetic wraps.
# Every local starts at zero, as in the tests' original (its frames are zeroed): a local read
# before it is written (plan_move's) reads the same in both.
add_compile_options(-fsigned-char -fno-strict-aliasing -fwrapv -ftrivial-auto-var-init=zero)
# GCC shortens a loop to the bounds an array is declared with. The 1994 code reads past an
# array by design, into the next field of its memory (g_mem is the original's): the loop must
# run as written.
add_compile_options($<$<COMPILE_LANG_AND_ID:CXX,GNU>:-fno-aggressive-loop-optimizations>
                    $<$<COMPILE_LANG_AND_ID:C,GNU>:-fno-aggressive-loop-optimizations>)

# The port's code (src/game, src/port, src/platform, src/main, src/features) builds without
# warnings under -Wall -Wextra. In src/game two stay off: its functions keep the original's parameters, used
# or not (the tests call them by name, code_ptr stores them), and its char is signed by design,
# an index the original's (-fsigned-char). src/mapedit and third_party are other projects' code,
# built as they are, with no warnings.
option(OPENCOL_WERROR "warnings are errors" OFF)
set(PORT_WARNINGS -Wall -Wextra)
if(OPENCOL_WERROR)
  # GCC's maybe-uninitialized is a guess that changes with the version and the target (GCC 13 on
  # x86-64 reports a parameter): every local starts at zero (-ftrivial-auto-var-init), so it
  # stays a warning, not an error
  list(APPEND PORT_WARNINGS -Werror $<$<CXX_COMPILER_ID:GNU>:-Wno-error=maybe-uninitialized>)
endif()

# A sanitized build (tools/soak.py): AddressSanitizer on the port's own memory -- the native tables'
# rows, the native regions, the indexes. The original's memory is one
# array (g_mem), and the 1994 code's reads past its arrays stay inside it, where ASan does not
# look. With UndefinedBehaviorSanitizer's checks the 1994 code keeps to.
option(OPENCOL_SANITIZE "AddressSanitizer and UndefinedBehaviorSanitizer (tools/soak.py)" OFF)
if(OPENCOL_SANITIZE)
  # Not alignment: the original's records are packed (2 or 1), their fields where 1994 put them.
  # Not bounds: the 1994 code reads past its arrays into the next global, by design, inside g_mem.
  set(SANITIZE -fsanitize=address,undefined -fno-sanitize=alignment,bounds -fno-omit-frame-pointer)
  add_compile_options(${SANITIZE})
  add_link_options(${SANITIZE})
endif()

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
file(GLOB PORT_SOURCES CONFIGURE_DEPENDS src/port/*.cpp src/platform/*.cpp)
# the features written on src/port/api.h alone (CONTRIBUTING.md, "Writing a feature";
# tools/api_check.py), built with the port
file(GLOB FEATURE_SOURCES CONFIGURE_DEPENDS src/features/*.cpp)
list(APPEND PORT_SOURCES ${FEATURE_SOURCES})
# the backends (src/platform/backend.h): one per program
list(FILTER PORT_SOURCES EXCLUDE REGEX "/src/platform/(headless|sdl)\\.cpp$")

# third_party/: the CPU that runs the original's sound driver, and the AdLib's OPL2 chip
file(GLOB THIRD_PARTY_SOURCES CONFIGURE_DEPENDS third_party/libx86emu/*.c third_party/ymfm/*.cpp)
add_library(thirdparty OBJECT ${THIRD_PARTY_SOURCES})
target_include_directories(thirdparty PUBLIC third_party/libx86emu/include third_party/ymfm)
target_compile_options(thirdparty PRIVATE -w)

# third_party/lua: Lua 5.4, unmodified, for the scripts OpenCol runs in a sandbox (src/port/script.cpp,
# docs/scripting.md), built as C, a static library. Only the core and the five libraries a script
# gets (base, string, table, math, utf8): io, os, debug, package and coroutine, linit's
# luaL_openlibs and the lua and luac programs are not built, so nothing can open them.
# cmake/lua_user.h: every string hash starts from one seed, so pairs() walks the same in every run.
set(LUA_SOURCES lapi.c lcode.c lctype.c ldebug.c ldo.c ldump.c lfunc.c lgc.c llex.c lmem.c lobject.c
    lopcodes.c lparser.c lstate.c lstring.c ltable.c ltm.c lundump.c lvm.c lzio.c lauxlib.c
    lbaselib.c lstrlib.c ltablib.c lmathlib.c lutf8lib.c)
list(TRANSFORM LUA_SOURCES PREPEND ${CMAKE_SOURCE_DIR}/third_party/lua/)
add_library(lua STATIC ${LUA_SOURCES})
set_target_properties(lua PROPERTIES LINKER_LANGUAGE C)
target_compile_definitions(lua PRIVATE LUA_USER_H="lua_user.h")
target_include_directories(lua PRIVATE ${CMAKE_SOURCE_DIR}/cmake)
target_compile_options(lua PRIVATE -w)

# OpenCol's own files, built in: its text (src/port/text/: the English catalogue opencol.pot, the
# translations LANG.po, the dialogs' layout OPENCOL.TXT; docs/text.md) and its pictures
# (src/port/cursors/: the action cursors, action_cursor.cpp). Every file's bytes in a source of
# the build's own, a table src/port/i18n.cpp and action_cursor.cpp read by name
file(GLOB OPENCOL_TEXT_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/port/text/*
     ${CMAKE_SOURCE_DIR}/src/port/cursors/*.png)
list(SORT OPENCOL_TEXT_FILES)
set(OPENCOL_TEXT_DATA "")
set(OPENCOL_TEXT_TABLE "")
set(OPENCOL_TEXT_N 0)
foreach(f ${OPENCOL_TEXT_FILES})
  get_filename_component(name ${f} NAME)
  if(name MATCHES "^\\.")
    continue()
  endif()
  file(READ ${f} hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
  string(APPEND OPENCOL_TEXT_DATA "static const unsigned char f${OPENCOL_TEXT_N}[] = {${bytes} 0};\n")
  string(APPEND OPENCOL_TEXT_TABLE "    {\"${name}\", f${OPENCOL_TEXT_N}, sizeof f${OPENCOL_TEXT_N} - 1},\n")
  math(EXPR OPENCOL_TEXT_N "${OPENCOL_TEXT_N} + 1")
endforeach()
configure_file(cmake/opencol_text.cpp.in ${CMAKE_BINARY_DIR}/opencol_text.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${OPENCOL_TEXT_FILES}) # (an edit: built again)

add_library(game OBJECT ${GAME_SOURCES} ${PORT_SOURCES} ${CMAKE_BINARY_DIR}/opencol_text.cpp)
target_include_directories(game PUBLIC src/include src/port src/game)
# third_party's headers, which the sound card includes, are its code: no warnings from them
target_include_directories(game SYSTEM PUBLIC third_party/libx86emu/include third_party/ymfm)
target_compile_options(game PRIVATE ${PORT_WARNINGS})
set_source_files_properties(${GAME_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-char-subscripts")
# Lua's headers for src/port/script.cpp alone: the only file that includes them
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/port/script.cpp PROPERTIES
                            INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/third_party/lua)

# OpenCol's version, which the main menu shows (src/port/opencol_version.cpp): OPENCOL_VERSION
# when given (the releases, tools/release.sh), else `git describe`, asked again at every build
set(OPENCOL_VERSION "" CACHE STRING "OpenCol's version (empty: git describe)")
set(VERSION_HEADER ${CMAKE_BINARY_DIR}/generated/opencol_version.h)
add_custom_target(opencol-version
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DOUT=${VERSION_HEADER}
          -DVERSION=${OPENCOL_VERSION} -P ${CMAKE_SOURCE_DIR}/cmake/version.cmake
  BYPRODUCTS ${VERSION_HEADER} VERBATIM)
add_dependencies(game opencol-version)
target_include_directories(game PRIVATE ${CMAKE_BINARY_DIR}/generated)

add_library(headless OBJECT src/platform/headless.cpp)
target_include_directories(headless PUBLIC src/include src/port src/game)
target_compile_options(headless PRIVATE ${PORT_WARNINGS})

# tests/unit and tests/lockstep load the port as a shared library
add_library(port SHARED $<TARGET_OBJECTS:game> $<TARGET_OBJECTS:thirdparty> $<TARGET_OBJECTS:headless>)
target_include_directories(port PUBLIC src/include src/port src/game)
# dladdr (src/port/mem.cpp) is libdl's before glibc 2.34; ${CMAKE_DL_LIBS} is empty elsewhere
target_link_libraries(port PRIVATE lua ${CMAKE_DL_LIBS})

# opencol-headless: the tests' program (no window, no sound, the tests' clock)
add_executable(opencol-headless src/main/main.cpp $<TARGET_OBJECTS:game> $<TARGET_OBJECTS:thirdparty>
               $<TARGET_OBJECTS:headless>)
target_include_directories(opencol-headless PRIVATE src/include src/port src/game)
target_compile_options(opencol-headless PRIVATE ${PORT_WARNINGS})
target_link_libraries(opencol-headless PRIVATE lua ${CMAKE_DL_LIBS})

# opencol: the game, in a window, with sound (SDL3), when SDL3 is installed (its CMake package;
# -DSDL3_DIR=... names one, as the releases do)
find_package(SDL3 CONFIG QUIET)
# OPENCOL_STATIC_SDL (the releases, tools/release.sh): SDL3's static library, linked into
# opencol, so the program is one file
option(OPENCOL_STATIC_SDL "link SDL3's static library into opencol" OFF)
set(SDL_FOUND FALSE)
if(OPENCOL_STATIC_SDL AND TARGET SDL3::SDL3-static)
  set(SDL_FOUND TRUE)
  set(SDL_TARGET SDL3::SDL3-static)
elseif(OPENCOL_STATIC_SDL)
  message(FATAL_ERROR "OPENCOL_STATIC_SDL: no SDL3::SDL3-static (SDL3_DIR: ${SDL3_DIR})")
elseif(TARGET SDL3::SDL3)
  set(SDL_FOUND TRUE)
  set(SDL_TARGET SDL3::SDL3)
endif()
# The map editor (src/mapedit: OpenCol/mapedit's code, copied, ORIGIN.md), built into opencol:
# its C as it is, its globals prefixed (src/mapedit/embed.h, prefix.h), its host on opencol's
# window (src/mapedit/host.cpp). `--target mapedit-prefix` makes prefix.h again when its code changes.
set(MAPEDIT_DIR ${CMAKE_SOURCE_DIR}/src/mapedit)
if(SDL_FOUND)
  file(GLOB MAPEDIT_SOURCES CONFIGURE_DEPENDS ${MAPEDIT_DIR}/core/*.c ${MAPEDIT_DIR}/editor/*.c
       ${MAPEDIT_DIR}/ui/*.c ${MAPEDIT_DIR}/sys/*.c)
  list(APPEND MAPEDIT_SOURCES ${MAPEDIT_DIR}/port/msc_runtime.c ${MAPEDIT_DIR}/port/png.c
       ${MAPEDIT_DIR}/port/mpx_files.c)
  set(MAPEDIT_INCLUDES ${MAPEDIT_DIR} ${MAPEDIT_DIR}/port ${MAPEDIT_DIR}/include ${MAPEDIT_DIR}/platform)
  add_library(mapedit OBJECT ${MAPEDIT_SOURCES} ${MAPEDIT_DIR}/host.cpp
              ${MAPEDIT_DIR}/run.cpp)
  target_include_directories(mapedit PRIVATE ${MAPEDIT_INCLUDES} src/platform)
  target_link_libraries(mapedit PRIVATE ${SDL_TARGET})
  target_compile_options(mapedit PRIVATE -w
    $<$<COMPILE_LANGUAGE:C>:-include ${MAPEDIT_DIR}/embed.h>)
  # the same code without the prefix, for tools/mapedit_prefix.py only
  add_library(mapedit_scan OBJECT EXCLUDE_FROM_ALL ${MAPEDIT_SOURCES})
  target_include_directories(mapedit_scan PRIVATE ${MAPEDIT_INCLUDES})
  target_link_libraries(mapedit_scan PRIVATE ${SDL_TARGET})
  target_compile_options(mapedit_scan PRIVATE -w)
  find_package(Python3 COMPONENTS Interpreter)
  add_custom_target(mapedit-prefix
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/mapedit_prefix.py $<TARGET_OBJECTS:mapedit_scan>
            > ${MAPEDIT_DIR}/prefix.h
    DEPENDS mapedit_scan COMMAND_EXPAND_LISTS VERBATIM)
  set(MAPEDIT_OBJECTS $<TARGET_OBJECTS:mapedit>)
  # tests/editor load the editor's code and the game's in one library, a test window in place of
  # the player's (src/mapedit/test_window.cpp): the editor's functions beside the game's
  add_library(mapedit_test SHARED $<TARGET_OBJECTS:game> $<TARGET_OBJECTS:thirdparty>
              $<TARGET_OBJECTS:headless> $<TARGET_OBJECTS:mapedit> ${MAPEDIT_DIR}/test_window.cpp)
  target_include_directories(mapedit_test PRIVATE src/platform)
  target_link_libraries(mapedit_test PRIVATE lua ${SDL_TARGET} ${CMAKE_DL_LIBS})
else()
  set(MAPEDIT_OBJECTS)
endif()

if(SDL_FOUND)
  add_executable(opencol src/main/main.cpp src/platform/sdl.cpp $<TARGET_OBJECTS:game> $<TARGET_OBJECTS:thirdparty>
                 ${MAPEDIT_OBJECTS})
  if(MAPEDIT_OBJECTS)
    target_compile_definitions(opencol PRIVATE OPENCOL_MAPEDIT)
  endif()
  target_compile_definitions(opencol PRIVATE OPENCOL_SDL)
  target_include_directories(opencol PRIVATE src/include src/port src/game)
  target_compile_options(opencol PRIVATE ${PORT_WARNINGS})
  target_link_libraries(opencol PRIVATE lua ${SDL_TARGET} ${CMAKE_DL_LIBS})
  if(WIN32)
    # a window program (no console), its C and C++ runtimes inside it (llvm-mingw's clang: -static
    # links its libc++, libunwind and winpthreads; GCC's own runtimes need their own switches)
    target_link_options(opencol PRIVATE -mwindows -static
                        $<$<CXX_COMPILER_ID:GNU>:-static-libgcc -static-libstdc++>)
  elseif(OPENCOL_STATIC_SDL AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # the Linux release: its C++ runtime inside it, the system's C library (glibc) outside
    target_link_options(opencol PRIVATE -static-libgcc -static-libstdc++)
  endif()
else()
  message(STATUS "SDL3 not found (its CMake package): opencol, the game, is not built")
endif()
