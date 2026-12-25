#pragma once
#include "initgcchartest_decls.h"

namespace gamecore {
// Exact port of st_playObjAnim (RETAIL GAMECORE 0x40194658)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010A488 -- drains its letters and sleeps once, and again while gcGlobalVar+0x1AC is set, before the scrRun loop
inline void hostEntry_st_playObjAnim(void*) {
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    ::kernel::isysLetterObjDiscardLetterAll(obj);
    ::kernel::isysSleepSubThread();
    while (*reinterpret_cast<const volatile std::uint32_t*>(&gcGlobal()->pauseGame) != 0) {
        ::kernel::isysLetterObjDiscardLetterAll(obj);
        ::kernel::isysSleepSubThread();
    }
    do {
        ::gamecore::scrRun();
    } while (true);
}
}  // namespace gamecore
