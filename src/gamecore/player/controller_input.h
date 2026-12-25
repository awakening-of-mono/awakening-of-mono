#pragma once
#include "../ios/isys_accessors.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::mat4_mul_vec4 — the 0x40100e60 COP2 chain

#include <cstdint>
#include <cmath>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/collision/collision_finder_hit_struct.h"

// 0x400419E0 is MANAGER's import OFFSET 0x419e0 over the wrong base; true entry 0x400919E0.
// GLOBAL scope, so this is ::manager::.
namespace manager {
inline int32_t glBegin(int32_t primType);
inline void ResetCharacterObjGeoDynamics(int32_t obj);
}

namespace gamecore {
void initLayoutCharObj(int* obj, std::int32_t flag);
}

namespace gamecore {
extern void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
extern void DebugDispLineCircle(const void* matrix, float f12);
}

// Exact port of processControllerInputWithDeadzone (RETAIL GAMECORE 0x40100538)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40100540 -- class offsets and data at retail addresses (no other change)
// UPGRADED: mods -- processControllerInputWithDeadzone is hookable
inline void processControllerInputWithDeadzone(float moveScale, uint8_t* selfObj, uint8_t* viewObj) {
    AOM_MOD_HOOK(processControllerInputWithDeadzone, moveScale, selfObj, viewObj);
    ::manager::LayoutClass* selfLayout = ::manager::GetLayoutClass(selfObj);
    ::manager::LayoutClass* viewLayout = ::manager::GetLayoutClass(viewObj);

    // 0x4010058c/90: HI16/LO16 on the DATA import padManagerData.
    const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
    float stickX = -((float)pad->leftStickX / 127.5f - 1.0f);  // 0x4010059c
    float stickY = (float)pad->leftStickY / 127.5f - 1.0f;     // 0x401005a4

    float rotInput;
    if ((pad->held & 3) == 0) {  // 0x40100610
        rotInput = 0.0f;
    } else {
        rotInput = (float)pad->rightStickY / 127.5f - 1.0f;  // 0x40100620
    }

    // Calculate stick magnitude for deadzone check
    float stickLenSq = stickX * stickX + stickY * stickY;
    float dirX, dirY;

    if (stickLenSq < 0.15999997f) {
        // Inside deadzone - zero out input
        stickX = 0.0f;
        stickY = 0.0f;
        dirX = 0.0f;
        dirY = 0.0f;
    } else {
        // Outside deadzone - normalize and apply masking
        float stickLen = ::vu0::ps2_sqrtf(stickLenSq);
        float invLen = ::vu0::ps2_div(1.0f, stickLen);
        dirY = stickY * invLen;  // Normalized Y
        dirX = stickX * invLen;  // Normalized X

        if (stickLen <= 1.0f) {
            // Apply dead zone masking (40% threshold)
            float dirXAbs = (dirX < 0.0f) ? -dirX : dirX;
            float dirYAbs = (dirY < 0.0f) ? -dirY : dirY;
            float yThreshold = dirYAbs * 0.39999998f;  // 40% Y threshold
            float xThreshold = dirXAbs * 0.39999998f;  // 40% X threshold

            // X-axis masking
            float stickXAbs = (stickX < 0.0f) ? -stickX : stickX;
            if (xThreshold <= stickXAbs) {
                float sign = (0.0f <= stickX) ? 1.0f : -1.0f;
                if (stickX < 0.0f) {
                    stickX = -stickX;
                }
                dirX = sign * (stickX - xThreshold) * (::vu0::ps2_div(dirX, (dirXAbs - xThreshold)));
            } else {
                dirX = 0.0f;
            }

            // Y-axis masking
            float stickYAbs = (stickY < 0.0f) ? -stickY : stickY;
            if (yThreshold <= stickYAbs) {
                float sign = (0.0f <= stickY) ? 1.0f : -1.0f;
                if (stickY < 0.0f) {
                    stickY = -stickY;
                }
                dirY = sign * (stickY - yThreshold) * (::vu0::ps2_div(dirY, (dirYAbs - yThreshold)));
            } else {
                dirY = 0.0f;
            }
        }
    }

    stickY = dirY;
    stickX = dirX;

    // Process trigger/rotation input with 40% deadzone
    float rotSpeed;
    if (rotInput < 0.0f) {
        if (-0.39999998f < rotInput) {
            rotSpeed = 0.0f;
        } else {
            float excess = -0.39999998f - rotInput;
            rotSpeed = -1.0f * excess * 1.6666665f;
        }
    } else {
        if (rotInput < 0.39999998f) {
            rotSpeed = 0.0f;
        } else {
            float excess = rotInput - 0.39999998f;
            rotSpeed = 1.0f * excess * 1.6666665f;
        }
    }

    // Check if movement threshold is met (0.64 for stick, 0.8 for rotation)
    // Using VU0 intrinsics for vector magnitude calculation
    float vec4[4] = {stickX, 0.0f, stickY, 0.0f};
    // vmul + vaddbc to get dot product (magnitude squared)
    float mag_sq = vec4[0] * vec4[0] + vec4[2] * vec4[2];

    if (mag_sq <= 0.63999987f &&
        ((rotSpeed >= 0.0f && rotSpeed <= 0.79999995f) || (rotSpeed < 0.0f && rotSpeed >= -0.79999995f))) {
        // 4010093C/64/78 HI16+LO16 sect=5 symBase=0x40208DF0 addend 0 -> 0x40208DFC.
        // Not the same cell as renderDebugPlayerInfo's guard (0x40208E00, and an int).
        padMoveSpeedRamp() = 1.0f;  // 40100958/5C/64
    } else {
        padMoveSpeedRamp() = padMoveSpeedRamp() + gcGlobal()->systemDelta;  // 40100940/44/48/50
    }

    // Build movement vector
    alignas(16) uint32_t moveVec[4];  // sp+0x00: GetMoveVectorOnWV stores a whole quadword here
    if (viewLayout == 0) {
        const uint32_t* zu = reinterpret_cast<const uint32_t*>(ZUnitVector);
        moveVec[0] = zu[0];
        moveVec[1] = zu[1];
        moveVec[2] = zu[2];
        moveVec[3] = zu[3];
    } else {
        // Calculate movement direction from input
        float movement_vec[4] = {stickX, 0.0f, stickY, 0.0f};
        float rotation_vec[4] = {0.0f, 0.0f, 0.0f, rotSpeed};
        ::manager::GetMoveVectorOnWV(
            moveScale * 30.0f * padMoveSpeedRamp(),  // 40100974/78
            reinterpret_cast<uint8_t*>(moveVec), reinterpret_cast<const uint8_t*>(movement_vec),
            reinterpret_cast<const uint8_t*>(rotation_vec),
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(viewLayout->nodeMatrices10.addr)));
    }

    // Copy position to destination buffer (offset 0x134 and 0x138)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint32_t* curPos = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    uint32_t* prevPos = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(selfLayout->prevPosPtr.addr));
    prevPos[0] = curPos[0];
    prevPos[1] = curPos[1];
    prevPos[2] = curPos[2];
    prevPos[3] = curPos[3];

    // Add offset to base position
    uint32_t newPos[4];
    ::manager::DEBUG_update_position(
        reinterpret_cast<float*>(newPos),
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(selfLayout->posPtr.addr)));

    // VU0 vector add: newPos = newPos + moveVec
    float* vec_a = (float*)newPos;
    float vec_b[4] = {*(float*)&moveVec[0], *(float*)&moveVec[1], *(float*)&moveVec[2], *(float*)&moveVec[3]};
    vec_a[0] += vec_b[0];
    vec_a[1] += vec_b[1];
    vec_a[2] += vec_b[2];
    vec_a[3] += vec_b[3];

    uint32_t quatAddr = selfLayout->quatPtr.addr;

    // Update state functions
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)));
    ::manager::CallLayoutObjDebugResetFunc(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)));
    gamecore::initLayoutCharObj(reinterpret_cast<int*>(selfObj), 0);

    // Commit changes to target object
    ::manager::LayoutClass* const newLayout = ::manager::GetLayoutClass(selfObj);
    uint8_t* newLayoutBytes = reinterpret_cast<uint8_t*>(newLayout);
    if (newLayoutBytes != nullptr) {
        int iVar7_int = (int)(intptr_t)newLayoutBytes;

        // Update position at offset 0x134
        uint32_t* newPosDst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(newLayout->posPtr.addr));
        newPosDst[0] = newPos[0];
        newPosDst[1] = newPos[1];
        newPosDst[2] = newPos[2];
        newPosDst[3] = newPos[3];

        // Update position at offset 0x40
        reinterpret_cast<uint32_t&>(newLayout->rootPos[0]) = newPos[0];
        reinterpret_cast<uint32_t&>(newLayout->rootPos[1]) = newPos[1];
        reinterpret_cast<uint32_t&>(newLayout->rootPos[2]) = newPos[2];
        reinterpret_cast<uint32_t&>(newLayout->rootPos[3]) = newPos[3];

        // Update rotation at offset 0x30
        reinterpret_cast<uint32_t&>(newLayout->velocity[0]) = (uint32_t)ZeroVector[0];
        reinterpret_cast<uint32_t&>(newLayout->velocity[1]) = (uint32_t)((uint64_t)ZeroVector[0] >> 32);
        reinterpret_cast<uint32_t&>(newLayout->velocity[2]) = ZeroVector[2];
        reinterpret_cast<uint32_t&>(newLayout->velocity[3]) = ZeroVector[3];

        void* chara = reinterpret_cast<void*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(selfObj)));
        ::manager::CharacterClass* const charaObj = reinterpret_cast<::manager::CharacterClass*>(chara);
        if (chara == nullptr) {
            // No animation - use simple movement update.  Disasm-confirmed args
            // (0x40100a78/80): a0=newLayoutBytes (GPR pool), f12=100.0f (FP pool) -- the
            // current code had these in the wrong pool/order and as raw bit patterns.
            ::manager::UpdateLayoutClassSimpleGeometry(newLayoutBytes, 100.0f);
            // GetClothDynamics(objHandle, dt, param2, targetParam, flagParam) -- disasm-
            // confirmed at 0x40100a84-aa4: a0=selfObj, f12=0.01f, f13=100.0f, a1=1, a2=0.
            ::manager::GetClothDynamics(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)), 0.01f, 100.0f, 1,
                                        0);
            ::manager::UpdateLayoutClassPastSimpleGeometry(newLayout);
        } else {
            // Animation-based movement update
            ::manager::UpdateCharacterClassGeometry(reinterpret_cast<uint8_t*>(chara));
            ::manager::charrootdyn_getRegularColFinderPosition(
                &charaObj->collisionFinderPos[0], reinterpret_cast<uint8_t*>(chara),
                reinterpret_cast<const float*>(static_cast<uintptr_t>(newLayout->quatPtr.addr)),
                reinterpret_cast<const float*>(static_cast<uintptr_t>(newLayout->posPtr.addr)));
            ::manager::UpdateCharacterClassPastGeometry(charaObj);
            ::manager::SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)), 1);
        }

        ::manager::SetLayoutClassRootQuaternion(newLayoutBytes,
                                                reinterpret_cast<const float*>(static_cast<uintptr_t>(quatAddr)));
    }
}

