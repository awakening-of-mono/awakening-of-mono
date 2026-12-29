#pragma once

#include <cstdint>
#include <cstring>  // std::memcpy / std::memset
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetSinCosf (0x40010DD8)
#include "../../kernel/platform/coop_view_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "death_tentacle_work_struct.h"
#include "fallen_leaf_work_struct.h"
#include "fallen_leaf_data_struct.h"
// also ::kernel::iosGetRandom,
// ::kernel::iosGetATan2fExact, and (via
// kernel_decls.h) ::kernel::
// SetQuaternionByCosineAxisRotateVWithNoRegularize
#include "../script/geometry_work_block.h"
#include "../script/guard_ai_tasks.h"
#include "../script/r1_alert.h"
#include "../path/user_path_work_ex.h"
#include "../horse/calculate_steering_rotation.h"
#include "../locomotion/calc_prog_rot_ratio.h"
#include "../nico/nico_common.h"
#include "../path/path_work_accessors.h"
#include "../nico/nico_script_funcs.h"
#include "discharge.h"               // renderParticleEffectsVariant 0x4014DFB8,
                                     // renderParticleEffects 0x4014DB28
#include "special_effect_manager.h"  // the ONE definition of
                                     // gamecore::getSpecialEffectObjWork (0x401220A8
                                     // preview / 0x40125518 retail), used by all four
                                     // effect entry points below.  It is declared
                                     // `static` there -- internal linkage -- so a
                                     // forward declaration alone could never reach it;
                                     // the definition has to be IN the TU.  A no-op in
                                     // every existing include order (boss/boss.h:26
                                     // already pulls it, ahead of both umbrellas'
                                     // fallen_effects.h line), and it demands no link
                                     // edge: internal linkage means each TU compiles
                                     // its own copy.

#ifndef fallen_effects_manager_imports_DECLARED
#define fallen_effects_manager_imports_DECLARED
namespace manager {
inline uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner, const float* clipMatrix);
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);
inline int32_t GetWaterSurfacePositionY(float* out, const uint8_t* posQuad, int32_t groupId, float rayStartY,
                                        float rayEndY);
}
#endif
inline void updateAttractionForces(int32_t* particleWords);  // 0x4014CF80 math/update_random_vector_jitter.h
// ---------------------------------------------------------------------------

// Fallen effects (leaves, rocks) — environmental particle systems
// Ported from GAMECORE.XFF decompilation

