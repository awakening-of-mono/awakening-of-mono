inline void setMovieSkip(int32_t value);

extern "C" int32_t aomcc_mpeg_execCancelCheck(uint32_t ps2CodeWord);

// Exact port of mpegChkPlaying (PREVIEW MANAGER 0x402E4A40).
// UPGRADED: mods -- mpegChkPlaying is hookable
//
inline int32_t mpegChkPlaying(int32_t callbackPtr) {
    AOM_MOD_HOOK(mpegChkPlaying, callbackPtr);
    if (callbackPtr != 0) {                                                            // 402e4a44
        setMovieSkip(aomcc_mpeg_execCancelCheck(static_cast<uint32_t>(callbackPtr)));  // 402e4a54
    }
    return ::mpegPlayState();
}
