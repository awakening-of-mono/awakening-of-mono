#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion — the reloc-NAMED KERNEL
                                                   // constant dischargeMain passes as SCRSetLWSGeometry's
                                                   // 4th argument (see the call site in dischargeMain)
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetSinCosf (0x40010DD8); also pulls in
                                                   // kernel_decls.h's ::kernel::Mat4 (renderParticleEffectsVariant)
namespace kernel {
void iosUnitMatrix(Mat4& mat);               // KERNEL 0x4000C970 (kernel/math/ios_matrix.h:1211)
void iosRotMatrixX(Mat4& out, float angle);  // KERNEL 0x4000CFA8 (kernel/math/ios_matrix.h:661)
}
namespace manager {
int* getFogUnderWater();                       // MANAGER 0x4020DD98 (manager/sprite/sprite_object.h:1053)
inline void modelResetSurface(int32_t index);  // manager/model/model_reset_surface_layer.h
void transMicroCode(int32_t microcodeId);      // MANAGER 0x40290260 (manager/render/micro_code_manager.h)
void ptclmanBuildVtxPacket(void* vertexData,
                           int32_t count);  // MANAGER 0x4021D8C8 (manager/particle/ptclman_build_mat_packet.h:125)
}
#include "../ai/ai_util.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../gameflow/staff_roll_start.h"
#include "special_effect_manager.h"
#include "../render/lws_texture_setup.h"  // Canonical _SCRSetupLWS declaration (uint64_t return type)
#include "arrow_water_work_struct.h"
#include "discharge_work_struct.h"

// Forward declarations
namespace manager {
struct CameraContext;
}

namespace manager {
CameraContext* iosgluGetCameraContext();
}  // 0x40213570, zero arguments
namespace manager {
inline void texTransRequest(int32_t texObj, int32_t flags, int32_t ctx);  // manager/tex/tex_trans.h
}

namespace gamecore {

// Exact port of dischargeInit (RETAIL GAMECORE 0x4014A780)
// UPGRADED: mods -- dischargeInit is hookable
inline void dischargeInit(uint8_t* discharge_obj) {
    AOM_MOD_HOOK(dischargeInit, discharge_obj);
    const int32_t work_id = getSpecialEffectObjWork(static_cast<int>(reinterpret_cast<uintptr_t>(discharge_obj)));
    DischargeWork* const work = ::kernel::ps2mem::ps2ptr<DischargeWork>(static_cast<uint32_t>(work_id));
    SpecialEffectObj* const obj = reinterpret_cast<SpecialEffectObj*>(discharge_obj);

    uint32_t data_obj_id = obj->def->editWorkDef;
    const DischargeEditWorkInitData* const data =
        reinterpret_cast<const DischargeEditWorkInitData*>(getEditWorkInitData(data_obj_id));

    DischargeRingSlot* ring_base = reinterpret_cast<DischargeRingSlot*>(work + 1);
    work->ring.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ring_base));

    float particle_count_f = data->devideNum;
    int32_t particle_count = static_cast<int32_t>(particle_count_f);
    work->particleCount = particle_count;

    DischargeRingSlot* slot = ring_base;

    if (particle_count > 0) {
        constexpr float ANGLE_SCALE = 0x1.921fb40000000p+2;
        float count_f = static_cast<float>(particle_count);

        for (int32_t i = 0; i < particle_count; i++) {
            float angle = (::vu0::ps2_div(static_cast<float>(i), count_f)) * ANGLE_SCALE;
            float* const sub_struct = slot->rotMatrix;

            float sin_val = -::kernel::iosGetSinf(angle);
            slot->dir[0] = sin_val;
            slot->dir[1] = 0.0f;
            float cos_val = ::kernel::iosGetCosf(angle);
            slot->dir[2] = cos_val;
            slot->dir[3] = 1.0f;

            slot->sinCosA[0] = 1.0f;
            slot->sinCosA[1] = 0.0f;
            slot->sinCosA[2] = 0.0f;
            slot->sinCosA[3] = 0.0f;
            slot->sinCosB[0] = 1.0f;
            slot->sinCosB[1] = 0.0f;
            slot->sinCosB[2] = 0.0f;
            slot->sinCosB[3] = 0.0f;

            // jal 0x4000c970 = kernel::iosUnitMatrix(Mat4&); jal 0x4000d018 = kernel::iosRotMatrixY
            // (Mat4&, float) with a0 unchanged from the iosUnitMatrix call (same buffer) and
            // f12 = -angle (neg.s f12,f20,f0 in the jal's own delay slot).
            ::kernel::iosUnitMatrix(*reinterpret_cast<kernel::Mat4*>(sub_struct));
            ::kernel::iosRotMatrixY(*reinterpret_cast<kernel::Mat4*>(sub_struct), -angle);

            ++slot;
        }
    }

    // a0 = the word at the sect=0 DATA import ScriptAnimationObjDef_EEL_THUNDER_CIRCLE; a2/a3 are the retail
    // ZeroPoint / IdentityQuaternion cells (relocs name them; decoded 0x40035190 / 0x40035100 carry the +0x30 skew).
    uint32_t result = _SCRSetupLWS(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_EEL_THUNDER_CIRCLE")), 0,
        cell::kernel::ZeroPoint /* ZeroPoint */, cell::kernel::IdentityQuaternion /* IdentityQuaternion */, 0);
    work->lws = result;
    _SCRStartLWS(result, static_cast<int32_t>(0xFFFFFFFF), 1, 0);
}

