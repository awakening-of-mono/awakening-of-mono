#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"
#include "../character/character_class_struct.h"
#include "layout_class_struct.h"
// Body fragment included by layout_class_geometry_includes.h inside its namespace+prelude; not standalone.

// Exact port of getClothGeometry (RETAIL MANAGER 0x40245C20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402417C8 -- cloth def table lc+0x180; character class offsets; surface-detect and chain callbacks at work +0xC/+0x10
// UPGRADED: mods -- getClothGeometry is hookable
inline void getClothGeometry(int32_t objHandle, int32_t charObj, float dt, float invDt) {
    AOM_MOD_HOOK(getClothGeometry, objHandle, charObj, dt, invDt);
    ::manager::LayoutClass* layout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));
    if (static_cast<int32_t>(layout->clothDefs.addr) == 0)
        return;

    uint8_t charType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    ::manager::CharacterClass* cc =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
             ->scriptCharacter20.character70;
    ::manager::CharacterClass* cc2 = cc;
    if (charType != ::kernel::kScriptCharObj) {
        cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        if (charType == ::kernel::kScriptLwsOrientObj)
            cc2 = cc;
    }
    if (static_cast<uint8_t>(cc2->clothUpdateDisable) != 0)
        return;

    if (objHandle == charObj) {
        if (layout->hasGeometryPointer != 0) {
            int32_t parentObj = ::manager::GetGeometryPointerObject(&layout->geometryPointer);
            if (parentObj != 0) {
                uint8_t pType =
                    ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(parentObj))->type;
                int32_t pcc = parentObj + 0x90;
                ::manager::CharacterClass* pccObj =
                    ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(pcc));
                if (pType != ::kernel::kScriptCharObj && pType != ::kernel::kScriptLwsOrientObj) {
                    pcc = 0;
                    pccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(pcc));
                }
                if (pcc != 0 && (pccObj->clothResetSteps & ::manager::kClothResetStepsMask) != 0) {
                    cc2->clothResetSteps = pccObj->clothResetSteps & ::manager::kClothResetStepsMask;
                }
            }
        }
    }

    uint8_t* initPtr = &cc2->clothResetSteps;
    if (*initPtr != 0) {
        reinterpret_cast<int32_t&>(layout->velocity[0]) = 0;
        reinterpret_cast<int32_t&>(layout->velocity[1]) = 0;
        reinterpret_cast<int32_t&>(layout->velocity[2]) = 0;
        reinterpret_cast<int32_t&>(layout->velocity[3]) = 0;
        GetLayoutClassWindGeometry(layout, ::ZeroVector);
        GetClothDynamics(objHandle, dt, invDt, 1, 0);
        ResetClothDynamics(objHandle);

        uint8_t counter = *initPtr;
        for (int32_t iters = static_cast<int32_t>(counter & ::manager::kClothResetStepsMask); iters > 0; --iters) {
            GetClothDynamics(objHandle, dt, invDt, 1, 0);
        }
        counter = *initPtr;
        *initPtr = counter | ::manager::kClothResetDone;
    }

    int32_t collDB = cc2->characterTypeGroups + cc2->characterType * 4;
    int32_t collisionMode = 2;
    ::manager::ClothWork* const clothHeaderObj = layout->clothWork.get();
    if (clothHeaderObj->chainDetectFunc == 0) {
        uint32_t cbAddr = clothHeaderObj->overSurfDetectFunc;
        int32_t result = 0;
        if (cbAddr != 0 && aomcc_cloth_surfDetect(cbAddr, charObj, collDB, &result)) {
            collisionMode = (result != 0) ? 1 : 0;
        } else {
            // cbAddr==0 (the binary's no-callback arm) OR an unmapped token (deferred) -> +0x35e.
            collisionMode = (static_cast<uint8_t>(cc2->waterIn) == 0) ? 1 : 0;
        }
    }
    GetClothDynamics(objHandle, dt, invDt, collisionMode, collDB);
}

// Exact port of GetGeometryPointerCharColAttr (PREVIEW MANAGER 0x40242f60):
// UPGRADED: mods -- GetGeometryPointerCharColAttr is hookable
inline uint64_t GetGeometryPointerCharColAttr(const void* geo) {
    AOM_MOD_HOOK(GetGeometryPointerCharColAttr, geo);
    alignas(16) uint64_t surfaceAttribute[2];
    GetGeometryPointerSurfaceAttribute(surfaceAttribute, reinterpret_cast<const ::manager::GeometryPointer*>(geo));
    return surfaceAttribute[0];
}

