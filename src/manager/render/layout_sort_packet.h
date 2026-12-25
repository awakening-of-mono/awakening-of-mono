#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include "../model/nmo_model_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include <cstring>
#include <cstdlib>                     // std::getenv (AOM_DIAG_SCHAR temp trace)
#include <SDL.h>                       // SDL_Log (AOM_DIAG_SCHAR temp trace)
#include "particle_sprite_includes.h"  // manager::GetLayoutClass(uint8_t*), iosgluGetCameraContext() (in-TU canonical)
#include "../../kernel/math/vu0_intrinsics.h"  // vu0:: SIMD
#include "../../kernel/kernel.h"  // iosCalcFColorToBrightness (KERNEL 0x40011b98); kernel::isysGroupFor*, iosDlLockObj
#include "../../kernel/math/quaternion.h"  // kernel::GetQuaternionByAxisDirZY (KERNEL 0x4000DC80) — orchestrator doRotQuat
#include "../../link/extern_c_forward_decls.h"
#include "../../link/bridges/draw_vtable_dispatch.h"  // manager::resolveDrawSlot — host dispatch for the +0xd0/d4/d8/dc/e0 PS2 fn-ptr slots
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../../kernel/platform/settings_backend.h"  // shadowFollowSunOn, shadowDistanceFadeOn (UPGRADED)
#include "colossus_shadow_backend.h"
#include "shadow_man_order_backend.h"

// Raw-pointer KERNEL matrix leaves (same raw-decl idiom used elsewhere in MANAGER ports).
extern void iosInverseMatrix(uint8_t* dst, const uint8_t* src);  // 0x4000ca08

// calcLightSortListObjs callees not yet declared elsewhere (binary C-linkage symbols at these exact
// addresses). The LightColMan wrappers (732c8/739f0/73998) are UNPORTED entry-wrappers — fine,
// calcLightSortListObjs is dormant until the orchestrator drives it.
extern "C" {
void SetCameraReverbFlag(int32_t camCtx);  // SetCameraReverbFlag      (0x402739f0)
}

namespace manager {

inline int32_t GetFirstSortObj(int32_t list);                           // 0x4028B1D8
inline int32_t GetNextSortObj(int32_t listAddr, int32_t currentEntry);  // 0x4028B128
inline void LoopExecPreLightColMan();                                   // 0x402732C8
inline void LoopExecAfterLightColMan();                                 // 0x40273998

// getSpecularity (0x40216458): real body src/manager/lighting/light_param.h (returns int32_t*).
int32_t* getSpecularity();

// Exact port of buildLayoutSortPacket (RETAIL MANAGER 0x4027A2D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40271EC8 -- material block +0x260/+0x288/+0x28C and character class +0x370 are the only differences
// UPGRADED: shadow_follow_sun -- colossi keep the light's extrusion instead of straight down
// UPGRADED: shadow_distance_fade -- a colossus's light packet is named to the shadow volume backend
// UPGRADED: mods -- buildLayoutSortPacket is hookable
inline void buildLayoutSortPacket(int32_t obj) {
    AOM_MOD_HOOK(buildLayoutSortPacket, obj);
    using namespace vu0;

    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    const int32_t ctxA = static_cast<int32_t>(lc->dispBlock.addr);
    ::manager::DispModelClass* const ctxAObj =
        ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(ctxA));
    const uint64_t flags = ctxAObj->dispFlags;

    if ((flags & ::manager::kDispModelUnlit) == 0) {
        // ---- MAIN PATH (0x40271fb8): specular brightness + clip matrix ----
        const int32_t light = static_cast<int32_t>(lc->sortObj);
        alignas(16) float lightDir[4];
        const ::manager::GeoDispClass* const lightGd =
            ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(light));
        lightDir[0] = lightGd->normalLightMatrix[0];
        lightDir[1] = lightGd->normalLightMatrix[4];
        lightDir[2] = lightGd->normalLightMatrix[8];
        lightDir[3] = 1.0f;

