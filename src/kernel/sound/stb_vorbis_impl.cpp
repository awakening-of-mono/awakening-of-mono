// stb_vorbis (public domain / MIT, nothings/stb, fetched by CMakeLists.txt at a pinned commit): the Ogg Vorbis decoder
// behind mods' sound.play (mod_sound_backend.h). Its own translation unit, so its macros stay out of the game's.
#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "stb_vorbis.c"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
