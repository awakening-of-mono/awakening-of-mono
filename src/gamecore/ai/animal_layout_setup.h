#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "ai_util/gex_collision_proc.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector / ::ZUnitVector, named by the relocations
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "small_manager_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

extern "C" {
std::int32_t* getSObjNode(std::int32_t param);
}
namespace gamecore {
inline void Kite_InitKitePathPoint(float* point);
inline void Kite_InitEventCheck(std::int32_t* eventCheck);
inline void Kite_SetAnimalLayout(float radius, float halfHeight, float distParam, float* outWork, const float* posVec);
}

// Exact port of setupAnimalLayout (RETAIL GAMECORE 0x401A8900)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198520 -- 0x920 kite work; spread from init +0x14; type 8 without a node sets no layout; type +0x1C rolls a random +0x28C
// UPGRADED: mods -- setupAnimalLayout is hookable
inline void setupAnimalLayout(std::uintptr_t kiteAddr) {
    AOM_MOD_HOOK(setupAnimalLayout, kiteAddr);
    ::gamecore::KiteWork* const kite = reinterpret_cast<::gamecore::KiteWork*>(kiteAddr);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::uintptr_t node = reinterpret_cast<std::uintptr_t>(getSObjNode(self));
    const float spread = kite->editWorkInitData->groupArea;
    alignas(16) float posVec[4];

    if (node == 0) {
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        if (kite->animal.type != ::gamecore::kAnimalKiteSpecial) {
            std::memcpy(posVec, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr)),
                        16);
            ::gamecore::Kite_SetAnimalLayout(20.0f, 10.0f, spread, &kite->kitePathWork.layout.pos[0], posVec);
        }
        kite->animal.group08 = 0;
        kite->animal.group04 = -1;
        return;
    }

    std::memcpy(posVec, reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->point20.pos, 16);
    const float radius = reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->point20.radius;
    float halfHeight = reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->point20.halfHeight;
    if (kite->animal.type == ::gamecore::kAnimalKiteSpecial) {
        AI_SetAnimalLayout(radius, halfHeight, &kite->layout810.pos[0], posVec);
        halfHeight = halfHeight * 0.5f;
        posVec[1] = posVec[1] + halfHeight * 0.5f;
    }
    ::gamecore::Kite_SetAnimalLayout(radius, halfHeight, spread, &kite->kitePathWork.layout.pos[0], posVec);
    kite->animal.group08 = reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->pointIndex;
    kite->animal.group04 = reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->area;

    const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                        ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                        ->dataAdrs;
    if (tableBase == 0u)
        return;
    const std::uintptr_t rec = static_cast<std::uintptr_t>(
        tableBase +
        static_cast<std::uint32_t>(
            static_cast<std::int32_t>(reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->point20.animalType) *
            static_cast<std::int32_t>(sizeof(::gamecore::SmallAnimalType))));
    if (reinterpret_cast<const ::gamecore::SmallAnimalType*>(rec)->requireInitGeometry == 0) {
        reinterpret_cast<std::int32_t&>(kite->motionSpeedBonus) = 0;
    } else {
        kite->surprised = 0;
        kite->motionSpeedBonus = ::kernel::iosGetRandom() * 30.0f;
    }
    const std::uintptr_t rec2 = static_cast<std::uintptr_t>(
        tableBase +
        static_cast<std::uint32_t>(
            static_cast<std::int32_t>(reinterpret_cast<const ::gamecore::SmallManagerNode*>(node)->point20.animalType) *
            static_cast<std::int32_t>(sizeof(::gamecore::SmallAnimalType))));
    kite->checkImpact =
        static_cast<std::int32_t>(reinterpret_cast<const ::gamecore::SmallAnimalType*>(rec2)->impactDamageOn);
}