namespace gamecore {

extern int32_t DldSysUndefSymbol;  // Null marker from GAMECORE globals

inline void AI_GetRandomCircleOfsXZ(float minRadius, float maxRadius, float* out);
extern uintptr_t getEditWorkInitData(uint32_t objId);
inline float AI_GetInterRatio(float value, float rangeMin, float rangeMax, float outMin, float outMax);

}
void initMeshTablePlanes(std::uintptr_t unusedObj, std::uintptr_t meshHandle, std::intptr_t spawnIndex);
inline void updateAttractionForces(int32_t* particleWords);  // 0x4014CF80, math/update_random_vector_jitter.h
namespace gamecore {

// Exact port of initDeathTentacleNode (RETAIL GAMECORE 0x40149DD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144278 -- meshCreate gets t1 = 0; the player group gcGlobalVar+0x2B0
// UPGRADED: mods -- initDeathTentacleNode is hookable
inline void initDeathTentacleNode(uint8_t* obj, void* allocator, uint8_t* param_data, int index_param) {
    AOM_MOD_HOOK(initDeathTentacleNode, obj, allocator, param_data, index_param);
    ::gamecore::DeathTentacleWork* const param_dataObj = reinterpret_cast<::gamecore::DeathTentacleWork*>(param_data);
    ::gamecore::DeathTentacleNodeWork* const objObj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(obj);
    using namespace vu0;

    // The loop enters at the test; the store is the beq's delay slot, so it runs on every pass.
    uint8_t* camera_obj;
    while (true) {
        camera_obj = reinterpret_cast<uint8_t*>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
        objObj->playerObj = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(camera_obj));
        if (camera_obj != nullptr)
            break;
        ::gamecore::scrRun();
    }
    objObj->allocPtn = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(allocator));

    // Allocate particle buffers
    int particle_count = param_dataObj->pointCount;
    objObj->unused_80 = 0;
    objObj->pointCount = particle_count;

    void* buffer1 = ::kernel::iosMallocAlign(static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(allocator)),
                                             particle_count * 16, 16);
    objObj->points.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(buffer1));

    void* buffer2 = ::kernel::iosMallocAlign(static_cast<::ios::Partition>(reinterpret_cast<std::uintptr_t>(allocator)),
                                             particle_count * 16, 16);
    objObj->prevPoints.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(buffer2));

    // Initialize state
    objObj->interestCount = 0;
    objObj->segmentLength = 0.5f;
    objObj->finished = 0;
    objObj->owner.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(param_data));

    // Get model info from camera
    int model_id = param_dataObj->ownerObj;
    objObj->unused_modelId = model_id;

    ::manager::LayoutClass* model_obj = ::manager::GetLayoutClass(camera_obj);
    vec4f base_pos;
    {
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        uint8_t* model_data = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(model_obj->posPtr.addr));
        base_pos = load(model_data);
        store(objObj->prevPlayerPos, base_pos);
    }

    // Clear rotation quaternion at offset 0x60
    store(objObj->playerVelocity, VF00);

    // Check spawn mode
    if (index_param < param_dataObj->ribbonNodeCount) {
        // Mode 1: Initialize trigger array
        objObj->drawMode = 1;

        int trigger_count = param_dataObj->segmentMeshCount;
        if (trigger_count > 0) {
            uint32_t* trigger_ptr = reinterpret_cast<uint32_t*>(&objObj->segmentMeshes[0]);
            for (int i = 0; i < trigger_count; i++) {
                *trigger_ptr++ = 0;
            }
        }

        int fallback_mode = static_cast<int>(param_dataObj->ribbonPathTable.addr);
        objObj->ribbonPathTable = fallback_mode;
    } else {
        // Mode 2: Spawn multiple objects
        objObj->drawMode = 0;

        int spawn_count = param_dataObj->segmentMeshCount;
        int decay_counter = particle_count * 2;  // Calculate decay

        for (int i = 0; i < spawn_count; i++) {
            const auto obj_type = ::kernel::rootPtn;
            int param2 = 2;
            int param3;
            int param4 = 1;
            int param5 = 0;

            if (i == spawn_count - 1) {
                // Last object gets half decay
                param3 = (decay_counter + static_cast<int>(static_cast<uint32_t>(decay_counter) >> 31)) >> 1;
            } else {
                param3 = 30;
                decay_counter -= 58;
            }

            const int32_t spawned = ::manager::meshCreate(obj_type, param2, param3, param4, param5, 0);

            if (spawned != 0) {
                int spawn_index = i * 29;
                ::initMeshTablePlanes(reinterpret_cast<std::uintptr_t>(obj),
                                      static_cast<std::uintptr_t>(static_cast<uint32_t>(spawned)),
                                      static_cast<std::intptr_t>(spawn_index));
            }

            objObj->segmentMeshes[i] = spawned;
        }

        objObj->ribbonPathTable = 0;
    }

    // Initialize particle system with param data
    ::computeOrientationBasis(objObj, param_dataObj, index_param);

    // Copy base state (16 bytes from obj+0xd0 to obj+0x370)
    vec4f state_vec = load(objObj->originPos);
    store(objObj->interestPos, state_vec);
    float state_scalar = objObj->basePos[1];
    objObj->interestPos[1] = state_scalar;

    // Generate random direction vector and normalize it (VU0 operations)
    const auto signedRandom = [] {
        const float r = ::kernel::iosGetRandom();
        return ps2_fsub(ps2_fadd(r, r), 1.0f);
    };
    objObj->randomDir[0] = signedRandom();
    objObj->randomDir[1] = signedRandom();
    objObj->randomDir[2] = signedRandom();
    store(objObj->randomDir, normalize3(load(objObj->randomDir)));

    const float r5 = ::kernel::iosGetRandom();
    const float scale = -objObj->segmentLength;
    objObj->state = 1;
    objObj->stateDuration = 10.0f;
    objObj->stateTimeScale = 1.0f;
    const vec4f ref_pos = load(objObj->baseDir);
    objObj->prevState = 0;
    objObj->randomDir[3] = ps2_fsub(ps2_fadd(r5, r5), 1.0f);
    reinterpret_cast<int&>(objObj->unused_totalTime) = 0;
    reinterpret_cast<int&>(objObj->stateTime) = 0;
    uint8_t* const buf1_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objObj->points.addr));
    uint8_t* const buf2_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objObj->prevPoints.addr));
    const vec4f step = vmulbc_x(ref_pos, vec4f{scale, 0.0f, 0.0f, 0.0f});

    store(buf1_ptr, load(objObj->basePos));
    *reinterpret_cast<float*>(buf1_ptr + 0x0c) = 0.5f;
    int i = 1;
    std::memcpy(buf2_ptr, buf1_ptr, 16);
    while (i < objObj->pointCount) {
        store(buf1_ptr + i * 16, vadd(load(buf1_ptr + (i - 1) * 16), step));
        *reinterpret_cast<float*>(buf1_ptr + i * 16 + 0x0c) = 0.5f;
        std::memcpy(buf2_ptr + i * 16, buf1_ptr + i * 16, 16);
        ++i;
    }
}

