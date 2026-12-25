#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../path/user_path_work_struct.h"
#include "../animation/gaze_ctrl_work_struct.h"

// The script control work (RETAIL): getSCRDataCtrlWork = align16(AI work + 4) = AI work +0x10; the mammoth AI
// work (0x41B0, no tail) bounds it. Sub-works with their own constructors and no struct yet are byte arrays; a
// union names the fields read through the control work.
namespace manager {
struct LayoutClass;
}

namespace gamecore {

enum MoveCtrlType : std::int32_t {  // guess
    kMoveCtrlFastLeg = 0,           // guess
    kMoveCtrlSlowLeg = 1,           // guess
    kMoveCtrlBird = 2,              // guess
    kMoveCtrlWorm = 3,              // guess
    kMoveCtrlMulti = 4,             // guess
    kMoveCtrlBird2 = 5,             // guess
    kMoveCtrlHorse = 6,             // guess
};

struct SCRDataCtrlWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    UserPathWorkEx pathEx;
    union {
        GazeCtrlWork gazeCtrlWork;
        struct {
            std::uint8_t pad3CC0[0x14];
            std::int32_t gazeValidPos;
            std::uint8_t pad3CD8[0x18];
            std::int32_t gazeObj;
            std::uint8_t pad3CF4[0x1C];
        };
    };
    union {
        std::uint8_t moveCtrlWork[0x320];  // fast leg / slow leg / bird / worm / horse, by ctrlType
        struct {
            std::int32_t moveAttainFlag;
            std::uint8_t pad3D14[0xAC];
            std::uint8_t secondMoveCtrlWork[0x270];  // the slow-leg type's bird work
        };
    };
    union {
        std::uint8_t perceptionWork[0x60];
        struct {
            float lastPlayerPos[4];
            float lastSeenPlayerPos[4];  // guess
            float sightTime;             // guess
            float nearTime;              // guess
            float unperceivedTime;       // guess
            std::int32_t playerInSight;
            union {
                std::uint8_t perceptResult[0x10];  // perceptionExec's result, copied whole; guess
                struct {
                    union {
                        std::uint32_t sightFlags[2];  // guess
                        std::uint64_t sight;  // SCRConditionInstantaneousPlayerInSight tests both words with one `ld`
                    };
                    float anglePlayerWorldXZ;  // guess
                    std::int32_t unused_anglePlayerWorldYZ;  // written, never read; guess
                };
            };
            Ptr32<std::uint8_t> perceptionParam;
            std::uint32_t eyeNode;  // guess
            Ptr32<std::uint8_t> playerObj;
            Ptr32<::manager::LayoutClass> playerLayout;
            float distToPlayerWorldXZ;  // guess
            float distToPlayerWorld;    // guess
            std::int32_t bowSoundTime;  // guess
            std::uint8_t pad408C[0x4];
        };
    };
    std::int32_t ctrlType;
    std::int32_t modeChanged;     // guess
    Ptr32<std::uint8_t> oldMode;  // guess
    Ptr32<std::uint8_t> nowMode;
    Ptr32<std::uint8_t> nextMode;
    float modeTime;
    float orientLapsedTime;  // guess
    float volumeTime0;
    std::int32_t modeMotionStarted;  // guess
    float randomVal;
    Ptr32<std::uint8_t> orientCheckCtrl;  // guess
    std::uint32_t orientCheckMotion;      // guess
    union {
        std::uint8_t attackWork[0x18];
        struct {
            Ptr32<std::uint8_t> attackTable;  // guess
            Ptr32<std::uint8_t> attackEntry;  // guess
            std::int32_t attackCount;         // guess
            float attackEntryTime;            // guess
            float attackPassageTime;  // guess
            float attackCooldown;     // guess
        };
    };
    float parentRelateTime;          // guess
    std::int32_t parentRelateEntry;  // guess
    union {
        std::uint8_t hintWork[0x14];
        struct {
            Ptr32<std::uint8_t> hintData;  // guess
            std::int32_t hintCount;        // guess
            std::int32_t hintPlayCount;  // guess
            float hintTime;              // guess
            std::int32_t hintPlayed;     // guess
        };
    };
    union {
        std::uint8_t angryWork[0x8];
        struct {
            Ptr32<std::uint8_t> angryDef;  // guess
            float angryValue;
        };
    };
    std::uint8_t pad40FC[0x4];
    union {
        std::uint8_t eyeWork[0x60];
        struct {
            Ptr32<std::uint8_t> eyeDef;  // guess
            Ptr32<std::uint8_t> eyeMode;  // guess
            float eyeModeLapsedTime;  // guess
            std::uint8_t pad410C[0x4];
            float eyeColorScale[20];  // five vectors; guess
        };
    };
    std::int32_t deathLoopMotion;
    Ptr32<std::uint8_t> bossBgmScript;  // guess
    Ptr32<std::uint8_t> demoCtrl;       // guess
    Ptr32<std::uint8_t> deathMode;      // guess
    std::int32_t deathStartMotion;      // guess
    Ptr32<std::uint32_t> baseFuncList;  // guess
    Ptr32<std::uint32_t> frameFuncList;
    Ptr32<std::uint32_t> stageList;       // guess
    Ptr32<std::uint32_t> deadMotionList;  // guess
    std::uint8_t arrowThrustWork[0x8];  // guess
    std::uint8_t pad418C[0x4];
    std::uint64_t targetAttr;  // guess
    std::int32_t returnStart;  // guess
    std::uint8_t pad419C[0x4];
};