// Exact port of dischargeMain (RETAIL GAMECORE 0x4014A8F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144E08 -- camera context and script-anim class offsets, layers 11/21, microcode 7
// UPGRADED: mods -- dischargeMain is hookable
inline void dischargeMain(uint8_t* discharge_obj) {
    AOM_MOD_HOOK(dischargeMain, discharge_obj);
    alignas(16) float sp0[4];
    alignas(16) float centrePos[4];
    alignas(16) float scaleVec[4];
    alignas(16) float scaleSrc[4];
    alignas(16) float maxCorner[4];
    alignas(16) float minCorner[4];
    alignas(16) float ptclMatParams[4];

    const int32_t work_id = getSpecialEffectObjWork(static_cast<int>(reinterpret_cast<uintptr_t>(discharge_obj)));
    DischargeWork* const work = ::kernel::ps2mem::ps2ptr<DischargeWork>(static_cast<uint32_t>(work_id));
    SpecialEffectObj* const obj = reinterpret_cast<SpecialEffectObj*>(discharge_obj);

    // Update parent work
    uint32_t parent_obj_id = obj->def->editWorkDef;
    const DischargeEditWorkInitData* const data =
        reinterpret_cast<const DischargeEditWorkInitData*>(getEditWorkInitData(parent_obj_id));

    // Extract work data
    uint32_t quat_base = work->ring.addr;
    uint32_t parent_obj = work->lws;
    int32_t particle_count = work->particleCount;
    float* const discharge_pos = obj->pos;

    SCRSetLWSGeometry(parent_obj, 0, reinterpret_cast<uint64_t*>(discharge_pos),
                      reinterpret_cast<uint64_t*>(const_cast<float*>(::IdentityQuaternion)));

    // Compute discharge scale factors
    float scale_x = work->scaleX;
    float scale_y = work->scaleY;
    float combined = scale_x * scale_y;

    // Store combined scale
    scaleSrc[0] = combined;
    scaleSrc[1] = 1.0f;

    // Duplicate for second buffer
    scaleSrc[3] = 1.0f;
    std::memcpy(scaleVec, scaleSrc, 8);

    // Compute secondary scale
    float scale_2 = scale_y * scale_x;
    scaleSrc[2] = scale_2;
    std::memcpy(&scaleVec[2], &scaleSrc[2], 8);

    // Get parent module and apply transform
    ::manager::LayoutClass* parent_module =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent_obj)));
    ::manager::SetLayoutClassScaleElem(parent_module, scaleVec, 0);

    if (scale_y == 0.0f) {
        ::manager::ScriptAnimationClass* const cls =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(parent_obj));
        int32_t state_val = cls->playMode;

        if (state_val != 1) {
            _SCRStartLWS(parent_obj, -1, 1, 0);
        }
        return;  // 40144ef0 / 40144f08: both sub-paths reach the epilogue
    }

    // Main discharge path
    ::manager::ScriptAnimationClass* const cls2 =
        ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(parent_obj));
    int32_t state_val_2 = cls2->playMode;

    if (state_val_2 != 5) {
        _SCRStartLWS(parent_obj, -1, 5, 0);
    }

    // Load discharge position
    std::memcpy(centrePos, discharge_pos, 16);

    // Apply Y offset from the edit-work block
    float y_offset = data->offsetY;  // lwc1 f2,28(s4) @0x40144F40
    float discharge_y = centrePos[1];
    discharge_y += scale_y * y_offset;
    centrePos[1] = discharge_y;

    // Duplicate positions for collision check
    std::memcpy(minCorner, centrePos, 16);
    std::memcpy(maxCorner, centrePos, 16);

    // Compute adjusted positions
    float pos_x_1 = minCorner[0];
    float pos_x_2 = minCorner[2];
    float pos_x_base = maxCorner[0];
    float pos_z_base = maxCorner[2];

    minCorner[0] = pos_x_1 - scale_x;
    minCorner[2] = pos_x_2 - scale_x;
    maxCorner[0] = pos_x_base + scale_x;
    maxCorner[2] = pos_z_base + scale_x;

    // Collision check
    const ::manager::CameraContext* global_obj = ::manager::iosgluGetCameraContext();
    int32_t collision = ::manager::clipByMinMaxCube(minCorner, maxCorner, global_obj->matrix5A0);

    if (collision != 0) {
        return;
    }

    std::memcpy(sp0, data->color, 16);  // lq v0,0(s4) @0x40144FC0
    int* fogPtr = ::manager::getFogUnderWater();
    uint32_t valid = *reinterpret_cast<uint32_t*>(fogPtr);
    if (valid != 0) {
        ::kernel::iosDlPushLayer(11);
    } else {
        ::kernel::iosDlPushLayer(21);
    }

    // 0x40144FFC: the tagged ref is the definition's FIELD ref18.
    uint32_t effect_param;
    {
        extern int32_t DldSysUndefSymbol;
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&obj->def->texListRef));
        const ::kernel::ps2mem::BackRef<void> tag = obj->def->texListRef;
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        effect_param = (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                           ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs
                           : 0u;
    }

    ::manager::texTransRequest(::kernel::ps2mem::ps2ptr<DischargeTexRec>(effect_param)->texObj, 0, 0);
    ::manager::transMicroCode(7);

    constexpr uint32_t TIME_CONST_ADDR = cell::gamecore::dischargePtclMatParams;
    std::memcpy(ptclMatParams, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(TIME_CONST_ADDR)), 16);

    // Begin effect rendering
    ::manager::ptclmanBegin();
    ::manager::ptclmanBuildMatPacket(ptclMatParams[0], ptclMatParams[1], 1);
    ::manager::ptclmanEnd();

    constexpr float ANGLE_SCALE = 0x1.921fb40000000p+2;  // 2*PI (0x40c90fda)
    DischargeRingSlot* quat_ptr = ::kernel::ps2mem::ps2ptr<DischargeRingSlot>(static_cast<std::uint32_t>(quat_base));

    // 4014ab70 blez s5 and 4014acdc beq s1,zero both land on the iosDlPopLayer at 4014ad04.
    for (int i = 0; i < particle_count; i++, ++quat_ptr) {
        uintptr_t particle_obj = reinterpret_cast<uintptr_t>(::manager::ptclDisplayListGet(2));

        float time_scale = gcGlobal()->animeDelta;
        if (time_scale != 0.0f) {
            float rand1 = ::kernel::iosGetRandom();
            ::kernel::iosGetSinCosf(quat_ptr->sinCosA, rand1 * ANGLE_SCALE);

            float rand2 = ::kernel::iosGetRandom();
            ::kernel::iosGetSinCosf(quat_ptr->sinCosB, rand2 * ANGLE_SCALE);
        }
        if (particle_obj == 0) {
            continue;
        }

        uint8_t* particle = reinterpret_cast<uint8_t*>(particle_obj);

        // ===== VU0 SECTION 1 =====
        using namespace vu0;

        // Compute discharge direction scaled by combined factor
        float discharge_scale = scale_y * scale_x;
        const float* const dir_vec = quat_ptr->dir;

        vec4f vf5 = load(dir_vec);

        // vmulbc.xyz.x vf5, vf5, vf6
        vec4f vf6;
        std::memcpy(&vf6.x, &discharge_scale, 4);
        vf5.x *= vf6.x;
        vf5.y *= vf6.x;
        vf5.z *= vf6.x;
        // vf5.w unchanged

        store(particle, vf5);

        // ===== VU0 SECTION 2 =====
        // Add discharge position offset
        vec4f vf5_vel = load(particle);
        vec4f vf6_pos = load(centrePos);

        // vadd.xyz vf5, vf5, vf6
        vf5_vel.x += vf6_pos.x;
        vf5_vel.y += vf6_pos.y;
        vf5_vel.z += vf6_pos.z;
        // vf5_vel.w unchanged

        store(particle, vf5_vel);

        // 4014ac24 sub.s f0,f0,f2: (+0x14 - +0x18) * scale_y + +0x18.
        float max_size = data->maxSize;
        float min_size = data->minSize;
        float y_interp = (max_size - min_size) * scale_y + min_size;
        *reinterpret_cast<float*>(particle + 0x0c) = y_interp;

        // Copy parent work vector
        std::memcpy(particle + 0x10, sp0, 16);

        // Copy quaternion base
        std::memcpy(particle + 0x20, quat_ptr->sinCosA, 16);

        // ===== VU0 SECTION 3 =====
        // Compute secondary particle velocity
        discharge_scale = scale_y * scale_x * data->secandRadiusCoff;  // lwc1 f2,32(s4) @0x40145164

        vf5 = load(dir_vec);
        std::memcpy(&vf6.x, &discharge_scale, 4);

        // vmulbc.xyz.x vf5, vf5, vf6
        vf5.x *= vf6.x;
        vf5.y *= vf6.x;
        vf5.z *= vf6.x;

        store(particle + 0x30, vf5);

        // ===== VU0 SECTION 4 =====
        // Add position offset to secondary
        vf5 = load(particle + 0x30);
        vf6 = load(centrePos);

        vf5.x += vf6.x;
        vf5.y += vf6.y;
        vf5.z += vf6.z;

        store(particle + 0x30, vf5);

        // Compute secondary Y with scale
        y_interp = (max_size - min_size) * scale_y + min_size;
        y_interp *= data->secandSizeCoff;  // lwc1 f1,36(s4) @0x401451B4
        *reinterpret_cast<float*>(particle + 0x3c) = y_interp;

        // Copy work data
        std::memcpy(particle + 0x40, sp0, 16);
        std::memcpy(particle + 0x50, quat_ptr->sinCosB, 16);

        ::manager::ptclDisplayListPut(2);
        ::manager::ptclmanBegin();
        ::manager::ptclmanBuildEnvPacket(1.0f, ptclMatParams, 2, quat_ptr->rotMatrix, 0, 0);
        ::manager::ptclmanBuildVtxPacket(reinterpret_cast<void*>(particle_obj), 2);
        ::manager::ptclmanEnd();
    }

    ::kernel::iosDlPopLayer();
}

