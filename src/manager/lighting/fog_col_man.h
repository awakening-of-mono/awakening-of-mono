#pragma once
#include "../../kernel/isys/sheet_header_struct.h"
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2lowp (sub-64KB main-RAM globals)
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport (SH_FsEffectDEFAULT)
#include <cstring>                                 // std::strstr / std::strcmp / std::memcpy
#include "../../kernel/math/vu0_intrinsics.h"      // vu0::vec4f + the VU0 macro-op helpers
#include "fog_col_man_struct.h"
#include "../effects/fs_effect_rec_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "../particle/particle_effect_struct.h"
#include "../render/fog_cell_params_struct.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion — the KERNEL DATA import
                                                   // the reloc at 0x4026A990/98 names

namespace manager {

inline int getFogNearDist();
inline int getFogFarDist();
inline int getFogNearRate();
inline int getFogFarRate();

inline int32_t getFogNearDist();
inline int32_t getFogFarDist();
inline int32_t getFogNearRate();
inline int32_t getFogFarRate();
// Exact port of ExecFogColMan (RETAIL MANAGER 0x40271810)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026A3E0 -- the fs effect record is 0x60 bytes
// UPGRADED: mods -- ExecFogColMan is hookable
inline void ExecFogColMan(int64_t cameraPtr) {
    AOM_MOD_HOOK(ExecFogColMan, cameraPtr);
    FogColMan* const fogRec = fogColMan();
    uint32_t& fogFlags = fogRec->flags;                                               // was uRam00001740
    int32_t& fogManCountC = fogRec->activeCount;                                      // was iRam00001744
    uint32_t& fogNearDistV = reinterpret_cast<uint32_t&>(fogRec->stageFog.nearDist);  // was uRam00001708
    uint32_t& fogFarDistV = reinterpret_cast<uint32_t&>(fogRec->stageFog.farDist);    // was uRam0000170c
    float& fogOffsetV = fogRec->stageFog.offset;                                      // was fRam00001710
    uint32_t& fogNearRateV = reinterpret_cast<uint32_t&>(fogRec->stageFog.nearRate);  // was uRam00001714
    uint32_t& fogFarRateV = reinterpret_cast<uint32_t&>(fogRec->stageFog.farRate);    // was uRam00001718
    uint32_t& fogModeWord = reinterpret_cast<uint32_t&>(fogRec->stageFog.fogMode);    // was uRam0000172c
    // isysAddGroupWithLinkParam is still called UNQUALIFIED at :138 and must stay.
    extern void isysAddGroupWithLinkParam(int32_t obj, int32_t group, int32_t p3, int32_t p4);
    extern int32_t DldSysUndefSymbol;
    const uint8_t& fogColR = fogRec->stageFog.colorR;  // was bRam000016fe
    const uint8_t& fogColG = fogRec->stageFog.colorG;  // was bRam000016ff
    const uint8_t& fogColB = fogRec->stageFog.colorB;  // was bRam00001700

    // getFogUnderWater() returns int* pointing to the fog state field
    int32_t* fogStatePtr = getFogUnderWater();
    *fogStatePtr = 0;

    int32_t fogManCount = fogManCountC;

    // Clean up inactive managers if dirty flag is set
    if ((fogFlags & kFogColManChanged) != 0) {
        if ((fogFlags & kFogColManRemoved) != 0) {
            // Iterate active fog managers (group base+0xA0 = 0x4031C950)
            int32_t node = ::kernel::isysGroupForFirst(kFogGroupActive_A0);
            // Host isysGroupForFirst returns objDataPtr directly (PS2's lw at offset 0 is already applied)
            int32_t lastObj = node;

            while (node != 0) {
                lastObj = node;
                const uint32_t obj = static_cast<uint32_t>(lastObj);
                FogColClass* const workPtr =
                    (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kFogColObj)
                        ? &::kernel::ps2mem::ps2ptr<FogColObj>(obj)->fogCol20
                        : ::kernel::ps2mem::ps2ptr<FogColClass>(0u);

                // Check for inactive flag (bit 13 at +0x40)
                if ((workPtr->flags & kFogColTransient) != 0) {
                    workPtr->flags = 0;
                    isysAddGroupWithLinkParam(lastObj, kFogGroupPool_98, 0, 0);  // -> pool (+0x98)
                    ::kernel::_isysDeleteGroup(lastObj, kFogGroupActive_A0, 0);  // out of active (+0xA0)
                }

                node = ::kernel::isysGroupForNext(node);
            }

            if (lastObj != 0) {
                ::kernel::isysGroupForExit(lastObj);
            }
        }

        // Recount active fog managers
        fogManCountC = 0;
        int32_t node = ::kernel::isysGroupForFirst(kFogGroupActive_A0);
        int32_t count = 0;
        int32_t last = 0;

        while (node != 0) {
            last = node;  // 400ba50c lw s0,0(v0)
            node = ::kernel::isysGroupForNext(node);
            count++;
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);  // 400ba518..20

        fogManCount = count;
    }

    fogManCountC = fogManCount;

    uint8_t* const cameraObj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cameraPtr));
    float* camPosPtr = reinterpret_cast<float*>(get_camera_position(cameraObj));
    float camPos[4];
    camPos[0] = camPosPtr[0];
    camPos[1] = camPosPtr[1];
    camPos[2] = camPosPtr[2];
    camPos[3] = camPosPtr[3];

    float* camDirPtr = reinterpret_cast<float*>(get_camera_direction(cameraObj));
    float camDir[4];
    camDir[0] = camDirPtr[0];
    camDir[1] = camDirPtr[1];
    camDir[2] = camDirPtr[2];
    camDir[3] = camDirPtr[3];

    int32_t* const activeFogManagers = fogRec->activeClasses;
    int32_t activeCount = 0;

    int32_t lastObj = 0;  // 400ba544 s5 = 0
    int32_t node = ::kernel::isysGroupForFirst(kFogGroupActive_A0);

    if (node != 0) {
        lastObj = node;

        do {
            FogColClass* workPtr = nullptr;
            if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(lastObj))->type ==
                ::kernel::kFogColObj) {
                workPtr = &::kernel::ps2mem::ps2ptr<FogColObj>(static_cast<uint32_t>(lastObj))->fogCol20;
            }

            if (workPtr != nullptr && workPtr->available != 0) {  // 0x400BA59C lw v0,128(s0)
                float delta[4];
                delta[0] = workPtr->position[0] - camPos[0];
                delta[1] = workPtr->position[1] - camPos[1];
                delta[2] = workPtr->position[2] - camPos[2];
                delta[3] = workPtr->position[3] - camPos[3];

                float distSq = delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2];
                float maxDist = workPtr->rangeSq;
                workPtr->distanceSq = distSq;

                if (distSq < maxDist) {
                    // Test if camera is inside fog volume
                    float matrix[64];
                    // 0x400BA5D8/DC/E0: a0 = sp+32 (the matrix), a1 = s0+0x10 (vec10, the
                    // quaternion), a2 = s0 (vec00, the position).  ::kernel:: -- the reloc
                    // at 0x400BA5E4 is a sect=0 runtime-linked import to 0x4000FA90.
                    ::kernel::GetInverseMatrixFromQuaternionPos(matrix, workPtr->quaternion, workPtr->position);

                    bool isInside = false;
                    uint32_t volumeType = workPtr->flags;  // 0x400BA5EC lw v1,64(s0)

                    if ((volumeType & kFogColBall) != 0) {
                        float weight = GetRateInOutEllipticalSphereVolumeWithInverseMatrix(
                            matrix, camPos, workPtr->inRange, workPtr->outRange);
                        workPtr->rate = weight;
                        if (weight >= 0.0f) {
                            isInside = true;
                        }
                    } else if ((volumeType & kFogColBox) != 0) {
                        float weight = GetRateInOutCubeVolumeWithInverseMatrix(matrix, camPos, workPtr->inRange,
                                                                               workPtr->outRange);
                        workPtr->rate = weight;
                        if (weight >= 0.0f) {
                            isInside = true;
                        }
                    }

                    if (isInside) {
                        activeFogManagers[activeCount++] =
                            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(workPtr));
                    }
                }
            }

            node = ::kernel::isysGroupForNext(node);
            if (node == 0)
                break;
            lastObj = node;  // Host returns objDataPtr directly
        } while (true);
    }

    if (lastObj != 0) {                       // 400ba66c beq s5,zero
        ::kernel::isysGroupForExit(lastObj);  // 400ba674
    }

    // Apply fog effects
    if (activeCount == 0) {
        // No fog managers active: apply default fog
        if ((fogFlags & kFogColManDefaultApplied) == 0) {
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogNearDist())) = fogNearDistV;
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogFarDist())) = fogFarDistV;
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogNearRate())) = fogNearRateV;
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogFarRate())) = fogFarRateV;
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(getFogOffset())) =
                static_cast<int32_t>(fogOffsetV);
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorR())) =
                static_cast<uint32_t>(fogColR);
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorG())) =
                static_cast<uint32_t>(fogColG);
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(getFogColorB())) =
                static_cast<uint32_t>(fogColB);

            // 0x400BA700..0x400BA720: the SH_FsEffectDEFAULT import, null while it still equals
            // *(DldSysUndefSymbol).
            const int32_t shAddr = static_cast<int32_t>(::kernel::xff_import::resolveImport("SH_FsEffectDEFAULT"));
            const int32_t shDefault = ((DldSysUndefSymbol ^ shAddr) != 0) ? shAddr : 0;

            if ((fogModeWord & 2) != 0) {
                *getFogUnderWater() = 1;
            }

            if (shDefault != 0) {  // 0x400BA734
                const int32_t table = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(shDefault))
                        ->dataAdrs);                                   // 0x400BA73C
                const int32_t index = fogRec->stageFog.fsEffectIndex;  // 0x400BA748
                if (table != 0 && index != -1) {
                    fsEffectSetParam(table + index * 96);  // retail 0x40271B84..94: the 0x60 record
                }
            }

            fogFlags |= kFogColManDefaultApplied;
        }

        ::fsEffectDefault();  // 0x400BA778, MANAGER 0x4020D2C0 -- body at GLOBAL scope here
    } else {
        // Insertion sort, ascending on +0x48: 0x400BA7D0 c.olt.s f1(current),f0(prev) shifts
        // while the current one is the smaller.
        if (activeCount > 1) {
            for (int32_t i = 1; i < activeCount; i++) {
                int32_t current = activeFogManagers[i];
                float currentPriority = ::kernel::ps2mem::ps2ptr<FogColClass>(static_cast<uint32_t>(current))->rangeSq;

                int32_t j = i - 1;
                while (
                    j >= 0 &&
                    currentPriority <
                        ::kernel::ps2mem::ps2ptr<FogColClass>(static_cast<uint32_t>(activeFogManagers[j]))->rangeSq) {
                    activeFogManagers[j + 1] = activeFogManagers[j];
                    j--;
                }
                activeFogManagers[j + 1] = current;
            }
        }

        blendFogLayers(kFogColMan, activeCount, camPos, camDir);
        fogFlags &= ~kFogColManDefaultApplied;
    }

    fogFlags &= ~kFogColManChanged;
    foginterp();
}

