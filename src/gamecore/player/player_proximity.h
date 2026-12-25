#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../ai/ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {
int32_t normalizeAndClampDirectionYawPitch(void* dirOut, float* yawOut, float* pitchOut, const float* srcVec,
                                           float defaultYaw);
inline bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents);
}

// Exact port of checkPlayerProximityAndCollision (RETAIL GAMECORE 0x4019AA88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018CC50 -- container tail offsets; kite path points in the 0x5A0 bat layout
// UPGRADED: mods -- checkPlayerProximityAndCollision is hookable
inline int32_t checkPlayerProximityAndCollision(const ::gamecore::BatWork* playerState) {
    AOM_MOD_HOOK(checkPlayerProximityAndCollision, playerState);
    using namespace vu0;

    // Load proximity check flag from player state (+0x2c offset)
    int32_t proximityEnabled = playerState->isLeader;

    if (proximityEnabled != 0) {
        // Proximity check path

        // Get collision object list (jal 0x40019690 = isysGroupForFirst).  a0 is the literal
        // constant 0x40209274 (gcGlobalVar+0x274, reloc-confirmed -- see
        // ai/steering_params_and_pair_search.h for the same constant).
        int32_t currentEntry = ::kernel::isysGroupForFirst(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));

        bool matchFound = true;    // s2 = assume match until proven otherwise
        int32_t lastObjectId = 0;  // s3

        // Iterate over collision objects
        while (currentEntry != 0) {
            lastObjectId = currentEntry;
            int32_t prevEntry = currentEntry;

            // Get object data from ID (jal 0x40089f28 = manager::GetScriptCharacterClass)
            ::manager::ScriptCharacterClass* objectData = ::manager::GetScriptCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastObjectId)));

            // 4-byte field (the cell GetSCRCharaAIWorkPtr reads).
            const std::uint32_t collisionTypeAddr = objectData->aiWork.addr;
            ::gamecore::BatWork* const collisionTypeAddrObj =
                ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(collisionTypeAddr);
            ::gamecore::BatWork* collisionType = collisionTypeAddrObj;

            if (collisionTypeAddr != 0) {
                // Check collision type value (+0 offset)
                int32_t typeValue = collisionType->animal.type;
                if (typeValue == 4) {
                    // Check collision subtype (+8 offset)
                    int32_t subType = collisionType->animal.group08;
                    int32_t playerType = playerState->animal.group08;

                    if (subType == playerType && subType != -1) {
                        // Check collision ID matching
                        int32_t collisionId1 = collisionType->curPathPoint.pointIdx;
                        int32_t playerId1 = playerState->nextPathPoint.pointIdx;
                        int32_t playerId2 = playerState->pendingNextPathPoint.pointIdx;

                        if (playerId1 != collisionId1 && playerId2 != collisionId1) {
                            // Compare collision flags (+0x1ac offset = 428)
                            int32_t collisionFlags = collisionType->mode;
                            int32_t playerFlags = playerState->mode;

                            if (collisionFlags != playerFlags) {
                                matchFound = false;
                            }

                            // Compare player collision ID
                            int32_t playerCollisionId = playerState->curPathPoint.pointIdx;
                            if (playerCollisionId != collisionId1) {
                                matchFound = false;
                            }
                        }
                    }
                }
            }

            // Get next entry in list (jal 0x40019c50 = isysGroupForNext)
            currentEntry = ::kernel::isysGroupForNext(prevEntry);
        }

        // Finalize (jal 0x40019d38 = isysGroupForExit).  Disasm-confirmed: the argument is the
        // last LOADED objectId (s3), not the entry pointer isysGroupForFirst/Next returned (s0).
        if (lastObjectId != 0) {
            ::kernel::isysGroupForExit(lastObjectId);
        }

        // Return early if no match found
        if (!matchFound) {
            return 0;
        }

        // Load collision check flag from player state (+0x270 offset = 624)
        int32_t collisionCheckEnabled = playerState->playerNearPointLatch;

        if (collisionCheckEnabled != 0) {
            // Load target object from player state (+0x20 offset = 32)
            const ::gamecore::BatEditWorkInitData* targetObject = playerState->editWorkInitData.get();

            // Load player position from state (+0x40 offset = 64)
            vec4f playerPos = load(playerState->playerAIParam.pos);

            vec4f refPos = load(playerState->curPathPoint.pos);

            // Compute distance vector (vsub.xyzw)
            vec4f distVec = vsub(playerPos, refPos);

            // Compute distance squared using VU0 (vmul.xyz + vaddbc sum)
            vec4f distSq = vmul(distVec, distVec);

            // Sum X + Y + Z into X component (vaddbc.x.y then vaddbc.x.z)
            distSq.x = distSq.x + distSq.y;  // vaddbc.x.y
            distSq.x = distSq.x + distSq.z;  // vaddbc.x.z

            // Extract distance squared from VU0 register X (qmfc2)
            float distanceSq = distSq.x;

            // Load collision radius from target object (+0x30 offset = 48)
            float collisionRadius = targetObject->attackEventEndDist;

            // Compute radius squared
            float radiusSq = collisionRadius * collisionRadius;

            // in-range (distanceSq <= radiusSq) yields v0=0, out-of-range yields v0=1 -- the
            // inverse of the naive reading.  Traced by simulation, not guessed.
            return (distanceSq <= radiusSq) ? 0 : 1;
        } else {
            return 0;
        }

    } else {
        // Alternative proximity check path (non-VU0)
        // Load state flags from player (+0x28, +0x30 offsets)
        int32_t flag1 = playerState->leaderObj;
        if (flag1 == 0) {
            return 0;
        }

        // address -- ps2ptr maps a PS2 0 into the 0x30000000 shadow, which is not nullptr.
        const uint32_t otherObjectAddr = playerState->leaderWork.addr;
        ::gamecore::BatWork* const otherObjectAddrObj = ::kernel::ps2mem::ps2ptr<::gamecore::BatWork>(otherObjectAddr);
        if (otherObjectAddr == 0) {
            return 0;
        }
        const ::gamecore::BatWork* otherObject = otherObjectAddrObj;

        // Check state values (+0x1a0, +0x19c offsets)
        int32_t stateVal1 = playerState->prevRequest;
        int32_t stateVal2 = playerState->state;

        if (stateVal1 == 4 || stateVal2 == 4) {
            return 0;
        }

        // symmetric -- only otherId1 returns 1 on a match; otherId2/otherId3/an equal otherId4
        // all return 0.  Traced by simulation; the asymmetry is real, not a transcription error.
        int32_t playerId = playerState->curPathPoint.pointIdx;
        int32_t otherId1 = otherObject->prevPathPoint.pointIdx;
        if (otherId1 == playerId) {
            return 1;
        }
        int32_t otherId2 = otherObject->curPathPoint.pointIdx;
        if (otherId2 == playerId) {
            return 0;
        }
        int32_t otherId3 = otherObject->nextPathPoint.pointIdx;
        if (otherId3 == playerId) {
            return 0;
        }
        int32_t otherId4 = otherObject->pendingNextPathPoint.pointIdx;
        return (otherId4 != playerId) ? 1 : 0;
    }
}

#include "../camera/camera_target_proximity.h"