// Exact port of UpdateLayoutClassSimpleGeometry (PREVIEW MANAGER 0x4026CC98)
// UPGRADED: mods -- UpdateLayoutClassSimpleGeometry is hookable
void UpdateLayoutClassSimpleGeometry(uint8_t* layoutClass, float timeScale = 0.0f) {
    AOM_MOD_HOOK(UpdateLayoutClassSimpleGeometry, layoutClass, timeScale);
    using namespace vu0;
    const uintptr_t lc = reinterpret_cast<uintptr_t>(layoutClass);
    ::manager::LayoutClass* const lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
    uint8_t flags = lcObj->matrixFlags;

    // Bit 0: copy root quaternion to bone transform array
    if (flags & ::manager::kLayoutNodeQuats) {
        int32_t src = static_cast<int32_t>(lcObj->quatPtr.addr);
        int32_t dst = static_cast<int32_t>(lcObj->nodeQuats.addr);
        std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dst)),
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(src)), 16);
        flags = lcObj->matrixFlags;
    }

    int16_t boneCount = lcObj->nbNodes;

    // Bit 1: build rotation matrix from root quaternion
    if (flags & ::manager::kLayoutNodeWorld) {
        float* matOut = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices2.addr)));
        const float* quat = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->quatPtr.addr)));
        const float* pos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->posPtr.addr)));
        {
            const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
            const float xx = x * x, yy = y * y, zz = z * z;
            const float xy = x * y, xz = x * z, yz = y * z;
            const float wx = w * x, wy = w * y, wz = w * z;
            matOut[0] = 1.0f - 2.0f * (yy + zz);
            matOut[1] = 2.0f * (xy - wz);
            matOut[2] = 2.0f * (xz + wy);
            matOut[3] = 0.0f;
            matOut[4] = 2.0f * (xy + wz);
            matOut[5] = 1.0f - 2.0f * (xx + zz);
            matOut[6] = 2.0f * (yz - wx);
            matOut[7] = 0.0f;
            matOut[8] = 2.0f * (xz - wy);
            matOut[9] = 2.0f * (yz + wx);
            matOut[10] = 1.0f - 2.0f * (xx + yy);
            matOut[11] = 0.0f;
            matOut[12] = pos[0];
            matOut[13] = pos[1];
            matOut[14] = pos[2];
            matOut[15] = 1.0f;
        }

        flags = lcObj->matrixFlags;
        if (!(!(flags & ::manager::kLayoutNodeWorld))) {
            if (flags & ::manager::kLayoutNodeInverse) {
                float* srcMats = ::kernel::ps2mem::ps2ptr<float>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices2.addr)));
                float* dstMats = ::kernel::ps2mem::ps2ptr<float>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices10.addr)));
                for (int i = 0; i < boneCount; i++) {
                    const float* s = srcMats + i * 16;
                    float* d = dstMats + i * 16;
                    d[0] = s[0];
                    d[1] = s[4];
                    d[2] = s[8];
                    d[3] = 0.0f;
                    d[4] = s[1];
                    d[5] = s[5];
                    d[6] = s[9];
                    d[7] = 0.0f;
                    d[8] = s[2];
                    d[9] = s[6];
                    d[10] = s[10];
                    d[11] = 0.0f;
                    d[12] = -(s[0] * s[12] + s[1] * s[13] + s[2] * s[14]);
                    d[13] = -(s[4] * s[12] + s[5] * s[13] + s[6] * s[14]);
                    d[14] = -(s[8] * s[12] + s[9] * s[13] + s[10] * s[14]);
                    d[15] = 1.0f;
                }
                flags = lcObj->matrixFlags;
            }

            // Bit 2 (0x04): gate for the whole lower half — if clear the binary branches
            // straight to the velocity tail (0x400bce4c), so bits 6/7 NEVER run without it.
            if (!(!(flags & ::manager::kLayoutNodeScaled))) {
                {
                    int32_t dst15c = static_cast<int32_t>(lcObj->nodeMatrices4.addr);
                    int32_t src158 = static_cast<int32_t>(lcObj->nodeMatrices2.addr);
                    const float* scl = &lcObj->scale[0];
                    for (int i = 0; i < boneCount; i++) {
                        float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dst15c + i * 64));
                        const float* src2 =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(src158 + i * 64));
                        for (int c = 0; c < 4; c++)
                            dst[c] = src2[c] * scl[0];
                        for (int c = 0; c < 4; c++)
                            dst[4 + c] = src2[4 + c] * scl[1];
                        for (int c = 0; c < 4; c++)
                            dst[8 + c] = src2[8 + c] * scl[2];
                        for (int c = 0; c < 4; c++)
                            dst[12 + c] = src2[12 + c];
                    }
                    flags = lcObj->matrixFlags;
                }

                if (flags & ::manager::kLayoutNodePastToCurrent) {
                    alignas(16) float smat[16];
                    ::kernel::iosGetScaleMatrixV(reinterpret_cast<float*>(smat), &lcObj->prevInvScale[0]);
                    int32_t m16c = static_cast<int32_t>(lcObj->nodeMatrices40.addr);
                    int32_t m168 = static_cast<int32_t>(lcObj->nodeMatrices20.addr);
                    int32_t m15c = static_cast<int32_t>(lcObj->nodeMatrices4.addr);
                    alignas(16) float tmp[16];
                    for (int i = 0; i < boneCount; i++) {
                        const float* mD =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m168 + i * 64));
                        const float* mL =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m15c + i * 64));
                        float* outW = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(m16c + i * 64));
                        for (int r = 0; r < 4; r++) {  // tmp = mD x S
                            vec4f br = load(mD + r * 4);
                            vec4f acc = vmulabc_x(load(smat + 0), br);
                            acc = vmaddabc_y(acc, load(smat + 4), br);
                            acc = vmaddabc_z(acc, load(smat + 8), br);
                            store(tmp + r * 4, vmaddbc_w(acc, load(smat + 12), br));
                        }
                        for (int r = 0; r < 4; r++) {  // outW = tmp x mL
                            vec4f br = load(tmp + r * 4);
                            vec4f acc = vmulabc_x(load(mL + 0), br);
                            acc = vmaddabc_y(acc, load(mL + 4), br);
                            acc = vmaddabc_z(acc, load(mL + 8), br);
                            store(outW + r * 4, vmaddbc_w(acc, load(mL + 12), br));
                        }
                    }
                    flags = lcObj->matrixFlags;
                }

                if (flags & ::manager::kLayoutNodeCurrentToPast) {
                    alignas(16) float invV[4];
                    alignas(16) float sclV[4];
                    alignas(16) float smat2[16];
                    ::kernel::iosGetScaleInverseVector(reinterpret_cast<float*>(invV), &lcObj->prevInvScale[0]);
                    const float* invScale = &lcObj->invScale[0];
                    const vec4f scaleRatio = vmul(load(invV), load(invScale));
                    sclV[0] = scaleRatio.x;
                    sclV[1] = scaleRatio.y;
                    sclV[2] = scaleRatio.z;
                    sclV[3] = invV[3];  // vmul.xyz — w passes through
                    ::kernel::iosGetScaleMatrixV(reinterpret_cast<float*>(smat2), reinterpret_cast<const float*>(sclV));
                    int32_t m170 = static_cast<int32_t>(lcObj->nodeMatrices80.addr);
                    int32_t m168b = static_cast<int32_t>(lcObj->nodeMatrices20.addr);
                    int32_t m164 = static_cast<int32_t>(lcObj->nodeMatrices10.addr);
                    alignas(16) float tmp1[16], invD[16];
                    for (int i = 0; i < boneCount; i++) {
                        const float* mN =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m164 + i * 64));
                        const float* mD =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m168b + i * 64));
                        float* outS = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(m170 + i * 64));
                        for (int r = 0; r < 4; r++) {  // tmp1 = mN x S2
                            vec4f br = load(mN + r * 4);
                            vec4f acc = vmulabc_x(load(smat2 + 0), br);
                            acc = vmaddabc_y(acc, load(smat2 + 4), br);
                            acc = vmaddabc_z(acc, load(smat2 + 8), br);
                            store(tmp1 + r * 4, vmaddbc_w(acc, load(smat2 + 12), br));
                        }
                        // invD = rigidInverse(mD) — verbatim bit-4 block (0x400bd0a8-0x400bd118)
                        invD[0] = mD[0];
                        invD[1] = mD[4];
                        invD[2] = mD[8];
                        invD[3] = 0.0f;
                        invD[4] = mD[1];
                        invD[5] = mD[5];
                        invD[6] = mD[9];
                        invD[7] = 0.0f;
                        invD[8] = mD[2];
                        invD[9] = mD[6];
                        invD[10] = mD[10];
                        invD[11] = 0.0f;
                        vec4f n28 = vmulbc_xyz_x(load(mD + 12), vec4f{-1.0f, 0.0f, 0.0f, 0.0f});
                        n28.w = 0.0f;
                        vec4f r3 = vmulabc_x(vec4f{mD[0], mD[4], mD[8], 0.0f}, n28);
                        r3 = vmaddabc_y(r3, vec4f{mD[1], mD[5], mD[9], 0.0f}, n28);
                        r3 = vmaddabc_z(r3, vec4f{mD[2], mD[6], mD[10], 0.0f}, n28);
                        r3 = vmaddbc_w(r3, VF00, n28);
                        invD[12] = r3.x;
                        invD[13] = r3.y;
                        invD[14] = r3.z;
                        invD[15] = 1.0f;
                        for (int r = 0; r < 4; r++) {  // outS = tmp1 x invD
                            vec4f br = load(tmp1 + r * 4);
                            vec4f acc = vmulabc_x(load(invD + 0), br);
                            acc = vmaddabc_y(acc, load(invD + 4), br);
                            acc = vmaddabc_z(acc, load(invD + 8), br);
                            store(outS + r * 4, vmaddbc_w(acc, load(invD + 12), br));
                        }
                    }
                }
            }
        }
    }

    // Velocity tail (0x400bd1a0-0x400bd1f4): c.eq.s f20,0 -> zero path lq *(0x40033040)
    // (ZeroVector stale +0x10 cache — zeros); else vsub.xyzw (cur-prev, ALL 4 lanes)
    // then vmulbc.xyz.x by timeScale — the W lane keeps cur.w-prev.w UNSCALED.
    float* vel = &lcObj->velocity[0];
    if (timeScale != 0.0f) {
        const float* curPos = ::kernel::ps2mem::ps2ptr<float>(lcObj->posPtr.addr);
        const float* prevPos = ::kernel::ps2mem::ps2ptr<float>(lcObj->prevPosPtr.addr);
        store(vel, vmulbc_xyz_x(vsub(load(curPos), load(prevPos)), qmtc2(timeScale)));
    } else {
        // lq *(0x40033040) -> sq lc+0x30 (content = zeros)
        vel[0] = 0.0f;
        vel[1] = 0.0f;
        vel[2] = 0.0f;
        vel[3] = 0.0f;
    }

    if (AOM_DBG_ON(DiagFringe)) {
        int16_t bc0 = lcObj->nbNodes;
        uint8_t fl0 = lcObj->matrixFlags;
        if (bc0 == 1 && fl0 == 0x06) {
            static int s_ug = 0;
            if (s_ug++ < 60) {
                auto Rf = [](uintptr_t a) { return *reinterpret_cast<volatile float*>(a); };
                auto Ru = [](uintptr_t a) { return *reinterpret_cast<volatile uint32_t*>(a); };
                uint32_t pB =
                    reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))->posPtr.addr;
                uint32_t m15c = reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))
                                    ->nodeMatrices4.addr;
                AOM_DBG_ERR("[fringe-uls] lc=0x%08x ts=%.3f posIn=%s scale(lc+0x90)=(%.3f,%.3f,%.3f,%.3f) "
                            "m15c=0x%08x r3=(%.3f,%.3f,%.3f)\n",
                            static_cast<uint32_t>(lc), (double)timeScale, pB >= 0x10000u ? "" : "<null> ",
                            (double)reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))
                                ->scale[0],
                            (double)reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))
                                ->scale[1],
                            (double)reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))
                                ->scale[2],
                            (double)reinterpret_cast<volatile ::manager::LayoutClass*>(static_cast<std::uintptr_t>(lc))
                                ->scale[3],
                            m15c, m15c >= 0x10000u ? (double)Rf(m15c + 48) : 0.0,
                            m15c >= 0x10000u ? (double)Rf(m15c + 52) : 0.0,
                            m15c >= 0x10000u ? (double)Rf(m15c + 56) : 0.0);
                if (pB >= 0x10000u)
                    AOM_DBG_ERR("[fringe-uls]   posIn.xyz=(%.3f,%.3f,%.3f)\n", (double)Rf(pB + 0), (double)Rf(pB + 4),
                                (double)Rf(pB + 8));
            }
        }
    }
}

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