// Exact port of updatePlayerCharacterState (RETAIL GAMECORE 0x401001E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401001E8 -- no float argument (ForceAcceptMotion takes 0), retail class offsets, ResetCharacterObjGeoDynamics added, 0x78-byte slide record
// UPGRADED: mods -- updatePlayerCharacterState is hookable
inline void updatePlayerCharacterState(uint32_t charaHandle) {
    AOM_MOD_HOOK(updatePlayerCharacterState, charaHandle);
    int64_t charaAddr = static_cast<int64_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaHandle)))));  // 4010020c
    ::manager::CharacterClass* const chara =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>((int)charaAddr));

    // Store/restore camera effect state
    uint8_t* damageClass =
        reinterpret_cast<uint8_t*>(::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(charaHandle)));
    ::manager::FlushCollisionWork(static_cast<int32_t>(charaHandle));

    ::manager::CharacterClass* charaCls = chara;

    // The 352-byte frame's locals as one array, at the binary's sp offsets.
    alignas(16) uint8_t spArena[0x120] = {};
    uint8_t* const hitRecord = spArena;                                 // sp+0x00: ClipCollisionFinder's hit record
    uint8_t* const hitPos = spArena + 0x40;                             // sp+0x40: the record's hit-position quad
    float* const rayEnd = reinterpret_cast<float*>(spArena + 0x50);     // sp+0x50
    float* const circleMtx = reinterpret_cast<float*>(spArena + 0x60);  // sp+0x60: DebugDispLineCircle's matrix
    // sp+0xA0: SlideCollisionFinder4D's record [0xA0,0x118); DebugDispCollisionDB reads its entry at +0x20.
    uint8_t* const slideRecord = spArena + 0xA0;

    // Choose collision calculation path based on whether p_354 is set
    uint64_t* posSrc;
    if (charaCls->skeleton == 0) {
        // 0x40100288..0x401002b4: a2 = s2 = this function's a0; t0 is the WORD at cc+0x138.
        const uint32_t layout = charaCls->animation.curAnimation.addr;
        ::manager::charrootdyn_getCollisionDB(
            reinterpret_cast<uint32_t*>(&charaCls->collisionFinderCount),                  // a0
            charaCls->characterTypeGroups + charaCls->characterType * 4,                   // a1
            static_cast<int32_t>(charaHandle),                                             // a2
            ::kernel::ps2mem::ps2ptr<const float>(charaCls->layout.posPtr.addr),           // a3
            ::kernel::ps2mem::ps2ptr<const float>(charaCls->layout.prevPosPtr.addr),       // t0
            layout != 0 ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(layout) : nullptr,  // t1
            charaCls->collisionRadius);                                                    // f12
        posSrc = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(charaCls->layout.posPtr.addr));
    } else {
        // Use intermediate bone/skeleton transform at p_4B0
        ::manager::charrootdyn_getRegularColFinderPosition(
            &charaCls->collisionFinderPos[0],  // Bone transform buffer
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(charaAddr))),  // Character work
            reinterpret_cast<const float*>(
                static_cast<uintptr_t>(charaCls->layout.quatPtr.addr)),  // Orientation quaternion
            reinterpret_cast<const float*>(static_cast<uintptr_t>(charaCls->layout.posPtr.addr)));  // Position vector
        // 0x40100254..0x4010027c: a2 = s2 = this function's a0.
        const uint32_t layout = charaCls->animation.curAnimation.addr;
        ::manager::charrootdyn_getCollisionDB(
            reinterpret_cast<uint32_t*>(&charaCls->collisionFinderCount),
            charaCls->characterTypeGroups + charaCls->characterType * 4, static_cast<int32_t>(charaHandle),
            &charaCls->collisionFinderPos[0], &charaCls->prevCollisionFinderPos[0],
            layout != 0 ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(layout) : nullptr, charaCls->collisionRadius);
        posSrc = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(charaCls->layout.posPtr.addr));
    }

    // Copy current position to stack for collision check
    std::memcpy(rayEnd, posSrc, 16);                    // 401002c8 lq / 401002d0 sq 80(sp)
    rayEnd[1] = rayEnd[1] - charaCls->collisionRadius;  // 401002d4..401002e0 lwc1/sub.s/swc1 84(sp)

    // Perform collision ray check from camera to player
    int64_t rayHit = static_cast<int64_t>(reinterpret_cast<uintptr_t>(::manager::ClipCollisionFinder(
        hitRecord,  // Output collision result
        reinterpret_cast<const float*>(static_cast<uintptr_t>(charaCls->layout.posPtr.addr)),  // Camera position
        rayEnd,                                                                                // Player position
        &charaCls->collisionFinderCount)));                                                    // Collision parameters

    if (rayHit == 0) {
        // No collision - set debug line color to green
        glColor4f(0.0f, 1.0f, 0.0f, 1.0f);
    } else {
        // Collision detected - update position and draw debug visualization
        std::memcpy(rayEnd, hitPos, 16);  // 401002f0 lq 64(sp) / 40100304 sq 80(sp)

        // Set up debug rendering
        glEnable(7);
        ::gamecore::DebugDispRadiusIndicator(hitPos, 0x1.999998p-5f /*0x3D4CCCCC, ~0.05f*/, 0.0f, 0.0f, 0.0f);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

        ::kernel::Mat4& circleMatrix = *reinterpret_cast<::kernel::Mat4*>(circleMtx);
        ::kernel::iosUnitMatrix(circleMatrix);
        ::kernel::iosRotMatrixX(circleMatrix, 1.570796251296997f);  // 0x3FC90FDA

        // The hit position becomes the matrix's translation row (sp+0x90).
        std::memcpy(circleMtx + 12, hitPos, 16);
        ::gamecore::DebugDispLineCircle(&circleMatrix, 1.0f);
    }

    glEnable(3);
    glLoadMatrixf(UnitMatrix);       // 0x40100394, a0=UnitMatrix
    ::kernel::iosDlPushLayer(0x17);  // Additional mode
    ::manager::glBegin(1);

    // Push character position matrices
    glVertex3fv(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(charaCls->layout.posPtr.addr)));
    glVertex3fv(rayEnd);

    // Execute rendering pipeline
    glEnd();
    ::kernel::iosDlPopLayer();

    // Update character subsystems
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(charaHandle));
    ::kernel::StabilizeToYRotQuaternion(
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(charaCls->layout.quatPtr.addr)));

    ::manager::ForceAcceptMotion(0.0f, reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(charaAddr)),
                                 charaCls->defaultMotion);
    ::gamecore::ForceAcceptMotionControlChange(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(charaAddr)),
                                               static_cast<uint32_t>(charaCls->defaultControlMode));

    // Copy updated position to p_1070
    posSrc = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(charaCls->layout.posPtr.addr));
    uint64_t posXY = *posSrc;
    uint32_t posZ = *(uint32_t*)(posSrc + 1);
    uint32_t posW = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((int)(std::uintptr_t)posSrc + 0xc));
    reinterpret_cast<int&>(charaCls->suspensionRootPos[0]) = (int)posXY;
    reinterpret_cast<int&>(charaCls->suspensionRootPos[1]) = (int)(posXY >> 32);
    reinterpret_cast<uint32_t&>(charaCls->suspensionRootPos[2]) = posZ;
    reinterpret_cast<uint32_t&>(charaCls->suspensionRootPos[3]) = posW;

    // Adjust Y position by the height at p_384
    charaCls->suspensionRootPos[1] = charaCls->suspensionRootPos[1] - charaCls->scaledRootOffset[1];

    // Update all character state systems.  Five of these were renamed lowercase-first
    // elsewhere in this collapse-case-duplicates pass (tracking_db.py search confirms each);
    // the PascalCase spelling now names nothing.
    uint8_t* charaBytes = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaAddr));
    ::manager::CharacterClass* const charaObj = reinterpret_cast<::manager::CharacterClass*>(charaBytes);
    ::manager::ResetCharacterClassSyncMode(charaBytes);      // Motion update
    ::manager::ResetCharacterClassMotInterpInfo(charaObj);   // Collision update
    ::manager::ResetCharacterClassIKInfo(charaObj);          // Animation frame
    ::manager::ResetCharacterClassFallDownInfo(charaBytes);  // Animation blend
    ::manager::SetCharacterClassWindDynamics(chara,
                                             nullptr);  // Physics/dynamics
    ::manager::DebugResetCharacterObjControlTarget(static_cast<int32_t>(charaHandle),
                                                   static_cast<int32_t>(charaHandle));  // Input processing
    ::manager::ResetCharacterClassCtrlRelationInfos(charaBytes);                        // State machine
    ::manager::resetCharacterClassDynamicsElement(charaBytes);                          // Movement finalize
    ::manager::ResetCharacterClassSlideStatus(charaObj);                                // Render prepare
    ::manager::ResetCharacterClassPositionMemoryInfo(charaBytes);                       // Effects update
    ::manager::ResetCharacterClassWaterStatus(charaBytes);                              // Sound triggers
    ::manager::ResetCharacterClassMotionInterpRootOfs(charaObj, nullptr);               // Event dispatch
    ::manager::ResetCharacterObjGeoDynamics(static_cast<int32_t>(charaHandle));

    // Restore camera effect state
    ResetDamageClass(damageClass);
    ::manager::CallLayoutObjDebugResetFunc(static_cast<int32_t>(charaHandle));

    // Mark character as updated this frame
    charaCls->padControlEnable = 1;

    int64_t slid = ::manager::SlideCollisionFinder4D(
        slideRecord,                                                              // workCtx / output contact point
        ::kernel::ps2mem::ps2ptr<const float>(charaCls->layout.prevPosPtr.addr),  // startPosPtr
        ::kernel::ps2mem::ps2ptr<const float>(charaCls->layout.posPtr.addr),      // endPosPtr
        charaCls->collisionFinder,                                                // params
        nullptr,                                                                  // collObjList
        charaCls->collisionSphere[3],                                             // radius
        0.01f);                                                                   // slideThreshold, 0x3c23d70a

    if (slid != 0) {
        // Ground contact found - update position to contact point
        uint32_t* posDst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(charaCls->layout.posPtr.addr));
        posDst[0] = *(uint32_t*)&slideRecord[0];
        posDst[1] = *(uint32_t*)&slideRecord[4];
        posDst[2] = *(uint32_t*)&slideRecord[8];
        posDst[3] = *(uint32_t*)&slideRecord[12];

        ::gamecore::DebugDispRadiusIndicator(slideRecord, 0x1.999998p-4f /*0x3DCCCCCC, ~0.1f*/, 0.0f, 0.0f, 0.0f);
        ::manager::DebugDispCollisionDB(reinterpret_cast<::manager::SlideCollisionResult*>(slideRecord)->collResult, 0);
    }

    // Final character state updates
    ::manager::GetCharaVCollisionStatus(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(charaAddr)));
    ::manager::charrootdyn_getChainStatus(static_cast<int32_t>(charaHandle));
}