inline const char* const kStr_MEMOCA_VOL_NOTHING = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaVolNothing));  // sect8+0x1750 "MEMOCA_VOL_NOTHING"
inline const char* const kStr_SAVEFILE_SELECT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strSavefileSelect));  // sect8+0x17d8 "SAVEFILE_SELECT"
inline const char* const kStr_SAVEFILE_OVERWRITE_ALERT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strSavefileOverwriteAlert));  // sect8+0x17e8 "SAVEFILE_OVERWRITE_ALERT"
inline const char* const kStr_FILE_SAVING_ALERT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strFileSavingAlert));  // sect8+0x1808 "FILE_SAVING_ALERT"
inline const char* const kStr_FILE_SAVE_FAIL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strFileSaveFail));  // sect8+0x1820 "FILE_SAVE_FAIL"
inline const char* const kStr_FILE_SAVE_FINISH = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strFileSaveFinish));  // sect8+0x1830 "FILE_SAVE_FINISH"
inline const char* const kStr_BACKHOME_NO_MEMOCA = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strBackhomeNoMemoca));  // "BACKHOME_NO_MEMOCA"
inline const char* const kStr_SAVE_START_ALERT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strSaveStartAlert));  // sect8+0x1860 "SAVE_START_ALERT"

// Exact port of initFallenEffectBatch15 (RETAIL GAMECORE 0x40163EA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015CDA0 -- fifteen save layers, the save state 0x4022D6F0, alerts
// shown before being selected
// UPGRADED: mods -- initFallenEffectBatch15 is hookable
// The save menu's card-pulled check: when the child saw a change and the port's bit is clear, hide every save
// layer and show MEMOCA_NOTHING(2). Returns 1 when it did.
inline uint32_t initFallenEffectBatch15(void* param1, void* param2) {
    AOM_MOD_HOOK(initFallenEffectBatch15, param1, param2);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* const menu = static_cast<uint8_t*>(param1);
    int32_t* const w = static_cast<int32_t*>(param2);
    if (w[4] == 0)
        return 0;
    const int32_t bit = (w[5] >> (static_cast<uint32_t>(w[10]) & 31u)) & 1;
    w[4] = 0;
    if (bit != 0)
        return 0;
    for (const uint32_t name :
         {cell::gamecore::strMemocaCheck, cell::gamecore::strMemocaVolNothing, cell::gamecore::strMemocaAccessFail,
          cell::gamecore::strMemocaFormatAlert, cell::gamecore::strMemocaFormating, cell::gamecore::strMemocaFormated,
          cell::gamecore::strMemocaFormatFail, cell::gamecore::strSavefileSelect,
          cell::gamecore::strSavefileOverwriteAlert, cell::gamecore::strFileSavingAlert,
          cell::gamecore::strFileSaveFail, cell::gamecore::strFileSaveFinish, cell::gamecore::strBackhomeNoMemoca,
          cell::gamecore::strSaveStartAlert, cell::gamecore::strButtonManual})
        ::manager::SpriteMenuSetDispFlagByHash(menu, ::kernel::MakeStrHashValue(ps2ptr<const char>(name)), 0);
    const uint32_t nothing = w[10] != -1 ? cell::gamecore::strMemocaNothing
                                         : cell::gamecore::strMemocaNothing2;  // MEMOCA_NOTHING / MEMOCA_NOTHING2
    const int32_t layer = static_cast<int32_t>(::SpriteMenuGetLayerNoByHash(
        reinterpret_cast<uintptr_t>(menu), ::kernel::MakeStrHashValue(ps2ptr<const char>(nothing))));
    gcGlobalVar_mc_save_state = 18;
    if (layer != -1) {
        ::SpriteMenuSetDispFlag(reinterpret_cast<uintptr_t>(menu), static_cast<uintptr_t>(layer), 1);
        ::SpriteMenuSetLayer(reinterpret_cast<uintptr_t>(menu), static_cast<uintptr_t>(layer));
    }
    w[4] = 0;
    w[1] = 1;
    w[8] = 0;
    return 1;
}