// Exact port of UpdateLayoutClassParentGeometry (PREVIEW MANAGER 0x4026F9C8):
// UPGRADED: mods -- UpdateLayoutClassParentGeometry is hookable
inline int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* layoutClass, const float* posOffset,
                                               const float* localOffset) {
    AOM_MOD_HOOK(UpdateLayoutClassParentGeometry, layoutClass, posOffset, localOffset);
    using namespace vu0;
    ::manager::LayoutClass* const lc = layoutClass;

    // 1. clear own link moved-flag (0x400bf9e8-0x400bf9f4)
    int32_t link = static_cast<int32_t>(lc->geoDynamics.addr);
    if (link != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(link))->warped = 0;
    }
    // 2. parent gate (0x400bf9f8-0x400bf9fc)
    if (lc->hasGeometryPointer == 0) {
        return 0;
    }
    // 3. sample the geometry pointer (0x400bfa04-0x400bfa0c: jal 0x2ac178, a1=lc+0xc0)
    alignas(16) float qp[8];  // sp: quat @0, pos @+0x10
    GetGeometryPointerQuatPos(qp, &lc->geometryPointer);

    // 4. world pos := sampled pos (+ optional a1 offset) (0x400bfa10-0x400bfa30)
    float* pos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));
    std::memcpy(pos, qp + 4, 16);  // lq 16(sp) ; sq 0(*(lc+0x134))
    if (posOffset != nullptr) {
        const float* off = posOffset;
        pos[0] += off[0];
        pos[1] += off[1];
        pos[2] += off[2];  // vadd.xyz
    }

    // 5. root quat := quat_mul(rel(lc+0x60), sampled) (0x400bfa34-0x400bfa6c)
    float* quat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)));
    {
        vec4f sampled = {qp[0], qp[1], qp[2], qp[3]};  // vf11 (first)
        const float* rel = &lc->parentLocalQuat[0];
        vec4f relq = {rel[0], rel[1], rel[2], rel[3]};  // vf12 (second)
        vec4f r = quat_mul(relq, sampled);
        quat[0] = r.x;
        quat[1] = r.y;
        quat[2] = r.z;
        quat[3] = r.w;  // sqc2 0(*(lc+0x13c))
    }

    // 6. optional local-offset arm (0x400bfa70-0x400bfb08): rotate a2 by the
    //    FINAL quat (verbatim VU0 rows; 4th term = vf0*(v.w)) and add to pos.
    if (localOffset != nullptr) {
        const float* srcQuat =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)));
        const vec4f vf0 = {0.0f, 0.0f, 0.0f, 1.0f};
        // vaddbc.xyz.w vf12,vf0,vf0 — .xyz written, .w left unwritten (0)
        vec4f vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, 0.0f};
        vec4f vf11 = {srcQuat[0], srcQuat[1], srcQuat[2], srcQuat[3]};
        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};
        vec4f acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }
        acc = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }
        acc = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }
        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        // vmulabc.xyzw.x ACC,vf14,vf8 ; ...y vf15 ; ...z vf16 ; vmaddbc.xyzw.w vf10,vf0,vf8
        const float* v = localOffset;
        vec4f vf8 = {v[0], v[1], v[2], v[3]};
        vec4f a2acc = vmulabc_x(vf14, vf8);
        a2acc = vmaddabc_y(a2acc, vf15, vf8);
        a2acc = vmaddabc_z(a2acc, vf16, vf8);
        vec4f rot = vmaddbc_w(a2acc, vf0, vf8);
        // vadd.xyz: pos += rotated offset (0x400bfaf4-0x400bfb08)
        pos[0] += rot.x;
        pos[1] += rot.y;
        pos[2] += rot.z;
    }

    // 7. parent moved-flag tail (0x400bfb0c-0x400bfb80)
    bool moved = false;  // a1
    int32_t parentObj = ::manager::GetGeometryPointerObject(&lc->geometryPointer);
    if (parentObj != 0) {
        ::manager::LayoutClass* plc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
        if (plc != 0) {
            int32_t plink = static_cast<int32_t>(plc->geoDynamics.addr);
            if (plink != 0 &&
                ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(plink))->warped != 0) {
                // prev pos := cur pos (0x400bfb44-0x400bfb54)
                const float* cur = ::kernel::ps2mem::ps2ptr<const float>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));
                float* prev = ::kernel::ps2mem::ps2ptr<float>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(lc->prevPosPtr.addr)));
                std::memcpy(prev, cur, 16);
                moved = true;
            }
        }
    }
    if (moved) {
        int32_t link2 = static_cast<int32_t>(lc->geoDynamics.addr);
        if (link2 != 0) {
            ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(link2))->warped = 1;
        }
        return 1;
    }
    return 0;
}
void CopyMultiMatrix(char* dst, const char* src, int count);  // geometry_pointer.h (fwd — circular include)