void gluGetLookAtPosition(float* out, float distance);

// Exact port of NewCreateFogColClass (PREVIEW MANAGER 0x4026A8B8)
// UPGRADED: mods -- NewCreateFogColClass is hookable
inline int32_t NewCreateFogColClass(int32_t lightMgr, uint32_t flags, int32_t name) {
    AOM_MOD_HOOK(NewCreateFogColClass, lightMgr, flags, name);
    FogColClass* fogClass = nullptr;  // s0
    int32_t lastObj = 0;              // s1

    // Host isysGroupForFirst returns objDataPtr directly, so the binary's `lw s1,0(v0)` at
    // 0x400BA90C is already applied — same convention as ExecFogColMan above.
    int32_t link = ::kernel::isysGroupForFirst(lightMgr + static_cast<int32_t>(offsetof(FogColMan, poolGroup)));
    if (link != 0) {
        lastObj = link;
        uint8_t* obj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastObj));
        if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kFogColObj)
            fogClass = &reinterpret_cast<FogColObj*>(obj)->fogCol20;
        ::kernel::isysAddGroupWithLinkParam(lastObj, lightMgr + static_cast<int32_t>(offsetof(FogColMan, activeGroup)),
                                            0,
                                            0);  // 400ba928
        ::kernel::_isysDeleteGroup(lastObj, lightMgr + static_cast<int32_t>(offsetof(FogColMan, poolGroup)),
                                   0);  // 400ba938
        ::kernel::ps2mem::ps2ptr<FogColMan>(static_cast<uint32_t>(lightMgr))->flags |= kFogColManAdded;
    }
    if (lastObj != 0)
        ::kernel::isysGroupForExit(lastObj);  // 400ba954
    if (fogClass == nullptr)
        return 0;

    fogClass->flags = flags | (kFogColTransient | kFogColFixed | kFogColBall);  // 400ba98c

    float camPos[4];
    gluGetLookAtPosition(camPos, 8.0f);                           // 400ba988
    std::memcpy(fogClass->position, camPos, 16);                  // 400ba9ac
    std::memcpy(fogClass->quaternion, ::IdentityQuaternion, 16);  // 400ba9b8

    float defCol[4];
    std::memcpy(defCol, reinterpret_cast<const void*>(&fogColClassDefaultColor()), 16);
    std::memcpy(fogClass->inRange, defCol, 16);  // 400ba9c4
    // vmulbc.xyzw.x vf5,vf5,vf6 — all four lanes scaled by 0x3FA66666.
    const float scaled[4] = {defCol[0] * 1.3f, defCol[1] * 1.3f, defCol[2] * 1.3f, defCol[3] * 1.3f};
    std::memcpy(fogClass->outRange, scaled, 16);  // 400ba9d4

    fogClass->nearRate = 255.0f;
    fogClass->dirColorB = 0xff;
    fogClass->nearDist = 35.0f;
    fogClass->farDist = 65000.0f;
    fogClass->farRate = 62.0f;
    fogClass->unused_fogParam10 = 0.5f;
    fogClass->colorR = 0xff;
    fogClass->colorG = 0;
    fogClass->colorB = 0;
    fogClass->dirColorR = 0;
    fogClass->dirColorG = 0;
    fogClass->offset = 0.0f;
    fogClass->distanceSq = 0.0f;

    float m = fogClass->outRange[0];
    if (m < fogClass->outRange[1])
        m = fogClass->outRange[1];
    if (m < fogClass->outRange[2])
        m = fogClass->outRange[2];
    fogClass->name = name;
    // vmul.xyz then vaddbc.x.y + vaddbc.x.z on a splatted lane: x = m*m + m*m + m*m.
    fogClass->rangeSq = m * m + m * m + m * m;
    return 1;
}

