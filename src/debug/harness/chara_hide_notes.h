#pragma once
#include <cstdint>

namespace aom::dbg {

// What the character-class hide callback (aomcc_charaHideCallback) was last called with, per
// object, for the AOM_CHAR_STATUS log: calls since the last read, hide=1 count, last hide value.
struct CharaHideNote {
    std::int32_t obj = 0;
    std::uint32_t calls = 0;
    std::uint32_t hidden = 0;
    std::int32_t last = -1;
};

inline CharaHideNote* charaHideNotes() {
    static CharaHideNote notes[8];
    return notes;
}

inline void noteCharaHide(std::int32_t obj, std::int32_t hide) {
    CharaHideNote* n = charaHideNotes();
    for (int i = 0; i < 8; ++i) {
        if (n[i].obj == obj || n[i].obj == 0) {
            n[i].obj = obj;
            ++n[i].calls;
            n[i].hidden += hide != 0 ? 1u : 0u;
            n[i].last = hide;
            return;
        }
    }
}

// Returns the note for `obj` and clears its counters (a zeroed note when it was never called).
inline CharaHideNote takeCharaHide(std::int32_t obj) {
    CharaHideNote* n = charaHideNotes();
    for (int i = 0; i < 8; ++i) {
        if (n[i].obj == obj) {
            CharaHideNote r = n[i];
            n[i].calls = 0;
            n[i].hidden = 0;
            return r;
        }
    }
    CharaHideNote r;
    r.obj = obj;
    return r;
}

}  // namespace aom::dbg