// Exact port of UpdateLayoutClassPastSimpleGeometry (PREVIEW MANAGER 0x4026FBE8)
// UPGRADED: mods -- UpdateLayoutClassPastSimpleGeometry is hookable
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass) {
    AOM_MOD_HOOK(UpdateLayoutClassPastSimpleGeometry, layoutClass);
    // lw (32-bit PS2 slot pointers — an int32_t** deref would read 8 bytes on x64,
    // fusing the 0x134/0x138 fields into a garbage host pointer)
    const uint32_t current = layoutClass->posPtr.addr;
    const uint32_t past = layoutClass->prevPosPtr.addr;
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(past)),
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(current)), 16);
    std::memcpy(layoutClass->prevInvScale, layoutClass->invScale, 16);
    if ((layoutClass->matrixFlags & ::manager::kLayoutNodePastInverse) != 0) {
        CopyMultiMatrix(
            reinterpret_cast<char*>(static_cast<uintptr_t>(layoutClass->nodeMatrices20.addr)),  // a0 = lw 0x168 (dst)
            reinterpret_cast<const char*>(
                static_cast<uintptr_t>(layoutClass->nodeMatrices10.addr)),  // a1 = lw 0x164 (src)
            static_cast<int>(layoutClass->nbNodes));                        // a2 = lh 0x1b4
    }
}