// Exact port of fallenLeafInit (RETAIL GAMECORE 0x40152670)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014D800 -- work fields +0x40, particle stride 0x80
// UPGRADED: mods -- fallenLeafInit is hookable
inline void fallenLeafInit(uintptr_t effectObjAddr) {
    AOM_MOD_HOOK(fallenLeafInit, effectObjAddr);
    using namespace vu0;

    FallenLeafWork* const work = ::kernel::ps2mem::ps2ptr<FallenLeafWork>(
        static_cast<uint32_t>(getSpecialEffectObjWork(static_cast<int>(effectObjAddr))));
    SpecialEffectSysWork* const sys = &work->sysWork;
    work->particles.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work->particleTable));
    work->sys.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sys));  // delay slot of the call
    initGeometryWorkBlock(reinterpret_cast<uint32_t*>(sys), effectObjAddr);

    SpecialEffectParticle* p = work->particles.get();
    SpecialEffectNode* const nodes =
        reinterpret_cast<SpecialEffectNode*>(reinterpret_cast<uint8_t*>(p) + (sys->particleCount << 7));
    work->nodes.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodes));

    SpecialEffectObj* const param = reinterpret_cast<SpecialEffectObj*>(effectObjAddr);
    alignas(16) float origin[4];  // sp+0: `lq`/`sq` of param+0x20
    std::memcpy(origin, param->pos, 16);
    auto cfgOf = [param]() { return param->def.get(); };
    SpecialEffectDef* cfg = cfgOf();

    // Every particle: { cos, sin, 0, 0 } at +0x30 from a random angle kept at +0x1C, vf0 at +0x50/+0x60,
    // +0x78 = 1, the spawn position copied to +0x40, and two random phases at +0x04/+0x08.
    auto seed = [&](SpecialEffectParticle* q, float twoPi) {
        const float angle = ::kernel::iosGetRandom() * twoPi;
        q->heading = angle;
        ::kernel::iosGetSinCosf(&q->headingCos, angle);
        store(q->velocity, VF00);
        store(q->jitterForce, VF00);
        q->jitterActive = 1;
        q->jitterPeriod = 0.0f;
        q->jitterTimer = 0.0f;
        q->distanceTravelled = 0.0f;
        q->speed = 0.0f;
        q->burstCount = 0;
        q->alpha = 1.0f;
        q->spin = 0.0f;
        std::memcpy(q->spawnPos, q->pos, 16);
        q->randomFactor = ::kernel::iosGetRandom();
        q->owner.addr = work->sys.addr;
        q->distanceTravelled = ::kernel::iosGetRandom();
    };
    const float twoPi = 6.283185f;  // 0x40C90FDA

    if (cfg->circleMode != 0) {
        const int32_t leafCount = cfg->circleCount;
        const float minRadius = cfg->minRadius;
        const float maxRadius = cfg->maxRadius;
        for (int32_t n = 0; n < leafCount; ++n) {
            float* const pos = p->pos;
            AI_GetRandomCircleOfsXZ(minRadius, maxRadius, pos);
            store(pos, vadd_xyz(load(origin), load(pos)));
            seed(p, twoPi);
            ++p;
        }
    } else {
        origin[0] = origin[0] - cfg->gridWidth * 0.5f;
        origin[2] = origin[2] - cfg->gridDepth * 0.5f;
        for (int32_t row = 0; row < cfg->gridRows; ++row) {
            alignas(16) float rowOrigin[4];  // sp+0x10
            std::memcpy(rowOrigin, origin, 16);
            for (int32_t col = 0; col < cfg->gridColumns; ++col) {
                std::memcpy(p->pos, rowOrigin, 16);
                const float rx = ::kernel::iosGetRandom();
                p->pos[0] = p->pos[0] + rx * cfgOf()->gridWidth;
                const float rz = ::kernel::iosGetRandom();
                p->pos[2] = p->pos[2] + rz * cfgOf()->gridDepth;
                seed(p, twoPi);
                cfg = cfgOf();
                ++p;
            }
        }
    }

    // Node chain (stride 0x40) from the end of the particle array, count at sys+0x120.
    SpecialEffectNode* node = nodes;
    sys->freeNode = static_cast<int32_t>(reinterpret_cast<uintptr_t>(nodes));
    for (int32_t k = 0; k < sys->nodeCount;) {
        store(node->pos, VF00);
        node->next = 0;
        SpecialEffectNode* const next = node + 1;
        node->active = 0;
        node->alpha = 0.0f;
        node->scale = 0.0f;
        node->age = 0.0f;
        node->scaleSpeed = 0.0f;
        const bool hasNext = k < sys->nodeCount - 1;
        ++k;
        node->next = hasNext ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(next)) : 0;
        node = next;
    }
}

