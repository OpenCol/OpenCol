# third_party

Code by others that OpenCol builds into the game, unmodified except as noted.

- `libx86emu/`: libx86emu 3.5 (https://github.com/wfeldt/libx86emu), an x86 real-mode CPU
  emulator; X11-style license in `libx86emu/LICENSE`. It runs the original's sound driver
  (`src/platform/soundcard.cpp`). Changed: `mem.c` does no host port i/o off Linux (the
  handler OpenCol installs serves every port).
- `ymfm/`: ymfm (https://github.com/aaronsgiles/ymfm), Yamaha FM sound chip emulators; the
  OPL files only. BSD 3-Clause license in `ymfm/LICENSE`. It is the AdLib's OPL2 chip.
- `lua/`: Lua 5.4.9 (https://www.lua.org, `lua-5.4.9.tar.gz`, SHA-256
  2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6), the files of its `src/`;
  MIT license in `lua/LICENSE` (the notice at the end of `lua.h`, copied). It runs the scripts
  OpenCol sandboxes (`src/port/script.cpp`, docs/scripting.md). Unchanged; built (CMakeLists.txt)
  without `lua.c`, `luac.c`, `linit.c` and the libraries a script must not have (io, os, debug,
  package, coroutine), and with `cmake/lua_user.h`, OpenCol's settings, through Lua's own
  `LUA_USER_H`.
