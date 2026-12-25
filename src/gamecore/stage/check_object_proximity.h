#pragma once

#include <cstdint>
#include "../ai/ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"

// Forward declarations for external dependencies
namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
}

extern "C" {}

// Exact port of checkObjectProximity (RETAIL GAMECORE 0x4019A8B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018CA78 -- container tail offsets; kite path points in the 0x5A0 bat layout
// UPGRADED: mods -- checkObjectProximity is hookable
inline bool checkObjectProximity(int batAddr) {
    AOM_MOD_HOOK(checkObjectProximity, batAddr);
    ::gamecore::BatWork* const bat = ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(static_cast<std::uint32_t>(batAddr));
    ::gamecore::BatWork* otherBat;
    bool near;
    int myPointIdx;
    uintptr_t groupIter;
    int leaderAddr;
    float waitDist;

    if (bat->isLeader == 0) {
        near = false;
        if ((((bat->leaderObj != 0) && (leaderAddr = static_cast<int>(bat->leaderWork.addr), leaderAddr != 0)) &&
             (near = false, bat->prevRequest != ::gamecore::kBatStateLand)) &&
            (near = false, bat->state != ::gamecore::kBatStateLand)) {
            myPointIdx = bat->curPathPoint.pointIdx;
            near = true;
            ::gamecore::BatWork* const leader =
                ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(static_cast<std::uint32_t>(leaderAddr));
            if (((leader->prevPathPoint.pointIdx != myPointIdx) &&
                 (near = false, leader->curPathPoint.pointIdx != myPointIdx)) &&
                (near = false, leader->nextPathPoint.pointIdx != myPointIdx)) {
                near = leader->pendingNextPathPoint.pointIdx != myPointIdx;
            }
        }
    } else {
        waitDist = bat->editWorkInitData->waitEventDist;

        // VU0 distance check (vsub.xyzw + vmul.xyz + vaddbc.x.y + vaddbc.x.z)
        float srcX = bat->playerAIParam.pos[0];
        float srcY = bat->playerAIParam.pos[1];
        float srcZ = bat->playerAIParam.pos[2];
        float dstX = bat->curPathPoint.pos[0];
        float dstY = bat->curPathPoint.pos[1];
        float dstZ = bat->curPathPoint.pos[2];
        float dx = srcX - dstX;
        float dy = srcY - dstY;
        float dz = srcZ - dstZ;
        float distSq = dx * dx + dy * dy + dz * dz;

        near = false;
        if (distSq <= waitDist * waitDist) {
            near = true;
            groupIter = ::kernel::isysGroupForFirst(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
            int animalObj = 0;
            if (groupIter != 0) {
                animalObj = static_cast<int>(groupIter);
                while (true) {
                    ::manager::ScriptCharacterClass* const classPtr = ::manager::GetScriptCharacterClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(animalObj)));
                    otherBat = reinterpret_cast<::gamecore::BatWork*>(static_cast<uintptr_t>(classPtr->aiWork.addr));
                    int otherPointIdx = static_cast<int>(reinterpret_cast<uintptr_t>(classPtr) & 0xFFFFFFFF);
                    if (((otherBat != nullptr) && (otherBat->animal.type == ::gamecore::kAnimalBat)) &&
                        ((otherBat->animal.group08 == bat->animal.group08 &&
                          (((otherBat->animal.group08 != -1 && (otherPointIdx = otherBat->curPathPoint.pointIdx,
                                                                bat->nextPathPoint.pointIdx != otherPointIdx)) &&
                            (bat->pendingNextPathPoint.pointIdx != otherPointIdx)))))) {
                        if (bat->mode != otherBat->mode) {
                            near = false;
                        }
                        if (bat->curPathPoint.pointIdx != otherPointIdx) {
                            near = false;
                        }
                    }
                    groupIter = ::kernel::isysGroupForNext(groupIter);
                    if (groupIter == 0)
                        break;
                    animalObj = static_cast<int>(groupIter);
                }
            }
            if (animalObj != 0) {
                ::kernel::isysGroupForExit(animalObj);
            }
        }
    }
    return near;
}