// Exact port of getOutSideVectorXYZSquare (PREVIEW MANAGER 0x4026b678):
// UPGRADED: mods -- getOutSideVectorXYZSquare is hookable
inline float getOutSideVectorXYZSquare(const uint8_t* lightWork) {
    AOM_MOD_HOOK(getOutSideVectorXYZSquare, lightWork);
    // Its one caller is the e3demo GRPTOOLS fog object tool (0x740), which passes a FogColClass and stores the
    // result to rangeSq.
    const FogColClass* const fogClass = reinterpret_cast<const FogColClass*>(lightWork);
    float x = fogClass->outRange[0];
    float y = fogClass->outRange[1];
    float z = fogClass->outRange[2];
    float maxVal = x;
    if (x < y)
        maxVal = y;
    if (z > maxVal)
        maxVal = z;
    // VU0: vmul + vaddbc.y + vaddbc.z = sum of 3 identical squared components
    return maxVal * maxVal * 3.0f;
}

// Exact port of InitFogColMan (PREVIEW MANAGER 0x4026B0D8)
// UPGRADED: mods -- InitFogColMan is hookable
inline void InitFogColMan() {
    AOM_MOD_HOOK(InitFogColMan);
    FogColMan* const base = fogColMan();            // 400bb0dc/e4
    std::memset(base, 0, 0x2B0);                    // 400bb0f4 memset(s0, 0, 688)
    int32_t* fogTable = &base->activeClasses[127];  // 400bb100 v0 = s0+672
    for (int32_t i = 127; i >= 0; --i) {            // 400bb108 v1--, 400bb11c bgez
        *fogTable = 0;                              // 400bb10c sw zero,0(v0)
        --fogTable;                                 // 400bb120 addiu v0,v0,-4
    }
    const int32_t b = kFogColMan;
    ::kernel::isysInitGroup(b + static_cast<int32_t>(offsetof(FogColMan, poolGroup)));   // 400bb124 jal 0x40019bd8
    ::kernel::isysInitGroup(b + static_cast<int32_t>(offsetof(FogColMan, namedGroup)));  // 400bb12c jal 0x40019bd8
    ::kernel::isysInitGroup(b +
                            static_cast<int32_t>(offsetof(FogColMan, activeGroup)));  // 400bb140 j   0x40019bd8 (tail)
}