// Exact port of debugObjectListSelector (RETAIL GAMECORE 0x40104F38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401048C0 -- the context initialisation and the header line are gone
// UPGRADED: mods -- debugObjectListSelector is hookable
// UNRECOVERABLE: retail never initialises the kprintf context at sp+0 (only the selected row sets its colour), so
// its other fields are stack leftovers.  CHOICE: a zeroed buffer -- tie-breaker: no value is derivable.
// No argument is read. The selection index is the GAMECORE cell .data+0x1A4.
inline std::uintptr_t debugObjectListSelector() {
    AOM_MOD_HOOK(debugObjectListSelector);
    alignas(16) uint8_t ctxBuf[64] = {};  // sp+0..0x3F
    void* const ctx = ctxBuf;

    int32_t* const sel = &debugObjectListSelection();
    int32_t count = 0;
    int32_t last = 0;
    for (int32_t n = ::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
         n != 0; ++count) {  // 40104944
        last = n;            // 40104964 lw s0,0(v0), folded
        n = ::kernel::isysGroupForNext(n);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    if (!(*sel < count))
        *sel = 0;  // 4010498c slt / beql + delay-slot sw

    int32_t i = 0;
    int32_t cur = 0;
    std::uintptr_t picked = 0;
    for (int32_t n = ::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
         n != 0; n = ::kernel::isysGroupForNext(n)) {  // 4010499c / 40104a24
        cur = n;                                       // 401049bc / 40104a34, folded
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)));
        if (i == *sel) {
            ::manager::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f,
                                                 *reinterpret_cast<::manager::KPrintfContext*>(ctx), 0);
            ::manager::kprintfContext(
                ctx, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strL2GoToFmt)),
                lc->name.addr);
        }
        if (i == *sel)
            picked = static_cast<uint32_t>(cur);  // 40104a28 movz s6,s3 (re-reads the cell)
        ++i;
    }
    if (cur != 0)
        ::kernel::isysGroupForExit(cur);
    return picked;
}