        const CameraContext* const camCtx = iosgluGetCameraContext();
        const float* specPtr = reinterpret_cast<float*>(getSpecularity());
        const float brightness = ::kernel::iosCalcFColorToBrightness(&lightGd->lightColorMatrix[12]);

        ::manager::DispModelPacket* rs = ctxAObj->currentPacket.get();
        rs->shadingParams[1] = specPtr[0] * brightness;

        // Specular dot product (VU0):
        vec4f vf5 = load(camCtx->direction);
        vec4f vf6 = load(lightDir);
        vec4f vf7 = vaddbc_w(VF00, VF00);  // .x lane = 1.0
        vf6 = vmul(vf5, vf6);
        vec4f acc = vaddbc_x(VF00, vf6);  // acc.x = vf6.x
        acc = vmaddbc_y(acc, vf7, vf6);   // acc.x += vf7.x*vf6.y
        vf6 = vmaddbc_z(acc, vf7, vf6);   // vf6.x = acc.x + vf7.x*vf6.z
        const float dot = vf6.x;

        {
            float* prsD4 = &rs->shadingParams[1];
            float* prsD8 = &rs->shadingParams[2];
            *prsD8 = ::vu0::ps2_fmul(*prsD4, ::vu0::ps2_fadd(::vu0::ps2_fmul(::vu0::ps2_fadd(dot, 1.0f), 0.25f), 0.5f));
        }

        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (cc != 0 && cc->characterType == ::manager::kCharacterTypeColossus) {
            rs = ctxAObj->currentPacket.get();
            if (::kernel::platform::shadowDistanceFadeOn())
                ::manager::getColossusShadowBackend().note(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rs)));
            if (!::kernel::platform::shadowFollowSunOn()) {
                reinterpret_cast<int32_t&>(rs->lightVector[0][3]) = 0;
                rs->lightVector[1][3] = 1.0f;
                reinterpret_cast<int32_t&>(rs->lightVector[2][3]) = 0;
            }
        }

        const CameraContext* const camCtx2 = iosgluGetCameraContext();
        alignas(16) uint8_t M[64];
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(M),
                                *reinterpret_cast<const ::kernel::Mat4*>(camCtx2->viewMatrix));
        store(M + 0x30, VF00);  // 4th row = {0,0,0,1}
        ::kernel::iosTransposeMatrix(*reinterpret_cast<::kernel::Mat4*>(M),
                                     *reinterpret_cast<const ::kernel::Mat4*>(M));

        // L = M x L, not L x M: 0x400c211c `vmulabc.xyzw.x ACC,vf14,vf24` scales L's row by M's
        // lane. This takes L's w lanes (the shadow extrusion) to view space as well.
        rs = ctxAObj->currentPacket.get();
        {
            float (*const mbase)[4] = rs->lightVector;
            vec4f l0 = load(mbase[0]);
            vec4f l1 = load(mbase[1]);
            vec4f l2 = load(mbase[2]);
            vec4f l3 = load(mbase[3]);
            vec4f m[4] = {load(M + 0x00), load(M + 0x10), load(M + 0x20), load(M + 0x30)};
            for (int i = 0; i < 4; ++i) {
                vec4f a = vmulabc_x(l0, m[i]);
                a = vmaddabc_y(a, l1, m[i]);
                a = vmaddabc_z(a, l2, m[i]);
                m[i] = vmaddbc_w(a, l3, m[i]);
            }
            for (int i = 0; i < 4; ++i)
                store(mbase[i], m[i]);
        }

        // Scale rs[0x1c],[0x2c],[0x3c] by (-ctxA[0x288] * ctxA[0x28c]).
        for (int row : {0, 1, 2}) {
            const int32_t cA = static_cast<int32_t>(lc->dispBlock.addr);
            ::manager::DispModelClass* const cAObj =
                ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(cA));
            const float k1 = cAObj->shadowLength;
            const float k2 = cAObj->shadowLengthScale;
            ::manager::DispModelPacket* const rsx = cAObj->currentPacket.get();
            float* p = &rsx->lightVector[row][3];
            *p = *p * (-k1) * k2;
        }
    } else if ((flags & 8) != 0) {
        // ---- (flags&4)!=0 && (flags&8)!=0 (0x40271f0c): inverse-matrix transform ----
        const int32_t bm = static_cast<int32_t>(lc->nodeMatrices2.addr);
        alignas(16) uint8_t M[64];
        ::kernel::iosCopyMatrix(
            *reinterpret_cast<::kernel::Mat4*>(M),
            *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(bm))));
        iosInverseMatrix(M, M);

        ::manager::DispModelPacket* const rs = ctxAObj->currentPacket.get();
        alignas(16) float v[4];
        v[0] = rs->lightVector[0][0];
        v[1] = rs->lightVector[0][1];
        v[2] = rs->lightVector[0][2];
        v[3] = 1.0f;

        vec4f r0 = load(M + 0x00), r1 = load(M + 0x10), r2 = load(M + 0x20), r3 = load(M + 0x30);
        vec4f vv = load(v);
        vec4f a = vmulabc_x(r0, vv);
        a = vmaddabc_y(a, r1, vv);
        a = vmaddabc_z(a, r2, vv);
        vec4f out = vmaddbc_w(a, r3, vv);
        store(v, out);
        rs->lightVector[0][0] = out.x;
        rs->lightVector[0][1] = out.y;
        rs->lightVector[0][2] = out.z;
    } else {
        // ---- (flags&4)!=0 && (flags&8)==0 (0x40271fa0) ----
        ::manager::DispModelPacket* const rs = ctxAObj->currentPacket.get();
        store(rs->lightColor[0], VF00);
        reinterpret_cast<int32_t&>(rs->lightVector[0][3]) = 0;
    }
}

