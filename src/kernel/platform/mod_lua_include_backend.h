#pragma once

// The one include of the Lua C API for mod code; every mod Lua file includes it, ahead of sol2.
// With MSVC the Lua core is C, so its API has C linkage and lua_error is a longjmp that /EHs
// unwinds. Elsewhere the core is compiled as C++ (CMakeLists.txt) so lua_error throws through the
// mod code's C++ frames; its API then has C++ linkage, and sol2 must be told.
#ifdef _MSC_VER
extern "C" {
#include "lauxlib.h"
#include "lua.h"
}
#else
#ifndef SOL_USING_CXX_LUA
#define SOL_USING_CXX_LUA 1
#endif
#include "lauxlib.h"
#include "lua.h"
#endif
