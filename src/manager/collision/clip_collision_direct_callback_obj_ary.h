#pragma once

#include "../geometry/layout_class_struct.h"
#include <cstdint>
#include <cstring>

#include "clip_collision_direct_callback.h"  // ccd_* helpers (usings at manager scope),
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"
// BSP A/B/C, invmat, iosAbsVector/_CalcCollisionMultiDepSurfBoundary/EntryModifiedManager

namespace manager {

// Exact port of ClipCollisionDirectCallBackObjAry (RETAIL MANAGER 0x402B5328)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A87D8 -- BSP path gated by a segB0 cylinder test; U8U24 root via the visitors
inline int64_t ClipCollisionDirectCallBackObjAry(int32_t* out, float* pos, float* ray, int32_t* objAry,
                                                 int32_t objCount, ccd_FilterFn filterCb, ccd_ObjPreFn preCb,
                                                 ccd_LeafPreFn sweepCb, ccd_LeafRecFn recCb, void* userArg) {
    using namespace vu0;

    // ---- stack-frame quads/scalars (host mirror of the 592-byte PS2 frame) ----
    float dirBasis[16];         // sp+0x00 (invmat 2nd out; the preCb a1 arg)
    float M[16];                // sp+0x40
    float bestSeed[4];          // sp+0x80
    float bestRec[4];           // sp+0xA0
    float segXform[16];         // sp+0xB0 (M * quadRow-matrix, 4 columns)
    float segB0[4];             // sp+0xF0
    ccd_paramBlk leafParams{};  // sp+0x100 leaf-parameter role
    float blk100[4];            // sp+0x100 quad-scratch role (pv seed / dep corner)
    float blk110[4];            // sp+0x110 (pv recB / dep corner in M space)
    float blk120[4];            // sp+0x120 (dep seed)
    // sp+0x130..0x180 lives in the ps2mem arena: sp+0x130 (0x8D7C) and sp+0x160 (0x90F8) are
    // handed to recCb, whose consumers take the record as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x50, 0x40);
    int32_t* const recDB =
        reinterpret_cast<int32_t*>(s_recFrame + 0x00);  // sp+0x130 (BSP clipA seed / pv record / dep low rec)
    float* const absScratch =
        reinterpret_cast<float*>(s_recFrame + 0x10);  // sp+0x140 (iosAbsVector out / dep boundary quad)
    float* const vcScratch = reinterpret_cast<float*>(s_recFrame + 0x20);  // sp+0x150 (clipB-clipA / dep vc2)
    float* const clipA = reinterpret_cast<float*>(s_recFrame + 0x30);  // sp+0x160 (s2; also the dep-twin record quad)
    float* const clipB = reinterpret_cast<float*>(s_recFrame + 0x40);  // sp+0x170 (s1)
    std::memset(blk100, 0, sizeof(blk100));
    std::memset(blk110, 0, sizeof(blk110));
    std::memset(blk120, 0, sizeof(blk120));
    std::memset(recDB, 0, 0x10);

    const uint8_t* M8 = reinterpret_cast<const uint8_t*>(M);

    // ---- 0x87E0/0x8800 + jal @0x883C : f20 = invmat(M=sp+0x40, dirBasis=sp+0, pos, ray) ----
    float rayDepth = ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirBasis, pos, ray);

    bool found = false;  // sp+0x198 (sw zero @0x8854)
    // 0x884C c.olt.s f20,0 ; 0x8850 bc1t -> 0x8868 -> tail v0=0.
    if (rayDepth < 0.0f)
        return 0;

    store(bestSeed, load(reinterpret_cast<const uint8_t*>(ray)));  // 0x8858 lq(s0) ; 0x8860 sq 128