// ---- buildLayoutSortPacketSimple callee decls (canonical bodies exist; overloads with
//      GetLayoutClass(uint8_t*)). SetClothAccessSwitch 0x402B2FF0 is declared-only (the leaf
//      is unported) — fine: buildLayoutSortPacketSimple is dormant until the orchestrator drives it. ----
int GetTwoWayLinkNext(int node);                         // 0x402C1420 -> *(int*)(node+4)  (canonical in-TU sig)
int GetTwoWayLinkData(int node);                         // 0x402C1440 -> *(int*)(node+8)  (canonical in-TU sig)
void SetClothAccessSwitch(uint32_t workPtr, char flag);  // 0x402B2FF0 (decl-only)

// Exact port of calcLightSortListObjs (RETAIL MANAGER 0x4027A878)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40272458 -- the sort-packet pass runs before the link copy, skips linked objects and scales the display block +0x80 vector
// UPGRADED: mods -- calcLightSortListObjs is hookable
inline void calcLightSortListObjs(int64_t sortList) {
    AOM_MOD_HOOK(calcLightSortListObjs, sortList);
    typedef void (*DrawCb)(uint32_t, int64_t);

    LoopExecPreLightColMan();
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    SetCameraReverbFlag(static_cast<int32_t>(reinterpret_cast<uintptr_t>(ctx->position)));

    // ---- Pass 1: run each object's +0xe0 calc-light slot ----
    int64_t entry = GetFirstSortObj(static_cast<int32_t>(sortList));
    if (entry != 0) {
        uint32_t objId = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));
        for (;;) {
            ::manager::LayoutClass* const layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
            if (layout == 0) {
                ::manager::GeoDispClass* const geo = ::manager::GetGeoDispClass(static_cast<int32_t>(objId));
                if (geo != nullptr) {
                    DrawCb cb = reinterpret_cast<DrawCb>(::manager::resolveDrawSlot(geo->calcLightFunc));
                    if (cb != nullptr)
                        cb(objId, entry);
                }
            } else {
                const int32_t matBlock = static_cast<int32_t>(layout->dispBlock.addr);
                const int32_t drawCls = static_cast<int32_t>(layout->sortObj);
                if ((::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->dispFlags &
                     ::manager::kDispModelLightCalc) != 0 &&
                    drawCls != 0) {
                    DrawCb cb = reinterpret_cast<DrawCb>(::manager::resolveDrawSlot(
                        ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(drawCls))
                            ->calcLightFunc));
                    if (cb != nullptr)
                        cb(objId, entry);
                }
            }
            entry = GetNextSortObj(static_cast<int32_t>(sortList), static_cast<int32_t>(entry));
            if (entry == 0)
                break;
            objId = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));
        }
    }

    // ---- Pass 2: sort packet for unlinked objects; display block +0x80 scaled by the model def +0x2C ----
    for (entry = GetFirstSortObj(static_cast<int32_t>(sortList)); entry != 0;
         entry = GetNextSortObj(static_cast<int32_t>(sortList), static_cast<int32_t>(entry))) {
        const uint32_t objId = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
        if (layout == 0)
            continue;
        const int32_t drawCls = static_cast<int32_t>(layout->sortObj);
        if ((layout->dispBlock->dispFlags & ::manager::kDispModelLightCalc) == 0 || drawCls == 0 ||
            ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(drawCls))->calcLightFunc == 0)
            continue;
        if (static_cast<int32_t>(layout->lightParent) == 0)
            buildLayoutSortPacket(static_cast<int32_t>(objId));
        ::manager::DispModelClass* const matBlock = layout->dispBlock.get();
        const uint32_t model = matBlock->model.addr;
        const uint32_t res = ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(model)->entry;
        const uint32_t def = ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(res)->data;
        const float scale = ::kernel::ps2mem::ps2ptr<::manager::NmoModelData>(def)->lightColorScale;
        if (scale == 1.0f)
            continue;
        float* const vec = matBlock->currentPacket->lightColor[3];
        for (int i = 0; i < 4; ++i)
            vec[i] *= scale;
    }

    // ---- Pass 3: propagate draw-state from each obj's +0x198 source link ----
    for (entry = GetFirstSortObj(static_cast<int32_t>(sortList)); entry != 0;
         entry = GetNextSortObj(static_cast<int32_t>(sortList), static_cast<int32_t>(entry))) {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(*reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry)))));
        if (layout == 0)
            continue;
        const int32_t matBlock = static_cast<int32_t>(layout->dispBlock.addr);
        ::manager::DispModelClass* const matBlockObj =
            ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock));
        const int32_t drawCls = static_cast<int32_t>(layout->sortObj);
        const int32_t srcLink = static_cast<int32_t>(layout->lightParent);
        if (!((matBlockObj->dispFlags & ::manager::kDispModelLightCalc) != 0 && drawCls != 0 &&
              ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(drawCls))->calcLightFunc !=
                  0 &&
              srcLink != 0))
            continue;
        ::manager::LayoutClass* const srcLayout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(srcLink)));
        const int32_t dstDraw = static_cast<int32_t>(layout->sortObj);
        const int32_t srcDraw = static_cast<int32_t>(srcLayout->sortObj);
        ::manager::GeoDispClass* const dstGd =
            reinterpret_cast<::manager::GeoDispClass*>(static_cast<uintptr_t>(dstDraw));
        const ::manager::GeoDispClass* const srcGd =
            ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(srcDraw));
        for (int i = 0; i < 4; ++i)
            dstGd->boundSphere[i] = srcGd->boundSphere[i];
        {
            uint64_t* d =
                &::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(dstDraw))->lightFlags;
            const uint8_t s = srcGd->lightFlagsByte0;
            *d = (*d & ~static_cast<uint64_t>(1)) | (static_cast<uint64_t>(s) & 1);
        }
        {
            const int32_t srcMat = static_cast<int32_t>(srcLayout->dispBlock.addr);
            uint64_t* d = &matBlockObj->dispFlags;
            const uint64_t sBit3 =
                (::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(srcMat))->dispFlags >> 3) &
                1;
            *d = (*d & ~(static_cast<uint64_t>(1) << 3)) | (sBit3 << 3);
        }
        {
            ::manager::DispModelPacket* const dstDisp = matBlockObj->currentPacket.get();
            const int32_t srcMatBlk = static_cast<int32_t>(srcLayout->dispBlock.addr);
            const ::manager::DispModelPacket* const srcDisp =
                ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(srcMatBlk))
                    ->currentPacket.get();
            ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(dstDisp->lightColor),
                                    *reinterpret_cast<const ::kernel::Mat4*>(srcDisp->lightColor));
            ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(dstDisp->lightVector),
                                    *reinterpret_cast<const ::kernel::Mat4*>(srcDisp->lightVector));
            dstDisp->shadingParams[1] = srcDisp->shadingParams[1];
            dstDisp->shadingParams[2] = srcDisp->shadingParams[2];
        }
    }

    LoopExecAfterLightColMan();  // tail call
}

