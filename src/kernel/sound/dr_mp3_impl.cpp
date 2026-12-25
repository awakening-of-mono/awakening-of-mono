// dr_mp3 (public domain / MIT-0, mackron/dr_libs, fetched by CMakeLists.txt at a pinned commit): the MP3 decoder
// behind mods' music files (mod_music_encode_backend.h). Its own translation unit, so its macros stay out of the game's.
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "dr_mp3.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
