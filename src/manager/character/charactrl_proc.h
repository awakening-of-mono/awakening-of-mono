#pragma once
#include "../manager_cells_scalar.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>   // [schar-cc] body-entry diagnostic (AOM_DIAG_SCHAR)
#include <cstdlib>  // getenv
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../link/name_registry_backend.h"
#include "../input/pad_manager_data.h"
#include "character_class_struct.h"
#include "control_def_rec_struct.h"
#include "../input/pad_manager_channel_struct.h"
#include "../geometry/layout_class_struct.h"

// The cc+0x9B8 control-bypass callback word is a PS2 code address (link_bridges.h dispatches it).
extern "C" int aomcc_charCtrl_bypassFunc(uint32_t fnAddr, int32_t obj, void* stage);
extern "C" void aomcc_charCtrl_execControlCallback(uint32_t ps2CodeWord, int32_t a0, int32_t a1);

namespace manager {

::manager::CharacterClass* GetCharacterClass(uint8_t* obj);                                   // 0x402419E0
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);                                         // 0x4026F1A0
void ccp_ResetCharacterClassMailRelationalTriggerFlags(float lockDelta, uint8_t* charClass);  // 0x4024d310
void ccp_RecvCharacterObjMail(int32_t obj);                                                   // 0x4024d328
void ccp_CheckLetter(int32_t obj, int32_t letterPtr);                                         // 0x402df430
void ccp_iosPadGetXZInputL(float* out, const void* padData);                                  // 0x40005870
void ccp_GetDifferencialQuaternionWithNoRegularize(void* out, const void* axis1, const void* dir,
                                                   const void* axis2);                           // 0x4000fec8
void ccp_computeSecureParentLinkInfo(uint8_t* output, uint8_t* charClass, const float* param3);  // 0x40247e90
void ccp_requestChildConditionAdditionMotions(int32_t p1, uint8_t* cc, int32_t p3, void* data,
                                              uint8_t flag);  // 0x4024a730
void ccp_collisionSubtaskDispatch(int32_t ownerObj, uint8_t* charClass, int32_t collData, void* data,
                                  uint8_t flag);  // 0x4024ae40
void ccp_GetMainAnimation(int32_t obj, float dt);
void ccp_GetSubAnimation(int32_t obj, float dt);
void ccp_ResetCharacterClassCtrlRelationInfos(uint8_t* charClass);  // 0x40242090