    // ---- object-array loop: entry 0x885C -> test 0x9214 ; body 0x8870 ; advance 0x920C ----
    int32_t idx = 0;           // host mirror of (cursor-a3)/4
    int32_t count = objCount;  // sp+0x194
    // 0x9208..0x9210 : cursor += 4
    for (;; idx += 1) {
        count -= 1;  // 0x9218 addiu v0,v0,-1
        if (count == -1)
            break;  // 0x9220/0x9228 bne v1,-1
        {
            // ---- 0x8870..0x8884 : per-object FILTER callback (t1) ----
            // v0 = *(sp+0x184) loaded in the loop-test delay slot @0x922C.
            if (filterCb != nullptr) {
                int32_t obj0 = objAry[idx];  // 0x8880 lw a0,0(cursor)
                if (filterCb(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj0)), userArg) ==
                    0)         // 0x887C jalr ; a1=*(sp+0x258) @0x8878
                    continue;  // 0x8884 beq -> 0x920C
            }
            {
                int32_t obj = objAry[idx];  // 0x8894 lw a0,0(cursor) (reload)
                ::manager::LayoutClass* curLC = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4026F1A0 @0x8898
                //   (delay sw a0,468 : sp+0x1D4 = obj)
                const ::manager::LayoutClass* lcp = curLC;  // sp+0x19C (sw v0,412 @0x88A0)

                // 0x88A4 lb : if *(int8*)(curLC+0x1B8)==0 -> advance (0x91F0 v1=0 -> 0x9208).
                if (lcp->collisionEnable != 0) {
                    // 0x88B0 lb : if *(int8*)(curLC+0x1BB)==0 -> advance (beql 0x91F4, v1=0).
                    if (static_cast<int8_t>(lcp->collisionActive) != 0) {
                        {
                            // 0x88BC/0x88C4 : s8 = *(*(curLC+0x184)+0x20) ; 0x88D8 (bc1t delay, always):
                            // f21(margin) = *(float*)(curLC+0x90)
                            int32_t collHdr = static_cast<const int32_t>(lcp->collisionData.addr);
                            ::manager::CollisionDbHeader* dbHdr =
                                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                                    static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                             static_cast<uint32_t>(collHdr))
                                                             ->header20.addr)));  // sp+0x1A0
                            const ::manager::CollisionDbHeader* hdr = dbHdr;
                            float objScale = lcp->scale[0];

