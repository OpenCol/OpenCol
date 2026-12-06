/* lua_user.h -- OpenCol's settings for Lua (third_party/lua), read through LUA_USER_H by lua.h
 * when Lua itself is built (CMakeLists.txt), so Lua's files stay as they came.
 *
 * Every Lua state's string hashes start from one seed, not from the time and the addresses Lua
 * mixes in by default: a table keyed by strings is walked by pairs() in the same order in every
 * run, so a script given the same seed does the same (docs/scripting.md). The seed was only a
 * defence against hash flooding, which a script that runs alone cannot use against anyone. */
#ifndef OPENCOL_LUA_USER_H
#define OPENCOL_LUA_USER_H
#define luai_makeseed(L) 0u
#endif
