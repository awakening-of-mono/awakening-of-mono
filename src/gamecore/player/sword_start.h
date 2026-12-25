#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector / ::ZUnitVector / ::IdentityQuaternion / ::ZeroPoint
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../manager/model/nmo_model_header_struct.h"

// The three local callees are global-scope bodies:
inline void computeDirectionDotProducts(uint8_t* objPtr,
                                        uint8_t* swordPosIn);    // 0x401ACFC0
inline void computeCollisionLerp(uint8_t* a0, uint8_t* a1);      // 0x401AC158
inline void updateWeakpointEffectDisplay(uint64_t* swordPoint);  // 0x401AC7D8

namespace kernel {
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);  // 0x4000F9D8
inline void GetQuaternionFromMatrix(float* q, const float* m);                                       // 0x4000FFE0
inline void iosApplyRotMatrix(Mat4& out, const Mat4& mat, const Mat4& vec);                          // 0x4000C940
inline float iosGetATan2fExact(float y, float x);
inline float iosGetCosf(float rad);
inline float iosGetSinf(float rad);
}

namespace manager {
inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
namespace lightlayout {
inline void _CalcLightLayoutObj(int32_t layoutObj, int32_t resolveLightParent);  // 0x4027A608
}
}  // namespace manager

namespace gamecore {

inline void nico_weaponUpdateGeometry(intptr_t objData);  // 0x4013E0C0
inline int isSeamlessStage();                             // 0x40121838
inline uint64_t SCRGetFirstObj(uint32_t listAddr);        // 0x4013C3A0
inline uint8_t isWeaponTargetMarker(void* scriptObj);     // 0x401713C0
inline std::intptr_t CheckSCRCharaAIWorkPtr(void* obj);   // 0x40187310
std::int32_t _omakeSelectFlagChk(int id);                 // 0x40113A08
void scrRun();                                            // 0x40187200

// Exact port of nico_swordstart (RETAIL GAMECORE 0x401C21B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AD470 -- adds the _CalcLightLayoutObj light pass and the light-quad scale
// UPGRADED: mods -- nico_swordstart is hookable
inline void nico_swordstart() {
    AOM_MOD_HOOK(nico_swordstart);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t obj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s1
    uint8_t* const lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // s2
    uint8_t* const layoutClass = ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(lc));
    ::manager::LayoutClass* const layoutClassObj = reinterpret_cast<::manager::LayoutClass*>(layoutClass);