// Exact port of UpdateLayoutClassGeometry (PREVIEW MANAGER 0x4026FDE0)
// UPGRADED: mods -- UpdateLayoutClassGeometry is hookable
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* layoutClass) {
    AOM_MOD_HOOK(UpdateLayoutClassGeometry, layoutClass);
    using namespace vu0;
    ::manager::LayoutClass* const lc = layoutClass;
    uint8_t flags = lc->matrixFlags;
    const int16_t boneCount = lc->nbNodes;

    if (!(flags & ::manager::kLayoutNodeWorld))
        return;

    // Bit 4: per-bone rigid inverse of *(lc+0x158)[i] into *(lc+0x164)[i] (0x400BFE40..0x400BFEB0,
    // the pextlw/pcpyld transpose plus row3 = -(pos) through the transposed rows), the same block
    // as UpdateLayoutClassSimpleGeometry's.
    if (flags & ::manager::kLayoutNodeInverse) {
        const float* srcMats = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices2.addr)));
        float* dstMats =
            ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices10.addr)));
        for (int i = 0; i < boneCount; i++) {
            const float* s = srcMats + i * 16;
            float* d = dstMats + i * 16;
            d[0] = s[0];
            d[1] = s[4];
            d[2] = s[8];
            d[3] = 0.0f;
            d[4] = s[1];
            d[5] = s[5];
            d[6] = s[9];
            d[7] = 0.0f;
            d[8] = s[2];
            d[9] = s[6];
            d[10] = s[10];
            d[11] = 0.0f;
            vec4f n28 = vmulbc_xyz_x(load(s + 12), vec4f{-1.0f, 0.0f, 0.0f, 0.0f});
            n28.w = 0.0f;
            vec4f r3 = vmulabc_x(vec4f{s[0], s[4], s[8], 0.0f}, n28);
            r3 = vmaddabc_y(r3, vec4f{s[1], s[5], s[9], 0.0f}, n28);
            r3 = vmaddabc_z(r3, vec4f{s[2], s[6], s[10], 0.0f}, n28);
            r3 = vmaddbc_w(r3, VF00, n28);
            d[12] = r3.x;
            d[13] = r3.y;
            d[14] = r3.z;
            d[15] = 1.0f;
        }
        flags = lc->matrixFlags;
    }

    // Bit 2 clear ends the function (0x400BFED4 beq -> 0x400C0230): bits 6 and 7 need it.
    if (!(flags & ::manager::kLayoutNodeScaled))
        return;
    {
        // iosScaleMatrixV(*(lc+0x15c)[i], *(lc+0x158)[i], lc+0x90) per bone (0x400BFF10).
        const int32_t dst15c = static_cast<int32_t>(lc->nodeMatrices4.addr);
        const int32_t src158 = static_cast<int32_t>(lc->nodeMatrices2.addr);
        const float* scl = &lc->scale[0];
        for (int i = 0; i < boneCount; i++) {
            float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dst15c + i * 64));
            const float* src = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(src158 + i * 64));
            for (int c = 0; c < 4; c++)
                dst[c] = src[c] * scl[0];
            for (int c = 0; c < 4; c++)
                dst[4 + c] = src[4 + c] * scl[1];
            for (int c = 0; c < 4; c++)
                dst[8 + c] = src[8 + c] * scl[2];
            for (int c = 0; c < 4; c++)
                dst[12 + c] = src[12 + c];
        }
        flags = lc->matrixFlags;
    }

    // Bit 6: *(lc+0x16c)[i] = (*(lc+0x168)[i] x S) x *(lc+0x15c)[i], S = iosGetScaleMatrixV(lc+0xB0)
    // (0x400BFF3C jal 0x4000D248; the two vmulabc chains at 0x400BFF80 and 0x400BFFF0).
    if (flags & ::manager::kLayoutNodePastToCurrent) {
        alignas(16) float smat[16];
        ::kernel::iosGetScaleMatrixV(reinterpret_cast<float*>(smat), &lc->prevInvScale[0]);
        const int32_t m16c = static_cast<int32_t>(lc->nodeMatrices40.addr);
        const int32_t m168 = static_cast<int32_t>(lc->nodeMatrices20.addr);
        const int32_t m15c = static_cast<int32_t>(lc->nodeMatrices4.addr);
        alignas(16) float tmp[16];
        for (int i = 0; i < boneCount; i++) {
            const float* mD = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m168 + i * 64));
            const float* mL = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m15c + i * 64));
            float* outW = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(m16c + i * 64));
            for (int r = 0; r < 4; r++) {
                vec4f br = load(mD + r * 4);
                vec4f acc = vmulabc_x(load(smat + 0), br);
                acc = vmaddabc_y(acc, load(smat + 4), br);
                acc = vmaddabc_z(acc, load(smat + 8), br);
                store(tmp + r * 4, vmaddbc_w(acc, load(smat + 12), br));
            }
            for (int r = 0; r < 4; r++) {
                vec4f br = load(tmp + r * 4);
                vec4f acc = vmulabc_x(load(mL + 0), br);
                acc = vmaddabc_y(acc, load(mL + 4), br);
                acc = vmaddabc_z(acc, load(mL + 8), br);
                store(outW + r * 4, vmaddbc_w(acc, load(mL + 12), br));
            }
        }
        flags = lc->matrixFlags;
    }

    // Bit 7: *(lc+0x170)[i] = (*(lc+0x164)[i] x S2) x rigidInverse(*(lc+0x168)[i]),
    // S2 = iosGetScaleMatrixV(iosGetScaleInverseVector(lc+0xB0) .xyz* lc+0xA0) (0x400C0078..0x400C0228).
    if (flags & ::manager::kLayoutNodeCurrentToPast) {
        alignas(16) float invV[4];
        alignas(16) float sclV[4];
        alignas(16) float smat2[16];
        ::kernel::iosGetScaleInverseVector(reinterpret_cast<float*>(invV), &lc->prevInvScale[0]);
        const float* invScale = &lc->invScale[0];
        sclV[0] = invV[0] * invScale[0];
        sclV[1] = invV[1] * invScale[1];
        sclV[2] = invV[2] * invScale[2];
        sclV[3] = invV[3];
        ::kernel::iosGetScaleMatrixV(reinterpret_cast<float*>(smat2), reinterpret_cast<const float*>(sclV));
        const int32_t m170 = static_cast<int32_t>(lc->nodeMatrices80.addr);
        const int32_t m168 = static_cast<int32_t>(lc->nodeMatrices20.addr);
        const int32_t m164 = static_cast<int32_t>(lc->nodeMatrices10.addr);
        alignas(16) float tmp1[16], invD[16];
        for (int i = 0; i < boneCount; i++) {
            const float* mN = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m164 + i * 64));
            const float* mD = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(m168 + i * 64));
            float* outS = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(m170 + i * 64));
            for (int r = 0; r < 4; r++) {
                vec4f br = load(mN + r * 4);
                vec4f acc = vmulabc_x(load(smat2 + 0), br);
                acc = vmaddabc_y(acc, load(smat2 + 4), br);
                acc = vmaddabc_z(acc, load(smat2 + 8), br);
                store(tmp1 + r * 4, vmaddbc_w(acc, load(smat2 + 12), br));
            }
            invD[0] = mD[0];
            invD[1] = mD[4];
            invD[2] = mD[8];
            invD[3] = 0.0f;
            invD[4] = mD[1];
            invD[5] = mD[5];
            invD[6] = mD[9];
            invD[7] = 0.0f;
            invD[8] = mD[2];
            invD[9] = mD[6];
            invD[10] = mD[10];
            invD[11] = 0.0f;
            vec4f n28 = vmulbc_xyz_x(load(mD + 12), vec4f{-1.0f, 0.0f, 0.0f, 0.0f});
            n28.w = 0.0f;
            vec4f r3 = vmulabc_x(vec4f{mD[0], mD[4], mD[8], 0.0f}, n28);
            r3 = vmaddabc_y(r3, vec4f{mD[1], mD[5], mD[9], 0.0f}, n28);
            r3 = vmaddabc_z(r3, vec4f{mD[2], mD[6], mD[10], 0.0f}, n28);
            r3 = vmaddbc_w(r3, VF00, n28);
            invD[12] = r3.x;
            invD[13] = r3.y;
            invD[14] = r3.z;
            invD[15] = 1.0f;
            for (int r = 0; r < 4; r++) {
                vec4f br = load(tmp1 + r * 4);
                vec4f acc = vmulabc_x(load(invD + 0), br);
                acc = vmaddabc_y(acc, load(invD + 4), br);
                acc = vmaddabc_z(acc, load(invD + 8), br);
                store(outS + r * 4, vmaddbc_w(acc, load(invD + 12), br));
            }
        }
    }
}