// Exact port of SetInitFogColClassFromStageData (PREVIEW MANAGER 0x4026B450)
// UPGRADED: mods -- SetInitFogColClassFromStageData is hookable
inline void SetInitFogColClassFromStageData(const uint8_t* stageData) {
    AOM_MOD_HOOK(SetInitFogColClassFromStageData, stageData);
    FogColClass* const fogCol = &fogColMan()->stageFog;
    const FogCellParams* const params = reinterpret_cast<const FogCellParams*>(stageData);

    fogCol->nearDist = params->nearDist;
    fogCol->farDist = params->farDist;
    fogCol->nearRate = params->nearRate;
    fogCol->farRate = params->farRate;
    fogCol->offset = static_cast<float>(params->offset);
    fogCol->colorR = static_cast<uint8_t>(params->colorR);
    fogCol->colorG = static_cast<uint8_t>(params->colorG);
    fogCol->colorB = static_cast<uint8_t>(params->colorB);
}

// Exact port of GetFogColClass (PREVIEW MANAGER 0x4026B640):
// UPGRADED: mods -- GetFogColClass is hookable
inline FogColClass* GetFogColClass(int objPtr) {
    AOM_MOD_HOOK(GetFogColClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kFogColObj
               ? &::kernel::ps2mem::ps2ptr<FogColObj>(o)->fogCol20
               : nullptr;
}

// Exact port of GetGeoDispClass (PREVIEW MANAGER 0x4026b780):
// UPGRADED: mods -- GetGeoDispClass is hookable
inline GeoDispClass* GetGeoDispClass(int objPtr) {
    AOM_MOD_HOOK(GetGeoDispClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kGeoDispObj
               ? &::kernel::ps2mem::ps2ptr<GeoDispObj>(o)->geoDisp20
               : nullptr;
}

inline bool IsFullFixFormat(uint32_t value);

constexpr int32_t kFogColGroupPool_98 = static_cast<int32_t>(cell::manager::fogColGroupPool);
constexpr int32_t kFogColGroupNamed_9C = static_cast<int32_t>(cell::manager::fogColGroupNamed);
constexpr int32_t kFogColGroupActive_A0 = static_cast<int32_t>(cell::manager::fogColGroupActive);

// Exact port of applyFogColLayoutCommand (PREVIEW MANAGER 0x4026AAC0)
// Name invented: not in the binary
// UPGRADED: mods -- applyFogColLayoutCommand is hookable
inline int32_t applyFogColLayoutCommand(int32_t work, int32_t def, int32_t src) {
    AOM_MOD_HOOK(applyFogColLayoutCommand, work, def, src);
    using namespace vu0;

    FogColClass* const w = ::kernel::ps2mem::ps2ptr<FogColClass>(static_cast<uint32_t>(work));
    const AnimObjResourceNode* const d =
        ::kernel::ps2mem::ps2ptr<const AnimObjResourceNode>(static_cast<uint32_t>(def));
    const ObjectAnimationFrame* const s =
        ::kernel::ps2mem::ps2ptr<const ObjectAnimationFrame>(static_cast<uint32_t>(src));

    // Colour bytes below: the unsigned float->int sequence (c.ole.s 2^31); its 0x80000000 OR
    // misses the low byte the sb stores.

    const int32_t type = d->nodeType;               // 400BAAD4 lw a3,0(t0)
    if (static_cast<uint32_t>(type - 15) >= 18u) {  // 400BAAD8/DC/E0
        return 0;                                   // 400BAAE4 a0 = 0
    }

    if (type == ::manager::kAnimTrackFogAnim) {
        // 400BADF0..400BAE3C -- the position/orientation command.
        const uint32_t f = w->flags;  // 400BADF0
        if ((f & kFogColPlaced) != 0)
            return 0;                                               // 400BADF4/F8 + a0 = 0
        w->flags = f | kFogColPlaced;                               // 400BAE00/08
        std::memcpy(w->position, s->fogColPlace.position, 16);      // 400BAE1C/20 lq/sq
        std::memcpy(w->quaternion, s->fogColPlace.quaternion, 16);  // 400BAE24/2C lq/sq
        // 400BAE30..3C: the quad at src+0x30 halved into work+0x20 (vf6.x = 0x3F000000).
        store(w->inRange, vmulbc_x(load(s->fogColPlace.range), vec4f{0.5f, 0.0f, 0.0f, 0.0f}));
    } else if (type == ::manager::kAnimTrackFogColExtent) {
        // 400BADB8..400BADE8 -- the extent command.
        w->flags = w->flags | kFogColExtent;  // 400BADB8/CC/D0
        store(w->outRange, vmulbc_x(load(s->fogColPlace.range), vec4f{0.5f, 0.0f, 0.0f, 0.0f}));
    } else if (type == ::manager::kAnimTrackFogColBall || type == ::manager::kAnimTrackFogColBox ||
               (type >= 0x12 && type <= 0x15)) {
        uint32_t flags = w->flags;  // 400BAB00 / 400BAB18
        if ((type == ::manager::kAnimTrackFogColBall || type == ::manager::kAnimTrackFogColBox) &&
            (flags & kFogColShaped) != 0) {
            return 0;  // 400BAB04/08/0C
        }
        // 400BAB1C..400BAC24 -- the second jump table (0x40317950), types 15..21.  Every arm
        // sets a0 = src + 0x10, several of them from a branch DELAY SLOT that always runs.
        const float* const colorSrc = s->fogColParam.color;
        switch (type) {
        case ::manager::kAnimTrackFogColBall:
            flags |= kFogColShaped | kFogColBall;
            break;  // 400BAB48/50
        case ::manager::kAnimTrackFogColBox:
            flags |= kFogColShaped | kFogColBox;
            break;                                  // 400BAB58/60
        case ::manager::kAnimTrackFogColBallFlag4:  // 400BAB68
            if ((flags & kFogColShaped) != 0) {
                if ((flags & (kFogColDirectional | kFogColBall)) == 0)
                    return 0;  // 400BAB74/78
                flags |= kFogColPairDone;
                w->flags = flags;  // 400BAB80/84/88
            }
            flags |= kFogColShaped | kFogColSplitAmbient | kFogColBall;  // 400BAB90
            break;
        case ::manager::kAnimTrackFogColBoxFlag4:  // 400BAB98
            if ((flags & kFogColShaped) != 0) {
                if ((flags & (kFogColDirectional | kFogColBox)) == 0)
                    return 0;  // 400BABA4/A8
                flags |= kFogColPairDone;
                w->flags = flags;  // 400BABB0/B4/B8
            }
            flags |= kFogColShaped | kFogColSplitAmbient | kFogColBox;  // 400BABC0
            break;
        case ::manager::kAnimTrackFogColBallDirectional:  // 400BABC8
            if ((flags & kFogColShaped) != 0) {
                if ((flags & (kFogColSplitAmbient | kFogColBall)) == 0)
                    return 0;  // 400BABD4/D8
                flags |= kFogColPairDone;
                w->flags = flags;  // 400BABE0/E4/E8
            }
            flags |= kFogColShaped | kFogColDirectional | kFogColBall;  // 400BABF0
            break;
        case ::manager::kAnimTrackFogColBoxDirectional:  // 400BABF8
            if ((flags & kFogColShaped) != 0) {
                if ((flags & (kFogColSplitAmbient | kFogColBox)) == 0)
                    return 0;  // 400BAC04/08
                flags |= kFogColPairDone;
                w->flags = flags;  // 400BAC10/14/18
            }
            flags |= kFogColShaped | kFogColDirectional | kFogColBox;  // 400BAC1C
            break;
        default:
            break;  // unreachable -- the first switch already filtered the type
        }
        w->flags = flags;  // 400BAC20

        if ((flags & kFogColDirectional) != 0) {  // 400BAC28
            // 400BAC30..400BACD8 -- the DIRECTIONAL colour triple.
            w->dirColorR = static_cast<uint8_t>((2147483648.0f <= (colorSrc[0]))
                                                    ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[0]), 2147483648.0f))
                                                    : ::vu0::ps2_cvt_w_s(colorSrc[0]));
            w->dirColorG = static_cast<uint8_t>((2147483648.0f <= (colorSrc[1]))
                                                    ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[1]), 2147483648.0f))
                                                    : ::vu0::ps2_cvt_w_s(colorSrc[1]));
            w->dirColorB = static_cast<uint8_t>((2147483648.0f <= (colorSrc[2]))
                                                    ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[2]), 2147483648.0f))
                                                    : ::vu0::ps2_cvt_w_s(colorSrc[2]));
        } else {
            // 400BACE0..400BADB4 -- the AMBIENT colour triple plus the six fog scalars, whose
            // destinations are exactly the +0x58/5C/60/64/68/6C cells blendFogLayers blends.
            w->colorR = static_cast<uint8_t>((2147483648.0f <= (colorSrc[0]))
                                                 ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[0]), 2147483648.0f))
                                                 : ::vu0::ps2_cvt_w_s(colorSrc[0]));
            w->colorG = static_cast<uint8_t>((2147483648.0f <= (colorSrc[1]))
                                                 ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[1]), 2147483648.0f))
                                                 : ::vu0::ps2_cvt_w_s(colorSrc[1]));
            w->colorB = static_cast<uint8_t>((2147483648.0f <= (colorSrc[2]))
                                                 ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((colorSrc[2]), 2147483648.0f))
                                                 : ::vu0::ps2_cvt_w_s(colorSrc[2]));
            w->nearDist = s->fogColParam.nearDist;             // 400BAD84/88
            w->farDist = s->fogColParam.farDist;               // 400BAD8C/90
            w->offset = s->fogColParam.offset;                 // 400BAD94/98
            w->nearRate = s->fogColParam.nearRate;             // 400BAD9C/A0
            w->farRate = s->fogColParam.farRate;               // 400BADA4/A8
            w->unused_fogParam10 = s->fogColParam.fogParam10;  // 400BADAC/B4
        }
    } else {
        return 0;  // types 22..31 -> 400BAE60
    }

    // 400BAE40/44/48: IsFullFixFormat(*(int32_t*)*(int32_t*)(def + 8)).  The polarity is the
    // INVERSE of the light sibling: here it is NOT-full-fix that sets the flag.
    const int32_t fmtPtr = d->nodeData;
    const bool full = IsFullFixFormat(
        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(fmtPtr))));  // 400BAE44 jal
    if (!full) {                                // 400BAE4C bne v0,zero
        w->flags = w->flags | kFogColEnvelope;  // 400BAE54/58/5C
    }
    return 1;  // 400BAE50 (beq delay slot)
}