static_assert(offsetof(SCRDataCtrlWork, pathEx) == 0x0);
static_assert(offsetof(SCRDataCtrlWork, gazeCtrlWork) == 0x3CC0);
static_assert(offsetof(SCRDataCtrlWork, pad3CC0) == 0x3CC0);
static_assert(offsetof(SCRDataCtrlWork, gazeValidPos) == 0x3CD4);
static_assert(offsetof(SCRDataCtrlWork, pad3CD8) == 0x3CD8);
static_assert(offsetof(SCRDataCtrlWork, gazeObj) == 0x3CF0);
static_assert(offsetof(SCRDataCtrlWork, pad3CF4) == 0x3CF4);
static_assert(offsetof(SCRDataCtrlWork, moveCtrlWork) == 0x3D10);
static_assert(offsetof(SCRDataCtrlWork, moveAttainFlag) == 0x3D10);
static_assert(offsetof(SCRDataCtrlWork, pad3D14) == 0x3D14);
static_assert(offsetof(SCRDataCtrlWork, secondMoveCtrlWork) == 0x3DC0);
static_assert(offsetof(SCRDataCtrlWork, perceptionWork) == 0x4030);
static_assert(offsetof(SCRDataCtrlWork, lastPlayerPos) == 0x4030);
static_assert(offsetof(SCRDataCtrlWork, lastSeenPlayerPos) == 0x4040);
static_assert(offsetof(SCRDataCtrlWork, sightTime) == 0x4050);
static_assert(offsetof(SCRDataCtrlWork, nearTime) == 0x4054);
static_assert(offsetof(SCRDataCtrlWork, unperceivedTime) == 0x4058);
static_assert(offsetof(SCRDataCtrlWork, playerInSight) == 0x405C);
static_assert(offsetof(SCRDataCtrlWork, perceptResult) == 0x4060);
static_assert(offsetof(SCRDataCtrlWork, sightFlags) == 0x4060);
static_assert(offsetof(SCRDataCtrlWork, sight) == 0x4060);
static_assert(offsetof(SCRDataCtrlWork, anglePlayerWorldXZ) == 0x4068);
static_assert(offsetof(SCRDataCtrlWork, unused_anglePlayerWorldYZ) == 0x406C);
static_assert(offsetof(SCRDataCtrlWork, perceptionParam) == 0x4070);
static_assert(offsetof(SCRDataCtrlWork, eyeNode) == 0x4074);
static_assert(offsetof(SCRDataCtrlWork, playerObj) == 0x4078);
static_assert(offsetof(SCRDataCtrlWork, playerLayout) == 0x407C);
static_assert(offsetof(SCRDataCtrlWork, distToPlayerWorldXZ) == 0x4080);
static_assert(offsetof(SCRDataCtrlWork, distToPlayerWorld) == 0x4084);
static_assert(offsetof(SCRDataCtrlWork, bowSoundTime) == 0x4088);
static_assert(offsetof(SCRDataCtrlWork, pad408C) == 0x408C);
static_assert(offsetof(SCRDataCtrlWork, ctrlType) == 0x4090);
static_assert(offsetof(SCRDataCtrlWork, modeChanged) == 0x4094);
static_assert(offsetof(SCRDataCtrlWork, oldMode) == 0x4098);
static_assert(offsetof(SCRDataCtrlWork, nowMode) == 0x409C);
static_assert(offsetof(SCRDataCtrlWork, nextMode) == 0x40A0);
static_assert(offsetof(SCRDataCtrlWork, modeTime) == 0x40A4);
static_assert(offsetof(SCRDataCtrlWork, orientLapsedTime) == 0x40A8);
static_assert(offsetof(SCRDataCtrlWork, volumeTime0) == 0x40AC);
static_assert(offsetof(SCRDataCtrlWork, modeMotionStarted) == 0x40B0);
static_assert(offsetof(SCRDataCtrlWork, randomVal) == 0x40B4);
static_assert(offsetof(SCRDataCtrlWork, orientCheckCtrl) == 0x40B8);
static_assert(offsetof(SCRDataCtrlWork, orientCheckMotion) == 0x40BC);
static_assert(offsetof(SCRDataCtrlWork, attackWork) == 0x40C0);
static_assert(offsetof(SCRDataCtrlWork, attackTable) == 0x40C0);
static_assert(offsetof(SCRDataCtrlWork, attackEntry) == 0x40C4);
static_assert(offsetof(SCRDataCtrlWork, attackCount) == 0x40C8);
static_assert(offsetof(SCRDataCtrlWork, attackEntryTime) == 0x40CC);
static_assert(offsetof(SCRDataCtrlWork, attackPassageTime) == 0x40D0);
static_assert(offsetof(SCRDataCtrlWork, attackCooldown) == 0x40D4);
static_assert(offsetof(SCRDataCtrlWork, parentRelateTime) == 0x40D8);
static_assert(offsetof(SCRDataCtrlWork, parentRelateEntry) == 0x40DC);
static_assert(offsetof(SCRDataCtrlWork, hintWork) == 0x40E0);
static_assert(offsetof(SCRDataCtrlWork, hintData) == 0x40E0);
static_assert(offsetof(SCRDataCtrlWork, hintCount) == 0x40E4);
static_assert(offsetof(SCRDataCtrlWork, hintPlayCount) == 0x40E8);
static_assert(offsetof(SCRDataCtrlWork, hintTime) == 0x40EC);
static_assert(offsetof(SCRDataCtrlWork, hintPlayed) == 0x40F0);
static_assert(offsetof(SCRDataCtrlWork, angryWork) == 0x40F4);
static_assert(offsetof(SCRDataCtrlWork, angryDef) == 0x40F4);
static_assert(offsetof(SCRDataCtrlWork, angryValue) == 0x40F8);
static_assert(offsetof(SCRDataCtrlWork, pad40FC) == 0x40FC);
static_assert(offsetof(SCRDataCtrlWork, eyeWork) == 0x4100);
static_assert(offsetof(SCRDataCtrlWork, eyeDef) == 0x4100);
static_assert(offsetof(SCRDataCtrlWork, eyeMode) == 0x4104);
static_assert(offsetof(SCRDataCtrlWork, eyeModeLapsedTime) == 0x4108);
static_assert(offsetof(SCRDataCtrlWork, pad410C) == 0x410C);
static_assert(offsetof(SCRDataCtrlWork, eyeColorScale) == 0x4110);
static_assert(offsetof(SCRDataCtrlWork, deathLoopMotion) == 0x4160);
static_assert(offsetof(SCRDataCtrlWork, bossBgmScript) == 0x4164);
static_assert(offsetof(SCRDataCtrlWork, demoCtrl) == 0x4168);
static_assert(offsetof(SCRDataCtrlWork, deathMode) == 0x416C);
static_assert(offsetof(SCRDataCtrlWork, deathStartMotion) == 0x4170);
static_assert(offsetof(SCRDataCtrlWork, baseFuncList) == 0x4174);
static_assert(offsetof(SCRDataCtrlWork, frameFuncList) == 0x4178);
static_assert(offsetof(SCRDataCtrlWork, stageList) == 0x417C);
static_assert(offsetof(SCRDataCtrlWork, deadMotionList) == 0x4180);
static_assert(offsetof(SCRDataCtrlWork, arrowThrustWork) == 0x4184);
static_assert(offsetof(SCRDataCtrlWork, pad418C) == 0x418C);
static_assert(offsetof(SCRDataCtrlWork, targetAttr) == 0x4190);
static_assert(offsetof(SCRDataCtrlWork, returnStart) == 0x4198);
static_assert(offsetof(SCRDataCtrlWork, pad419C) == 0x419C);
static_assert(sizeof(SCRDataCtrlWork) == 0x41A0);

}  // namespace gamecore