inline void CopyMultiMatrix(char* dst, const char* src, int count);

// Exact port of UpdateLayoutClassPastGeometry (PREVIEW MANAGER 0x40270260)
// UPGRADED: mods -- UpdateLayoutClassPastGeometry is hookable
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass) {
    AOM_MOD_HOOK(UpdateLayoutClassPastGeometry, layoutClass);
    ::manager::LayoutClass* lc = layoutClass;
    uint8_t* current = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));
    uint8_t* past = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(lc->prevPosPtr.addr)));
    std::memcpy(past, current, 16);
    // Copy scale vec4: 0xa0 -> 0xb0 (delay-slot store: unconditional)
    std::memcpy(lc->prevInvScale, lc->invScale, 16);
    if ((lc->matrixFlags & ::manager::kLayoutNodePastInverse) != 0) {
        // j @0x402702a0: CopyMultiMatrix(dst=*(lc+0x168), src=*(lc+0x164),
        // count=lh(lc+0x1b4) sign-extended).
        CopyMultiMatrix(reinterpret_cast<char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                            static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices20.addr)))),
                        reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                            static_cast<uint32_t>(static_cast<int32_t>(lc->nodeMatrices10.addr)))),
                        static_cast<int32_t>(lc->nbNodes));
    }
}