// Exact port of fallenLeafMain (RETAIL GAMECORE 0x40153140)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014E298 -- work fields +0x40, particle stride 0x80, camera context +0x5A0
// UPGRADED: coop -- the group moves while either half's camera sees it, and draws when this frame's does
// UPGRADED: mods -- fallenLeafMain is hookable
inline void fallenLeafMain(uintptr_t effectObjAddr) {
    AOM_MOD_HOOK(fallenLeafMain, effectObjAddr);
    // getSpecialEffectObjWork: no local declaration -- the `extern "C"` one that stood here
    // could not bind the canonical `static int gamecore::getSpecialEffectObjWork(int)`.

    const FallenLeafWork* const leafWork = ::kernel::ps2mem::ps2ptr<FallenLeafWork>(
        static_cast<uint32_t>(getSpecialEffectObjWork(static_cast<int>(effectObjAddr))));
    SpecialEffectObj* const pData = reinterpret_cast<SpecialEffectObj*>(effectObjAddr);
    int32_t nodeArray = static_cast<int32_t>(leafWork->nodes.addr);          // node array
    int32_t particleArray = static_cast<int32_t>(leafWork->particles.addr);  // particle array
    int32_t sysAddr = static_cast<int32_t>(leafWork->sys.addr);              // system block
    SpecialEffectSysWork* const sys = leafWork->sys.get();

    SpecialEffectDef* const def = pData->def.get();
    uintptr_t editData = getEditWorkInitData(def->editWorkDef);

    // Resolve linked collision data
    uint32_t groupRefWord = def->groupRef.word;
    int32_t groupSheet;
    uint32_t relOffset = groupRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
    if (relOffset == 0) {
        groupSheet = 0;
    } else {
        groupSheet = *::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&def->groupRef)) - relOffset);
    }
    int32_t leafData;
    if (groupSheet == 0 || groupSheet == DldSysUndefSymbol) {
        leafData = 0;
    } else {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(groupSheet));
        leafData = static_cast<int32_t>(sheet->dataAdrs + ((groupRefWord >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                           ::kernel::ps2mem::kBackRefIndexMask) *
                                                              sheet->type->recordSize);
    }

    const SpecialEffectEditData* const objPtr = reinterpret_cast<const SpecialEffectEditData*>(editData);

    // lq 32(s5), sq to sp+0x10 (min) and sp+0 (max); only lanes x and z move.
    alignas(16) float maxCorner[4];
    alignas(16) float minCorner[4];
    std::memcpy(minCorner, pData->pos, 16);
    std::memcpy(maxCorner, pData->pos, 16);
    const float m10 = ::kernel::ps2mem::ps2ptr<FallenLeafData>(static_cast<uint32_t>(leafData))->boundsMargin;
    const float m14 = objPtr->sizeMax;
    if (def->circleMode == 0) {
        // Grid mode bounds
        const float halfW = def->gridWidth * 0.5f;
        const float halfH = def->gridDepth * 0.5f;
        minCorner[0] = minCorner[0] - ((halfW + m10) + m14);
        minCorner[2] = minCorner[2] - ((halfH + m10) + m14);
        maxCorner[0] = maxCorner[0] + ((halfW + m10) + m14);
        maxCorner[2] = maxCorner[2] + ((halfH + m10) + m14);
    } else {
        // Circle mode bounds: the min uses +0x34, the max +0x38
        const float radius = def->minRadius;
        const float height = def->maxRadius;
        minCorner[0] = minCorner[0] - ((radius + m10) + m14);
        minCorner[2] = minCorner[2] - ((radius + m10) + m14);
        maxCorner[0] = maxCorner[0] + ((height + m10) + m14);
        maxCorner[2] = maxCorner[2] + ((height + m10) + m14);
    }

    const float* ctxPtr = ::manager::iosgluGetCameraContext()->matrix5A0;
    int32_t clipped = static_cast<int32_t>(::manager::clipByMinMaxCube(minCorner, maxCorner, ctxPtr));

    sys->activeCount = 0;
    sys->nodeDrawCount = 0;

    // The other half's draw is aom_coopOtherViewSpecialEffects.
    namespace coop = ::kernel::platform::coop;
    const bool drawHere = clipped == 0;
    if (coop::view().full && clipped != 0) {
        const coop::OtherViewScope other(1 - coop::view().player);
        clipped = static_cast<int32_t>(
            ::manager::clipByMinMaxCube(minCorner, maxCorner, ::manager::iosgluGetCameraContext()->matrix5A0));
    }

    if (clipped == 0) {
        int32_t particleIdx = 0;

        sampleGeometryPositions(effectObjAddr, ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(sysAddr)),
                                static_cast<uintptr_t>(static_cast<uint32_t>(particleArray)));

        sys->sizeMin = objPtr->sizeMin;
        sys->sizeMax = objPtr->sizeMax;
        sys->jitterStrength = objPtr->jitterStrength;
        sys->drag = objPtr->drag;
        sys->forceScale = objPtr->forceScale;
        sys->returnPull = objPtr->returnPull;

        int32_t particleAddr = particleArray;
        int32_t count = sys->particleCount;
        if (count > 0) {
            do {
                ::updateAttractionForces(
                    reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(particleAddr))));
                particleIdx++;
                particleAddr += 0x80;
            } while (particleIdx < sys->particleCount);
        }

        int32_t nodeIdx = 0;
        count = sys->nodeCount;
        if (count > 0) {
            int32_t nodeAddr = nodeArray;
            do {
                updateTimedWorkBlock(reinterpret_cast<uint8_t*>(&sys->nodeCount),
                                     ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(nodeAddr)));
                nodeIdx++;
                nodeAddr += 0x40;
            } while (nodeIdx < sys->nodeCount);
        }

        if (!drawHere)
            return;
        renderParticleEffectsVariant(static_cast<int32_t>(effectObjAddr), sysAddr,
                                     static_cast<int64_t>(static_cast<uint32_t>(particleArray)),
                                     static_cast<int64_t>(editData),
                                     ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(nodeArray)));
        renderParticleEffects(static_cast<int>(effectObjAddr), sysAddr, particleArray,
                              reinterpret_cast<uint32_t*>(editData));
    }
}

}  // namespace gamecore

#include "arrow_water_main.h"

#include "fallen_leaf_size.h"
// === end transitional wrapper ===