// Exact port of renderParticleEffects (RETAIL GAMECORE 0x401529C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014DB28 -- work offsets +0x40, stride 0x80, layer 18 + surface reset, microcode 7
// UPGRADED: mods -- renderParticleEffects is hookable
inline void renderParticleEffects(int effectObjAddr, int sysWorkAddr, int particleAddr, uint32_t* colorOutBase) {
    AOM_MOD_HOOK(renderParticleEffects, effectObjAddr, sysWorkAddr, particleAddr, colorOutBase);
    extern int32_t DldSysUndefSymbol;
    SpecialEffectSysWork* const sys =
        ::kernel::ps2mem::ps2ptr<SpecialEffectSysWork>(static_cast<uint32_t>(sysWorkAddr));
    int groupCount = sys->groupCount;
    // UNRECOVERABLE: a zero group count reaches the compiler's divide trap (break 7 at 0x40152A24);
    // the PS2 handler's outcome is not in the module. Choice: return, which retail does for
    // every count <= 0 at 0x40152B44 after one side-effect-free getter.
    if (groupCount == 0) {
        return;
    }

    int totalItems = sys->particleCount;
    int itemsPerGroup = totalItems / groupCount;
    int remainder = totalItems % groupCount;

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const SpecialEffectObj* const effectObj = ps2ptr<SpecialEffectObj>(static_cast<uint32_t>(effectObjAddr));
    const uint32_t ref1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&effectObj->def->groupRef));
    const ::kernel::ps2mem::BackRef<void> val1 = effectObj->def->groupRef;
    uint32_t header = val1.back() != 0 ? *ps2ptr<uint32_t>(ref1 - val1.back()) : 0u;
    const uint32_t level1 = (header != 0 && header != undef)
                                ? ps2ptr<::kernel::SheetHeader>(header)->dataAdrs +
                                      val1.index() * ps2ptr<::kernel::SheetHeader>(header)->type->recordSize
                                : 0u;
    const ::kernel::ps2mem::BackRef<void> val2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(level1);
    const uint32_t mask2 = val2.back();
    header = mask2 != 0 ? *ps2ptr<uint32_t>(level1 - mask2) : 0u;
    const int dataPtr = (header != 0 && header != undef)
                            ? static_cast<int>(ps2ptr<::kernel::SheetHeader>(header)->dataAdrs +
                                               val2.index() * ps2ptr<::kernel::SheetHeader>(header)->type->recordSize)
                            : 0;

    alignas(16) uint64_t romConst[2] = {
        // sp+0: one quadword (sd 0/8(sp))
        *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::dischargeColorConst)),
        *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::dischargeColorConst + 0x8u))};

    uint32_t* colorOut = colorOutBase;

    const ::manager::CameraContext* globalState = ::manager::iosgluGetCameraContext();
    float viewX = globalState->position[0];
    float viewY = globalState->position[1];
    float viewZ = globalState->position[2];
    if (groupCount <= 0) {
        return;
    }

    uint8_t subStruct[64];
    ::kernel::iosUnitMatrix(*reinterpret_cast<kernel::Mat4*>(subStruct));
    ::kernel::iosRotMatrixX(*reinterpret_cast<kernel::Mat4*>(subStruct), 1.570796251296997f);

    if (dataPtr != 0) {
        ::kernel::iosDlPushLayer(18);
        ::manager::modelResetSurface(18);

        int groupIdx = 0;
        if (groupCount > 0) {
            do {
                int visibleCount = 0;

                float distThreshold = sys->editData->drawDistance;
                float maxDistSq = distThreshold * distThreshold;
                float nearDistSq = maxDistSq * 0.79999995f;

                int itemsInGroup = itemsPerGroup;
                if (groupIdx < remainder) {
                    itemsInGroup++;
                }

                uint32_t colorR = colorOut[0];
                uint32_t colorG = colorOut[1];
                uint32_t colorB = colorOut[2];
                uint32_t colorA = colorOut[3];

                int remaining = itemsInGroup;
                SpecialEffectParticle* partPtr = ps2ptr<SpecialEffectParticle>(static_cast<uint32_t>(particleAddr));

                while (remaining > 0) {
                    float pX = partPtr->pos[0];
                    float pY = partPtr->pos[1];
                    float pZ = partPtr->pos[2];

                    float dx = viewX - pX;
                    float dy = viewY - pY;
                    float dz = viewZ - pZ;
                    float distSq = dx * dx + dy * dy + dz * dz;

                    remaining--;

                    if (distSq < nearDistSq) {
                        visibleCount++;
                        *reinterpret_cast<uint32_t*>(&partPtr->alpha) = colorA;
                    } else if (distSq < maxDistSq) {
                        visibleCount++;
                        float alpha =
                            AI_GetInterRatio(distSq, nearDistSq, maxDistSq, *reinterpret_cast<float*>(&colorA), 0.0f);
                        partPtr->alpha = alpha;
                    } else {
                        partPtr->alpha = -1.0f;
                    }

                    ++partPtr;
                }

                if (visibleCount > 0) {
                    uint32_t* batch = reinterpret_cast<uint32_t*>(::manager::ptclDisplayListGet(visibleCount));

                    if (batch != nullptr) {
                        uint32_t* texPtr =
                            ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(groupIdx * 4 + dataPtr));
                        const ::kernel::ps2mem::BackRef<void> texTag =
                            *reinterpret_cast<const ::kernel::ps2mem::BackRef<void>*>(texPtr);
                        uint32_t texSize = texTag.back();
                        int texHeader;
                        if (texSize == 0) {
                            texHeader = 0;
                        } else {
                            texHeader = *::kernel::ps2mem::ps2ptr<int>(
                                static_cast<std::uint32_t>(static_cast<int>(reinterpret_cast<std::uintptr_t>(texPtr)) -
                                                           static_cast<int>(texSize)));
                        }

                        int texData;
                        if (texHeader == 0 || texHeader == DldSysUndefSymbol) {
                            texData = 0;
                        } else {
                            const ::kernel::SheetHeader* const texSheet =
                                ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(texHeader));
                            texData =
                                static_cast<int>(texSheet->dataAdrs + texTag.index() * texSheet->type->recordSize);
                        }

                        uint32_t texParam = ps2ptr<DischargeTexRec>(static_cast<uint32_t>(texData))->texObj;

                        int remaining2 = itemsInGroup;
                        const SpecialEffectParticle* srcPart =
                            ps2ptr<SpecialEffectParticle>(static_cast<uint32_t>(particleAddr));
                        uint32_t* dest = batch;

                        while (remaining2 > 0) {
                            float visibility = srcPart->alpha;

                            if (visibility >= 0.0f) {
                                std::memcpy(&dest[0], srcPart->pos, 16);

                                std::memcpy(&dest[8], &srcPart->headingCos, 4);
                                std::memcpy(&dest[9], &srcPart->headingSin, 4);
                                dest[10] = static_cast<uint32_t>(srcPart->unused_texOffsetU);
                                dest[11] = static_cast<uint32_t>(srcPart->unused_texOffsetV);

                                float interp =
                                    AI_GetInterRatio(srcPart->randomFactor, 0.0f, 1.0f, sys->sizeMin, sys->sizeMax);
                                dest[3] = *reinterpret_cast<uint32_t*>(&interp);

                                dest[4] = colorR;
                                dest[5] = colorG;
                                dest[6] = colorB;
                                dest[7] = colorA;

                                std::memcpy(&dest[7], &srcPart->alpha, 4);

                                dest += 12;
                            }

                            remaining2--;
                            ++srcPart;
                        }

                        ::manager::ptclDisplayListPut(visibleCount);
                        ::manager::texTransRequest(texParam, 0, 0);
                        ::manager::transMicroCode(7);  // retail table index (the host table is retail)
                        ::manager::ptclmanBegin();
                        ::manager::ptclmanBuildMatPacket(1.0f, 1.0f, 0);
                        ::manager::ptclmanBuildEnvPacket(1.0f, romConst, 2, subStruct, 0, 0);
                        ::manager::ptclmanBuildVtxPacket(reinterpret_cast<void*>(batch), visibleCount);
                        ::manager::ptclmanEnd();
                    }
                }

                groupIdx++;
                sys->activeCount += visibleCount;
                particleAddr += itemsInGroup * static_cast<int>(sizeof(SpecialEffectParticle));
            } while (groupIdx < groupCount);
        }

        ::kernel::iosDlPopLayer();
    }
}