// Exact port of GetLayoutClassWindGeometry (PREVIEW MANAGER 0x40270388)
// UPGRADED: mods -- GetLayoutClassWindGeometry is hookable
inline void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* windVector) {
    AOM_MOD_HOOK(GetLayoutClassWindGeometry, obj, windVector);
    float len;  // sp+0x30
    const float* accum = GetWindVector(&len, static_cast<int32_t>(obj->posPtr.addr));

    ::manager::GeoDynamics* output = obj->geoDynamics.get();

    if (windVector == nullptr) {
        // The full accumulator quad, then the scalar length GetWindVector just wrote.
        std::memcpy(output->relativeWind, accum, 16);
        output->relativeWindSpeed = len;
    } else {
        const vu0::vec4f r5 = vu0::vadd_xyz(
            vu0::vmulbc_xyz_x(vu0::load(windVector), vu0::vec4f{-1.0f, 0.0f, 0.0f, 0.0f}), vu0::load(accum));
        float result[4] = {r5.x, r5.y, r5.z, r5.w};
        std::memcpy(output->relativeWind, result, 16);

        float dot3 = vu0::dot3(r5, r5);
        output->relativeWindSpeed = vu0::vsqrt(dot3);
    }

    {
        const float* obj30 = &obj->velocity[0];
        const vu0::vec4f d5 =
            vu0::vadd_xyz(vu0::vmulbc_xyz_x(vu0::load(obj30), vu0::vec4f{-1.0f, 0.0f, 0.0f, 0.0f}), vu0::load(accum));
        output->windSpeedAgainstVelocity = vu0::vsqrt(vu0::dot3(d5, d5));
    }

    // 0x400c04a8-b0: lq v0,0(a1); sq v0,112(v1) — output+0x70 = the FULL
    // accumulator quad (the cloth-env wind quad ClothForceDrive consumes).
    std::memcpy(output->wind, accum, 16);
}

// Exact port of UpdateAliasLayoutObjClothGeometry (RETAIL MANAGER 0x402789F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270BD8 -- layout class: cloth def table +0x184 -> +0x180
// UPGRADED: mods -- UpdateAliasLayoutObjClothGeometry is hookable
// UNRECOVERABLE: nothing.  The single argument is a GPR and no path sets v0, so neither the
// argument shape nor the void return is ambiguous.
// ⚠ THE `GetLayoutClass` FORWARD DECLARATION THIS PARAGRAPH DESCRIBES
// NOW SITS AHEAD OF THIS FUNCTION'S BANNER (search upward for the UpdateAliasLayoutObjClothGeometry
// banner).  Moved 2026-09-04, unchanged in every other respect: the address census walks up from
// a definition through blank and comment lines only, so a declaration standing between the
// banner and the body orphaned a correct banner and made this port read as unattributed.
// The reasoning stays here, beside the body that depends on it.
inline void UpdateAliasLayoutObjClothGeometry(int32_t obj) {
    AOM_MOD_HOOK(UpdateAliasLayoutObjClothGeometry, obj);
    // 0x400C0BE4-0x400C0C58: the first inlined GetLayoutClass dispatch -> s0.
    ::manager::LayoutClass* const dstLc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

    // 0x400C0C5C/60: the alias link. beql -> the bare epilogue when it is null.
    if (static_cast<std::int32_t>(dstLc->clothDefs.addr) == 0)
        return;

    // 0x400C0C68: the aliased source object, then 0x400C0C6C-0x400C0CE0 — the SECOND inlined
    // dispatch, identical table, result into a1.
    const std::int32_t srcObj = static_cast<std::int32_t>(dstLc->aliasTarget.addr);
    ::manager::LayoutClass* const srcLc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(srcObj)))));

    // 0x400C0CE4/E8: the source's cloth/wind work buffer.
    const std::int32_t srcGeo = static_cast<std::int32_t>(srcLc->geoDynamics.addr);
    if (srcGeo != 0) {
        // 0x400C0CF0-0x400C0CF8: +0x80, the wind length.
        {
            const float v = srcLc->geoDynamics->relativeWindSpeed;
            dstLc->geoDynamics->relativeWindSpeed = v;
        }
        // 0x400C0CFC-0x400C0D08: +0x84, the turbulence scalar.
        {
            const float v = srcLc->geoDynamics->windSpeedAgainstVelocity;
            dstLc->geoDynamics->windSpeedAgainstVelocity = v;
        }
        // 0x400C0D0C-0x400C0D18: +0x60, the 128-bit wind quad (lq/sq).
        {
            const float* const s = srcLc->geoDynamics->relativeWind;
            float* const d = dstLc->geoDynamics->relativeWind;
            std::memcpy(d, s, 16);
        }
        // 0x400C0D1C-0x400C0D2C: +0x70, the second wind quad (lq/sq).
        {
            const float* const s = srcLc->geoDynamics->wind;
            float* const d = dstLc->geoDynamics->wind;
            std::memcpy(d, s, 16);
        }
    } else {
        // 0x400C0D30-0x400C0D58: the source has no work buffer -> clear the destination's.
        // ZeroVector (reloc NAME; TRUE cell 0x40033030), inlined as four zero floats.
        // The `lw a0,412(s0)` in the beql's delay slot is what supplies this first store's base.
        dstLc->geoDynamics->relativeWindSpeed = 0.0f;         // 0x400C0D38
        dstLc->geoDynamics->windSpeedAgainstVelocity = 0.0f;  // 0x400C0D3C/40
        std::memcpy(dstLc->geoDynamics->relativeWind, ::ZeroVector, 16);
        std::memcpy(dstLc->geoDynamics->wind, ::ZeroVector, 16);
    }
}

void AddLayoutObjSubLink(int32_t result, int64_t obj);