// Exact port of initKiteAnimalWorkStructure (RETAIL GAMECORE 0x401A8AB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401986E8 -- 0x920 kite work: waits for the +0x24 owner, control mode table shifted by one, new +0x7E0 / +0x8A0 blocks
// UPGRADED: mods -- initKiteAnimalWorkStructure is hookable
inline void initKiteAnimalWorkStructure(std::uintptr_t kiteAddr) {
    AOM_MOD_HOOK(initKiteAnimalWorkStructure, kiteAddr);
    ::gamecore::KiteWork* const kite = reinterpret_cast<::gamecore::KiteWork*>(kiteAddr);
    auto i32 = [kiteAddr](int off) -> std::int32_t& { return *reinterpret_cast<std::int32_t*>(kiteAddr + off); };
    auto quad = [kiteAddr](int off, const void* src) { std::memcpy(reinterpret_cast<void*>(kiteAddr + off), src, 16); };
    static const float kVf0[4] = {0.0f, 0.0f, 0.0f, 1.0f};

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const selfLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    for (;;) {
        const uint64_t obj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
        kite->playerObj = static_cast<std::int32_t>(obj);
        if (obj != 0)
            break;
        ::gamecore::scrRun();
    }
    ::gamecore::AI_InitAnimalOptimize(reinterpret_cast<uintptr_t>(&kite->optimize));

    kite->mode = 9;
    kite->ctrlRequest = ::gamecore::kKiteRequestNone;
    kite->flockState = ::gamecore::kKiteFlockFollower;
    kite->landPointIdx = -1;
    kite->moveState = -1;
    kite->prevMode = -1;
    kite->moveRequest = ::gamecore::kKiteMoveStand;
    kite->prevRequest = ::gamecore::kKiteMoveStand;
    kite->request = ::gamecore::kKiteMoveStand;
    kite->surprised = 1;
    kite->isLeader = 0;
    kite->playerParented = 0;
    kite->wasPlayerParented = 0;
    kite->randomGoalOnFloor = 1;
    kite->heightCapLatched = 0;
    reinterpret_cast<std::int32_t&>(kite->goalRiseVelocity) = 0;
    reinterpret_cast<std::int32_t&>(kite->goalRise) = 0;
    for (int off : {0x2F4, 0x2F8, 0x2FC, 0x300, 0x320, 0x308, 0x304, 0x290, 0x294, 0x298, 0x29C, 0x2A0, 0x2A4, 0x7B8})
        i32(off) = 0;
    quad(0x2B0, kVf0);
    quad(0x2C0, kVf0);
    quad(0x2D0, kVf0);
    reinterpret_cast<std::int32_t&>(kite->motionSpeedBonus) = 0;
    kite->motionSpeedRatio = 1.0f;
    kite->randomSpeedRatio = 1.0f;
    kite->leanSpeedRatio = 1.0f;
    kite->paceSpeedRatio = 1.0f;
    reinterpret_cast<std::int32_t&>(kite->sightRadius) = 0;

    ::manager::LayoutClass* const owner =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kite->playerObj)));
    quad(0x350, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(owner->quatPtr.addr)));
    quad(0x330, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(owner->posPtr.addr)));
    quad(0x340, kVf0);
    reinterpret_cast<std::int32_t&>(kite->playerSpeed) = 0;
    kite->userPathWork.addr = 0;
    ::gamecore::Kite_InitKitePathPoint(&kite->curPathPoint.pos[0]);
    ::gamecore::Kite_InitKitePathPoint(&kite->nextPathPoint.pos[0]);
    ::gamecore::Kite_InitKitePathPoint(&kite->prevPathPoint.pos[0]);
    ::gamecore::Kite_InitKitePathPoint(&kite->pendingPathPoint.pos[0]);
    ::gamecore::Kite_InitKitePathPoint(&kite->pendingNextPathPoint.pos[0]);
    ::gamecore::Kite_InitEventCheck(&kite->eventCheck.eventId);
    kite->hasPathPoint = 0;
    kite->circleSide = 1;
    kite->goalSlopeCos = 1.0f;
    kite->ownPath = 0;
    kite->useRandomGoalPos = 0;
    reinterpret_cast<std::int32_t&>(kite->modeStartGoalDist) = 0;
    reinterpret_cast<std::int32_t&>(kite->goalCornerAngle) = 0;
    reinterpret_cast<std::int32_t&>(kite->goalSlopeSin) = 0;

    {
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        const std::uint32_t mode = cc->controlMode;
        namespace xi = ::kernel::xff_import;
        std::int32_t ctrl;
        if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_DEFAULT")))
            ctrl = ::gamecore::kKiteCtrlDefault;
        else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_TAKEOFF")))
            ctrl = ::gamecore::kKiteCtrlTakeoff;
        else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_FLY")))
            ctrl = ::gamecore::kKiteCtrlFly;
        else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_SURFING")))
            ctrl = ::gamecore::kKiteCtrlSurfing;
        else if (mode == xi::rd32(xi::resolveImport("ControlMode_KITE_LANDING")))
            ctrl = ::gamecore::kKiteCtrlLanding;
        else
            ctrl = (mode ^ xi::rd32(xi::resolveImport("ControlMode_KITE_DEATH"))) != 0 ? ::gamecore::kKiteCtrlDefault
                                                                                       : ::gamecore::kKiteCtrlDeath;
        kite->controlMode = ctrl;
    }

    quad(0x230, ::ZUnitVector);
    quad(0x2E0, ::ZeroVector);
    quad(0x5D0, ::ZeroVector);
    kite->checkImpact = 1;
    quad(0x5E0, ::ZeroVector);
    kite->damageFrames = 0;
    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->checkAreaExist = 0;
    {
        const void* const pos = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(selfLayout->posPtr.addr));
        for (int off : {0x780, 0x5F0, 0x5A0, 0x5B0, 0x590, 0x620, 0x660, 0x600, 0x680})
            quad(off, pos);
    }
    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->hSlideMode = 1;

    kite->velocityScale = 1.0f;
    kite->approachDone = 0;
    for (int off : {0x7E4, 0x7E0, 0x7EC, 0x7F0, 0x7F4, 0x7FC, 0x800, 0x804})
        i32(off) = 0;
    kite->goalPathClear = 1;
    quad(0x830, reinterpret_cast<const void*>(&kite->homePos[0]));
    quad(0x840, kVf0);
    quad(0x850, kVf0);
    quad(0x860, kVf0);
    quad(0x870, kVf0);
    AI_SetAnimalLayout(420.0f, 40.0f, &kite->layout810.pos[0],
                       &kite->homePos[0]);  // 0x43D20000, 0x42200000
    for (int off = 0x8A0; off <= 0x8D0; off += 8) {
        i32(off) = 0;
        i32(off + 4) = 0;
    }
    for (int off = 0x900; off <= 0x910; off += 8) {
        i32(off + 4) = 0;
        i32(off) = 0;
    }
    kite->velYRerollSign = 1;
    reinterpret_cast<std::int32_t&>(kite->smoothedRoll) = 0;
    kite->velXRerollSign = 1;
    reinterpret_cast<std::int32_t&>(kite->swayBank) = 0;
    quad(0x8F0, kVf0);
    kite->selfObj = self;
}
