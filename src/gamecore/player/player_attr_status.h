#pragma once

#include "../../kernel/isys/xff_import_backend.h"
#include "player_decls.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "hang_point_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

int64_t checkTwoBoneCollisionRay(uint32_t* hangPointRow, ::manager::GeometryPointer* outWall,
                                 ::manager::GeometryPointer* outGrip, int64_t bits, uint64_t obj);

// Both bodies are global-scope `inline`, collision/check_collision_with_height_threshold.h.
inline int testCollisionRaysWithBasis(::manager::GeometryPointer* outWall, ::manager::GeometryPointer* outGrip,
                                      uint8_t* charaObj, uint8_t* rays, int rayCount);
inline void checkCollisionWithHeightThreshold(uint8_t* param1, uint8_t* param2, uint8_t* param3, uint8_t* param4);

// Exact port of attrStatusUpdate (RETAIL GAMECORE 0x401905B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40184F60 -- three arguments, forwarded as the two output geometry pointers and the object
// UPGRADED: mods -- attrStatusUpdate is hookable
// UNRECOVERABLE: the return type. v0 is left holding the last callee's result and nothing calls
// this function, so nothing observes it. Choosing int64_t (a choice, not a derivation); the
// tie-breaker is the callee's own return type.
inline int64_t attrStatusUpdate(std::uint8_t* outWall, std::uint8_t* outGrip, uint64_t obj) {
    AOM_MOD_HOOK(attrStatusUpdate, outWall, outGrip, obj);
    int64_t bits = 0;
    for (int i = 0; i < 4; i++)
        bits = checkTwoBoneCollisionRay(&::gamecore::gPlayerHangPointTable[i * 6],
                                        reinterpret_cast<::manager::GeometryPointer*>(outWall),
                                        reinterpret_cast<::manager::GeometryPointer*>(outGrip), bits, obj);
    return bits;
}

namespace manager {
extern std::uint32_t MotRootDyn_EDGEXZ;
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline int CheckCollisionInsideOfObjectBoundary(float margin, const std::uint8_t* obj, const float* position);
inline std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                                std::int32_t (*filterCb)(void*, void*),
                                                std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                                std::int32_t (*sweepCb)(void*, void*, void*),
                                                std::int32_t (*recCb)(void*, void*), void* userArg);
inline std::int64_t ClipCollisionDirectCallBackObjAry(std::int32_t* out, float* pos, float* ray, std::int32_t* objAry,
                                                      std::int32_t objCount, std::int32_t (*filterCb)(void*, void*),
                                                      std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                                      std::int32_t (*sweepCb)(void*, void*, void*),
                                                      std::int32_t (*recCb)(void*, void*), void* userArg);
inline std::int32_t charrootdyn_detectCharClimbableWall(std::uint32_t edgeDistance, std::uint32_t edgeHeight,
                                                        std::uint32_t minNormalYBits, std::uint32_t minPlaneDistBits,
                                                        std::uint8_t* outResult, const void* surface, int pointCount,
                                                        const void* posStart, const void* posEnd,
                                                        std::int32_t* collisionDB);
}  // namespace manager

namespace gamecore {
inline std::uint64_t nico_GetGeometryPointerAttr(void* geo);
}  // namespace gamecore