// Exact port of CreateSubLinkObjByGeometryPointer (PREVIEW MANAGER 0x4028FD20):
// UPGRADED: mods -- CreateSubLinkObjByGeometryPointer is hookable
inline int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize) {
    AOM_MOD_HOOK(CreateSubLinkObjByGeometryPointer, geoPtr, geoSize);
    extern void InitTwoWayLink(uint8_t*, uint8_t*);
    extern void AddLayoutObjSubLink(int32_t result, int64_t obj);

    // Step 1: allocate from the KERNEL root partition (a0 = &rootPtn — see the note above).
    void* objRaw = reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(::kernel::_isysCreateObj(static_cast<int32_t>(static_cast<uint32_t>(::kernel::rootPtn)),
                                                       ::kernel::kSubLinkObj, 48, geoSize + 32, 0, 16))));
    if (objRaw == nullptr)
        return 0;
    int64_t obj = static_cast<int64_t>(reinterpret_cast<uintptr_t>(objRaw));

    // Step 2: register static callback.
    ::kernel::isysSetObjImmediateDeleteFunc(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(objRaw)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkObjDelete))));

    // Step 3: linkNode = (type == 0x15) ? obj+0x1C : NULL
    uint8_t* objPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj));
    uint8_t* linkNode =
        (reinterpret_cast<const ::kernel::IsysObj*>(objPtr)->type == ::kernel::kSubLinkObj) ? (objPtr + 0x1C) : nullptr;

    // Step 4: init two-way list node.
    InitTwoWayLink(linkNode, objPtr);

    // Step 5: allocate payload via arena pointer at *obj, store at +0x10.
    int32_t arena = *reinterpret_cast<int32_t*>(objPtr);
    void* payload = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(arena)),
                                             static_cast<size_t>(geoSize), 16);
    // 400dfdb8 `sw v0,16(s0)` -- a 4-byte store; an 8-byte one would also clear +0x14.
    reinterpret_cast<::manager::SubLinkClass*>(linkNode)->deleteFuncInfo =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(payload));

    // Step 6: zero deleteFunc slot (sw zero, 12(v1)).
    reinterpret_cast<::manager::SubLinkClass*>(linkNode)->deleteFunc = 0;

    // Step 7+8: route obj into the geometry's collision table.
    int32_t tableSlot = ::manager::GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));
    AddLayoutObjSubLink(tableSlot, obj);

    return obj;
}

extern "C" void aomcc_sublink_execDeleteCallback(uint32_t ps2CodeWord, int32_t a0, int32_t a1);  // link_bridges.h
inline int32_t DeleteTwoWayLink(int32_t nodeAddr);                                               // 0x402C1328
// Exact port of subLinkObjDelete (PREVIEW MANAGER 0x4028FE08)
// Name invented: not in the binary
// UPGRADED: mods -- subLinkObjDelete is hookable
// The sub-link object's immediate-delete function (CreateSubLinkObj / ...ByGeometryPointer).
// cls+0xC is a 4-byte code word, run through the sub-link seam with a0 = obj, a1 = cls+0x10.
inline void subLinkObjDelete(int32_t obj) {
    AOM_MOD_HOOK(subLinkObjDelete, obj);
    namespace pm = ::kernel::ps2mem;
    const uint32_t o = static_cast<uint32_t>(obj);
    const uint32_t cls = (pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kSubLinkObj) ? o + 0x1C : 0u;
    ::manager::SubLinkClass* const sub = pm::ps2ptr<::manager::SubLinkClass>(cls);
    const uint32_t fn = sub->deleteFunc;
    if (fn != 0) {
        aomcc_sublink_execDeleteCallback(fn, obj, static_cast<int32_t>(sub->deleteFuncInfo));
        sub->deleteFunc = 0;
    }
    DeleteTwoWayLink(static_cast<int32_t>(
        (pm::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kSubLinkObj) ? o + 0x1C : 0u));  // tail j 0x402C1328
}

// Exact port of MakeGeometryPointerGlobalInfo (PREVIEW MANAGER 0x402a3f30):
// UPGRADED: mods -- MakeGeometryPointerGlobalInfo is hookable
inline void MakeGeometryPointerGlobalInfo(::manager::GeometryPointer* geomPtr) {
    AOM_MOD_HOOK(MakeGeometryPointerGlobalInfo, geomPtr);
    geomPtr->state = ::manager::kGeoPtrGlobal;
}

// Exact port of stop_wind_emitter_geometry_pointer_reference (PREVIEW MANAGER 0x402c01f8):
// UPGRADED: mods -- stop_wind_emitter_geometry_pointer_reference is hookable
inline int stop_wind_emitter_geometry_pointer_reference(int index) {
    AOM_MOD_HOOK(stop_wind_emitter_geometry_pointer_reference, index);
    uint32_t emitterAddr = 0;
    if (static_cast<uint32_t>(index) < 80u) {  // 401101fc sltiu -- UNSIGNED compare
        const uint32_t* windEmitterTable = &windEmitterPool();
        emitterAddr = windEmitterTable[index];
    }
    // 40110218 `beq a0,zero,0x40110240` is the ONLY return-0, and both failure arms reach it:
    // 40110204 `bnel` annuls its delay slot when NOT taken, so `daddu a0,zero,zero` runs only
    // on the out-of-range path and leaves a0 == 0 for this same test.
    if (emitterAddr == 0) {
        return 0;
    }
    ::manager::WindEmitter* const emitter = ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(emitterAddr);
    const uint32_t type = static_cast<uint32_t>(emitter->type);  // 40110220 lw v1,0(a0) -- read BEFORE the +0x8 store
    emitter->geometryPointerReference = 0;                       // 4011022c, the plain (non-likely) bne delay slot
    if (type == 2) {
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterJudgeVolume>(emitterAddr)->volumeObj = 0;
    }
    return 1;
}

// Exact port of InitialScriptAnimeWindGeometryPointer (PREVIEW MANAGER 0x40310880)
inline const uint32_t InitialScriptAnimeWindGeometryPointer[20] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

// Exact port of InitialGeometryPointer (PREVIEW MANAGER 0x40310B00)
inline const uint32_t InitialGeometryPointer[16] = {
    0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