// Exact port of applyFogColTextureCommand (RETAIL MANAGER 0x402722A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026AE78 -- SH_FsEffectDEFAULT records: 0x60 stride, name hash at +0, flags +0x18
// UPGRADED: mods -- applyFogColTextureCommand is hookable
inline int32_t applyFogColTextureCommand(int32_t work, int64_t def, int64_t src, int p4, int32_t obj,
                                         int64_t t1 /*t1 -- never read; see the banner*/) {
    AOM_MOD_HOOK(applyFogColTextureCommand, work, def, src, p4, obj, t1);
    using namespace vu0;

    extern int32_t DldSysUndefSymbol;

    FogColClass* const w = ::kernel::ps2mem::ps2ptr<FogColClass>(static_cast<uint32_t>(work));
    const AnimObjResourceNode* const d =
        ::kernel::ps2mem::ps2ptr<const AnimObjResourceNode>(static_cast<uint32_t>(static_cast<uint64_t>(def)));
    const int32_t srcAddr = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(src)));
    const int32_t defAddr = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(def)));

    const uint32_t flags0 = w->flags;  // 400BAEBC
    if (flags0 == 0) {                 // 400BAEC0
        // ---- first visit, 400BAEC8..400BAFB8 ----
        // 400BAEC8's delay slot is a `nop`, so a0..a3 still hold this function's own arguments;
        // a3 (p4) is passed on but applyFogColLayoutCommand never reads it.
        if (applyFogColLayoutCommand(work, defAddr, srcAddr) == 0) {
            return 0;  // 400BAED0 -> 400BB0A8
        }
        w->flags = w->flags | kFogColNamed;                                                 // 400BAED8/E4/E8
        char* const name = ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(d->name));  // 400BAEEC
        w->name = d->name;                                                                  // 400BAEF4 (jal delay slot)
        char* const hit = std::strstr(name, "eff_");                                        // 400BAEF0
        w->fogMode = 0;                                                                     // 400BAEF8
        char* const key = (hit != nullptr) ? hit + 4 : nullptr;                             // 400BAEFC / 400BAF04 movn
        w->fsEffectIndex = -1;                                                              // 400BAF00/0C
        w->available = 1;                                                                   // 400BAF14 (beq delay slot)

        if (key != nullptr) {  // 400BAF10
            // 400BAF18..400BAF30: the unresolved-import guard.  `movz v0,zero,v1` leaves the
            // import address in v0 unless *(DldSysUndefSymbol) equals it.
            // Unresolved, v0 = 0 and the loads hit page 0.
            const int32_t shAddr =
                static_cast<int32_t>(::kernel::xff_import::resolveImport("SH_FsEffectDEFAULT"));  // 400BAF24 addiu
            const int32_t* const base = ::kernel::ps2mem::ps2ptr<int32_t>(
                ((DldSysUndefSymbol ^ shAddr) == 0) ? 0u : static_cast<uint32_t>(shAddr));
            const int32_t count = base[3];  // 400BAF34 lw s3,12(v0)
            if (0 < count) {                // 400BAF38/3C
                const FsEffect* rec =       // 400BAF40/44 lw a0,16(v0)
                    ::kernel::ps2mem::ps2ptr<const FsEffect>(static_cast<uint32_t>(base[4]));
                int32_t i = 0;  // 400BAF28
                for (;;) {
                    const uint32_t keyHash = static_cast<uint32_t>(::kernel::MakeStrHashValue(key));
                    if (rec->nameHash == keyHash) {
                        w->fsEffectIndex = i;
                        if ((rec->flags & 3u) != 0) {
                            w->fogMode = w->fogMode | 2;
                        }
                        break;
                    }
                    ++i;
                    if (!(i < count))
                        break;
                    ++rec;
                }
            }
        }
        ::kernel::isysAddGroupWithLinkParam(obj, kFogColGroupNamed_9C, 0, 0);  // 400BAF98
        ::kernel::_isysDeleteGroup(obj, kFogColGroupPool_98, 0);               // 400BAFAC
        return 1;                                                              // 400BAFB0
    }

    // ---- later visits, 400BAFC0..400BB0A4 ----
    if ((flags0 & kFogColNamed) == 0)
        return 0;  // 400BAFC0/C4 (beql, s5 = 0)
    const char* const prevName = ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(w->name));  // 400BAFCC
    const char* const thisName =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(d->name));  // 400BAFD4 (jal delay)
    if (std::strcmp(prevName, thisName) != 0)
        return 0;  // 400BAFD0/D8 (s5 = 0)

    if (applyFogColLayoutCommand(work, defAddr, srcAddr) == 0) {  // 400BAFEC
        return 0;                                                 // 400BAFF4 -> 400BB0A8
    }
    const uint32_t flags = w->flags;  // 400BAFFC
    // 400BAFF8..400BB008: `movz v1,v0,a0` -- 0x1D0 when (flags & 0xC) == 0, else 0x1F0.
    const uint32_t mask = ((flags & (kFogColSplitAmbient | kFogColDirectional)) == 0)
                              ? (kFogColNamed | kFogColExtent | kFogColPlaced | kFogColShaped)
                              : (kFogColNamed | kFogColExtent | kFogColPlaced | kFogColPairDone | kFogColShaped);
    if ((flags & mask) != mask)
        return 1;  // 400BB00C/10 (bnel, s5 = 1)

    // 400BB018..400BB05C: 3 * max(extent.x, extent.y, extent.z)^2, computed as a dot3 of (m,m,m).
    float m = w->outRange[0];  // 400BB018
    {
        const float y = w->outRange[1];  // 400BB01C
        if (m < y)
            m = y;                       // 400BB020/24 (bc1tl)
        const float z = w->outRange[2];  // 400BB02C
        if (m < z)
            m = z;  // 400BB030/34 (bc1tl)
    }
    // The binary writes m to sp+0x08, sp+0x00 and sp+0x04 and `lqc2`s all four lanes; lane w is
    // stack residue and is never read, because vmul.xyz and the two vaddbc touch x/y/z only.
    vec4f q = {m, m, m, 0.0f};                   // 400BB03C/40/44/48
    q = {q.x * q.x, q.y * q.y, q.z * q.z, q.w};  // 400BB04C vmul.xyz
    q.x = q.x + q.y;                             // 400BB050 vaddbc.x ..(y)
    q.x = q.x + q.z;                             // 400BB054 vaddbc.x ..(z)
    w->rangeSq = q.x;                            // 400BB058/5C/64

    // 400BB060..400BB07C: clear the completeness mask, then mark 0x400 unless 0x800 is already up.
    const uint32_t next = flags & ~mask;  // nor v1,zero,a0 + and
    w->flags = next;                      // 400BB074
    if ((next & kFogColEnvelope) == 0) {  // 400BB06C/70
        w->flags = next | kFogColFixed;   // 400BB078/7C
    }
    // 400BB080..400BB0A4: named -> active.
    ::kernel::isysAddGroupWithLinkParam(obj, kFogColGroupActive_A0, 0, 0);  // 400BB08C
    ::kernel::_isysDeleteGroup(obj, kFogColGroupNamed_9C, 0);               // 400BB09C
    return 1;                                                               // 400BB0A4
}