// Exact port of renderParticleEffectsVariant (RETAIL GAMECORE 0x40152E58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014DFB8 -- work offsets +0x40, layers 11 / 18 + surface reset, microcode 7
// UPGRADED: mods -- renderParticleEffectsVariant is hookable
inline void renderParticleEffectsVariant(std::int32_t effectObjAddr, std::int32_t sysWorkAddr, std::int64_t unreadA2,
                                         std::int64_t unreadA3, const std::uint8_t* effectNodes) {
    AOM_MOD_HOOK(renderParticleEffectsVariant, effectObjAddr, sysWorkAddr, unreadA2, unreadA3, effectNodes);
    SpecialEffectSysWork* const sys =
        ::kernel::ps2mem::ps2ptr<SpecialEffectSysWork>(static_cast<std::uint32_t>(sysWorkAddr));
    std::int32_t total = sys->nodeCount;
    std::int32_t visibleTotal = 0;
    if (total > 0) {
        const SpecialEffectNode* p = reinterpret_cast<const SpecialEffectNode*>(effectNodes);
        for (std::int32_t i = 0; i < total; ++i, ++p) {
            const std::int32_t nodeActive = p->active;
            const std::int32_t particleAddr = p->particle;
            if (nodeActive != 0 && particleAddr != 0 &&
                0.0f <=
                    ::kernel::ps2mem::ps2ptr<SpecialEffectParticle>(static_cast<std::uint32_t>(particleAddr))->alpha) {
                ++visibleTotal;
            }
        }
    }
    if (visibleTotal <= 0)
        return;

    void* batch = ::manager::ptclDisplayListGet(visibleTotal);
    if (batch == nullptr)
        return;

    using ::kernel::ps2mem::ps2ptr;
    extern std::int32_t DldSysUndefSymbol;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::uint32_t groupObj = 0;
    {
        const SpecialEffectObj* const effectObj = ps2ptr<SpecialEffectObj>(static_cast<std::uint32_t>(effectObjAddr));
        const std::uint32_t ref =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&effectObj->def->groupRef));
        const ::kernel::ps2mem::BackRef<void> tag = effectObj->def->groupRef;
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            groupObj = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    // The word at groupObj+4 is decoded with no index term and no test of groupObj itself.
    std::uint32_t texHeader = 0;
    {
        const std::uint32_t ref = groupObj + static_cast<std::uint32_t>(offsetof(DischargeGroupRec, texListRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            texHeader = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const std::uint32_t texParam = ps2ptr<DischargeTexRec>(texHeader)->texObj;

    const void* colorQw = reinterpret_cast<const void*>(&dischargeColorConstB());
    ::kernel::Mat4 subStruct;
    ::kernel::iosUnitMatrix(subStruct);
    ::kernel::iosRotMatrixX(subStruct, 1.570796251296997f);

    const SpecialEffectNode* p = reinterpret_cast<const SpecialEffectNode*>(effectNodes);
    std::uint8_t* dest = reinterpret_cast<std::uint8_t*>(batch);
    for (std::int32_t i = 0; i < total; ++i, ++p) {
        const std::int32_t nodeActive = p->active;
        const std::int32_t particleAddr = p->particle;
        if (nodeActive == 0 || particleAddr == 0 ||
            !(0.0f <= ps2ptr<SpecialEffectParticle>(static_cast<std::uint32_t>(particleAddr))->alpha)) {
            continue;
        }
        std::memcpy(dest + 0x00, p->pos, 12);
        std::memcpy(dest + 0x0C, &p->scale, 4);
        // dest+0x10..0x1B is All1Vector's xyz (the lq/sq through sp+0 at 0x40152FB4/0x40153048).
        const float one = 1.0f;
        std::memcpy(dest + 0x10, &one, 4);
        std::memcpy(dest + 0x14, &one, 4);
        std::memcpy(dest + 0x18, &one, 4);
        std::memcpy(dest + 0x1C, &p->alpha, 4);
        std::memcpy(dest + 0x20, p->sinCos, 16);
        dest += 0x30;
    }

    if (*::manager::getFogUnderWater() != 0) {
        ::kernel::iosDlPushLayer(11);
    } else {
        ::kernel::iosDlPushLayer(18);
        ::manager::modelResetSurface(18);
    }
    ::manager::ptclDisplayListPut(visibleTotal);
    ::manager::texTransRequest(texParam, 0, 0);
    ::manager::transMicroCode(7);
    ::manager::ptclmanBegin();
    ::manager::ptclmanBuildMatPacket(1.0f, 1.0f, 0);
    ::manager::ptclmanBuildEnvPacket(1.0f, colorQw, 2, &subStruct, nullptr, nullptr);
    ::manager::ptclmanBuildVtxPacket(batch, visibleTotal);
    ::manager::ptclmanEnd();
    ::kernel::iosDlPopLayer();

    sys->nodeDrawCount = visibleTotal;
}

// Exact port of dischargeTerm (RETAIL GAMECORE 0x4014ADD8)
// UPGRADED: mods -- dischargeTerm is hookable
inline void dischargeTerm(uint8_t* discharge_obj) {
    AOM_MOD_HOOK(dischargeTerm, discharge_obj);
    int32_t work = getSpecialEffectObjWork(static_cast<int>(reinterpret_cast<uintptr_t>(discharge_obj)));
    int32_t objToDelete =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<DischargeWork>(static_cast<uint32_t>(work))->lws);
    // 40145308: tail jump
    ::kernel::isysRequestDeleteObj(objToDelete);
}

// Exact port of getDischargeSize (RETAIL GAMECORE 0x4014AD98):
// UPGRADED: mods -- getDischargeSize is hookable
//   Returns computed discharge work size based on particle count.
//   work+0x10 contains particle count as float
//   Size formula: (particleCount * 112.0) + 32.0
inline int getDischargeSize(uint8_t* discharge_obj) {
    AOM_MOD_HOOK(getDischargeSize, discharge_obj);
    uint32_t obj_id = reinterpret_cast<const SpecialEffectDef*>(discharge_obj)->editWorkDef;
    // 0x401452b8 reloc 'getEditWorkInitData' (MANAGER 0x402E2388); a null id stays null.
    const DischargeEditWorkInitData* const work = reinterpret_cast<const DischargeEditWorkInitData*>(
        ::manager::getEditWorkInitData(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj_id))));
    float particle_count = work->devideNum;
    return static_cast<int>(particle_count * 112.0f + 32.0f);
}

}  // namespace gamecore
