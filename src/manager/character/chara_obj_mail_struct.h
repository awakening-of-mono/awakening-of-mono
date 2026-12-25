#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/geometry_pointer_struct.h"

// The 0x60-byte message the SendChara*Msg senders post to CharacterClass::mailQueue and RecvCharacterObjMail
// dispatches on type (1 control change, 2 controlled change, 3 sync, 4 node parent, 5 add sync).
namespace manager {

// CharaObjMail::type, named from the sender that posts each one.
enum CharaObjMailType : std::int32_t {
    kCharaMailNone = 0,                // RecvCharacterObjMail ignores it
    kCharaMailControlChange = 1,       // SendCharaControlChangeMsg
    kCharaMailControlledChange = 2,    // SendCharaControlledChangeMsg
    kCharaMailMotionSyncStart = 3,     // SendCharaMotionSyncStartMsg
    kCharaMailNodeParentSet = 4,       // SendCharaNodeParentSetMsg
    kCharaMailAddMotionSyncStart = 5,  // SendCharaAddMotionSyncStartMsg
};

struct CharaObjMail {  // guess
    union {
        GeometryPointer geometryPointer;  // types 2 and 4  // guess
        std::int32_t target;              // types 1, 3 and 5  // guess
    };
    std::int32_t controller;          // guess
    std::int32_t controllerPrevMode;  // guess
    std::uint8_t pad48[0x8];
    std::int32_t type;  // guess
    std::uint8_t pad54[0xC];
};
static_assert(offsetof(CharaObjMail, geometryPointer) == 0x0);
static_assert(offsetof(CharaObjMail, target) == 0x0);
static_assert(offsetof(CharaObjMail, controller) == 0x40);
static_assert(offsetof(CharaObjMail, controllerPrevMode) == 0x44);
static_assert(offsetof(CharaObjMail, pad48) == 0x48);
static_assert(offsetof(CharaObjMail, type) == 0x50);
static_assert(offsetof(CharaObjMail, pad54) == 0x54);
static_assert(sizeof(CharaObjMail) == 0x60);

}  // namespace manager
