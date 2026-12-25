#pragma once
#include <cstdint>

#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../path/user_path_work_retail.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "character_work_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../stage/stage_layout_struct.h"

namespace gamecore {
void updateScriptDataSystem(std::uint64_t work);
inline void setExecRayChkPathWork(int pathWork, int exec);
inline ::gamecore::PassageWork* getPassageWork(void* pathWorkBytes, uint32_t passageIndex);
inline void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
inline void deletePassageWork(::gamecore::UserPathWork* work, int index);
inline int32_t GetStageAreaNumberByPos(void* pos);
inline void setFreezeHorseCtrlWork(intptr_t work, int32_t freeze);
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
}  // namespace gamecore
namespace manager {
inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
}
inline void SetObjectGeoAndUnparent(uint32_t objId, uint32_t rootQuat, uint8_t* geoSource);
inline int* getPathDataAddr(int pathWork, int areaType);
extern "C" void DebugSetObjectGeometry(uint64_t obj, void* matrix, float* position);

// Exact port of updateDamageRecoveryTime (RETAIL GAMECORE 0x40155BA0), unnamed FUN_40155ba0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40150220 -- death-collision respawn and passage re-seat replace the area ray
// UPGRADED: mods -- updateDamageRecoveryTime is hookable
// a0 is the horse AIWork (taskObjectAreaLoop's s1).
inline void updateDamageRecoveryTime(std::uintptr_t aiWork) {
    AOM_MOD_HOOK(updateDamageRecoveryTime, aiWork);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::HorseWork* const horse = reinterpret_cast<::gamecore::HorseWork*>(aiWork);
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    std::uint8_t* const objp = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj));

    const std::int8_t standBy = static_cast<std::int8_t>(::manager::GetCharacterClass(objp)->preprocessDone);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(objp));

    auto animWord = [&]() {
        return *ps2ptr<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(objp)));
    };
    auto animRate = [&]() { return ps2ptr<::manager::MotionKind>(animWord())->lifeRecoveryRate; };

    float& recovery = horse->life;
    if (animWord() != 0 && 0.0f < animRate()) {
        const float scale = gcGlobal()->animeDelta;
        const float prev = recovery;
        const float value = prev + (animWord() == 0 ? scale * 0.0f : scale * animRate());
        recovery = value;
        recovery = (value <= 100.0f) ? value : 100.0f;
    } else if (animWord() != 0 && animRate() < 0.0f && ::manager::GetCharacterClass(objp)->motionShifted != 0) {
        const float prev = recovery;
        const float value = animWord() == 0 ? prev + 0.0f : prev + animRate();
        recovery = value;
        recovery = (0.0f <= value) ? value : 0.0f;
    }

    ::gamecore::UserPathWork* const pathWorkObj = &horse->scrDataCtrlWork10.pathEx.path;
    std::uint8_t* const pathWork = reinterpret_cast<std::uint8_t*>(pathWorkObj);
    const int pathWorkAddr = static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkObj));
    ::gamecore::setExecRayChkPathWork(pathWorkAddr, standBy != 0 ? 1 : 0);

    float& deathTimer = horse->deathTimer;
    bool reseated = false;
    bool clearTimer = true;
    if (horse->advertisFlag == 0 &&
        static_cast<std::uint32_t>(::manager::GetLayoutClass(objp)->hasGeometryPointer) != 0) {
        const std::uint32_t coli =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_COMPULSION_DEATH_COLI"));
        if (coli != 0 && static_cast<std::int32_t>(ps2ptr<::gamecore::StageLayout>(coli)->loadedObj) ==
                             ::manager::GetGeometryPointerObject(&::manager::GetLayoutClass(objp)->geometryPointer)) {
            clearTimer = false;
            const std::uint64_t player = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0
            const float timer = deathTimer + gcGlobal()->gameDelta;
            deathTimer = timer;
            if (10.0f < timer && player != 0) {
                const std::uint32_t mode =
                    ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)))->controlMode;
                if (::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_PLAYER_DEATH")) !=
                    mode) {
                    alignas(16) std::uint8_t pos[16];
                    const std::uint8_t* const refPos =
                        ps2ptr<std::uint8_t>(::manager::GetLayoutClass(objp)->posPtr.addr);
                    if (::gamecore::getNearPointPosUserPathWork(pathWork, pos, refPos, 2, -1) != 0) {
                        reseated = true;
                        const std::uint32_t quat = ::manager::GetLayoutClass(objp)->quatPtr.addr;
                        DebugSetObjectGeometry(static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
                                               reinterpret_cast<void*>(static_cast<std::uintptr_t>(quat)),
                                               reinterpret_cast<float*>(pos));
                    }
                }
            }
        }
    }
    if (clearTimer) {
        deathTimer = 0.0f;
    }

    const std::intptr_t ctrlWork = reinterpret_cast<std::intptr_t>(horse->scrDataCtrlWork10.moveCtrlWork);
    std::int32_t& passageCount = pathWorkObj->passageCount;
    auto passage = [&]() { return ::gamecore::getPassageWork(pathWork, 0); };
    if (standBy == 0 && reseated && pathWorkObj->userPathMode == 0 && passageCount != 0) {
        if (passage()->routeEnd != 0) {
            const std::int16_t idx = passage()->pointIdx;
            if (::gamecore::getPointDataByAreaIdx(pathWorkObj,
                                                  static_cast<std::uint32_t>(static_cast<std::int32_t>(idx)),
                                                  passage()->areaIdx) == nullptr) {
                ::gamecore::deletePassageWork(pathWorkObj, 0);
                while (passageCount != 0) {
                    ::gamecore::PassageWork* const entry = passage();
                    if (entry->routeEnd == 0)
                        break;
                    const std::uint32_t pointIdx =
                        static_cast<std::uint32_t>(static_cast<std::int32_t>(entry->pointIdx));
                    if (::gamecore::getPointDataByAreaIdx(pathWorkObj, pointIdx, entry->areaIdx) != nullptr) {
                        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(objp);
                        void* const point = ::gamecore::getPointDataByAreaIdx(pathWorkObj, pointIdx, entry->areaIdx);
                        ::SetObjectGeoAndUnparent(static_cast<std::uint32_t>(obj), layout->quatPtr.addr,
                                                  static_cast<std::uint8_t*>(point));
                        break;
                    }
                    ::gamecore::deletePassageWork(pathWorkObj, 0);
                }
            }
        }
        if (passageCount != 0 && passage()->routeEnd == 0) {
            const std::int32_t area = ::gamecore::GetStageAreaNumberByPos(passage());
            if (::getPathDataAddr(pathWorkAddr, area) == nullptr) {
                ::gamecore::setFreezeHorseCtrlWork(ctrlWork, 1);
            }
        }
    }

    ::gamecore::updateScriptDataSystem(static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)));
    horse->standBy = static_cast<std::uint32_t>(static_cast<std::int32_t>(standBy));
    ::gamecore::setFreezeHorseCtrlWork(ctrlWork, 0);
}