// Exact port of processCharaCtrlMailAndMotion (RETAIL MANAGER 0x4024FF98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024B6E0 -- one time step in f12 for the mail reset and the main/sub animation calls (preview split f12/f13); the after-motion-orient callback at cc+0x9BC runs last
// UPGRADED: coop -- a passenger's step leaves the horse to its driver's, so she runs once a tick and by one pad
// UPGRADED: mods -- processCharaCtrlMailAndMotion is hookable
inline void processCharaCtrlMailAndMotion(int32_t objHandle, int32_t camObj, int32_t ctrlMode, int32_t extended,
                                          float dt) {
    AOM_MOD_HOOK(processCharaCtrlMailAndMotion, objHandle, camObj, ctrlMode, extended, dt);
    using namespace vu0;

    const float f20 = dt;

    const int32_t s4 = objHandle;  // s4 = a0
    const int32_t s2 = camObj;     // s2 = a1
    const int32_t s3 = extended;   // s3 = a3
    const int32_t s5 = ctrlMode;   // s5 = a2 (input flag-index struct)

    uint8_t* const charClass = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));  // s8
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    const int32_t childTarget = charClassObj->controlTarget;  // childObj
    const bool pillion = ::aom_coopPillion(s4, childTarget);
    uint8_t* const collWork = reinterpret_cast<uint8_t*>(&charClassObj->controlDef);  // s1
    ::manager::CharaControlInput* const collRec = reinterpret_cast<::manager::CharaControlInput*>(collWork);

    if (AOM_DBG_ON(DiagSchar)) {
        static int s_entries = 0;
        if (s_entries++ < 6)
            AOM_DBG_ERR("[schar-cc] FUN_4024b6e0 BODY ENTERED obj=0x%08x cc=0x%08x "
                        "dt=%.4f childObj(cc+0x940)=0x%08x objHandle(cc+0x950)=0x%08x "
                        "-> BLOCK1(P1a)=%s\n",
                        static_cast<unsigned>(s4), static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(charClass)),
                        (double)dt, static_cast<unsigned>(childTarget),
                        static_cast<unsigned>(charClassObj->controlledTarget),
                        (charClassObj->controlledTarget == s4) ? "FIRES" : "skip");
    }

    const int32_t stk_1096 = (s3 == 0) ? s2 : 1;
    const int32_t stk_1088 = charClassObj->controlledTarget;  // objHandleField
    ::manager::CharacterClass* const stk_1092Obj =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)));  // cc_childClass
    uint8_t* const stk_1092 = reinterpret_cast<uint8_t*>(stk_1092Obj);
    if (AOM_DBG_ON(DiagSchar) && s4 == 0x380154f0) {
        static int s_cp = 0;
        if (s_cp < 12) {
            ++s_cp;
            AOM_DBG_ERR(
                "[ctrlproc] ENTER #%d s4=0x%08x s6=0x%08x stk_1088=0x%08x slotA(stk==s4)=%d slotB(s6!=s4)=%d animMode(cc+0xfa0)=%d\n",
                s_cp, static_cast<unsigned>(s4), static_cast<unsigned>(childTarget), static_cast<unsigned>(stk_1088),
                (stk_1088 == s4) ? 1 : 0, (childTarget != s4) ? 1 : 0,
                GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))->demoMotionMode);
        }
    }

    // ---- P1a: child relation mail/handler — gate on objHandle (0x4024b75c) ----
    if (stk_1088 == s4 && !pillion) {
        uint8_t* const childCls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))));
        ::manager::CharacterClass* const childClsObj = reinterpret_cast<::manager::CharacterClass*>(childCls);
        ccp_ResetCharacterClassMailRelationalTriggerFlags(f20, childCls);
        ccp_RecvCharacterObjMail(childTarget);
        ccp_CheckLetter(childTarget,
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CheckDamageLetter));
        int8_t b = static_cast<int8_t>(childClsObj->clothResetSteps);
        if ((b & ::manager::kClothResetDone) != 0)
            reinterpret_cast<int8_t&>(childClsObj->clothResetSteps) = 0;
    }

    // ---- P1b: self relation mail/handler — skip if childObj==self (0x4024b7a4 beql) ----
    if (childTarget != s4) {
        uint8_t* const selfCls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        ::manager::CharacterClass* const selfClsObj = reinterpret_cast<::manager::CharacterClass*>(selfCls);
        ccp_ResetCharacterClassMailRelationalTriggerFlags(f20, selfCls);
        ccp_RecvCharacterObjMail(s4);
        ccp_CheckLetter(s4, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CheckDamageLetter));
        int8_t b = static_cast<int8_t>(selfClsObj->clothResetSteps);
        if ((b & ::manager::kClothResetDone) != 0)
            reinterpret_cast<int8_t&>(selfClsObj->clothResetSteps) = 0;
    }

    // ---- P1c: control callback @charClass+0x9b4 (0x4024b7ec) ----
    const int32_t controlCb = charClassObj->controlCallBackFunc;
    if (controlCb != 0)
        aomcc_charCtrl_execControlCallback(static_cast<uint32_t>(controlCb), s4, stk_1096);

    if (stk_1096 != 0) {
        ::manager::LayoutClass* const layoutClassObj =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2)));  // 0x4024b80c
        uint8_t* const layoutClass = reinterpret_cast<uint8_t*>(layoutClassObj);

        // 0x4024b810: secondPad = (s3 != 0).  s2 and s3 are both reassigned to secondPad.
        const bool secondPad = s3 != 0;
        const int32_t chanIdx = secondPad;  // = s2 = s3 after 0x4024b820
        const ::manager::PadManagerChannel* const padBase = padManagerData();
        const ::manager::PadManagerChannel* const padChan = padBase + chanIdx;  // mult by 3992 (EE 3-op)
        const ::manager::PadManagerChannel* const padChan0 = padBase;

        // 0x4009B828 / 0x4009B830 read the direct-input bit (0x40000) and X BEFORE the reset
        // below overwrites them; SCRPlayableCharaTurnDirectInput set both on the previous frame.
        const int32_t directBit = static_cast<int32_t>(static_cast<int64_t>(collRec->padButtonFlags << 14) >> 32) & 1;
        const float directX = collRec->padStickX;

        // 0x4024b814..b870: copy the 0x80-byte identity transform table into collWork.
        {
            const uint8_t* src =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::playableCtrlStatusDefault));
            uint8_t* dst = collWork;
            const uint8_t* end = src + 0x80;
            do {
                std::memcpy(dst + 0x00, src + 0x00, 8);
                std::memcpy(dst + 0x08, src + 0x08, 8);
                std::memcpy(dst + 0x10, src + 0x10, 8);
                std::memcpy(dst + 0x18, src + 0x18, 8);
                src += 0x20;
                dst += 0x20;
            } while (src != end);
        }

        // 0x4024b874..b888: restore the direct-input X and OR 0x40000 into the reset +0x78.
        if (directBit != 0) {
            const uint64_t w78 = collRec->padButtonFlags;
            collRec->padStickX = directX;
            collRec->padButtonFlags = w78 | kCharaPadDirectInput;
        }

        // 0x4024b88c..b8b0: pad channel input.  out buffer = sp (X at +0, Z at +8).
        alignas(16) float padXZ[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        ccp_iosPadGetXZInputL(padXZ, &padChan->state);
        if (AOM_DBG_ON(DiagWalk)) {
            static int s_pw = 0;
            if (s_pw < 12) {
                ++s_pw;
                AOM_DBG_ERR("[walk-pad] FUN_4024b6e0 padXZ=(%.4f,%.4f,%.4f) bVar9=%d chanFlags=0x%08x\n",
                            (double)padXZ[0], (double)padXZ[1], (double)padXZ[2], secondPad, padChan->state.held);
            }
        }

        // 0x4024b8b4: if secondPad != 0, run the deadzone / normalize / curve shaping.
        if (secondPad) {
            const uint32_t chanFlags = padChan->state.held;

            // Lane 0 comes from d-pad Up/Down, not Left/Right (0x4024b8bc..b8f4)
            float padX;
            if ((chanFlags & ::kernel::kIosPadDown) != 0)
                padX = -1.0f;
            else if ((chanFlags & ::kernel::kIosPadUp) != 0)
                padX = 1.0f;
            else
                padX = 0.0f;
            float padZ = padXZ[2];  // raw Z/stick component
            padXZ[0] = padX;        // swc1 f4,0(sp)

            float len2 = padX * padX + padZ * padZ;
            const float kThresh = 0.15999997f;  // 0x3e23d708
            if (len2 < kThresh) {
                // 0x4024b918: zero both axes (f6 = f3 dead).
                padXZ[0] = 0.0f;
                padXZ[2] = 0.0f;
            } else {
                const float len = ::vu0::ps2_sqrt(len2);
                const float inv = ::vu0::ps2_div(1.0f, len);
                const float normZ = padZ * inv;  // div f3 = f3 * (1/len)
                const float normX = padX * inv;  // div f1 = f4 * (1/len)
                if (!(len < 1.0f)) {
                    padXZ[0] = normX;
                    padXZ[2] = normZ;
                } else {
                    // 0x4024b968..baa0: per-axis deadzone curve (len < 1.0).
                    float absX = (normX < 0.0f) ? -normX : normX;  // |X_norm|
                    float absZ = (normZ < 0.0f) ? -normZ : normZ;  // |Z_norm|
                    const float k04 = 0.39999998f;                 // 0x3ecccccc
                    const float zDeadband = absZ * k04;            // Z deadband
                    const float xDeadband = absX * k04;            // X deadband

                    // ---- X axis remap (0x4024b9a0..ba14) ----
                    // c.olt.s f4,0 selects sign-handling; both arms share the same body.
                    float xOut;
                    {
                        bool cond;
                        if (padX < 0.0f)
                            cond = !((-padX) < xDeadband);  // bc1t -> ba18 (zero)
                        else
                            cond = !(padX < xDeadband);
                        if (cond) {
                            float xin = padXZ[0];                       // = f4 stored at sp+0
                            float denom = absX - xDeadband;             // sub f1,f5,f3b
                            float ratio = ::vu0::ps2_div(absX, denom);  // div f1,f5,f1
                            float base;
                            float sign;
                            if (xin < 0.0f) {
                                sign = -1.0f;
                                base = (-xin) - xDeadband;
                            } else {
                                sign = 1.0f;
                                base = xin - xDeadband;
                            }
                            xOut = sign * (base * ratio);
                        } else {
                            xOut = 0.0f;
                        }
                    }
                    padXZ[0] = xOut;

                    // ---- Z axis remap (0x4024ba1c..baa0), f6 = raw Z carried ----
                    float rawZ = padZ;
                    float zOut;
                    {
                        bool cond;
                        if (rawZ < 0.0f)
                            cond = !((-rawZ) < zDeadband);
                        else
                            cond = !(rawZ < zDeadband);
                        if (cond) {
                            float denom = absZ - zDeadband;
                            float ratio = ::vu0::ps2_div(absZ, denom);
                            float base;
                            float sign;
                            if (rawZ < 0.0f) {
                                sign = -1.0f;
                                base = (-rawZ) - zDeadband;
                            } else {
                                sign = 1.0f;
                                base = rawZ - zDeadband;
                            }
                            zOut = sign * (base * ratio);
                        } else {
                            zOut = 0.0f;
                        }
                    }
                    padXZ[2] = zOut;
                }
            }
        }

        // 0x4024baa8..bae4: write shaped control floats into collWork.
        {
            const float zComp = padXZ[2];
            collRec->padStickY = -zComp;  // *(collWork+4) = -Z
            uint64_t w78 = collRec->padButtonFlags;
            int32_t bit = static_cast<int32_t>(static_cast<int64_t>(w78 << 14) >> 32) & 1;
            if (bit == 0) {
                collRec->padStickX = padXZ[0];  // *(collWork+8) = X
            } else {
                collRec->padButtonFlags = w78 & ~kCharaPadDirectInput;
            }
        }

        // 0x4024bae8..bb14: VU0 squared-length of {X,_,Z,_} -> collWork+0
        //   vmul.xz vf7 ; vaddbc.x.z -> vf7.x = X*X + Z*Z
        float lenSqXZ;
        {
            vec4f vf7 = load(padXZ);
            const float x2 = vf7.x * vf7.x;
            const float z2 = vf7.z * vf7.z;
            lenSqXZ = x2 + z2;  // vaddbc.x.z : x += z
        }
        collRec->padStickLengthSq = lenSqXZ;

        // 0x4024bb18..bb30: threshold + store motion-table word at +0xc.
        const float kLenThresh = 0.009999998f;  // 0x3c23d708
        const int32_t motWord = padChan->stickStableFrames[1];

        // 0x4009BB30 `sw v1,12(s1)` sits in the delay slot of a plain bc1f, so it runs on both arms.
        collRec->padStickStableFrames = motWord;
        if (lenSqXZ > kLenThresh) {
            alignas(16) float ctrlVec[4];
            ctrlVec[0] = collRec->padStickX;
            ctrlVec[1] = collRec->padStickY;
            ctrlVec[2] = 0.0f;
            ctrlVec[3] = 0.0f;
            const vec4f vf8 = load(ctrlVec);

            const int32_t mat0Ptr = (layoutClass != 0) ? static_cast<int32_t>(layoutClassObj->nodeMatrices2.addr) : 0;
            if (mat0Ptr == 0) {
                static bool s_w = false;
                if (!s_w && (AOM_DBG_ON(DiagWalk) || AOM_DBG_ON(DiagSchar))) {
                    s_w = true;
                    AOM_DBG_ERR("[walk-pad] camera layout-class transform (GetLayoutClass(camObj)"
                                "+0x158) not resident (layoutClass=0x%08x) — skipping camera-relative control "
                                "correction (host camera-obj task scheduler-skipped); root-motion still runs.\n",
                                static_cast<unsigned>(reinterpret_cast<uintptr_t>(layoutClass)));
                }
            }
            if (mat0Ptr != 0) {
                const ::kernel::Mat4* const mat0 = layoutClassObj->nodeMatrices2.get();
                const vec4f m0 = load(mat0->m[0]), m1 = load(mat0->m[1]), m2 = load(mat0->m[2]), m3 = load(mat0->m[3]);

                // xfCtrl = mat0 * vf8  (vmulabc.x + vmaddabc.y + vmaddabc.z + vmaddbc.w)
                vec4f acc = vmulabc_x(m0, vf8);
                acc = vmaddabc_y(acc, m1, vf8);
                acc = vmaddabc_z(acc, m2, vf8);
                const vec4f xfCtrl = vmaddbc_w(acc, m3, vf8);  // -> s0 (sp+0x10)

                // xfRef = mat0 * ZUnitVectorInv
                // ZUnitVectorInv = (0,0,-1,0); reloc-trap fix (decoded 0x400330c0 = ZDirVector; arena unwired), see op1-camera-up-reloc-trap
                const vec4f vf8b = vec4f{0.0f, 0.0f, -1.0f, 0.0f};
                vec4f acc2 = vmulabc_x(m0, vf8b);
                acc2 = vmaddabc_y(acc2, m1, vf8b);
                acc2 = vmaddabc_z(acc2, m2, vf8b);
                const vec4f xfRef = vmaddbc_w(acc2, m3, vf8b);  // -> a2 (sp+0x40)

                // Build "dir" vector from the child-class quaternion at *(cc_childClass+0x13c).
                // (0x4024bbcc..bc0c) — lane-exact VU0.
                const uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<const uint8_t>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(stk_1092Obj->layout.quatPtr.addr)));
                const vec4f vf4 = load(quatPtr);
                vec4f vf5 = vmul(vf4, vf4);          // vf5 = vf4*vf4
                const vec4f vf6r = vmr32(vf4);       // vf6 = vmr32(vf4)
                const vec4f vf7q = vmul(vf6r, vf4);  // vf7 = vmr32(vf4)*vf4
                vec4f vf6{0, 0, 0, 0};
                vf6.z = 0.0f + vf7q.y;    // vaddbc.z.y vf6,vf0,vf7 (vf0.z=0)
                vf6.z = vf6.z - vf7q.w;   // vsubbc.z.w vf6,vf6,vf7
                vf6.y = 0.0f - vf5.x;     // vsubbc.y.x vf6,vf0,vf5 (vf0.y=0)
                vf6.y = vf6.y - vf5.z;    // vsubbc.y.z vf6,vf6,vf5
                vf6.x = vf7q.x + vf7q.z;  // vaddbc.x.z vf6,vf7,vf7
                vf6.w = 0.0f;             // vsub.w vf6,vf0,vf0
                vf5.w = 1.0f + 1.0f;      // vadd.w vf5,vf0,vf0 (vf0.w=1) -> 2.0
                vf6.x *= vf5.w;
                vf6.y *= vf5.w;
                vf6.z *= vf5.w;  // vmulbc.xyz.w vf6,vf6,vf5
                vf6.y += 1.0f;   // vaddbc.y.w vf6,vf6,vf0 (vf0.w=1)
                alignas(16) float dirVec[4];
                store(dirVec, vf6);  // -> a1 (sp+0x30)

                // ccp_GetDifferencialQuaternionWithNoRegularize(out=sp+0x50, dir=sp+0x30, xfRef=sp+0x40, YUnitVector)
                alignas(16) float diffQuat[4];
                alignas(16) float xfRefBuf[4];
                store(xfRefBuf, xfRef);
                ccp_GetDifferencialQuaternionWithNoRegularize(diffQuat, dirVec, xfRefBuf,
                                                              reinterpret_cast<const void*>(::YUnitVector));

                const vec4f vf8c = xfCtrl;
                vec4f vf12{0, 0, 0, 0};
                vf12.x = 0.0f + 1.0f;
                vf12.y = 0.0f + 1.0f;
                vf12.z = 0.0f + 1.0f;
                vf12.w = 0.0f;  // vaddbc.xyz.w vf0
                vec4f vf11 = load(diffQuat);
                vec4f vf14{0, 0, 0, 0}, vf15{0, 0, 0, 0}, vf16{0, 0, 0, 0};
                // vmr32.w vfX,vf0 sets only .w = vmr32(vf0).w = vf0.x = 0 (already 0).

                // vopmula.xyz ACC,vf11,vf12 ; vmadd.xyz vf11,vf0,vf0 (=ACC) ; vmadd.xyz vf10,vf11,vf12
                const vec4f cross_1112 = vopmula(vf11, vf12);
                vf11.x = cross_1112.x;
                vf11.y = cross_1112.y;
                vf11.z = cross_1112.z;
                vec4f vf10q;
                vf10q.x = cross_1112.x + vf11.x * vf12.x;
                vf10q.y = cross_1112.y + vf11.y * vf12.y;
                vf10q.z = cross_1112.z + vf11.z * vf12.z;
                vf10q.w = 0.0f;
                // vmul.xyz vf13,vf11,vf10
                vec4f vf13;
                vf13.x = vf11.x * vf10q.x;
                vf13.y = vf11.y * vf10q.y;
                vf13.z = vf11.z * vf10q.z;
                vf13.w = 0.0f;
                // vopmula.xyz ACC,vf11,vf10 ; vmaddbc.xyz.w vf15 ; vmsubbc.xyz.w vf16
                const vec4f cross_1110 = vopmula(vf11, vf10q);
                vf15.x = cross_1110.x + vf10q.x * vf11.w;
                vf15.y = cross_1110.y + vf10q.y * vf11.w;
                vf15.z = cross_1110.z + vf10q.z * vf11.w;
                vf16.x = cross_1110.x - vf10q.x * vf11.w;
                vf16.y = cross_1110.y - vf10q.y * vf11.w;
                vf16.z = cross_1110.z - vf10q.z * vf11.w;
                // vopmula.xyz ACC,vf13,vf12 ; vmadd.xyz vf17,vf13,vf12
                const vec4f cross_1312 = vopmula(vf13, vf12);
                vec4f vf17;
                vf17.x = cross_1312.x + vf13.x * vf12.x;
                vf17.y = cross_1312.y + vf13.y * vf12.y;
                vf17.z = cross_1312.z + vf13.z * vf12.z;
                vf17.w = 0.0f;
                // vopmula.xyz ACC,vf15,vf12 ; vmadd.xyz vf15,vf0,vf0 (=cross)
                const vec4f cross_1512 = vopmula(vf15, vf12);
                vf15.x = cross_1512.x;
                vf15.y = cross_1512.y;
                vf15.z = cross_1512.z;
                // vsub.xyz vf14,vf12,vf17
                vf14.x = vf12.x - vf17.x;
                vf14.y = vf12.y - vf17.y;
                vf14.z = vf12.z - vf17.z;
                // vmove.yz vf17,vf14
                vf17.y = vf14.y;
                vf17.z = vf14.z;
                // vmove.y chain (must be ordered exactly as disasm)
                vf14.y = vf16.y;  // vmove.y vf14,vf16
                vf16.y = vf15.y;  // vmove.y vf16,vf15
                vf15.y = vf17.y;  // vmove.y vf15,vf17
                // vmove.z chain
                vf14.z = vf15.z;  // vmove.z vf14,vf15
                vf15.z = vf16.z;  // vmove.z vf15,vf16
                vf16.z = vf17.z;  // vmove.z vf16,vf17
                // ACC = vf14*vf8c.x ; += vf15*vf8c.y ; += vf16*vf8c.z ; vf10 = ACC + vf0*vf8c.w
                vec4f accF = vmulabc_x(vf14, vf8c);
                accF = vmaddabc_y(accF, vf15, vf8c);
                accF = vmaddabc_z(accF, vf16, vf8c);
                const vec4f outVec = vmaddbc_w(accF, VF00, vf8c);
                alignas(16) float outBuf[4];
                store(outBuf, outVec);
                std::memcpy(collRec->padCameraStick, outBuf, 16);  // lq sp+0x10 -> sq s1+0x10
            }  // end matrix-correction block (mat0Ptr != 0)
        }
        // else (lenSqXZ <= threshold): the VU0 correction block is skipped.

        {
            uint64_t w78 = collRec->padButtonFlags;

            const ::manager::CharaCtrlInputIndexRec* const s5Rec =
                ::kernel::ps2mem::ps2ptr<const ::manager::CharaCtrlInputIndexRec>(static_cast<uint32_t>(s5));
            const int32_t bIdx8 = s5Rec->jumpButton;           // a3
            const int32_t bIdx4 = s5Rec->nextWeaponButton;     // a2
            const int32_t bIdx14 = s5Rec->horseCallButton;     // t1
            const int32_t bIdx18 = s5Rec->grabButton;          // t4
            const int32_t bIdx10 = s5Rec->actionButton;        // t5
            const int32_t bIdxC = s5Rec->attackButton;         // t6
            const int32_t bIdx0 = s5Rec->prevWeaponButton;     // t7
            const int32_t bIdx1c = s5Rec->viewColossusButton;  // s0

            // 0x4024bcac..bce4: a3=bIdx8 ; a1 = 1<<bIdx8 ; v1=*(padBase+8+chanByte); if(v1 & a1) *(cw+0x20)=1
            const uint32_t maskA3 = 1u << (bIdx8 & 31);
            if ((padChan->state.pressed & maskA3) != 0)
                collRec->padJumpPressed = 1;

            // 0x4024bce8..bd5c: v1=padBase+chanByte ; if(*(v1+0xc) & a1){ *(cw+0x2c)=1;
            //   *(cw+0x30)=fixed(angle[ (chanIdx*998+bIdx8)<<2 + (padBase+8) + 0xf00 ]) }
            if ((padChan->state.released & maskA3) != 0) {
                collRec->padJumpReleased = 1;
                collRec->padJumpReleasedHeldTime =
                    static_cast<float>(static_cast<uint32_t>(padChan->maxHoldFrames[bIdx8])) * 0.016666666f;
            }
            // 0x4024bd60..bddc: a0 = 1<<bIdx8 ; v1=chanByte+padBase ; if(*(v1) & a0){ *(cw+0x24)=1;
            //   *(cw+0x28)=fixed(angle[ (chanIdx*998+bIdx8)<<2 + padBase + 0xe88 ]) }
            if ((padChan->state.held & maskA3) != 0) {
                collRec->padJumpHeld = 1;
                collRec->padJumpHeldTime =
                    static_cast<float>(static_cast<uint32_t>(padChan->holdFrames[bIdx8])) * 0.016666666f;
            }
            // 0x4024bde0..be74: a3=chanByte ; t2=padBase+8 ; a0 = 1<<bIdx14 ;
            //   if(*(chanByte + t2) & a0) *(cw+0x34)=1
            const uint32_t maskT1 = 1u << (bIdx14 & 31);
            {
                // 0x4009BE04 `bnel v0,zero` / `sw a1,52(s1)`: a branch-likely runs its delay slot only
                // when TAKEN, so the store fires when the bit is SET.
                if ((padChan->state.pressed & maskT1) != 0)
                    collRec->padHorseCallPressed = 1;
                if ((padChan->state.released & maskT1) != 0) {
                    collRec->padHorseCallReleased = 1;
                    collRec->padHorseCallReleasedHeldTime =
                        static_cast<float>(static_cast<uint32_t>(padChan->maxHoldFrames[bIdx14])) * 0.016666666f;
                }
            }
            // 0x4024be78..bef4: a3=padBase ; v1=chanByte+padBase ; if(*(v1) & a0){ *(cw+0x38)=1;
            //   *(cw+0x3c)=fixed(angle[ (chanIdx*998+bIdx14)<<2 + padBase + 0xe88 ]) }
            if ((padChan->state.held & maskT1) != 0) {
                collRec->padHorseCallHeld = 1;
                collRec->padHorseCallHeldTime =
                    static_cast<float>(static_cast<uint32_t>(padChan->holdFrames[bIdx14])) * 0.016666666f;
            }
            const uint32_t maskT4 = 1u << (bIdx18 & 31);
            {
                if ((padChan->state.pressed & maskT4) != 0)
                    w78 |= kCharaPadGrabPressed;
                if ((padChan->state.held & maskT4) != 0) {
                    collRec->padGrabHeld = 1;
                    collRec->padGrabHeldTime =
                        static_cast<float>(static_cast<uint32_t>(padChan->holdFrames[bIdx18])) * 0.016666666f;
                }
            }
            // 0x4024bfa0..c0f4: t5/t6/t7/a2/s0 bit-set block -> state bits in w78.
            //   t2=padBase ; t4=t2+8(=padBase+8) ; t0=chanByte ; a1p = t0+t4 ; a3p = t0+t2.
            {
                const uint32_t chanPressed = padChan->state.pressed;
                const uint32_t chanHeld = padChan->state.held;

                if ((chanPressed & (1u << (bIdx10 & 31))) != 0)
                    w78 |= kCharaPadActionPressed;  // t5
                if ((chanHeld & (1u << (bIdx10 & 31))) != 0)
                    w78 |= kCharaPadActionHeld;
                if ((chanPressed & (1u << (bIdxC & 31))) != 0)
                    w78 |= kCharaPadAttackPressed;  // t6
                if ((chanHeld & (1u << (bIdxC & 31))) != 0)
                    w78 |= kCharaPadAttackHeld;
                if ((chanPressed & (1u << (bIdx0 & 31))) != 0)
                    w78 |= kCharaPadPrevWeaponPressed;  // t7
                if ((chanPressed & (1u << (bIdx4 & 31))) != 0)
                    w78 |= kCharaPadNextWeaponPressed;  // a2
                const uint32_t mS0 = 1u << (bIdx1c & 31);
                if ((chanPressed & mS0) != 0)
                    w78 |= kCharaPadViewColossusPressed;  // s0 (a1p)
                if ((chanHeld & mS0) != 0)
                    w78 |= kCharaPadViewColossusHeld;  // s0 (a3p)
                // 0x4024c0b8: a2p = chanByte + (padBase + 0xc) ; if(*(a2p) & mS0) w78|=0x80
                if ((padChan->state.released & mS0) != 0)
                    w78 |= kCharaPadViewColossusReleased;
                // 0x4024c0dc: if(*(a1p) & 8) w78|=0x100
                if ((chanPressed & ::kernel::kIosPadR1) != 0)
                    w78 |= kCharaPadR1Pressed;

                // 0x4024c0f8..c16c: v1 = chanByte + t4(=padBase+8) ; 0x4009C10C bnel on bit 0x200 -> store
                //   cw+0x48 when SET (likely delay slot) ;
                //   v1 = chanByte + (padBase+0xc) ; if(*(v1)&0x200){ cw+0x54=1; angle=*(padBase+0xf2c); cw+0x58 }
                if ((padChan->state.pressed & ::kernel::kIosPadL3) != 0)
                    collRec->padL3Pressed = 1;
                if ((padChan->state.released & ::kernel::kIosPadL3) != 0) {
                    collRec->padL3Released = 1;
                    collRec->padL3ReleasedHeldTime =
                        static_cast<float>(static_cast<uint32_t>(padChan0->maxHoldFrames[9])) * 0.016666666f;
                }
            }
            // 0x4024c170..c1d4: v1=chanByte+padBase ; if(*(v1)&0x200){ cw+0x4c=1; angle=*(padBase+0xeac); cw+0x50 }
            if ((padChan->state.held & ::kernel::kIosPadL3) != 0) {
                collRec->padL3Held = 1;
                collRec->padL3HeldTime =
                    static_cast<float>(static_cast<uint32_t>(padChan0->holdFrames[9])) * 0.016666666f;
            }
            // 0x4024c1d8..c254: v1=chanByte+padBase ; if(*(v1+8)&0x400) cw+0x5c=1 ;
            //   if(*(v1+0xc)&0x400){ cw+0x68=1; angle=*(padBase+0xf30); cw+0x6c }
            {
                if ((padChan->state.pressed & ::kernel::kIosPadR3) != 0)
                    collRec->padR3Pressed = 1;
                if ((padChan->state.released & ::kernel::kIosPadR3) != 0) {
                    collRec->padR3Released = 1;
                    collRec->padR3ReleasedHeldTime =
                        static_cast<float>(static_cast<uint32_t>(padChan0->maxHoldFrames[10])) * 0.016666666f;
                }
            }
            // 0x4024c258..c2bc: v1=chanByte+padBase ; if(*(v1)&0x400){ cw+0x60=1; angle=*(padBase+0xeb0); cw+0x64 }
            if ((padChan->state.held & ::kernel::kIosPadR3) != 0) {
                collRec->padR3Held = 1;
                collRec->padR3HeldTime =
                    static_cast<float>(static_cast<uint32_t>(padChan0->holdFrames[10])) * 0.016666666f;
            }
            // 0x4024c2c0..c3ac: a0p = chanByte + (padBase+8) ; a3p = chanByte + padBase.  Single-bit tests.
            {
                uint32_t pressedBits = padChan->state.pressed;
                if ((pressedBits & ::kernel::kIosPadSelect) != 0) {
                    w78 |= kCharaPadSelectPressed;
                    pressedBits = padChan->state.pressed;
                }
                if ((pressedBits & ::kernel::kIosPadUp) != 0) {
                    w78 |= kCharaPadUpPressed;
                    pressedBits = padChan->state.pressed;
                }
                if ((pressedBits & ::kernel::kIosPadDown) != 0) {
                    w78 |= kCharaPadDownPressed;
                }  // lui 0x0001
                pressedBits = padChan->state.held;
                if ((pressedBits & ::kernel::kIosPadUp) != 0) {
                    w78 |= kCharaPadUpHeld;
                    pressedBits = padChan->state.held;
                }
                if ((pressedBits & ::kernel::kIosPadLeft) != 0) {
                    w78 |= kCharaPadLeftHeld;
                    pressedBits = padChan->state.held;
                }
                if ((pressedBits & ::kernel::kIosPadRight) != 0) {
                    w78 |= kCharaPadRightHeld;
                    pressedBits = padChan->state.held;
                }
                if ((pressedBits & ::kernel::kIosPadDown) != 0) {
                    w78 |= kCharaPadDownHeld;
                }  // lui 0x0002
            }
            collRec->padButtonFlags = w78;
        }

        // 0x4024c3b0..c418 is still inside P2: the 0x4024b804 skip lands at 0x4024c420, past it.
        {
            int32_t cmp = memcmp(
                collWork,
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::playableCtrlStatusDefault)),
                0x80);
            ::padControlFlag() = cmp;

            int8_t g9b0 = charClassObj->padControlEnable;
            if (g9b0 != 0) {
                uint8_t* dst = collWork + 0x80;
                uint8_t* src = collWork;
                uint8_t* end = collWork + 0x80;
                do {
                    std::memcpy(dst + 0x00, src + 0x00, 8);
                    std::memcpy(dst + 0x08, src + 0x08, 8);
                    std::memcpy(dst + 0x10, src + 0x10, 8);
                    std::memcpy(dst + 0x18, src + 0x18, 8);
                    src += 0x20;
                    dst += 0x20;
                } while (src != end);
            }
            if (AOM_DBG_ON(DiagWalk)) {
                static int s_cw = 0;
                if (s_cw < 6) {
                    ++s_cw;
                    AOM_DBG_ERR("[walk-cw] padControlEnable=%d collWork+0x00(speed2)=%.4f +0x04=%.4f +0x08=%.4f "
                                "+0x80=%.4f\n",
                                (int)g9b0, (double)collRec->padStickLengthSq, (double)collRec->padStickY,
                                (double)collRec->padStickX, (double)collRec->stickLengthSq);
                }
            }
        }
    }  // end P2 (stk_1096 != 0)

    // 0x4024c420..c44c: read yattsukePlayerR1On (YattsukeSetPlayerR1ON's word); if !=0 and
    //   *(charClass+0x360 halfword)==2 -> *(charClass+0x840) = 1.
    {
        int32_t flag = ::yattsukePlayerR1On();
        if (flag != 0) {
            int16_t h360 = charClassObj->characterType;
            if (h360 == 2)
                charClassObj->controlDef.grabHeld = 1;
        }
    }

    ccp_computeSecureParentLinkInfo(reinterpret_cast<uint8_t*>(&collRec->turnYAngleValid),
                                    reinterpret_cast<uint8_t*>(reinterpret_cast<std::uintptr_t>(stk_1092)),
                                    &collRec->stickLengthSq);

    // ====================================================================
    // P3 — per-relation MAIN/SUB animation dispatch (0x4024c458..c6f8).
    // ====================================================================

    // ---- Slot A: gate *(charClass+0x950)==s4(objHandle), relation = childObj(s6) ----
    if (stk_1088 == s4 && !pillion) {
        uint8_t* const relCls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))));  // s2
        ::manager::CharacterClass* const relClsObj = reinterpret_cast<::manager::CharacterClass*>(relCls);
        const int32_t mode = relClsObj->demoMotionMode;
        if (mode == 1) {
            ccp_GetMainAnimation(childTarget, f20);
            int8_t keyEnableOnDemo = relClsObj->scriptKeyEnableFlagOnDemoOrient;
            // disasm: a0=s6, a1=relCls, a2=collWork, a3=*(relCls+0x523).  Ported requestChildConditionAdditionMotions
            // sig (p1,obj,p3,data,flag) has a spurious p3 (body marks it unused): p3=0, data=a2, flag=a3.
            ccp_requestChildConditionAdditionMotions(childTarget, relCls,
                                                     /*p3 unused*/ 0, collWork, static_cast<uint8_t>(keyEnableOnDemo));
            ccp_GetSubAnimation(childTarget, f20);
        } else {
            // s3rel = (stk_1096==0) ? 1 : *(relCls+0x404)
            int32_t s3rel = (stk_1096 == 0) ? 1 : relClsObj->scriptKeyEnableFlag;
            int32_t cb = relClsObj->controlBypassFunc;  // a2
            uint8_t* s0buf = collWork;                  // s0 = s1 unless cb != 0
            if (cb != 0) {
                // sp+0x60 lives in the ps2mem arena: the bypass callback and collisionSubtaskDispatch
                // take it as a 32-bit address.
                static thread_local uint8_t* const stage =
                    reinterpret_cast<uint8_t*>(::kernel::ps2mem::createPartition(0x1f0, 0x40));
                s0buf = stage;                        // movn s0,sp+96,a2
                std::memcpy(stage, collWork, 0x1f0);  // copy s1[0..0x1f0) (480 + 16 tail)
                aomcc_charCtrl_bypassFunc(static_cast<uint32_t>(cb), childTarget, stage);  // jalr a2 (s6, stage)
            }
            // disasm: a0=s6, a1=relCls, a2=s0buf(collData), a3=s3rel.  Ported collisionSubtaskDispatch
            // sig (obj,charClass,collData,data,flag): collData=a2, data unused, flag=a3.
            ccp_collisionSubtaskDispatch(childTarget, relCls, static_cast<int32_t>(reinterpret_cast<intptr_t>(s0buf)),
                                         /*data unused*/ nullptr, static_cast<uint8_t>(s3rel));
            ccp_GetMainAnimation(childTarget, f20);
            // [AOM_DIAG_SCHAR] localize the cc+0x1c0 (motion-node) CLEAR: read it after each
            // of the 3 control calls (GetMainAnimation SETS it; which subsequent call zeroes it?).
            if (AOM_DBG_ON(DiagSchar)) {
                static int s_c1 = 0;
                if (s_c1 < 6) {
                    ++s_c1;
                    AOM_DBG_ERR(
                        "[ctrl-1c0] s6=0x%08x post-GetMainAnim   cc+0x1c0=0x%08x\n", static_cast<unsigned>(childTarget),
                        static_cast<std::uint32_t>(static_cast<std::int32_t>(
                            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))
                                ->animation.curAnimation.addr)));
                }
            }
            // requestChildConditionAdditionMotions: a0=s6, a1=relCls, a2=s0buf(data), a3=s3rel(flag); p3 spurious=0.
            ccp_requestChildConditionAdditionMotions(childTarget, relCls,
                                                     /*p3 unused*/ 0, s0buf, static_cast<uint8_t>(s3rel));
            if (AOM_DBG_ON(DiagSchar)) {
                static int s_c2 = 0;
                if (s_c2 < 6) {
                    ++s_c2;
                    AOM_DBG_ERR(
                        "[ctrl-1c0] s6=0x%08x post-FUN_4024a730  cc+0x1c0=0x%08x\n", static_cast<unsigned>(childTarget),
                        static_cast<std::uint32_t>(static_cast<std::int32_t>(
                            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))
                                ->animation.curAnimation.addr)));
                }
            }
            ccp_GetSubAnimation(childTarget, f20);
            if (AOM_DBG_ON(DiagSchar)) {
                static int s_c3 = 0;
                if (s_c3 < 6) {
                    ++s_c3;
                    AOM_DBG_ERR(
                        "[ctrl-1c0] s6=0x%08x post-GetSubAnim    cc+0x1c0=0x%08x\n", static_cast<unsigned>(childTarget),
                        static_cast<std::uint32_t>(static_cast<std::int32_t>(
                            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))
                                ->animation.curAnimation.addr)));
                }
            }
        }
    }

    // ---- Slot B: gate s6(childObj) != s4(objHandle), relation = self(s4) ----
    if (childTarget != s4) {
        uint8_t* const relCls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));  // s2
        ::manager::CharacterClass* const relClsObj = reinterpret_cast<::manager::CharacterClass*>(relCls);
        const int32_t mode = relClsObj->demoMotionMode;
        if (mode == 1) {
            ccp_GetMainAnimation(s4, f20);
            int8_t keyEnableOnDemo = relClsObj->scriptKeyEnableFlagOnDemoOrient;
            ccp_requestChildConditionAdditionMotions(s4, relCls,
                                                     /*p3 unused*/ 0, collWork, static_cast<uint8_t>(keyEnableOnDemo));
            ccp_GetSubAnimation(s4, f20);
        } else {
            int32_t s3rel = (stk_1096 == 0) ? 1 : relClsObj->scriptKeyEnableFlag;
            int32_t cb = relClsObj->controlBypassFunc;
            uint8_t* s0buf = collWork;
            if (cb != 0) {
                static thread_local uint8_t* const stage =
                    reinterpret_cast<uint8_t*>(::kernel::ps2mem::createPartition(0x1f0, 0x40));  // sp+0x60, as above
                s0buf = stage;
                std::memcpy(stage, collWork, 0x1f0);
                aomcc_charCtrl_bypassFunc(static_cast<uint32_t>(cb), s4, stage);
            }
            ccp_collisionSubtaskDispatch(s4, relCls, static_cast<int32_t>(reinterpret_cast<intptr_t>(s0buf)),
                                         /*data unused*/ nullptr, static_cast<uint8_t>(s3rel));
            ccp_GetMainAnimation(s4, f20);
            ccp_requestChildConditionAdditionMotions(s4, relCls,
                                                     /*p3 unused*/ 0, s0buf, static_cast<uint8_t>(s3rel));
            ccp_GetSubAnimation(s4, f20);
        }
    }

    if (childTarget != s4 && !pillion) {
        uint8_t* const cls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childTarget)))));
        ::manager::CharacterClass* const clsObj = reinterpret_cast<::manager::CharacterClass*>(cls);
        ccp_ResetCharacterClassCtrlRelationInfos(cls);
        clsObj->controlDef.outsideScriptCtrlStatus = 0;
    }
    if (stk_1088 == s4) {
        uint8_t* const cls = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4)))));
        ::manager::CharacterClass* const clsObj = reinterpret_cast<::manager::CharacterClass*>(cls);
        ccp_ResetCharacterClassCtrlRelationInfos(cls);
        clsObj->controlDef.outsideScriptCtrlStatus = 0;
    }

    // a1 at the jalr is whatever the preceding call left in it; the one routine GAMECORE installs here
    // (afterMotOrientWeaponSelectionChange, from initializePlayerState) never reads it.
    const int32_t afterMotOrientCb = charClassObj->afterMotOrientCallBackFunc;
    if (afterMotOrientCb != 0)
        aomcc_charCtrl_execControlCallback(static_cast<uint32_t>(afterMotOrientCb), s4, 0);
}

}  // namespace manager