// Exact port of AddCollMan (PREVIEW MANAGER 0x4026B148):
// UPGRADED: mods -- AddCollMan is hookable
inline int AddCollMan(int64_t param1, int64_t param2, int64_t param3) {
    AOM_MOD_HOOK(AddCollMan, param1, param2, param3);
    int groupIndex = 0;
    FogColClass* fogCol = nullptr;
    bool added = false;

    do {
        if (!added) {
            int32_t groupId = (groupIndex != 0) ? kFogColGroupPool_98 : kFogColGroupNamed_9C;

            int32_t node = ::kernel::isysGroupForFirst(groupId);
            // Host isysGroupForFirst returns objDataPtr directly (PS2's lw at offset 0 is already applied)
            int32_t lastObj = node;

            // Iterate through all objects in group
            for (; node != 0; node = ::kernel::isysGroupForNext(node)) {
                lastObj = node;
                const uint32_t obj = static_cast<uint32_t>(lastObj);
                fogCol = (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kFogColObj)
                             ? &::kernel::ps2mem::ps2ptr<FogColObj>(obj)->fogCol20
                             : nullptr;

                // Attempt to add collision data
                if ((fogCol != nullptr) &&
                    (applyFogColTextureCommand(static_cast<int32_t>(reinterpret_cast<uintptr_t>(fogCol)), param1,
                                               param2, groupIndex, lastObj, param3) != 0)) {
                    added = true;
                    break;
                }
            }

            // Clean up iteration
            if (lastObj != 0) {
                ::kernel::isysGroupForExit(lastObj);
            }
        }

        groupIndex = groupIndex + 1;
        if (1 < groupIndex) {
            // Done with both groups
            int result = added ? static_cast<int>(reinterpret_cast<uintptr_t>(fogCol)) : 0;
            fogColMan()->flags |= kFogColManAdded;
            return result;
        }
    } while (true);
}

// Exact port of GetFogColMan (PREVIEW MANAGER 0x4026B630), three instructions:
// UPGRADED: mods -- GetFogColMan is hookable
inline FogColMan* GetFogColMan() {
    AOM_MOD_HOOK(GetFogColMan);
    return fogColMan();
}

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
