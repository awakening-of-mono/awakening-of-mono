#pragma once

#include <SDL_syswm.h>

// Off Windows SDL_syswm.h pulls in Xlib, whose object-like macros collide with enumerators and
// members across the tree (ModType::None, Kind::Bool, enum class Status). The platform-data code
// needs only Xlib's types.
#ifndef _WIN32
#undef None
#undef Bool
#undef Status
#undef True
#undef False
#undef Always
#undef Success
#endif