// Counter for teleport operations
static int32_t g_teleport_counter = 0;

void reset_game_camera(char* camera);

inline void* get_main_cameraman();
inline void reset_game_camera(char* camera);
// Exact port of teleportCharacterToTarget (RETAIL GAMECORE 0x401050A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40104A78 -- character class offsets
// UPGRADED: mods -- teleportCharacterToTarget is hookable
inline void teleportCharacterToTarget(void* charaObj, void* targetObj) {
    AOM_MOD_HOOK(teleportCharacterToTarget, charaObj, targetObj);
    // Get source character info
    ::manager::LayoutClass* targetLayout = ::manager::GetLayoutClass(static_cast<uint8_t*>(targetObj));
    uint8_t* targetLayoutBytes = reinterpret_cast<uint8_t*>(targetLayout);
    ::manager::LayoutClass* targetLayoutView = reinterpret_cast<::manager::LayoutClass*>(targetLayoutBytes);
    if (targetLayoutBytes == 0) {
        return;
    }

    // Read source position from offset 0x134
    uint64_t* targetPos = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(targetLayout->posPtr.addr));
    uint32_t posZ = *(uint32_t*)(targetPos + 1);  // Z component
    uint32_t posW = *::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<std::uint32_t>((int)(std::uintptr_t)targetPos + 0xc));  // W component
    uint32_t posX = (uint32_t)*targetPos;                                   // X component
    float raisedY = (float)((uint64_t)*targetPos >> 32) + 10.0f;            // Y + 10.0 offset

    // Store source orientation for later
    uint32_t targetQuatAddr = targetLayout->quatPtr.addr;

    // Update character state systems
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)));
    ::manager::CallLayoutObjDebugResetFunc(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)));
    gamecore::initLayoutCharObj(reinterpret_cast<int*>(charaObj), 0);

    // Get destination character info
    uint8_t* selfLayoutBytes = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj)));
    ::manager::LayoutClass* selfLayoutView = reinterpret_cast<::manager::LayoutClass*>(selfLayoutBytes);
    ::manager::LayoutClass* selfLayoutObj = selfLayoutView;
    if (selfLayoutBytes != 0) {
        ::manager::LayoutClass* selfLayout = selfLayoutObj;

        // Write position to offset 0x134 (main position)
        uint32_t* selfPos = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
        selfPos[0] = posX;                  // X
        selfPos[1] = *(uint32_t*)&raisedY;  // Y + 10.0
        selfPos[2] = posZ;                  // Z
        selfPos[3] = posW;                  // W

        // Copy to offset 0x40-0x4c (secondary position)
        reinterpret_cast<uint32_t&>(selfLayout->rootPos[0]) = posX;
        selfLayout->rootPos[1] = raisedY;
        reinterpret_cast<uint32_t&>(selfLayout->rootPos[2]) = posZ;
        reinterpret_cast<uint32_t&>(selfLayout->rootPos[3]) = posW;

        // Copy orientation from global RAM state (0x33040-0x3304c)
        uint64_t zeroXY = ZeroVector[0];
        uint32_t zeroZ = ZeroVector[2];
        uint32_t zeroW = ZeroVector[3];
        reinterpret_cast<int&>(selfLayout->velocity[0]) = (int)zeroXY;
        reinterpret_cast<int&>(selfLayout->velocity[1]) = (int)(zeroXY >> 32);
        reinterpret_cast<uint32_t&>(selfLayout->velocity[2]) = zeroZ;
        reinterpret_cast<uint32_t&>(selfLayout->velocity[3]) = zeroW;

        // Update animation/movement systems based on character type
        uintptr_t charaAddr =
            reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)));
        ::manager::CharacterClass* const chara = reinterpret_cast<::manager::CharacterClass*>(charaAddr);
        if (charaAddr == 0) {
            // Simple character (no animation work) -- same disasm-confirmed shape as the
            // sibling call in processControllerInputWithDeadzone above.
            ::manager::UpdateLayoutClassSimpleGeometry(selfLayoutBytes, 100.0f);
            ::manager::GetClothDynamics(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)), 0.01f, 100.0f, 1,
                                        0);
            ::manager::UpdateLayoutClassPastSimpleGeometry(selfLayoutObj);
        } else {
            // Animated character - update bone transforms
            ::manager::UpdateCharacterClassGeometry(reinterpret_cast<uint8_t*>(charaAddr));
            ::manager::charrootdyn_getRegularColFinderPosition(
                &chara->collisionFinderPos[0], reinterpret_cast<uint8_t*>(charaAddr),
                reinterpret_cast<const float*>(static_cast<uintptr_t>(selfLayout->quatPtr.addr)),
                reinterpret_cast<const float*>(static_cast<uintptr_t>(selfLayout->posPtr.addr)));
            ::manager::UpdateCharacterClassPastGeometry(chara);
            ::manager::SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)), 1);
        }

        // Finalize character state
        ::manager::SetLayoutClassRootQuaternion(selfLayoutBytes,
                                                reinterpret_cast<const float*>(static_cast<uintptr_t>(targetQuatAddr)));
    }

    // Increment teleport counter
    g_teleport_counter = g_teleport_counter + 1;

    void* cameraman = get_main_cameraman();
    void* gameCamera = get_game_camera(cameraman);
    reset_game_camera(reinterpret_cast<char*>(gameCamera));
}

namespace manager {
inline float GAMEUTIL_get_dist_ratio(float val, float near, float far);
}
