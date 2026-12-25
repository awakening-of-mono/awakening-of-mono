#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

enum IsysObjKind : std::uint8_t {
    kUnknownIsysObj = 0x00,
    kIsysModuleObj = 0x01,
    kIsysEModuleObj = 0x02,
    kIsysSubThreadObj = 0x03,
    kSheetHeaderObj = 0x04,
    kSheetDataObj = 0x05,
    kScriptObj = 0x06,
    kTextureObj = 0x07,
    kHinagataObj = 0x08,
    kScriptCharObj = 0x09,
    kLayoutObj = 0x0A,
    kScriptLayoutObj = 0x0B,
    kWindowObj = 0x0C,
    kScriptAnimationObj = 0x0D,
    kScriptSpriteObj = 0x0E,
    kSWaySegment = 0x0F,
    kIsysLetterObj = 0x10,
    kSCameraObj = 0x11,
    kAnimationDefObj = 0x12,
    kLightObj = 0x13,
    kAmbientLightObj = 0x14,
    kSubLinkObj = 0x15,
    kScriptLwsOrientObj = 0x16,
    kScriptLwsOrientDefObj = 0x17,
    kFogColObj = 0x18,
    kGlobalLightObj = 0x19,
    kGameLightObj = 0x1A,
    kDebugLineObject = 0x1B,
    kIsysPathObj = 0x1C,
    kLwsDemoOrientManagerObj = 0x1D,
    kSlowGroupObj = 0x1E,
    kDrawContextObj = 0x1F,
    kEventScriptObj = 0x20,
    kScriptSpriteMenuObj = 0x21,
    kSpecialEffectObj = 0x22,
    kMeshObject = 0x23,
    kGeoDispObj = 0x24,
};

// The header _isysCreateObj writes at the start of every isys object. type is isysGetObjIdentifierByObj's
// table index; bit 0 of deleteState is the delete request and bits 1..15 the delete lock.
// typeAndState read as one word: bits 0..7 type, 8..15 groupIterCount, bit 16 the delete request, 17..31 the delete
// lock count (isysObjDeleteLock/UnLock).
inline constexpr std::uint32_t kIsysObjTypeMask = 0xFFu;
inline constexpr std::uint32_t kIsysObjGroupIterMask = 0xFF00u;
inline constexpr std::uint32_t kIsysObjDeleteRequest = 0x10000u;
inline constexpr int kIsysObjDeleteLockShift = 17;

struct IsysObj {
    std::uint32_t partition;
    std::uint32_t creatorPc;  // guess
    union {
        std::uint32_t typeAndState;  // guess
        struct {
            std::uint8_t type;            // guess
            std::uint8_t groupIterCount;  // guess
            std::uint16_t deleteState;    // guess
        };
    };
    std::uint16_t firstLink;          // guess
    std::uint16_t lastLink;           // guess
    std::uint32_t nextDeleteRequest;  // guess
    std::uint32_t destructor;         // guess
    std::uint32_t immediateDeleteFunc;
};
static_assert(offsetof(IsysObj, partition) == 0x0);
static_assert(offsetof(IsysObj, creatorPc) == 0x4);
static_assert(offsetof(IsysObj, typeAndState) == 0x8);
static_assert(offsetof(IsysObj, type) == 0x8);
static_assert(offsetof(IsysObj, groupIterCount) == 0x9);
static_assert(offsetof(IsysObj, deleteState) == 0xA);
static_assert(offsetof(IsysObj, firstLink) == 0xC);
static_assert(offsetof(IsysObj, lastLink) == 0xE);
static_assert(offsetof(IsysObj, nextDeleteRequest) == 0x10);
static_assert(offsetof(IsysObj, destructor) == 0x14);
static_assert(offsetof(IsysObj, immediateDeleteFunc) == 0x18);
static_assert(sizeof(IsysObj) == 0x1C);

// The script kinds isysLetterObjDiscardLetterAll accepts keep their letter post in the word after the header
// (isysInitISYSLetterObj creates it, deliverLetter pushes to it).
struct IsysLetterObj {
    IsysObj header;
    std::uint32_t letterPost;  // guess
};
static_assert(offsetof(IsysLetterObj, letterPost) == 0x1C);

}  // namespace kernel