// Exact port of findHangableWallByRaySweep (RETAIL GAMECORE 0x4018F0E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40183AF8 -- character class offsets
// player hang-direction probe.
// UPGRADED: mods -- findHangableWallByRaySweep is hookable
// IMAGE: PREVIEW  (isos/preview/GAMECORE_relocated.bin, base 0x40100000).  The name is
inline std::int32_t findHangableWallByRaySweep(std::uint8_t* outHangPos, std::uint8_t* outHangDir,
                                               std::uintptr_t charaObj, ::manager::CharacterClass* charClass,
                                               std::uint8_t* hangWork) {
    AOM_MOD_HOOK(findHangableWallByRaySweep, outHangPos, outHangDir, charaObj, charClass, hangWork);
    using ::vu0::vec4f;
    using ::vu0::load;
    using ::vu0::store;
    using ::vu0::vopmula;
    using ::vu0::vrsqrt;

    // Runtime-linked DATA imports resolve by NAME: X::rd32(X::resolveImport(n)) is the patched lui/lw word.
    namespace X = ::kernel::xff_import;

    static thread_local const std::uintptr_t s_fr = ::kernel::ps2mem::createPartition(1024, 0x10);
    unsigned char* const fr = reinterpret_cast<unsigned char*>(s_fr);

    const std::uint32_t geomValid = reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLinked;
    if (geomValid != 0) {
        ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(fr + 144),
                                              &reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundGeometry);
    }

    // 40183B54/5C  lui 0x4021 / addiu -27988 -> 0x402092AC = gcGlobalVar + 0x2AC
    const std::int32_t kHangObjGroup =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup));
    float* const charPos = reinterpret_cast<float*>(static_cast<std::uintptr_t>(charClass->layout.posPtr.addr));

    // --- 40183B68..40183BE4 : collect the group objects whose boundary contains us ---
    std::int32_t* const objAry = reinterpret_cast<std::int32_t*>(fr + 16);
    std::int32_t objCount = 0;  // s2
    bool overflow = false;      // s4
    std::int32_t lastObj = 0;   // s1
    std::int32_t cursor = ::kernel::isysGroupForFirst(kHangObjGroup);
    while (cursor != 0) {
        // 40183BA4 `lw s1,0(s0)` — NOT reproduced: the host cursor IS the object.
        lastObj = cursor;
        if (::manager::CheckCollisionInsideOfObjectBoundary(
                2.0f,
                reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(lastObj))),
                charPos) != 0) {
            if (objCount >= 32) {
                overflow = true;
                break;
            }
            objAry[objCount] = lastObj;
            ++objCount;
        }
        cursor = ::kernel::isysGroupForNext(cursor);
    }
    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);  // 40183BD8/E0
    }
    // 40183BE8/EC  v1 = -1 ; movz v1,s2,s4  -> stays -1 when the 32-slot array overflowed
    const std::int32_t numObjs = overflow ? -1 : objCount;
    if (numObjs == 0) {
        return 0;  // 40183BF0 -> 40184308  v0 = 0
    }

    const float* const geomChk = (geomValid != 0) ? reinterpret_cast<const float*>(fr + 144) : nullptr;

    float best = -1.0f;  // f21; 40183C2C  lui 0xBF80 = -1.0f

    // ==== PASS 1 : ray base = charPos with y lowered by 0.5 =======================
    store(fr + 336, load(charPos));  // 40183BF8/0C
    const float rayY1 = *reinterpret_cast<float*>(fr + 340) + (-0.5f);
    *reinterpret_cast<float*>(fr + 340) = rayY1;
    bool skipPass1 = false;
    if (geomChk != nullptr) {
        // 40183C40/44  lui 0x3DCC / ori 0xCCCC -> 0x3DCCCCCC = 0.099999994f.
        //   NOT 0.1f, whose bit pattern is 0x3DCCCCCD — one ulp higher.
        // 40183C50/54  c.olt.s f0,f2 / bc1t 0x40183EB0
        if (geomChk[1] - 0.099999994f < rayY1)
            skipPass1 = true;
    }
    if (!skipPass1) {
        for (std::int32_t dir = 0; dir < 8; ++dir) {  // 40183C5C..40183EAC
            // 40183C70..40183C88  sll s0,s6,16 / div s0,a2(=8) / mflo / sll,sra 16.
            //   (The `beql a2,zero / break` divide-by-zero trap at 40183C78 is dead:
            //    a2 is the constant 8.)
            const std::int16_t angle = static_cast<std::int16_t>((static_cast<std::int32_t>(dir) << 16) / 8);
            float sn = ::kernel::iosGetTableSin(angle);
            sn = sn + sn;
            *reinterpret_cast<float*>(fr + 368) = sn;         // 40183CA4
            *reinterpret_cast<std::uint32_t*>(fr + 372) = 0;  // 40183C9C
            float cs = ::kernel::iosGetTableCos(angle);       // 40183CA0
            cs = cs + cs;                                     // 40183CA8
            *reinterpret_cast<std::uint32_t*>(fr + 380) = 0;  // 40183CB0
            std::memcpy(fr + 352, fr + 368, 8);               // ld/sd 40183CAC/B4
            *reinterpret_cast<float*>(fr + 376) = cs;         // 40183CB8
            std::memcpy(fr + 360, fr + 376, 8);               // ld/sd 40183CBC/C0
            {  // 40183CC8..40183CD4  vadd.xyz vf5,vf5,vf6 — w kept from the ray base
                vec4f b = load(fr + 336);
                const vec4f step = load(fr + 352);
                b.x += step.x;
                b.y += step.y;
                b.z += step.z;
                store(fr + 368, b);
            }
            std::int64_t hit;
            if (numObjs < 0) {
                // 40183D18..40183D38  a3 = the isys group, t0..t3 = 0, 0(sp) = 0
                hit = ::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<std::int32_t*>(fr + 256), reinterpret_cast<float*>(fr + 336),
                    reinterpret_cast<float*>(fr + 368), kHangObjGroup, nullptr, nullptr, nullptr, nullptr, nullptr);
            } else {
                // 40183CE4..40183D08  a3 = the object array, t0 = count, rest 0
                hit = ::manager::ClipCollisionDirectCallBackObjAry(
                    reinterpret_cast<std::int32_t*>(fr + 256), reinterpret_cast<float*>(fr + 336),
                    reinterpret_cast<float*>(fr + 368), objAry, numObjs, nullptr,
                    static_cast<std::int32_t (*)(void*, void*, void*, void*, float)>(nullptr), nullptr, nullptr,
                    nullptr);
            }
            if (hit == 0)
                continue;  // 40183D3C
            // 40183D44..40183D5C  vsub.xyzw / vmul.xyz / vaddbc.x.y / vaddbc.x.z:
            //   vf7.x = |hit - rayBase|², and qmfc2 takes the x lane.
            const vec4f hp = load(fr + 320);
            const vec4f rb = load(fr + 336);
            const vec4f d = {hp.x - rb.x, hp.y - rb.y, hp.z - rb.z, hp.w - rb.w};
            const float distSq = d.x * d.x + d.y * d.y + d.z * d.z;
            // 40183D68..40183D84  take the first hit (best < 0) or a nearer one
            if (!(best < 0.0f) && !(distSq < best))
                continue;
            store(fr + 544, hp);  // 40183DC4 (delay slot)
            std::uint32_t f13bits;
            std::memcpy(&f13bits, &charClass->collisionRadius, 4);
            // outResult / collisionDB are 4-byte words; fr is in the arena, so fr + 384 fits.
            const std::int32_t wallHit = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, fr + 384, fr + 256, 1, fr + 544, charPos,
                &charClass->collisionFinderCount);
            bool hangable = true;  // 40183DCC  v1 = 1
            if (wallHit == 0) {
                hangable = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(fr + 256) & 4) != 0) {
                    hangable = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(fr + 256) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(fr + 256) & 2) == 0) {
                    hangable = true;
                }
            }
            if (!hangable)
                continue;  // 40183E38
            // 40183E44..40183E88  the ld/sd record copy: sp+256..335 -> sp+160..239
            std::memcpy(fr + 160, fr + 256, 80);
            best = distSq;  // 40183E84 mov.s f21,f20
            {               // 40183E90..40183E9C  vsub.xyzw of the winning hit against its ray base
                const vec4f h2 = load(fr + 320);
                const vec4f b2 = load(fr + 336);
                const vec4f dd = {h2.x - b2.x, h2.y - b2.y, h2.z - b2.z, h2.w - b2.w};
                store(fr + 240, dd);
            }
        }
    }

    // ==== PASS 2 (40183EB0) : only when pass 1 found nothing =====================
    // 40183EB4/B8  c.olt.s f1(0.0),f21 / bc1t 0x4018417C
    if (!(0.0f < best)) {
        store(fr + 640, load(charPos));  // 40183EC0/D0
        const float* const geomChk2 = (geomValid != 0) ? reinterpret_cast<const float*>(fr + 144) : nullptr;
        best = -1.0f;  // 40183EE0/E4
        const float rayY2 = *reinterpret_cast<float*>(fr + 644) + 0.0f;
        *reinterpret_cast<float*>(fr + 644) = rayY2;
        bool skipPass2 = false;
        if (geomChk2 != nullptr) {
            if (geomChk2[1] - 0.099999994f < rayY2)
                skipPass2 = true;  // 40183F0C -> 40184168
        }
        if (!skipPass2) {
            for (std::int32_t dir = 0; dir < 8; ++dir) {  // 40183F14..40184164
                const std::int16_t angle = static_cast<std::int16_t>((static_cast<std::int32_t>(dir) << 16) / 8);
                float sn = ::kernel::iosGetTableSin(angle);  // 40183F44
                sn = sn + sn;
                *reinterpret_cast<float*>(fr + 672) = sn;         // 40183F5C
                *reinterpret_cast<std::uint32_t*>(fr + 676) = 0;  // 40183F54
                float cs = ::kernel::iosGetTableCos(angle);       // 40183F58
                cs = cs + cs;                                     // 40183F60
                *reinterpret_cast<std::uint32_t*>(fr + 684) = 0;  // 40183F68
                std::memcpy(fr + 656, fr + 672, 8);               // 40183F64/6C
                *reinterpret_cast<float*>(fr + 680) = cs;         // 40183F70
                std::memcpy(fr + 664, fr + 680, 8);               // 40183F74/78
                {                                                 // 40183F80..8C
                    vec4f b = load(fr + 640);
                    const vec4f step = load(fr + 656);
                    b.x += step.x;
                    b.y += step.y;
                    b.z += step.z;
                    store(fr + 672, b);
                }
                std::int64_t hit;
                if (numObjs < 0) {
                    hit = ::manager::ClipCollisionDirectCallBack(  // 40183FEC
                        reinterpret_cast<std::int32_t*>(fr + 560), reinterpret_cast<float*>(fr + 640),
                        reinterpret_cast<float*>(fr + 672), kHangObjGroup, nullptr, nullptr, nullptr, nullptr, nullptr);
                } else {
                    hit = ::manager::ClipCollisionDirectCallBackObjAry(  // 40183FBC
                        reinterpret_cast<std::int32_t*>(fr + 560), reinterpret_cast<float*>(fr + 640),
                        reinterpret_cast<float*>(fr + 672), objAry, numObjs, nullptr,
                        static_cast<std::int32_t (*)(void*, void*, void*, void*, float)>(nullptr), nullptr, nullptr,
                        nullptr);
                }
                if (hit == 0)
                    continue;                     // 40183FF4
                const vec4f hp = load(fr + 624);  // 40183FFC..40184014
                const vec4f rb = load(fr + 640);
                const vec4f d = {hp.x - rb.x, hp.y - rb.y, hp.z - rb.z, hp.w - rb.w};
                const float distSq = d.x * d.x + d.y * d.y + d.z * d.z;
                if (!(best < 0.0f) && !(distSq < best))
                    continue;         // 40184020..4018403C
                store(fr + 848, hp);  // 4018407C (delay slot)
                std::uint32_t f13bits;
                std::memcpy(&f13bits, &charClass->collisionRadius, 4);
                const std::int32_t wallHit = ::manager::charrootdyn_detectCharClimbableWall(
                    0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, fr + 688, fr + 560, 1, fr + 848, charPos,
                    &charClass->collisionFinderCount);
                bool hangable = true;  // 40184084
                if (wallHit == 0) {
                    hangable = false;  // 40184088..401840EC
                    if ((::gamecore::nico_GetGeometryPointerAttr(fr + 560) & 4) != 0) {
                        hangable = true;
                    } else if ((::gamecore::nico_GetGeometryPointerAttr(fr + 560) & 1) != 0 &&
                               (::gamecore::nico_GetGeometryPointerAttr(fr + 560) & 2) == 0) {
                        hangable = true;
                    }
                }
                if (!hangable)
                    continue;                         // 401840F0
                std::memcpy(fr + 160, fr + 560, 80);  // 401840FC..40184140
                best = distSq;                        // 4018413C
                {                                     // 40184148..40184154
                    const vec4f h2 = load(fr + 624);
                    const vec4f b2 = load(fr + 640);
                    const vec4f dd = {h2.x - b2.x, h2.y - b2.y, h2.z - b2.z, h2.w - b2.w};
                    store(fr + 240, dd);
                }
            }
        }
        // 40184168..40184174  c.olt.s f0(0.0),f21 / bc1fl -> v0 = 0, epilogue
        if (!(0.0f < best)) {
            return 0;
        }
    }

    // ==== 4018417C : normalise the winning direction =============================
    {
        vec4f v5 = load(fr + 240);  // 4018417C
        // vmul.xyz vf7,vf5,vf5 ; vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z against vf0
        //   (vf0 = (0,0,0,1)) accumulate x²+y²+z² into vf7.w.
        const float lenSq = v5.x * v5.x + v5.y * v5.y + v5.z * v5.z;
        const float q = vrsqrt(1.0f, lenSq);  // vrsqrt Q,vf0w,vf7w
        v5.x *= q;
        v5.y *= q;
        v5.z *= q;  // vmulq.xyz — w kept
        store(fr + 240, v5);
    }

    {
        // 401841A8..401841B4  conjugate: vsubbc.x.w vf5,vf0,vf0 -> vf5.x = 0-1 = -1,
        //   then vmulbc.xyz.x vf11,vf11,vf5 negates ONLY xyz — w is outside the mask.
        vec4f vf11 = load(charClass->rootQuaternion);
        const float negOne = 0.0f - 1.0f;
        vf11.x *= negOne;
        vf11.y *= negOne;
        vf11.z *= negOne;
        store(fr + 880, vf11);

        const vec4f vf8 = load(fr + 240);  // 401841C0
        const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
        vf11 = load(fr + 880);  // 401841C8
        // 401841CC..401841D4  vmr32.w vf14/15/16,vf0 -> .w = vf0.x = 0 (mask .w only).
        //   vf10/vf13/vf17 are written xyz-only and their w lanes are never read.
        vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f vf10 = {0.0f, 0.0f, 0.0f, 0.0f};
        vec4f vf13 = {0.0f, 0.0f, 0.0f, 0.0f};

        // 401841D8/DC  vopmula.xyz ACC,vf11,vf12 ; vmadd.xyz vf11,vf0,vf0
        //   -> vf11.xyz = ACC.xyz = (q.y, q.z, q.x); vf11.w keeps q.w (outside the mask).
        vec4f acc = vopmula(vf11, vf12);
        vf11.x = acc.x;
        vf11.y = acc.y;
        vf11.z = acc.z;
        vf10.x = acc.x + vf11.x * vf12.x;
        vf10.y = acc.y + vf11.y * vf12.y;
        vf10.z = acc.z + vf11.z * vf12.z;
        vf13.x = vf11.x * vf10.x;
        vf13.y = vf11.y * vf10.y;
        vf13.z = vf11.z * vf10.z;
        // 401841E8..401841F0  ACC = (2zx, 2xy, 2yz); vf15 = ACC + vf10*w, vf16 = ACC - vf10*w
        acc = vopmula(vf11, vf10);
        vf15.x = acc.x + vf10.x * vf11.w;
        vf15.y = acc.y + vf10.y * vf11.w;
        vf15.z = acc.z + vf10.z * vf11.w;
        vf16.x = acc.x - vf10.x * vf11.w;
        vf16.y = acc.y - vf10.y * vf11.w;
        vf16.z = acc.z - vf10.z * vf11.w;
        // 401841F4/F8  vf17.xyz = (2z²+2y², 2x²+2z², 2y²+2x²)
        acc = vopmula(vf13, vf12);
        vf17.x = acc.x + vf13.x * vf12.x;
        vf17.y = acc.y + vf13.y * vf12.y;
        vf17.z = acc.z + vf13.z * vf12.z;
        // 401841FC/40184200  vf15 rotated one lane left (vopmula against (1,1,1))
        acc = vopmula(vf15, vf12);
        vf15.x = acc.x;
        vf15.y = acc.y;
        vf15.z = acc.z;
        vf14.x = vf12.x - vf17.x;
        vf14.y = vf12.y - vf17.y;
        vf14.z = vf12.z - vf17.z;
        // 40184208..40184220  the seven masked vmoves that shuffle the nine terms into
        //   rows: vf14 = row0, vf15 = row1, vf16 = row2 of the rotation matrix.
        vf17.y = vf14.y;
        vf17.z = vf14.z;
        vf14.y = vf16.y;
        vf16.y = vf15.y;
        vf15.y = vf17.y;
        vf14.z = vf15.z;
        vf15.z = vf16.z;
        vf16.z = vf17.z;
        // 40184224..40184234  vmulabc.xyzw.x / vmaddabc.xyzw.y / vmaddabc.xyzw.z /
        //   vmaddbc.xyzw.w with vf0 = (0,0,0,1) as the fourth row.
        vec4f lc;
        lc.x = vf14.x * vf8.x + vf15.x * vf8.y + vf16.x * vf8.z + 0.0f * vf8.w;
        lc.y = vf14.y * vf8.x + vf15.y * vf8.y + vf16.y * vf8.z + 0.0f * vf8.w;
        lc.z = vf14.z * vf8.x + vf15.z * vf8.y + vf16.z * vf8.z + 0.0f * vf8.w;
        lc.w = vf14.w * vf8.x + vf15.w * vf8.y + vf16.w * vf8.z + 1.0f * vf8.w;
        store(fr + 864, lc);
    }

    // ==== 40184238..40184304 : publish the results and pick the hang direction =====
    store(outHangDir, load(fr + 240));  // 4018423C/54
    store(outHangPos, load(charPos));   // 4018425C/68
    // 40184260/6C  outHangPos.y takes the winning hit point's y (record copy at sp+224).
    *reinterpret_cast<float*>(outHangPos + 4) = *reinterpret_cast<float*>(fr + 228);

    const float localX = *reinterpret_cast<float*>(fr + 864);
    const float localY = *reinterpret_cast<float*>(fr + 868);
    const float localZ = *reinterpret_cast<float*>(fr + 872);
    // 40184248/4C  lui 0x3F34 / ori 0xFDF3 -> 0x3F34FDF3 = 0.707f, the octant threshold
    //   (0x40184288/8C build 0xBF34FDF3 = -0.707f for the negative arms).
    const float kOct = 0.707f;

    // 40184274  the LEFT def is loaded in the ALWAYS-executed delay slot of the first
    // bc1f and survives every "not taken" arm, so it is the fallback when no axis clears
    // the threshold.  (Only the POSITIVE x arm is tested, hence left is the x default.)
    std::uint32_t def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerLeftDirectionHang"));
    if (kOct < localY) {                                                               // 40184258/70
        def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerUpDirectionHang"));     // 40184278/80
    } else if (localY < -kOct) {                                                       // 40184294/98
        def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerDownDirectionHang"));   // 401842A0/A8
    } else if (kOct < localZ) {                                                        // 401842B0/B4
        def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerFrontDirectionHang"));  // 401842BC/C4
    } else if (localZ < -kOct) {                                                       // 401842C8/CC
        def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerBackDirectionHang"));   // 401842D4/DC
    } else if (kOct < localX) {                                                        // 401842E0/E4
        def = X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerRightDirectionHang"));  // 401842EC/F0
    }
    // 401842F4/F8  a1 = def[1] ; jal CharaCtrlSetScriptCtrlStatus(a0 = the player object)
    ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(charaObj),
                                            ::kernel::ps2mem::ps2ptr<std::uint32_t>(def)[1]);
    return 1;  // 40184300/04
}