    float* const nodeMatrix =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::swordNodeMatrix));
    float* const swordQuat =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::fxQuatCellDefault));  // s0
    float* const swordPoint = fxPosCellDefault();

    alignas(16) uint8_t sp_00[16];  // world sword point
    // UNRECOVERABLE: sp+0x10 is read at 0x401AD680 before the first iosApplyRotMatrix writes it
    // (nothing in the prologue stores there), so the first pass through the angle arm reads stale
    // stack. CHOICE: zero, the host's value for a never-written local.
    alignas(16) uint8_t sp_10[16] = {};  // s5, iosApplyRotMatrix output
    alignas(16) uint8_t sp_20[16];
    alignas(16) uint8_t sp_30[16];  // s8
    alignas(16) uint8_t sp_40[16];
    std::memcpy(sp_20, reinterpret_cast<const void*>(&swordStartNegXAxis()),
                16);            // {-1,0,0,1}
    std::memset(sp_30, 0, 16);  // 0x401AD4F0
    std::memcpy(sp_40, reinterpret_cast<const void*>(&swordStartTipOfs()),
                16);                            // {0,0,0.1,1}
    reinterpret_cast<float*>(sp_30)[3] = 1.0f;  // 0x401AD52C

    const std::int32_t* const armA = &swordFxFieldActive();
    const std::int32_t* const armB = &swordFxBossActive();

    while (true) {
        swordFlareHitPlaneAttribute() = 0;  // 0x401AD548 sd
        if (gcGlobal()->pauseGame == 0) {   // gcGlobalVar+0x1AC
            nico_weaponUpdateGeometry(static_cast<intptr_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc))));
            ::manager::FlushCollisionWork(static_cast<int32_t>(obj));
        }

        if (isSeamlessStage() != 0) {
            ::manager::lightlayout::_CalcLightLayoutObj(static_cast<int32_t>(obj), 0);  // 0x401C22BC

            const ::manager::DispModelClass* const mat = layoutClassObj->dispBlock.get();
            const uint32_t m0 = mat->model.addr;
            const uint32_t m0_20 = ps2ptr<::kernel::IsysModuleObj>(m0)->entry;
            const float lightScale =
                ps2ptr<::manager::NmoModelData>(ps2ptr<::manager::NmoModelHeader>(m0_20)->data)->lightColorScale;
            float* const lightQuad = mat->currentPacket->lightColor[3];
            const vec4f lq = load(lightQuad);
            store(lightQuad, vec4f{lq.x * lightScale, lq.y * lightScale, lq.z * lightScale, lq.w * lightScale});

            const float* m = ps2ptr<float>(layoutClassObj->nodeMatrices2.addr);
            const vec4f c0 = load(m), c1 = load(m + 4), c2 = load(m + 8), c3 = load(m + 12);
            store(swordPoint, mat4_mul_vec4(c0, c1, c2, c3, load(sp_40)));  // 0x401AD59C
            ::kernel::GetQuaternionFromMatrix(swordQuat,
                                              ps2ptr<float>(layoutClassObj->nodeMatrices2.addr));  // 0x401AD5A4

            // r * q: xyz = r.xyz q.w + q.xyz r.w + r x q (vopmula vf12,vf11 / vopmsub vf11,vf12).
            alignas(16) float axisQuat[4];
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisQuat, static_cast<int16_t>(-32768), ::XUnitVector);
            store(swordQuat, quat_mul(load(axisQuat), load(swordQuat)));
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisQuat, static_cast<int16_t>(-32768), ::ZUnitVector);
            store(swordQuat, quat_mul(load(axisQuat), load(swordQuat)));

            ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(nodeMatrix),
                                                      static_cast<int32_t>(obj), 0,
                                                      const_cast<float*>(::IdentityQuaternion),
                                                      const_cast<float*>(::ZeroPoint));  // 0x401AD660

            if (*armA != 0 || *armB != 0) {
                vec4f a = load(sp_10);
                vec4f b = load(reinterpret_cast<const void*>(&gcGlobal()->cameraDir[0]));  // gcGlobalVar+0x360
                a.z = a.z + a.y;
                b.z = b.z + b.y;
                // vrsqrt Q,vf0w,vf7w: a zero length gives Q = FLT_MAX, so the xyz stay 0.
                const float ia = vrsqrt(1.0f, a.x * a.x + a.y * a.y + a.z * a.z);  // 0x401AD6C8
                a = {a.x * ia, a.y * ia, a.z * ia, a.w};
                const float ib = vrsqrt(1.0f, b.x * b.x + b.y * b.y + b.z * b.z);  // 0x401AD6EC
                b = {b.x * ib, b.y * ib, b.z * ib, b.w};

                float f20 = ::kernel::iosGetCosf(::kernel::iosGetATan2fExact(a.z, a.x) * 8.0f);
                f20 = (f20 + 1.0f) * 0.5f;
                float sinTerm = ::kernel::iosGetSinf(::kernel::iosGetATan2fExact(-b.z, b.x));
                sinTerm = (sinTerm + 1.0f) * 0.5f;
                const float scale = swordStartTiltScale();
                // 0x3F0CCCCC / 0xBF0CCCCC: one ulp below +-0.55f.
                f20 = ((f20 + sinTerm) * 0.5f) * 0x1.199998p-1f * scale + -0x1.199998p-1f;
                reinterpret_cast<float*>(sp_30)[2] = f20;  // 0x401AD778
            }

            m = ps2ptr<float>(layoutClassObj->nodeMatrices2.addr);  // 0x401AD77C / 0x401AD678 delay slot

            const vec4f d0 = load(m), d1 = load(m + 4), d2 = load(m + 8), d3 = load(m + 12);
            store(sp_00, mat4_mul_vec4(d0, d1, d2, d3, load(sp_30)));  // 0x401AD7A4
            ::kernel::iosApplyRotMatrix(
                *reinterpret_cast<::kernel::Mat4*>(sp_10),
                *reinterpret_cast<const ::kernel::Mat4*>(ps2ptr<float>(layoutClassObj->nodeMatrices2.addr)),
                *reinterpret_cast<const ::kernel::Mat4*>(sp_20));  // 0x401AD7B4

            // a2 = sp+0x10 is also set at both local calls; neither callee reads it.
            if (*armA != 0) {
                ::computeDirectionDotProducts(ps2ptr<uint8_t>(obj), sp_00);  // 0x401AD7CC
            } else if (*armB != 0) {
                void* const player = reinterpret_cast<void*>(
                    static_cast<std::uintptr_t>(static_cast<uint32_t>(SCRGetFirstObj(static_cast<std::uint32_t>(
                        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))));  // gcGlobalVar+0x2B0
                if (isWeaponTargetMarker(player) != 0) {
                    ::computeCollisionLerp(ps2ptr<uint8_t>(obj), sp_00);  // 0x401AD808
                }
            } else {
                reinterpret_cast<std::int32_t&>(swordLineWidthTarget()) = 0;
                reinterpret_cast<std::int32_t&>(swordLineWidthCur()) = 0;
            }

            void* const boss = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(static_cast<uint32_t>(SCRGetFirstObj(static_cast<std::uint32_t>(
                    reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))))));  // gcGlobalVar+0x2B8
            if (CheckSCRCharaAIWorkPtr(boss) != 0) {
                ::updateWeakpointEffectDisplay(reinterpret_cast<uint64_t*>(sp_00));  // 0x401AD844
            } else {
                const uint32_t emitter = swordGlowParticle();
                if (emitter != 0) {
                    const uint32_t sheet = ::kernel::xff_import::rd32(
                        ::kernel::xff_import::resolveImport("SParticleSheetData_S_GLOW_CLEAR"));
                    ::manager::set_npe_blend_ratio_particle_emitter(1.0f, sheet, emitter);  // 0x401AD86C
                }
            }

            uint8_t* parentLc = nullptr;
            ::manager::LayoutClass* parentLcObj =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(parentLc));
            if (layoutClassObj->hasGeometryPointer != 0) {  // 0x401C25FC
                parentLc = reinterpret_cast<uint8_t*>(
                    ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::GetGeometryPointerObject(
                        &reinterpret_cast<::manager::LayoutClass*>(layoutClass)->geometryPointer)))));
                parentLcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                    reinterpret_cast<uintptr_t>(parentLc));  // 0x401C2608
            }
            bool hide = false;
            if (parentLc != nullptr) {
                const ::manager::DispModelClass* const pmat = parentLcObj->dispBlock.get();
                hide = (pmat->dispFlags & ::manager::kDispModelAnyHide) != 0;  // 0x401C2624
            }
            if (!hide)
                hide = _omakeSelectFlagChk(7) != 0;  // 0x401C2634
            ::manager::SetLayoutObjAccessSwitch(static_cast<int>(obj), static_cast<char>(hide ? 0 : 1));
        }

        scrRun();
    }
}

}  // namespace gamecore
