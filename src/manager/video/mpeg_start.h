#pragma once
#include "../manager_cells_scalar.h"

namespace manager {

// Forward declaration -- the body is in audio/pcm_output_clear.h, which this TU sees later.
inline void setMovieSkip(int32_t value);

inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);

// Exact port of mpegStart (RETAIL MANAGER 0x402F1D08)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E49E8 -- a1, the audio stream, is stored in mpegPlayStrNumber
// UPGRADED: mods -- mpegStart is hookable
inline void mpegStart(int32_t movieId, int32_t audioStream) {
    AOM_MOD_HOOK(mpegStart, movieId, audioStream);
    ::mpegMovieId() = movieId;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::mpegPlayStrNumber)) = audioStream;
    ::mpegPlayState() = 0;
    setMovieSkip(0);
    createScriptObj(::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::moviePlayScriptEntry), 0u,
                    ::kernel::rootPtn, 0x8000u, 0, 9, 0, 0);
}

}  // namespace manager