                            // 0x88CC/0x88D0 : f2 = *(float*)(s8+0x2C) ; if f2 != 0 broad-phase gate.
                            float boundR = hdr->boundRadius;
                            if (boundR != 0.0f) {
                                float boundReach = boundR * objScale;                            // 0x88DC
                                int32_t posQuad = static_cast<const int32_t>(lcp->posPtr.addr);  // 0x88E0
                                float cc[4];                                                     // sp+0x90 (s0 @0x8890)
                                store(cc,
                                      ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                           ::vu0::load(M8 + 48),
                                                           load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                               static_cast<uint32_t>(posQuad)))));  // 0x88E8..0x890C
                                if (!(cc[0] * cc[0] + cc[1] * cc[1] < boundReach * boundReach && -boundReach < cc[2] &&
                                      cc[2] < rayDepth + boundReach))
                                    continue;  // 0x8910..0x8958 -> 0x91F4
                            }

                            // ---- 0x8960..0x89B8 : descTab + per-object context ----
                            int32_t descTab = static_cast<const int32_t>(lcp->collisionWork);
                            bool anyHit = false;  // sp+0x1BC (sw zero @0x896C)
                            int32_t triBase = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutCollisionWork>(
                                                  static_cast<uint32_t>(descTab))
                                                  ->groups;    // sp+0x1A4
                            int32_t surfTab = descTab + 0x28;  // sp+0x1A8
                            const ::manager::CollisionDbGroup* curGroup = hdr->groups.get();
                            int32_t triRow = static_cast<const int32_t>(lcp->nodeMatrices2.addr);   // sp+0x1AC
                            int32_t quadRow = static_cast<const int32_t>(lcp->nodeMatrices4.addr);  // sp+0x1B0
                            int32_t depRow = static_cast<const int32_t>(lcp->nodeMatrices10.addr);  // sp+0x1B4
                            store(bestRec, load(bestSeed));  // 0x8970 lq 128 ; 0x89B0 sq 160

                            // ============ outer surface-group loop (0x89C8..0x91CC) ============
                            // count *(s8+4) is RELOADED every pass (0x89B8 first, 0x9188/0x9194 advance).
                            for (int32_t surfI = 0; surfI < hdr->groupCount;) {  // sp+0x1B8
                                bool objHit = false;                             // sp+0x1C0 (binary zeroes it @0x89D4
                                                                                 // on the geometry path only; the skip
                                // path never reads it — hoist is inert)

                                // 0x89C8/0x89CC : if *(s4+4)==0 -> SKIP THIS GROUP entirely (-> 0x9198 advance).
                                if (curGroup->vertices.addr != 0) {
                                    // 0x8A50/0x8A54 : if *(s4+0x10)==0 -> dep tail (0x8DD8). No per-vertex on
                                    // this edge — per-vertex is reached ONLY via bspDesc==0 below.
                                    if (curGroup->surfaceCount != 0) {
                                        float groupReach = curGroup->boundRadius * objScale;
                                        // segB0(sp+0xF0) = quadRowMat * lq(s4+0x20) — the quad EMBEDDED at
                                        // s4+0x20 (0x8A60 addiu v0,s4,32 ; 0x8A6C lqc2 vf8,0(v0)), matrix =
                                        // *(sp+0x1B0) (0x8A64).
                                        store(segB0,
                                              ::vu0::mat4_mul_vec4(::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                       static_cast<uint32_t>(quadRow))),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               16),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               32),
                                                                   ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                   static_cast<uint32_t>(quadRow)) +
                                                                               48),
                                                                   load(curGroup->boundCenter)));  // 0x8A70..0x8A90

                                        // ---- 0x8A94..0x8AA8 : BSP-path PRE-FILTER callback (t2) ----
                                        // a0=segB0, a1=sp+0 (dirBasis) @0x8AA0, a2=M @0x8AA8, a3=userArg @0x8A9C,
                                        // $f12 = the object radius from 0x8A68.
                                        // 0x402B556C..55E8: M * segB0 must fall in the segment cylinder, else the dep tail.
                                        bool inReach;
                                        {
                                            float vc0[4];
                                            store(vc0,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(reinterpret_cast<const uint8_t*>(segB0))));
                                            inReach = vc0[0] * vc0[0] + vc0[1] * vc0[1] < groupReach * groupReach &&
                                                      -groupReach < vc0[2] && vc0[2] < rayDepth + groupReach;
                                        }
                                        if (inReach &&
                                            (preCb == nullptr || preCb(segB0, dirBasis, M, userArg, groupReach) != 0)) {
                                            // 0x8AB4/0x8AB8 : bspDesc = *(s8+0x1C); ==0 -> per-vertex (beql 0x8C60,
                                            // delay lw a0,468 = obj).
                                            int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);
                                            if (bspDesc == 0) {  // 0x8C60
                                                {
                                                    bool s6flag = false;  // s3 (0x8C60)
                                                    ::manager::LayoutClass* s6lc = ::manager::GetLayoutClass(
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            obj)));  // @0x8C64 (a0 = beql delay 0x8AC0)
                                                    std::memcpy(blk100, bestRec, 16);  // 0x8C70 lq 160 ; 0x8C74 sq 256
                                                    // vCount *(s4+0x10) RELOADED per pass (0x8C78 first, 0x8DBC advance).
                                                    for (int32_t v = 0; v < curGroup->surfaceCount; ++v) {
                                                        // surfB = getLayoutClassCollisionIndepSurfBoundary(s6lc, surfI, v) @0x8C94
                                                        uint8_t* surfB = reinterpret_cast<uint8_t*>(
                                                            ::manager::getLayoutClassCollisionIndepSurfBoundary(
                                                                s6lc, static_cast<uint32_t>(surfI),
                                                                static_cast<uint32_t>(v)));
                                                        float* recB = blk110;          // s2 = sp+0x110 (0x8C84)
                                                        std::memcpy(recB, surfB, 16);  // 0x8CA4 lq ; 0x8CA8 sq 272
                                                        recB[3] = 1.0f;  // 0x8C9C..0x8CAC swc1 f0(=1.0),284
                                                        float radius = reinterpret_cast<const ::vu0::vec4f*>(surfB)
                                                                           ->w;  // 0x8CB0 lwc1 f3,12(v0)
                                                        float vc[4];             // s1 = sp+0x120 (0x8C88)
                                                        store(vc, ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                      ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                      load(reinterpret_cast<const uint8_t*>(
                                                                          recB))));  // 0x8CB4..0x8CDC
                                                        if (!(vc[0] * vc[0] + vc[1] * vc[1] < radius * radius &&
                                                              -radius < vc[2] && vc[2] < rayDepth + radius))
                                                            continue;  // 0x8CE0..0x8D28 -> 0x8DBC

                                                        // ---- 0x8D2C..0x8D40 : sweep PRE-FILTER callback (t3) ----
                                                        // a0=recB(sp+0x110) @0x8D38, a1=M @0x8D40, a2=userArg @0x8D34.
                                                        if (sweepCb != nullptr) {
                                                            if (sweepCb(recB, M, userArg) == 0)  // 0x8D3C jalr
                                                                continue;  // 0x8D44 beql -> 0x8DC0
                                                        }
                                                        // packed = (surfI<<24) | v | 0x80000000  (0x8D50..0x8D60)
                                                        recDB[1] =
                                                            (surfI << ::manager::kCollisionSurfGroupShift) | v |
                                                            static_cast<int32_t>(
                                                                ::manager::kCollisionSurfInGroup);  // sw v0,308 @0x8D68
                                                        recDB[0] = obj;  // sw v1(*sp+0x1D4),304 @0x8D70
                                                        // ---- 0x8D58..0x8D7C : RECORD callback (*(sp+0x250)) ----
                                                        if (recCb != nullptr) {
                                                            if (recCb(recDB, userArg) ==
                                                                0)         // 0x8D7C jalr ; a1=*(sp+0x258)
                                                                continue;  // 0x8D84 beql -> 0x8DC0
                                                        }
                                                        // ClipCollisionDB(out, pos, seed(sp+0x100), recDB(sp+0x130)) @0x8D98
                                                        int64_t db = ::manager::ClipCollisionDB(
                                                            reinterpret_cast<std::uint8_t*>(out), pos, blk100,
                                                            const_cast<std::int32_t*>(recDB));
                                                        if (db != 0) {
                                                            out[0] = recDB[0];  // CopyCollisionDBData, inlined
                                                            out[1] = recDB[1];
                                                            s6flag = true;  // 0x8DB4
                                                            std::memcpy(
                                                                blk100,
                                                                reinterpret_cast<const uint8_t*>(
                                                                    reinterpret_cast<const ::manager::CollisionPoint*>(
                                                                        out)
                                                                        ->hitPoint),
                                                                16);  // 0x8DB0 lq 64(s5) ; 0x8DB8 sq 256
                                                        }
                                                    }
                                                    objHit = s6flag;  // 0x8DD0 sltu ; 0x8DD4 sw 448
                                                }
                                            } else {
                                                // ---- 0x8AC4 : s3 = GetLayoutClass(obj) ; build paramBlk (sp+0x100) ----
                                                ::manager::LayoutClass* const bspLayout = ::manager::GetLayoutClass(
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                                                uint8_t* bspLayoutBytes = reinterpret_cast<uint8_t*>(bspLayout);
                                                const uint8_t* bspTree =
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bspDesc));
                                                leafParams = ccd_paramBlk{};
                                                leafParams.recHdrWord = obj;            // sw a0,256 @0x8AE4
                                                leafParams.layoutCol = bspLayoutBytes;  // sw s3,260 @0x8B04
                                                leafParams.depth = rayDepth;            // swc1 f20,264 @0x8B08
                                                leafParams.M1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(triRow));
                                                leafParams.M2 = M8;
                                                leafParams.scale = objScale;
                                                leafParams.config = 0;
                                                leafParams.preCb = sweepCb;
                                                leafParams.recCb = recCb;
                                                leafParams.cbArg = userArg;
                                                const uint8_t* mDep = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(depRow));  // 0x8B18 (*(sp+0x1B4))
                                                store(clipA, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(pos))));
                                                store(clipB, ::vu0::mat4_mul_vec4(
                                                                 ::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                                 ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                                 load(reinterpret_cast<const uint8_t*>(bestRec))));
                                                std::memcpy(recDB, clipA, 16);  // 0x8B7C lq 352 ; 0x8B80 sq 304
                                                // 0x8B88..0x8BA0 : vcScratch = clipB - clipA ; iosAbsVector(abs, vc).
                                                store(vcScratch, vsub(load(clipB), load(clipA)));
                                                ::kernel::iosAbsVector(absScratch,
                                                                       vcScratch);  // jal 0x000118A8 @0x8BA0

                                                // ---- 0x8BA8 : BSP dispatch selector ----
                                                int32_t bspRet;
                                                if (reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                        ->wideNodes != 0) {
                                                    // BSP A (0x402A5478): node = *(s0+8) + *(s0+0xC)*16 (0x8BB4..0x8BC8).
                                                    uint8_t* node =
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                ->nodes +
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                    ->rootNode *
                                                                16));
                                                    bspRet = clipCollDirectTraverseBspI32(
                                                        out, clipA, clipB,
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc)),
                                                        node,
                                                        reinterpret_cast<uint8_t*>(&leafParams));  // @0x8BD0
                                                } else {
                                                    // 0x8BE0..0x8BF0 : triCnt = **(*(s3+0x184)+0x20) ; <3 -> B else C.
                                                    ::manager::CollisionDbHeader* s3hdr = ::kernel::ps2mem::ps2ptr<
                                                        ::manager::CollisionDbHeader>(
                                                        static_cast<std::uint32_t>(static_cast<int32_t>(
                                                            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                                static_cast<uint32_t>(static_cast<const int32_t>(
                                                                    bspLayout->collisionData.addr)))
                                                                ->header20.addr)));
                                                    int32_t triCnt = s3hdr->version;
                                                    uint8_t* node =
                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                ->nodes +
                                                            reinterpret_cast<const ::manager::CollisionDbTree*>(bspTree)
                                                                    ->rootNode *
                                                                8));
                                                    if (triCnt < 3)
                                                        bspRet = clipCollDirectTraverseBspU16(
                                                            out, clipA, clipB,
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(bspDesc)),
                                                            node,
                                                            reinterpret_cast<uint8_t*>(&leafParams));  // B @0x8C44
                                                    else {
                                                        // C: the 0x402B8E28 dispatch, inlined (0x402B5750..582C).
                                                        uint8_t* const dsc = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(bspDesc));
                                                        uint8_t* const pb = reinterpret_cast<uint8_t*>(&leafParams);
                                                        const int32_t ax = static_cast<int32_t>(
                                                            reinterpret_cast<const ::manager::CollisionDbPackedNode*>(
                                                                node)
                                                                ->packed &
                                                            3u);
                                                        if (clipB[ax] <= clipA[ax]) {
                                                            bspRet = clipCollDirectVisitHiBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                            if (bspRet == 0)
                                                                bspRet = clipCollDirectVisitLoBspU8U24(
                                                                    out, clipA, clipB, dsc, node, pb);
                                                        } else {
                                                            bspRet = clipCollDirectVisitLoBspU8U24(out, clipA, clipB,
                                                                                                   dsc, node, pb);
                                                            if (bspRet == 0)
                                                                bspRet = clipCollDirectVisitHiBspU8U24(
                                                                    out, clipA, clipB, dsc, node, pb);
                                                        }
                                                    }
                                                }
                                                if (bspRet != 0)
                                                    objHit = true;  // 0x8C4C/0x8C58
                                            }
                                        }
                                    }

                                    {
                                        // 0x8DD8/0x8DDC : if *(s4+0x50)==0 -> objHit check (0x9168).
                                        if (curGroup->multiDepSurfaceCount != 0) {
                                            // broad-phase, TWO transforms (0x8DE4..0x8E48):
                                            //   blk100(sp+0x100) = quadRowMat * lq(s4+0x60)   (corner quad)
                                            //   blk110(sp+0x110) = M * blk100                 (cyl space)
                                            float depReach = curGroup->multiDepBoundRadius * objScale;  // 0x8DE4/0x8DF0
                                            store(blk100,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                           static_cast<uint32_t>(quadRow))),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   16),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   32),
                                                                       ::vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                       static_cast<uint32_t>(quadRow)) +
                                                                                   48),
                                                                       load(curGroup->multiDepBoundCenter)));
                                            store(blk110,
                                                  ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                       ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                       load(reinterpret_cast<const uint8_t*>(blk100))));
                                            if ((blk110[0] * blk110[0] + blk110[1] * blk110[1] < depReach * depReach &&
                                                 -depReach < blk110[2] &&
                                                 blk110[2] < rayDepth + depReach)) {  // 0x8E4C..0x8E94
                                                bool depPre = true;
                                                if (preCb != nullptr) {
                                                    if (preCb(blk100, dirBasis, M, userArg, depReach) ==
                                                        0)               // 0x8EAC jalr
                                                        depPre = false;  // 0x8EB4 beq -> 0x916C (objHit
                                                                         // reloaded in the delay @0x8EB8)
                                                }
                                                if (depPre) {
                                                    // segXform = M * quadRow (4 columns, 0x402B5ACC..5B44), only on this path.
                                                    {
                                                        const uint8_t* qr = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(quadRow));
                                                        for (int c = 0; c < 4; ++c)
                                                            store(segXform + 4 * c,
                                                                  ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                      ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                      load(qr + 16 * c)));
                                                    }
                                                    // ---- setup (0x8EBC..0x8F10) ----
                                                    const int32_t depCount2 =
                                                        curGroup->multiDepSurfaceCount;  // sp+0x1D0 @0x8EC8
                                                    int32_t quadRow2 = static_cast<const int32_t>(
                                                        lcp->nodeMatrices4.addr);     // sp+0x1D8 @0x8EE0
                                                    int32_t s3surf = surfTab + 0x48;  // s3 @0x8ED8
                                                    int32_t s2cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSpheres.addr);  // s2 @0x8EE8
                                                    bool depHit = false;                         // sp+0x1C4 @0x8EEC
                                                    int32_t depHdrA = static_cast<const int32_t>(
                                                        hdr->groups.addr);  // sp+0x1C8 @0x8EF4
                                                    int32_t s6cursor = static_cast<int32_t>(
                                                        curGroup->multiDepSurfaceSlots.addr);  // s6 @0x8EF8
                                                    int32_t s8_14 = static_cast<const int32_t>(
                                                        hdr->vertexGroupLists.addr);    // sp+0x1CC @0x8F04
                                                    std::memcpy(blk120, bestRec, 16);   // 0x8EF0 lq 160 ; 0x8F08 sq 288
                                                    for (int32_t d = 0; d < depCount2;  // 0x8F0C blez ; 0x914C bne
                                                         ++d, s2cursor += 0x10,
                                                                 s6cursor += 4) {  // 0x9140/0x9144/0x9150
                                                        int32_t s0idx = *reinterpret_cast<const int32_t*>(
                                                            ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                static_cast<uint32_t>(s6cursor)));  // 0x8F20
                                                        int32_t markBase =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->modifiedFlags;  // 0x8F24
                                                        uint8_t mark =
                                                            *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                                                markBase + s0idx));  // 0x8F30/0x8F40 lbu
                                                        int32_t cornerA =
                                                            ::kernel::ps2mem::ps2ptr<const ::manager::ModifiedManager>(
                                                                static_cast<uint32_t>(s3surf))
                                                                ->elements +
                                                            (s0idx << 4);  // 0x8F34/0x8F3C/0x8F44 (s1)
                                                        int32_t corner3 =
                                                            static_cast<const int32_t>(hdr->cornerSurfaces.addr) +
                                                            (s0idx << 6);  // 0x8F38/0x8F2C/0x8F4C (t3)
                                                        if (mark == 0) {   // 0x8F48 bne -> 0x900C
                                                            // recLo(sp+0x130) = lq(s2) ; [3]=1.0 ; fd3 = *(s2+0xC)*f21.
                                                            float* recLo = reinterpret_cast<float*>(recDB);
                                                            std::memcpy(recLo,
                                                                        ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                            static_cast<uint32_t>(s2cursor)),
                                                                        16);  // 0x8F50/0x8F58
                                                            recLo[3] = 1.0f;  // 0x8F60 swc1 f22
                                                            float fd3 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                            static_cast<uint32_t>(s2cursor))
                                                                            ->w *
                                                                        objScale;  // 0x8F64/0x8F68
                                                            // absScratch(sp+0x140) = segXform * recLo (a0=*(sp+0x1DC) @0x8F54).
                                                            store(absScratch,
                                                                  ::vu0::mat4_mul_vec4(
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform)),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          16),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          32),
                                                                      ::vu0::load(
                                                                          reinterpret_cast<const uint8_t*>(segXform) +
                                                                          48),
                                                                      load(reinterpret_cast<const uint8_t*>(
                                                                          recLo))));  // 0x8F6C..0x8F90
                                                            if (!(absScratch[0] * absScratch[0] +
                                                                          absScratch[1] * absScratch[1] <
                                                                      fd3 * fd3 &&
                                                                  -fd3 < absScratch[2] &&
                                                                  absScratch[2] < rayDepth + fd3))  // 0x8F94..0x8FDC
                                                                continue;                           // -> 0x913C
                                                            // _CalcCollisionMultiDepSurfBoundary @0x8FF8 (args above).
                                                            ::manager::_CalcCollisionMultiDepSurfBoundary(
                                                                reinterpret_cast<float*>(
                                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                        static_cast<uint32_t>(cornerA))),
                                                                surfTab, triBase, quadRow2, depHdrA, s8_14, corner3);
                                                            ::manager::EntryModifiedManager(
                                                                ::kernel::ps2mem::ps2ptr<std::int32_t>(
                                                                    static_cast<std::uint32_t>(s3surf)),
                                                                s0idx);  // @0x9004 EntryModifiedManager
                                                        }
                                                        // ---- 0x900C join (both mark values): ----
                                                        //   sp+0x140 = (cornerA.xyz, 1.0) ; f2c = *(cornerA+0xC) ;
                                                        //   vcScratch(sp+0x150) = M * boundary quad.
                                                        vu0::vec4f bq = load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                            static_cast<uint32_t>(cornerA)));
                                                        bq.w = 1.0f;            // 0x900C/0x9018/0x901C
                                                        store(absScratch, bq);  // sq 320 @0x9018
                                                        float cornerR2 = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                             static_cast<uint32_t>(cornerA))
                                                                             ->w;  // 0x9020 lwc1 f2,12(s1)
                                                        store(vcScratch, ::vu0::mat4_mul_vec4(
                                                                             ::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                             ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                             bq));  // 0x9024..0x9048
                                                        // accept (0x904C..0x90B0), f2c NOT squared:
                                                        //   x^2+y^2 < f2c ; z<0 -> z^2 < f2c ;
                                                        //   z <= f20 -> ACCEPT else (z-f20)^2 < f2c.
                                                        bool acc = false;
                                                        if (vcScratch[0] * vcScratch[0] + vcScratch[1] * vcScratch[1] <
                                                            cornerR2) {
                                                            float fz = vcScratch[2];
                                                            bool passZneg = true;
                                                            if (!(0.0f <= fz))
                                                                passZneg = (fz * fz < cornerR2);  // 0x9074/0x9084
                                                            if (passZneg) {
                                                                if (fz <= rayDepth)
                                                                    acc = true;  // 0x9090/0x9094
                                                                else {
                                                                    float dd = fz - rayDepth;    // 0x909C
                                                                    acc = (dd * dd < cornerR2);  // 0x90A0/0x90A4
                                                                }
                                                            }
                                                        }
                                                        if (acc) {
                                                            // ---- 0x90B4..0x90C8 : dep-twin PRE-FILTER (t3) ----
                                                            // a0=cornerA, a1=0 @0x90C8, a2=userArg @0x90BC.
                                                            bool keep = true;
                                                            if (sweepCb != nullptr) {
                                                                if (sweepCb(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                                                static_cast<uint32_t>(cornerA)),
                                                                            0, userArg) == 0)  // 0x90C4 jalr
                                                                    keep = false;              // 0x90CC beq -> 0x9140
                                                            }
                                                            if (keep) {
                                                                // 0x90D4..0x90E8 : rec(sp+0x160): [0]=obj, [1]=(surfI<<24)|d.
                                                                int32_t* rec = reinterpret_cast<int32_t*>(clipA);
                                                                rec[0] = obj;  // sw a0,352 @0x90E4
                                                                rec[1] =
                                                                    (surfI << ::manager::kCollisionSurfGroupShift) |
                                                                    d;  // sw v0,356 @0x90E8
                                                                // ---- 0x90EC..0x90F8 : dep-twin RECORD cb (*(sp+0x250)) ----
                                                                if (recCb != nullptr) {
                                                                    if (recCb(rec, userArg) == 0)  // 0x90F8 jalr
                                                                        keep = false;  // 0x9100 beq -> 0x9140
                                                                }
                                                                if (keep) {
                                                                    // ClipCollisionDB(out, pos, seed(sp+0x120), rec) @0x9114.
                                                                    int64_t db = ::manager::ClipCollisionDB(
                                                                        reinterpret_cast<std::uint8_t*>(out), pos,
                                                                        blk120, const_cast<std::int32_t*>(rec));
                                                                    if (db != 0) {
                                                                        out[0] =
                                                                            rec[0];  // CopyCollisionDBData, inlined
                                                                        out[1] = rec[1];
                                                                        depHit = true;  // 0x9130/0x9134
                                                                        std::memcpy(
                                                                            blk120,
                                                                            reinterpret_cast<const uint8_t*>(
                                                                                reinterpret_cast<
                                                                                    const ::manager::CollisionPoint*>(
                                                                                    out)
                                                                                    ->hitPoint),
                                                                            16);  // 0x912C lq 64(s5) ; 0x9138 sq 288
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }  // s2/s6/d advance is the for-header (0x9140..0x9150)
                                                    // 0x9154..0x9164 : movn — if depHit -> objHit = 1.
                                                    if (depHit)
                                                        objHit = true;
                                                }
                                            }
                                        }
                                    }

                                    // 0x9168/0x916C : if objHit -> anyHit=1 ; bestRec = load(out+0x40).
                                    if (objHit) {
                                        anyHit = true;  // sw v1,444 @0x9178
                                        store(bestRec, load(reinterpret_cast<const uint8_t*>(out) +
                                                            0x40));  // 0x9174 lq 64(s5) ; 0x917C sq 160
                                    }
                                }
                                // 0x9198..0x91D0
                                ++curGroup;       // 0x919C
                                quadRow += 0x40;  // 0x91AC..0x91B4 (sp+0x1B0)
                                depRow += 0x40;   // 0x91B8..0x91C0 (sp+0x1B4)
                                triRow += 0x40;   // 0x91C4..0x91D0 (sp+0x1AC)
                                ++surfI;          // 0x91A0/0x91A4
                            }  // outer surface-group loop

                            // ---- per-object tail (0x91D4..0x9204) ----
                            // 0x91D8 : anyHit -> out+0x40 = bestRec ; v1=1 ; then 0x91F4 : v1 ->
                            // found=1 ; bestSeed = load(out+0x40).
                            if (anyHit) {
                                store(reinterpret_cast<uint8_t*>(
                                          reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint),
                                      load(bestRec));  // sq v0,64(s5) @0x91E8
                                found = true;          // sw v1,408 @0x9200
                                store(bestSeed,
                                      load(reinterpret_cast<const uint8_t*>(
                                          reinterpret_cast<const ::manager::CollisionPoint*>(out)
                                              ->hitPoint)));  // 0x91FC lq ; 0x9204 sq 128
                            }
                        }
                    }
                }
            }
        }
    }

    return found;  // 0x9230 lw v0,408(sp)
}

}  // namespace manager