// Exact port of player_updateAttrStatusAndFindHangPosWithFallDown (RETAIL GAMECORE 0x4018FDE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401847C0 -- the hang search fills a wall (+0x70) and a grip (+0xB0) geometry pointer and +0x60 is a bit set (1 edge grip, 2 hand grip)
// UPGRADED: mods -- player_updateAttrStatusAndFindHangPosWithFallDown is hookable
// RETAIL-LAYOUT: character class offsets
// RETAIL-LAYOUT: character work offsets
inline void player_updateAttrStatusAndFindHangPosWithFallDown(std::uintptr_t charaObj, uint8_t* hangWork,
                                                              int ridingFlag) {
    AOM_MOD_HOOK(player_updateAttrStatusAndFindHangPosWithFallDown, charaObj, hangWork, ridingFlag);
    // Runtime-linked DATA imports resolve by NAME: each X::rd32(X::resolveImport(n)) is the word the
    // patched lui/lw reads.
    namespace X = ::kernel::xff_import;

    // Forward declarations for local functions
    int64_t checkTwoBoneCollisionRay(uint32_t* charaObj, ::manager::GeometryPointer* outWall,
                                     ::manager::GeometryPointer* outGrip, int64_t bits, uint64_t obj);

    // Clear result flag at output+0x60
    reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags = 0;

    // Each reset is `lw v0,0(&sym)` then `lw a1,4(v0)`: v0 reads 0 while the import is unlinked and
    // the PS2 then reads page 0, which ps2ptr routes to the zero shadow.
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerEdgeGripSub")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerHandGripSub")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerUpDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerDownDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerRightDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerLeftDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerFrontDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
                                              ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(
                                                  X::resolveImport("ScriptCtrlDef_SCRPlayerBackDirectionHang")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerRHandSlipEdge")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerLHandSlipEdge")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerRDirectSlip")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerLDirectSlip")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerFDirectSlip")))[1]);
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerBDirectSlip")))[1]);

    // Get character class
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));

    // Check motion root and conditionally set script status
    std::uint32_t motRoot = static_cast<std::uint32_t>(charClass->motRootDyn);
    std::uint32_t edgeGripStatus = ::manager::MotRootDyn_EDGEXZ;

    if (motRoot == edgeGripStatus) {
        if (static_cast<std::uint8_t>(charClass->climbableWallA) == 0) {
            std::uint32_t* rec = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
                X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerRHandSlipEdge")));
            ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(charaObj), rec[1]);
        }
        if (static_cast<std::uint8_t>(charClass->climbableWallB) == 0) {
            std::uint32_t* rec = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
                X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerLHandSlipEdge")));
            ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(charaObj), rec[1]);
        }
    }

    // The DldSysUndefSymbol sentinel's VALUE: 0x401849B4 `lw v1,12180(v0)` with v0=0x40030000
    // loads THROUGH 0x40032F94, it does not compare against that address.
    const int NULL_MARKER = ::gamecore::DldSysUndefSymbol;

    uint8_t* animClass = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)))));
    ::manager::GeometryPointer* const wallGeo =
        &reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->wallGeometry;  // a0 of the hang-ray calls
    ::manager::GeometryPointer* const gripGeo =
        &reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripGeometry;  // a1
    int firstChild = *reinterpret_cast<int*>(animClass);                        // 40184974 lw v0,0(v0)

    // t1: the `bnel t1,zero,40184AB8` at 0x40184A74 makes the second loop the fallback for
    // BOTH "no first child" and "the packed reference resolved to 0".
    bool tookBasisPath = false;

    if (firstChild != 0) {  // 40184978
        int* nodeRef = reinterpret_cast<int*>(
            &::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(firstChild))
                 ->hangRayList);                                                     // 40184980 t0
        const std::uint32_t packed = *reinterpret_cast<std::uint32_t*>(nodeRef);     // 40184988 a3
        const std::uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 4018498C/90

        int base = 0;                                                                            // 401849A8 a0 = 0
        if (offset != 0) {                                                                       // 40184994
            base = *reinterpret_cast<int*>(reinterpret_cast<std::uintptr_t>(nodeRef) - offset);  // 40184998/A0
        }
        int rayArray = 0;                        // 401849E0 a2 = 0
        if (base != 0 && base != NULL_MARKER) {  // 401849AC / 401849B8
            rayArray =
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))
                                     ->dataAdrs) +  // 401849C8
                static_cast<int>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                 ::kernel::ps2mem::kBackRefIndexMask) *  // 401849BC/C4
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))
                                         ->type->recordSize);  // 401849C0/CC, 401849D0/D8
        }

        if (rayArray != 0) {  // 401849E4
            // The same offset from the same a3; only the field taken differs (+0xC, not +0x10).
            const std::uint32_t offset2 = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 401849EC/F0
            int base2 = 0;                                                                // 40184A08 a3 = 0
            if (offset2 != 0) {                                                           // 401849F4
                base2 = *reinterpret_cast<int*>(reinterpret_cast<std::uintptr_t>(nodeRef) - offset2);  // 401849F8/A00
            }
            int rayCount = 0;                          // 40184A28 / 40184A1C
            if (base2 != 0 && base2 != NULL_MARKER) {  // 40184A0C / 40184A18
                rayCount =
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base2))
                                         ->count);  // 40184A24
            }

            reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags =
                static_cast<std::uint32_t>(::testCollisionRaysWithBasis(
                    wallGeo, gripGeo, reinterpret_cast<uint8_t*>(charaObj),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(rayArray)), rayCount));

            // The chained bits of this loop are dropped: +0x60 keeps the ray result.
            std::int64_t chain = 0;
            for (int i = 0; i < 4; i++)
                chain = checkTwoBoneCollisionRay(&::gamecore::gPlayerHangPointTable[i * 6], nullptr, nullptr, chain,
                                                 charaObj);
            tookBasisPath = true;
        }
    }

    if (!tookBasisPath) {
        std::int64_t chain = 0;
        for (int i = 0; i < 4; i++)
            chain =
                checkTwoBoneCollisionRay(&::gamecore::gPlayerHangPointTable[i * 6], wallGeo, gripGeo, chain, charaObj);
        reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags = static_cast<std::uint32_t>(chain);
    }

    if ((reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags & 1) != 0) {
        std::uint32_t* rec =
            ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerEdgeGripSub")));
        ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(charaObj), rec[1]);
    }
    if ((reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags & 2) != 0) {
        std::uint32_t* rec =
            ::kernel::ps2mem::ps2ptr<std::uint32_t>(X::rd32(X::resolveImport("ScriptCtrlDef_SCRPlayerHandGripSub")));
        ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(charaObj), rec[1]);
    }
    if (reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripFlags == 0 && ridingFlag == 0) {
        // Fall-down check path
        ::manager::CharacterClass* charClass2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
        std::uint32_t controlMode = charClass2->controlMode;

        std::uintptr_t fallCheckResult = 0;
        if (controlMode == X::rd32(X::resolveImport("ControlMode_PLAYER_FALL")) ||
            controlMode == X::rd32(X::resolveImport("ControlMode_PLAYER_JUMP")) ||
            controlMode == X::rd32(X::resolveImport("ControlMode_PLAYER_RUN_FALL")) ||
            controlMode == X::rd32(X::resolveImport("ControlMode_PLAYER_TUMBLE_FALL")) ||
            controlMode == X::rd32(X::resolveImport("ControlMode_PLAYER_HANG_AFTER_FALL"))) {
            alignas(16) uint8_t stackA[16] = {0};
            alignas(16) uint8_t stackB[16] = {0};

            fallCheckResult =
                static_cast<std::uintptr_t>(findHangableWallByRaySweep(stackA, stackB, charaObj, charClass2, hangWork));

            if (fallCheckResult != 0) {
                ::checkCollisionWithHeightThreshold(reinterpret_cast<uint8_t*>(charaObj), hangWork, stackA, stackB);
            }
        }
    }

    // int32_t throughout: those are the manager spellings carrying the ported bodies, and the
    // sibling overloads visible here are link glue.
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)))));
    ::manager::LayoutClass* layoutClassPtr = layoutClass;
    std::uint32_t layoutFlag = static_cast<std::uint32_t>(layoutClassPtr->hasGeometryPointer);

    if (layoutFlag != 0) {
        std::uint32_t prevResult = reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLinked;
        if (prevResult != 0) {
            reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLinked = 0;
            ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLink)));
        }

        reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLinked = 1;
        ::manager::CopyGeometryPointer(&reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundGeometry,
                                       &layoutClassPtr->geometryPointer);

        const std::int32_t geomObj = ::manager::GetGeometryPointerObject(&layoutClass->geometryPointer);
        uint8_t* const layoutClass2 = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geomObj))));
        ::manager::AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                         &reinterpret_cast<::manager::LayoutClass*>(layoutClass2)->vColLinks)),
                                     static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
                                         reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->groundLink)));
    }
}