GeoDispClass* GetGeoDispClass(int objPtr);                           // lighting/fog_col_man.h
void AddSortObj(int32_t* list, int32_t entry);                       // 0x4028AFBC (render_state.h:706) -> addSortObj
inline int32_t GetFirstSortObj(int32_t list);                        // 0x4028B1D8
inline int32_t GetNextSortObj(int32_t listAddr, int32_t cur);        // 0x4028B128
void ClearSortList(uint32_t* sortList);                              // 0x4028B238
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);  // 0x4026CC98
void modelSetEnviroment();                                           // 0x4021D2D0 (lighting.h:1956)
void* GetLayoutDispObjGroup();
void graphFsEffectReset();                                                                 // render/graph_frame_init.h
extern "C" void aomcc_charaHideCallback(uint32_t ps2CodeWord, int32_t obj, int32_t hide);  // link_bridges.h

// Exact port of DispDispObjGroupModel (RETAIL MANAGER 0x4027AB88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40272708 -- hide callback at class +0xCC0, the walk under the object semaphore, no parent-chain or cloth pass
// UPGRADED: shadow_man_over_circle -- each ending shadow man's circle sorts just before him, so he draws over it
// UPGRADED: mods -- DispDispObjGroupModel is hookable
inline void DispDispObjGroupModel(int32_t camObj) {
    AOM_MOD_HOOK(DispDispObjGroupModel, camObj);
    using namespace vu0;

    int32_t* const pEnable = &layoutDisplayFlag();
    int32_t* const pSort1 = &sortDisplayList1();
    int32_t* const pSort2 = &sortDisplayList2();
    int32_t* const pGuard = &::cameraResetSw();

    const int32_t group = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutDispObjGroup()));
    if (*pEnable == 0)
        return;

    ::kernel::isysObjWaitSema();
    ::manager::graphFsEffectReset();
    int32_t lastObjId = 0;  // s3
    ::manager::ClearSortList(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(*pSort1)));

    int32_t node = ::kernel::isysGroupForFirst(group);
    while (node != 0) {
        const int32_t objId = node;  // host isysGroupForFirst/Next return the object handle, not the link node
        lastObjId = objId;
        ::manager::LayoutClass* const lcObj =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
        uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
        if (lc == 0) {
            const int32_t gdc = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetGeoDispClass(objId)));
            ::manager::GeoDispClass* const gd =
                ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(gdc));
            if (auto f = reinterpret_cast<void (*)(int32_t)>(::manager::resolveDrawSlot(gd->clipFunc)))
                f(objId);
            const float prio = gd->viewZ;
            if (0.0f < prio && 0.0f <= gd->clipResult) {
                gd->sortKey = prio;
                ::manager::AddSortObj(
                    reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(*pSort1))), gdc);
            }
        } else {
            ::manager::LayoutClass* const ctxLc =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj)));
            bool hide = true;     // s5
            int32_t prioRes = 1;  // s7
            const int32_t sub = static_cast<int32_t>(lcObj->sortObj);
            ::manager::GeoDispClass* const gd = reinterpret_cast<::manager::GeoDispClass*>(static_cast<uintptr_t>(sub));
            {
                uint64_t* const f250 = &reinterpret_cast<uint64_t&>(lcObj->dispBlock->scale);
                *f250 &= ~::manager::kDispModelMatricesDone;
            }

            bool moved = false;  // a1
            if (static_cast<int8_t>(lcObj->billboard) != 0) {
                uint8_t* const ctxQ = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctxLc->quatPtr.addr));
                vec4f zDir;
                {
                    const vec4f q = load(ctxQ);
                    const vec4f q2 = vmul(q, q);
                    const vec4f r1 = vmr32(q);
                    const vec4f m1 = vmul(r1, q);
                    const vec4f r2 = vmr32(r1);
                    const vec4f m2 = vmul(r2, q);
                    vec4f o{0.0f, 0.0f, 0.0f, 0.0f};
                    o.z = VF00.z - q2.x;
                    o.z = o.z - q2.y;
                    o.y = m1.y + m1.w;
                    o.x = m2.x - m2.y;
                    o.w = VF00.w - VF00.w;
                    const float two = VF00.w + VF00.w;
                    o.x = o.x * two;
                    o.y = o.y * two;
                    o.z = o.z * two;
                    o.z = o.z + VF00.w;
                    zDir = o;
                }
                vec4f yDir;
                {
                    const vec4f q = load(ctxQ);
                    const vec4f q2 = vmul(q, q);
                    const vec4f r1 = vmr32(q);
                    const vec4f m1 = vmul(r1, q);
                    vec4f o{0.0f, 0.0f, 0.0f, 0.0f};
                    o.z = VF00.z + m1.y;
                    o.z = o.z - m1.w;
                    o.y = VF00.y - q2.x;
                    o.y = o.y - q2.z;
                    o.x = m1.x + m1.z;
                    o.w = VF00.w - VF00.w;
                    const float two = VF00.w + VF00.w;
                    o.x = o.x * two;
                    o.y = o.y * two;
                    o.z = o.z * two;
                    o.y = o.y + VF00.w;
                    yDir = o;
                }
                float* const outQ = ::kernel::ps2mem::ps2ptr<float>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->quatPtr.addr)));
                ::kernel::GetQuaternionByAxisDirZY(outQ, reinterpret_cast<const float*>(&zDir),
                                                   reinterpret_cast<const float*>(&yDir));
                uint8_t* const q =
                    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<int32_t>(lcObj->quatPtr.addr)));
                store(q, quat_mul(load(lcObj->rootQuat), load(q)));
                moved = true;
            }
            if (static_cast<int8_t>(lcObj->cameraAttachMode) != 0) {
                const ::kernel::Mat4* const mat = ctxLc->nodeMatrices2.get();
                const vec4f v = load(lcObj->rootPos);
                vec4f acc = vmulabc_x(load(mat->m[0]), v);
                acc = vmaddabc_y(acc, load(mat->m[1]), v);
                acc = vmaddabc_z(acc, load(mat->m[2]), v);
                acc = vmaddbc_w(acc, load(mat->m[3]), v);
                store(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<int32_t>(lcObj->posPtr.addr))),
                      acc);
                uint8_t* const ctxQ = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctxLc->quatPtr.addr));
                store(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<int32_t>(lcObj->quatPtr.addr))),
                      quat_mul(load(lcObj->rootQuat), load(ctxQ)));
                moved = true;
            }
            if (moved)
                ::manager::UpdateLayoutClassSimpleGeometry(lc, 0.0f);

            if (lcObj->collisionEnable != 0) {
                if (auto f = reinterpret_cast<void (*)(int32_t)>(::manager::resolveDrawSlot(gd->clipFunc)))
                    f(objId);
                if (auto f = reinterpret_cast<int32_t (*)(int32_t)>(::manager::resolveDrawSlot(gd->visibilityFunc)))
                    prioRes = f(objId);
                if (0.0f < gd->viewZ && 0.0f <= gd->clipResult)
                    hide = prioRes == 0;
            }

            ::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
            if (cc != nullptr) {
                const uint32_t hideFn = cc->hideFunc;
                if (hideFn != 0)
                    aomcc_charaHideCallback(hideFn, objId, hide);
            }
            if (!hide) {
                gd->sortKey = gd->viewZ;
                ::manager::AddSortObj(
                    reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(*pSort1))), sub);
            }
        }
        node = ::kernel::isysGroupForNext(node);
    }
    if (lastObjId != 0)
        ::kernel::isysGroupForExit(lastObjId);

    ::manager::shadow_man_order::circlesBeforeTheirMen(*pSort1);
    ::manager::ClearSortList(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(*pSort2)));
    for (int32_t entry = ::manager::GetFirstSortObj(*pSort1); entry != 0;) {
        const int32_t nextEntry = ::manager::GetNextSortObj(*pSort1, entry);
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(entry)))));
        if (lc == 0 || (lc->dispBlock->dispFlags & ::manager::kDispModelHidden) == 0)
            ::manager::AddSortObj(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(*pSort2))),
                                  entry);
        entry = nextEntry;
    }
    int32_t head = ::manager::GetFirstSortObj(*pSort2);
    if (head != 0) {
        ::manager::modelSetEnviroment();

        calcLightSortListObjs(static_cast<int64_t>(static_cast<uint32_t>(*pSort2)));

        int32_t entry = ::manager::GetFirstSortObj(*pSort2);
        if (entry != 0) {
            int32_t objId = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(entry));
            for (;;) {
                ::manager::LayoutClass* const lc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
                if (lc == 0) {
                    ::manager::GeoDispClass* const gd = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetGeoDispClass(objId))));
                    if (objId != 0) {
                        ::kernel::iosDlLockObj(objId);
                    }
                    uint32_t drawFn = gd->dispFunc;
                    if (auto f = reinterpret_cast<void (*)(int32_t, int32_t)>(::manager::resolveDrawSlot(drawFn))) {
                        f(camObj, objId);
                    }
                } else {
                    ::manager::LayoutClass* lcb = lc;
                    int32_t sub = static_cast<int32_t>(lcb->sortObj);
                    ::manager::GeoDispClass* gd =
                        reinterpret_cast<::manager::GeoDispClass*>(static_cast<uintptr_t>(sub));
                    if (objId != 0) {
                        ::kernel::iosDlLockObj(objId);
                    }
                    uint32_t preFn = gd->preDispFunc;
                    if (preFn != 0) {
                        uint32_t extra = gd->preDispArg;
                        if (auto f = reinterpret_cast<void (*)(int32_t, int32_t, uint32_t)>(
                                ::manager::resolveDrawSlot(preFn))) {
                            f(camObj, objId, extra);
                        }
                    }
                    uint32_t drawFn = gd->dispFunc;
                    if (auto f = reinterpret_cast<void (*)(int32_t, int32_t)>(::manager::resolveDrawSlot(drawFn))) {
                        f(camObj, objId);
                    }
                }
                entry = ::manager::GetNextSortObj(*pSort2, entry);
                if (entry == 0)
                    break;
                objId = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(entry));
            }
        }
    }

    ::kernel::isysObjSignalSema();
    *pGuard = 0;
}

}  // namespace manager
