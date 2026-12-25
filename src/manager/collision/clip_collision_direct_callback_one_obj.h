#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../gamecore/player/clip_coll_direct_leaf_tests.h"  // ccd_paramBlk + the extern "C" FUN_* link names 0x402A7330's callees carry.
#include "clip_collision_direct_bsp_u8u24.h"  // the U8U24 child visitors
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_finder_hit_struct.h"
#include "layout_collision_work_struct.h"

namespace kernel {
void iosAbsVector(float* out, const float* in);
}  // KERNEL 0x400118A8

namespace manager {
inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj, uint32_t layoutIdx,
                                                         uint32_t surfIdx);  // 0x402944A0
inline void _CalcCollisionMultiDepSurfBoundary(float* outBoundary, int32_t skeletonBase, int32_t boneArray,
                                               int32_t matrixArray, int32_t localPosArray, int32_t parentInfoArray,
                                               int32_t vertList);  // 0x4029F1E8

void GetCollisionDBVertexPoint(std::int32_t* out, const std::int32_t* collResult);  // 0x4029FEC0 (clip_finder.h:495)

namespace freshre_a_detail {

float fra_GetArbitraryDirectionInverseMatrix(float* outMat, float* temp, const float* startPos,
                                             const float* endPos);  // 0x402AD450 (FLOAT ret)

typedef std::int32_t (*fra_ObjPreFn)(void* sphereQuad, void* dirMat, void* invMat, void* cbArg, float radius);

}  // namespace freshre_a_detail

// The cb3 judge the testTriangleCollision* callers pass.
inline std::int32_t collisionJudgeAttrCheck(std::int32_t collResult);                    // MANAGER 0x402A3AB8
extern "C" std::int32_t aomcc_collision_isPickupCollisionAttr(std::int32_t collResult);  // link/bridges

// UNRECOVERABLE: the POSITION of that float in a host parameter list.  PS2 EABI
// draws GPR and FP arguments from independent pools, so `f(void*,void*,void*,
// void*,float)` and any interleaving compile to byte-identical PS2 code; the
// pools are NOT independent on x64.  CHOICE (labelled as a choice): float LAST,
// on the tie-breaker that it keeps the four pointer slots in the same order as
// the sibling family's ccd_ObjPreFn.  NOTE the four sibling bodies
// (clip_collision_direct_callback*.h) type this slot as
// ccd_ObjPreFn and therefore DROP the float — a lossy-host-signature divergence
// recorded here, not fixed here (their files, their lanes).  Inert today: every
// in-tree caller passes cb1 = 0.
//
// ABI — the eight argument slots, from the prologue spills 0x400F7334..0x400F739C.
// The host signature below is UNCHANGED (5 headers forward-declare it and
// clip_collision_direct_callback_one_obj_double_side.h forwards to it), so the three callback words and
// the user param stay `int` and are converted through the EE window here:
//   a0 outResult   a1 pos(dirVec)  a2 rayStruct   a3 layoutHandle
//   t0 cb1 (object pre-filter)  t1 cb2 (leaf pre-filter, also paramBlk+0x1C)
//   t2 cb3 (leaf record, also paramBlk+0x20)  t3 cbParam (paramBlk+0x24)
// ===========================================================================
// Exact port of ClipCollisionDirectCallBackOneObj (RETAIL MANAGER 0x402B3BD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A7330 -- BSP/sweep gated by an objSphere cylinder test; U8U24 root via the visitors
// UPGRADED: mods -- ClipCollisionDirectCallBackOneObj is hookable
inline std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                                      unsigned long long layoutHandle, int cb1, int cb2, int cb3,
                                                      int cbParam) {
    AOM_MOD_HOOK(ClipCollisionDirectCallBackOneObj, outResult, dirVec, rayStruct, layoutHandle, cb1, cb2, cb3, cbParam);
    using namespace vu0;
    using ::gamecore::player_clipcolldirect_re::ccd_paramBlk;
    using ::gamecore::player_clipcolldirect_re::ccd_LeafPreFn;
    using ::gamecore::player_clipcolldirect_re::ccd_LeafRecFn;
    using freshre_a_detail::fra_ObjPreFn;

    std::int32_t* const outI = reinterpret_cast<std::int32_t*>(outResult);
    const std::int32_t handle = static_cast<std::int32_t>(static_cast<std::uint32_t>(layoutHandle));

    auto dropUnmapped = [](std::int32_t w) {
        ::kernel::name_registry::missingFunction("one-obj collision callback", static_cast<std::uint32_t>(w));
    };
    const fra_ObjPreFn objPreCb = nullptr;  // sp+0x178
    if (cb1 != 0)
        dropUnmapped(cb1);
    const ccd_LeafPreFn preCb = nullptr;  // sp+0x17C
    if (cb2 != 0)
        dropUnmapped(cb2);
    ccd_LeafRecFn recCb = nullptr;  // sp+0x180
    if (::kernel::name_registry::functionOf(static_cast<std::uint32_t>(cb3)) ==
        ::kernel::name_registry::fn::manager::collisionJudgeAttrCheck) {
        recCb = [](void* rec, void*) -> std::int32_t {
            return collisionJudgeAttrCheck(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rec)));
        };
    } else if (::kernel::name_registry::functionOf(static_cast<std::uint32_t>(cb3)) ==
               ::kernel::name_registry::fn::gamecore::isPickupCollisionAttr) {
        // GAMECORE 0x401B3000 (checkAIPickupCollision's judge) also reads only a0.
        recCb = [](void* rec, void*) -> std::int32_t {
            return aomcc_collision_isPickupCollisionAttr(
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(rec)));
        };
    } else if (cb3 != 0) {
        dropUnmapped(cb3);
    }
    void* const cbArg =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cbParam)));  // sp+0x184

    float dirMat[16];   // sp+0x000
    float M[16];        // sp+0x040
    float seg[4];       // sp+0x090
    float combMat[16];  // sp+0x0A0
    const std::uint8_t* const M8 = reinterpret_cast<const std::uint8_t*>(M);
    // The record slots sp+0x120 (0x7880) and sp+0x150 (0x7BF8) live in the ps2mem arena:
    // recCb's consumers take the record as a 32-bit address.
    static thread_local std::uintptr_t s_recFrame = ::kernel::ps2mem::createPartition(0x40, 0x40);

    // ---- 0x7398 : f20 = GetArbitraryDirectionInverseMatrix(sp+0x40, sp+0, pos, ray) ----
    const float segLen = freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(M, dirMat, dirVec, rayStruct);
    if (segLen < 0.0f)
        return 0;  // 0x73A4 c.olt.s f20,f21(0) ; bc1t 0x7CE8 (v0=0)

    // ---- 0x73B4 : layout class + the two enable bytes ----
    const ::manager::LayoutClass* const lcpObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));  // sp+0x188
    if (lcpObj->collisionEnable == 0)
        return 0;  // 0x73C4 -> 0x7CE0 (v1=0)
    if (static_cast<std::int8_t>(lcpObj->collisionActive) == 0)
        return 0;  // 0x73D0 beql -> 0x7CE4 (v1=0)

    ::manager::CollisionDbHeader* const collHdr =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcpObj->collisionData.addr)->header20.get();
    const ::manager::CollisionDbHeader* const hdr = collHdr;
    const float scale = lcpObj->scale[0];  // f22 (0x73EC, delay slot)

    // ---- 0x73E0 : object broad phase, only when *(s7+0x2C) != 0 ----
    const float objR = hdr->boundRadius;
    if (objR != 0.0f) {
        const float r = objR * scale;  // 0x73F0
        float sphereLoc[4];            // sp+0x080
        store(sphereLoc,
              ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                   load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                       static_cast<const int32_t>(lcpObj->posPtr.addr))))));  // 0x7420
        if (!(sphereLoc[0] * sphereLoc[0] + sphereLoc[1] * sphereLoc[1] < r * r && -r < sphereLoc[2] &&
              sphereLoc[2] < segLen + r))
            return 0;  // 0x746C -> 0x7CE4 (v1=0)
    }

    // ---- 0x7474..0x74C8 : per-object context ----
    store(seg, load(reinterpret_cast<const std::uint8_t*>(rayStruct)));  // 0x74BC sq 144(sp)
    std::int32_t i = 0;                                                  // sp+0x1A0 (0x747C)
    bool anyHit = false;                                                 // sp+0x1A4 (0x7484)
    const std::int32_t descTab = static_cast<const int32_t>(lcpObj->collisionWork);
    ::manager::LayoutCollisionWork* const descWork =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(descTab));
    const std::int32_t triBase = descWork->groups;  // sp+0x18C
    const std::int32_t surfTab = descTab + static_cast<std::int32_t>(offsetof(::manager::LayoutCollisionWork,
                                                                              multiDepVertexPoints));  // sp+0x190
    const ::manager::CollisionDbGroup* group = hdr->groups.get();
    std::int32_t triRow = static_cast<const int32_t>(lcpObj->nodeMatrices2.addr);   // sp+0x194, stride 0x40
    std::int32_t quadRow = static_cast<const int32_t>(lcpObj->nodeMatrices4.addr);  // sp+0x198, stride 0x40
    std::int32_t depRow = static_cast<const int32_t>(lcpObj->nodeMatrices10.addr);  // sp+0x19C, stride 0x40
    std::int32_t surfCount = hdr->groupCount;

    if (surfCount > 0) {  // 0x74C8 blez -> 0x7CCC
        for (;;) {
            // 0x74D4 `beq v0,zero,0x7C90` — a zero here jumps straight into the
            // advance block, i.e. a plain `continue`.
            if (group->vertices.addr != 0) {
                bool objHit = false;  // sp+0x1A8 (0x74DC)

                // 0x755C `beq v0,zero,0x78DC` — *(s4+0x10)==0 skips BOTH mode A
                // and mode B and lands on the dep tail.
                if (group->surfaceCount != 0) {
                    // 0x7568..0x759C : objSphere = quadRow * (the quad EMBEDDED at
                    // s4+0x20 — `addiu v0,s4,32` forms an ADDRESS, no `lw` deref).
                    const float objSphereR = group->boundRadius * scale;  // f12 @0x7574
                    float objSphere[4];                                   // sp+0x0E0
                    store(
                        objSphere,
                        ::vu0::mat4_mul_vec4(
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[0]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[1]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[2]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[3]),
                            load(group->boundCenter)));

                    // 0x402B3DDC..3E58: M * objSphere must fall in the segment cylinder, else the dep tail.
                    float objLoc[4];
                    store(objLoc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                       ::vu0::load(M8 + 48),
                                                       load(reinterpret_cast<const std::uint8_t*>(objSphere))));
                    bool preOk = objLoc[0] * objLoc[0] + objLoc[1] * objLoc[1] < objSphereR * objSphereR &&
                                 -objSphereR < objLoc[2] && objLoc[2] < segLen + objSphereR;
                    // ---- object PRE-FILTER (cb1); reject -> the dep tail ----
                    if (preOk && objPreCb != nullptr) {
                        if (objPreCb(objSphere, dirMat, M, cbArg, objSphereR) == 0)
                            preOk = false;  // 0x75B8 beql
                    }

                    if (preOk) {
                        const std::int32_t bspDesc = static_cast<const int32_t>(hdr->tree.addr);  // 0x75C0
                        if (bspDesc != 0) {
                            // ============ mode A : BSP traversal (0x75CC) ============
                            ::manager::LayoutClass* const lc2Obj = ::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));
                            uint8_t* const lc2 = reinterpret_cast<uint8_t*>(lc2Obj);
                            ccd_paramBlk pb{};                                                         // sp+0x0F0
                            pb.recHdrWord = handle;                                                    // +0x00 (0x75E4)
                            pb.layoutCol = lc2;                                                        // +0x04 (0x7608)
                            pb.depth = segLen;                                                         // +0x08 (0x760C)
                            pb.M1 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(triRow));  // +0x0C (0x75EC)
                            pb.M2 = M8;                                                                // +0x10 (0x75F0)
                            pb.scale = scale;                                                          // +0x14 (0x7610)
                            pb.config = 0;     // +0x18 (0x7614) sw zero
                            pb.preCb = preCb;  // +0x1C (0x7600)
                            pb.recCb = recCb;  // +0x20 (0x7604)
                            pb.cbArg = cbArg;  // +0x24 (0x7618)

                            const std::uint8_t* const mDep =
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(depRow));  // 0x761C
                            float clipA[4], clipB[4];
                            store(clipA, ::vu0::mat4_mul_vec4(::vu0::load(mDep), ::vu0::load(mDep + 16),
                                                              ::vu0::load(mDep + 32), ::vu0::load(mDep + 48),
                                                              load(reinterpret_cast<const std::uint8_t*>(
                                                                  dirVec))));  // sp+0x150 (0x764C)
                            store(clipB, ::vu0::mat4_mul_vec4(
                                             ::vu0::load(mDep), ::vu0::load(mDep + 16), ::vu0::load(mDep + 32),
                                             ::vu0::load(mDep + 48),
                                             load(reinterpret_cast<const std::uint8_t*>(seg))));  // sp+0x160 (0x767C)
                            // 0x402B3F48: the binary also copies clipA to sp+0xF0; nothing reads it.
                            float dv[4];  // sp+0x140 (0x7698)
                            store(dv, vsub(load(clipB), load(clipA)));
                            float absOut[4];                     // sp+0x130 (0x76A4)
                            ::kernel::iosAbsVector(absOut, dv);  // absOut is never read

                            ::manager::CollisionDbTree* const tree =
                                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbTree>(static_cast<uint32_t>(bspDesc));
                            std::uint8_t* const bd = reinterpret_cast<std::uint8_t*>(tree);
                            const std::int32_t nodeBase = tree->nodes;
                            const std::int32_t nodeIdx = tree->rootNode;
                            std::int32_t bspRet;
                            if (tree->wideNodes != 0) {                 // 0x76B0
                                bspRet = clipCollDirectTraverseBspI32(  // 0x76D4, node stride 16
                                    outI, clipA, clipB, bd,
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeBase + nodeIdx * 16)),
                                    reinterpret_cast<std::uint8_t*>(&pb));
                            } else {
                                // 0x76E8 : cnt = *(*(*(lc2+0x184)+0x20)) ; <3 -> 0x402A5FC0.
                                const std::int32_t cnt =
                                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2Obj->collisionData.addr)
                                        ->header20->version;
                                std::uint8_t* const node =
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeBase + nodeIdx * 8));
                                if (cnt < 3) {
                                    bspRet = clipCollDirectTraverseBspU16(  // 0x774C
                                        outI, clipA, clipB, bd, node, reinterpret_cast<std::uint8_t*>(&pb));
                                } else {
                                    // The 0x402B8E28 dispatch, inlined (0x402B3FC0..409C).
                                    std::uint8_t* const dsc = bd;
                                    std::uint8_t* const pp = reinterpret_cast<std::uint8_t*>(&pb);
                                    const std::int32_t ax = static_cast<std::int32_t>(
                                        reinterpret_cast<const ::manager::CollisionDbPackedNode*>(node)->packed & 3u);
                                    if (clipB[ax] <= clipA[ax]) {
                                        bspRet = clipCollDirectVisitHiBspU8U24(outI, clipA, clipB, dsc, node, pp);
                                        if (bspRet == 0)
                                            bspRet = clipCollDirectVisitLoBspU8U24(outI, clipA, clipB, dsc, node, pp);
                                    } else {
                                        bspRet = clipCollDirectVisitLoBspU8U24(outI, clipA, clipB, dsc, node, pp);
                                        if (bspRet == 0)
                                            bspRet = clipCollDirectVisitHiBspU8U24(outI, clipA, clipB, dsc, node, pp);
                                    }
                                }
                            }
                            if (bspRet != 0)
                                objHit = true;  // 0x7754/0x7760
                        } else {
                            // ========== mode B : per-vertex sweep (0x7768) ==========
                            bool sweepHit = false;  // s5
                            ::manager::LayoutClass* const lc3 = ::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));
                            float seedB[4];  // sp+0x0F0 (0x777C)
                            store(seedB, load(reinterpret_cast<const std::uint8_t*>(seg)));
                            if (group->surfaceCount > 0) {  // 0x7784 blezl
                                std::int32_t j = 0;
                                do {
                                    // 0x779C getLayoutClassCollisionIndepSurfBoundary(lc3, i, j)
                                    std::uint8_t* const b = getLayoutClassCollisionIndepSurfBoundary(
                                        lc3, static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(j));
                                    float recB[4];             // sp+0x100
                                    std::memcpy(recB, b, 16);  // 0x77B4
                                    recB[3] = 1.0f;            // 0x77B8 swc1 1.0,268(sp)
                                    const float radius =
                                        reinterpret_cast<const ::vu0::vec4f*>(b)->w;  // 0x77BC (NOT scaled)
                                    float sweepLoc[4];                                // sp+0x110 (0x77E4)
                                    store(sweepLoc,
                                          ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                               ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                               load(reinterpret_cast<const std::uint8_t*>(recB))));
                                    if ((sweepLoc[0] * sweepLoc[0] + sweepLoc[1] * sweepLoc[1] < radius * radius &&
                                         -radius < sweepLoc[2] && sweepLoc[2] < segLen + radius)) {  // 0x7830
                                        bool keep = true;
                                        if (preCb != nullptr) {  // 0x7844 jalr
                                            if (preCb(recB, M, cbArg) == 0)
                                                keep = false;
                                        }
                                        if (keep) {
                                            std::int32_t* const rec =  // sp+0x120
                                                reinterpret_cast<std::int32_t*>(s_recFrame + 0x00);
                                            std::memset(rec, 0, 0x10);
                                            rec[0] = handle;  // 0x7868
                                            rec[1] = (i << ::manager::kCollisionSurfGroupShift) |
                                                     j |  // 0x785C/64/6C/70
                                                     static_cast<std::int32_t>(::manager::kCollisionSurfInGroup);
                                            if (recCb != nullptr) {  // 0x7880 jalr
                                                if (recCb(rec, cbArg) == 0)
                                                    keep = false;
                                            }
                                            if (keep) {
                                                const std::int64_t db =  // 0x789C
                                                    ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(outI),
                                                                               dirVec, seedB,
                                                                               const_cast<std::int32_t*>(rec));
                                                if (db != 0) {
                                                    outI[0] = rec[0];  // CopyCollisionDBData, inlined
                                                    outI[1] = rec[1];
                                                    sweepHit = true;                       // 0x78B8
                                                    store(seedB, load(outResult + 0x40));  // 0x78BC
                                                }
                                            }
                                        }
                                    }
                                    ++j;  // 0x78C4
                                } while (j < group->surfaceCount);  // bound re-read @0x78C0
                            }
                            objHit = sweepHit;  // 0x78D4 sltu ; 0x78D8
                        }
                    }
                }

                // ============ dep tail (multi-dep boundary), 0x78DC ============
                if (group->multiDepSurfaceCount != 0) {  // 0x78E0
                    // 0x78E8..0x794C : depSphere = quadRow * (quad EMBEDDED at s4+0x60),
                    // then depLoc = M * depSphere.
                    const float depR = group->multiDepBoundRadius * scale;  // f12 @0x78F4
                    float depSphere[4];                                     // sp+0x0F0
                    store(
                        depSphere,
                        ::vu0::mat4_mul_vec4(
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[0]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[1]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[2]),
                            ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(quadRow))->m[3]),
                            load(group->multiDepBoundCenter)));
                    float depLoc[4];  // sp+0x100
                    store(depLoc, ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16), ::vu0::load(M8 + 32),
                                                       ::vu0::load(M8 + 48),
                                                       load(reinterpret_cast<const std::uint8_t*>(depSphere))));
                    // 0x7998 reject -> 0x7C70 (the objHit check), and 0x79B8 (cb1
                    // reject) -> 0x7C74, the SAME check — both skip the dep loop
                    // and the `depHit -> objHit` fold at 0x7C5C.
                    if ((depLoc[0] * depLoc[0] + depLoc[1] * depLoc[1] < depR * depR && -depR < depLoc[2] &&
                         depLoc[2] < segLen + depR)) {
                        bool preOk2 = true;
                        if (objPreCb != nullptr) {  // 0x79B0 jalr
                            if (objPreCb(depSphere, dirMat, M, cbArg, depR) == 0)
                                preOk2 = false;
                        }
                        if (preOk2) {
                            // combMat = M * quadRow (four columns, 0x402B433C..43B8), only on this path.
                            {
                                const std::uint8_t* const qr =
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quadRow));
                                for (int c = 0; c < 4; ++c)
                                    store(combMat + 4 * c,
                                          ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                               ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                               load(qr + 16 * c)));
                            }
                            const std::int32_t depCount = group->multiDepSurfaceCount;  // sp+0x1BC
                            ::manager::ModifiedManager* const depBounds =
                                &descWork->multiDepSurfaceBoundaries;  // 0x79D0
                            const std::int32_t quadRow0 =
                                static_cast<const int32_t>(lcpObj->nodeMatrices4.addr);  // sp+0x1C0 (un-offset)
                            const std::int32_t groupsBase = static_cast<const int32_t>(hdr->groups.addr);  // sp+0x1B4
                            const std::int32_t vtxGroupLists =
                                static_cast<const int32_t>(hdr->vertexGroupLists.addr);  // sp+0x1B8
                            std::int32_t depSphereAddr =
                                static_cast<int32_t>(group->multiDepSurfaceSpheres.addr);  // stride 0x10
                            std::int32_t depSlot = static_cast<int32_t>(group->multiDepSurfaceSlots.addr);  // stride 4
                            bool depHit = false;                                                            // sp+0x1B0
                            float seedC[4];  // sp+0x110 (0x7A00)
                            store(seedC, load(reinterpret_cast<const std::uint8_t*>(seg)));
                            if (depCount > 0) {  // 0x7A04 blez
                                // 0x7A0C re-arms f21 to 1.0f for the rest of the body
                                // (it held 0.0f only for the two entry compares).
                                std::int32_t k = 0;  // sp+0x1AC
                                do {
                                    const std::int32_t cornerIdx = *reinterpret_cast<const int32_t*>(
                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(depSlot)));  // 0x7A18
                                    const std::int32_t corner3 =  // t3 @0x7A38
                                        static_cast<const int32_t>(hdr->cornerSurfaces.addr) + (cornerIdx << 6);
                                    const std::int32_t boundAddr = depBounds->elements + (cornerIdx << 4);  // 0x7A40
                                    const std::uint8_t mark =  // 0x7A30 lbu
                                        *::kernel::ps2mem::ps2ptr<uint8_t>(
                                            static_cast<uint32_t>(depBounds->modifiedFlags + cornerIdx));
                                    bool advance = false;
                                    if (mark == 0) {       // 0x7A3C bne -> 0x7B00
                                        float depQuad[4];  // sp+0x120
                                        std::memcpy(
                                            depQuad,
                                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(depSphereAddr)),
                                            16);            // 0x7A4C
                                        depQuad[3] = 1.0f;  // 0x7A54
                                        const float dr = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                             static_cast<uint32_t>(depSphereAddr))
                                                             ->w *
                                                         scale;  // 0x7A5C
                                        float depLoc2[4];        // sp+0x130
                                        store(depLoc2,
                                              ::vu0::mat4_mul_vec4(
                                                  ::vu0::load(reinterpret_cast<const std::uint8_t*>(combMat)),
                                                  ::vu0::load(reinterpret_cast<const std::uint8_t*>(combMat) + 16),
                                                  ::vu0::load(reinterpret_cast<const std::uint8_t*>(combMat) + 32),
                                                  ::vu0::load(reinterpret_cast<const std::uint8_t*>(combMat) + 48),
                                                  load(reinterpret_cast<const std::uint8_t*>(depQuad))));
                                        // 0x7AD0 `beq v0,zero,0x7C3C` — REJECT GOES TO THE
                                        // LOOP ADVANCE, not to the mark!=0 join.
                                        if (!(depLoc2[0] * depLoc2[0] + depLoc2[1] * depLoc2[1] < dr * dr &&
                                              -dr < depLoc2[2] && depLoc2[2] < segLen + dr)) {
                                            advance = true;
                                        } else {
                                            // 0x7AEC _CalcCollisionMultiDepSurfBoundary, 8 GPR args:
                                            //   a0=s1  a1=s3  a2=surfTab  a3=triBase  t0=quadRow0
                                            //   t1=s4base  t2=s7_14  t3=corner3
                                            _CalcCollisionMultiDepSurfBoundary(
                                                reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                    static_cast<uint32_t>(boundAddr))),
                                                surfTab, triBase, quadRow0, groupsBase, vtxGroupLists, corner3);
                                            ::manager::EntryModifiedManager(reinterpret_cast<std::int32_t*>(depBounds),
                                                                            cornerIdx);  // 0x7AF8
                                        }
                                    }
                                    if (!advance) {
                                        // ---- 0x7B00 join (mark==0 accepted AND mark!=0) ----
                                        float bnd[4];  // sp+0x130
                                        std::memcpy(bnd,
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boundAddr)),
                                                    16);  // 0x7B0C
                                        bnd[3] = 1.0f;    // 0x7B14
                                        const float boundR = ::kernel::ps2mem::ps2ptr<const ::vu0::vec4f>(
                                                                 static_cast<uint32_t>(boundAddr))
                                                                 ->w;  // 0x7B18
                                        float bndLoc[4];               // sp+0x140
                                        store(bndLoc,
                                              ::vu0::mat4_mul_vec4(::vu0::load(M8), ::vu0::load(M8 + 16),
                                                                   ::vu0::load(M8 + 32), ::vu0::load(M8 + 48),
                                                                   load(reinterpret_cast<const std::uint8_t*>(bnd))));
                                        // Capsule accept, 0x7B44..0x7BA8 (f2 is used UNSQUARED):
                                        bool acc = false;
                                        if (bndLoc[0] * bndLoc[0] + bndLoc[1] * bndLoc[1] < boundR) {
                                            const float fz = bndLoc[2];
                                            bool zok = true;
                                            if (!(0.0f <= fz))
                                                zok = (fz * fz < boundR);  // 0x7B6C/78
                                            if (zok) {
                                                if (fz <= segLen)
                                                    acc = true;  // 0x7B88
                                                else {
                                                    const float d = fz - segLen;  // 0x7B94
                                                    acc = (d * d < boundR);
                                                }
                                            }
                                        }
                                        if (acc) {
                                            bool keep = true;
                                            if (preCb != nullptr) {  // 0x7BC0 jalr
                                                if (preCb(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                              static_cast<uint32_t>(boundAddr)),
                                                          nullptr, cbArg) == 0)
                                                    keep = false;
                                            }
                                            if (keep) {
                                                std::int32_t* const rec =  // sp+0x150
                                                    reinterpret_cast<std::int32_t*>(s_recFrame + 0x30);
                                                std::memset(rec, 0, 0x10);
                                                rec[0] = handle;  // 0x7BF0
                                                rec[1] = (i << ::manager::kCollisionSurfGroupShift) |
                                                         k;              // 0x7BE4 (no 0x80000000)
                                                if (recCb != nullptr) {  // 0x7BF8 jalr
                                                    if (recCb(rec, cbArg) == 0)
                                                        keep = false;
                                                }
                                                if (keep) {
                                                    const std::int64_t db =  // 0x7C14
                                                        ::manager::ClipCollisionDB(
                                                            reinterpret_cast<std::uint8_t*>(outI), dirVec, seedC,
                                                            const_cast<std::int32_t*>(rec));
                                                    if (db != 0) {
                                                        outI[0] = rec[0];  // CopyCollisionDBData, inlined
                                                        outI[1] = rec[1];
                                                        depHit = true;                         // 0x7C34
                                                        store(seedC, load(outResult + 0x40));  // 0x7C38
                                                    }
                                                }
                                            }
                                        }
                                    }
                                    depSphereAddr += 0x10;  // 0x7C40
                                    depSlot += 4;           // 0x7C48
                                    ++k;                    // 0x7C4C
                                } while (k < depCount);  // 0x7C50/54
                            }
                            if (depHit)
                                objHit = true;  // 0x7C68 movn
                        }
                    }
                }

                // ---- 0x7C70 : per-group fold + running-segment re-arm ----
                if (objHit) {
                    anyHit = true;                       // 0x7C80
                    store(seg, load(outResult + 0x40));  // 0x7C84
                }
            }

            // ---- outer advance (0x7C88..0x7CC4); surfCount re-read every pass ----
            surfCount = hdr->groupCount;
            ++group;
            ++i;
            quadRow += 0x40;
            depRow += 0x40;
            triRow += 0x40;
            if (i >= surfCount)
                break;
        }
    }

    // ---- 0x7CC8 : if anyHit -> *(out+0x40) = seg ; return 1 ----
    if (anyHit) {
        store(outResult + 0x40, load(reinterpret_cast<const std::uint8_t*>(seg)));
        return 1;  // sltu v0,zero,1
    }
    return 0;
}

}  // namespace manager

namespace manager {

std::int32_t ClipCollisionFinderWithKeep4DSlopeLimitCB(std::uint8_t* outHit, std::uint8_t* a1_endPos,
                                                       const std::uint8_t* srcQuad, const std::int32_t* collFinder,
                                                       std::uint8_t* volList, std::int32_t filterCB, std::int32_t hitCB,
                                                       std::uint8_t* userData, float limit);
std::int32_t ClipCollisionFinderWithKeep4DSlopeLimit(float slope, std::uint8_t* outResult, const float* startPos,
                                                     const std::uint8_t* rayCtx, const float* endPos,
                                                     const std::int32_t* finder);
std::uint32_t ClipCollisionFinderWithKeepSlopeLimit(float slope, std::uint32_t* outResult, const float* endPos,
                                                    const std::uint32_t* startPos, const std::int32_t* finder,
                                                    const std::uint8_t* slopeLimit);
std::int32_t ClipCollisionFinderWithKeepSlopeLimitCB(std::uint8_t* outHit, std::uint8_t* endPos,
                                                     const std::uint8_t* srcQuad, const std::int32_t* collFinder,
                                                     std::uint8_t* volList, std::int32_t filterCB, std::int32_t postCB,
                                                     std::uint8_t* userData, float limit);
std::int32_t GetVirtualVerticalPlane(float* out, const float* dir1, const float* dir2, const float* planePt,
                                     std::int32_t useAlt);
float GetPointDistanceFromPlane(const float* plane, const float* point);
void GetNormalPlane(float* outPlane, const float* inPlane);
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);
void GetPlaneFittingPointForUnnormalizedPlane(float* out, const float* plane, const float* point);

inline void getBossDBInfo(std::uint8_t* out, const std::uint8_t* in);
}  // namespace manager
extern "C" std::int32_t aomcc_hslide_execSecondHitJudge(std::uint32_t ps2CodeWord, std::int32_t* recA,
                                                        std::int32_t* recB);  // link_bridges.h
namespace manager {

// ===========================================================================
// UNRECOVERABLE: where the two floats sit among the eight register integers.
//   PS2 EABI draws GPR (a0-a3, t0-t3) and FP (f12, f13) arguments from
//   independent pools, so every interleaving assembles to the same PS2 code.
//   The host pools are NOT independent, so every call site must agree.
//   CHOSEN: floats in slots 5 and 6, the eleventh (stack) word last.
//   TIE-BREAKER: the order the preview definition had.
// ===========================================================================
// Exact port of charrootdyn_HslidecollisionCB (RETAIL MANAGER 0x4025B770)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40256658 -- 0x88-byte record (+0x40 getBossDBInfo block, +0x70 cleared, +0x80/+0x84 order pair), hit normals via GetNormalPlane, stack judge word on the second hit
// UPGRADED: mods -- charrootdyn_HslidecollisionCB is hookable
inline std::int32_t charrootdyn_HslidecollisionCB(std::uint8_t* outResult, std::uint8_t* rayStart, std::uint8_t* rayEnd,
                                                  std::uint8_t* offset, float slopeLimit, float moveScale,
                                                  std::uint8_t* finder, std::uint8_t* t1_cbMode, std::uint8_t* t2_cb1,
                                                  std::uint8_t* t3_cb2, std::uint32_t sp0_secondHitJudge) {
    AOM_MOD_HOOK(charrootdyn_HslidecollisionCB, outResult, rayStart, rayEnd, offset, slopeLimit, moveScale, finder,
                 t1_cbMode, t2_cb1, t3_cb2, sp0_secondHitJudge);
    using namespace vu0;

    alignas(16) float targetPos[4] = {};
    alignas(16) std::uint8_t firstHitRec[0x30] = {};
    alignas(16) float startPos[4] = {};
    alignas(16) float endPoint[4] = {};
    alignas(16) float moveDelta[4] = {};
    alignas(16) float slideTarget[4] = {};
    alignas(16) float endPos[4] = {};
    alignas(16) float spB0_0[4] = {};
    alignas(16) std::uint8_t secondHitRec[0x30] = {};
    alignas(16) float horizNormal[4] = {};
    alignas(16) float planeCorr[4] = {};
    alignas(16) float slideStep[4] = {};
    alignas(16) float wallPlaneB[4] = {};
    alignas(16) float wallPlaneA[4] = {};
    alignas(16) float slideHorizNormal[4] = {};
    alignas(16) float slideCorr[4] = {};

    const std::int32_t t1 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(t1_cbMode));
    const std::int32_t t2 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(t2_cb1));
    const float f23 = slopeLimit;
    const float f22 = moveScale;
    const std::int32_t* const ctx = reinterpret_cast<const std::int32_t*>(finder);
    ::manager::HslideCollisionResult* const res = reinterpret_cast<::manager::HslideCollisionResult*>(outResult);
    ::manager::CollisionFinderHit* const firstHit_ = reinterpret_cast<::manager::CollisionFinderHit*>(firstHitRec);
    ::manager::CollisionFinderHit* const secondHit_ = reinterpret_cast<::manager::CollisionFinderHit*>(secondHitRec);
    std::uint8_t* const block = reinterpret_cast<std::uint8_t*>(&res->bossInfo);

    const auto layoutOrder = [](std::uint32_t entryWord) -> std::int32_t {
        return ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(
                   ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(entryWord))->collisionWork)
            ->collisionDepth;
    };
    const auto clampOrder = [&](std::int32_t cur) {
        std::int32_t lo = res->maxCollisionDepth;
        std::int32_t hi = res->minCollisionDepth;
        if (lo < cur)
            lo = cur;
        if (cur < hi)
            hi = cur;
        res->minCollisionDepth = hi;
        res->maxCollisionDepth = lo;
    };
    // vmul.xz then vaddbc.x.z: FLT_MAX (.rodata 0x40327308) when the horizontal part is exactly zero.
    const auto slopeRatio = [](const std::uint8_t* n) -> float {
        const float nx = *reinterpret_cast<const float*>(n), ny = *reinterpret_cast<const float*>(n + 4),
                    nz = *reinterpret_cast<const float*>(n + 8);
        const float dotxz = nx * nx + nz * nz;
        return dotxz == 0.0f ? 3.4028234663852886e+38f : ::vu0::ps2_div(ny * ny, dotxz);
    };
    const auto steep = [](float ny, float ratio) {
        return (0.0f <= ny && ratio < 2.7888996601104736f) || (ny < 0.0f && ratio < 1.74239981174469f);
    };
    // Horizontalize the plane normal at src into sp+0x110, then step = h * (scale / h.n) and
    // corr = h * (-dist(plane, pt) / h.n) + step; returns via the out pointers.
    const auto horizontalSlide = [&](const std::uint8_t* plane, float scale, std::uint8_t* stepOut, std::uint8_t* pt) {
        std::uint8_t* const h = reinterpret_cast<std::uint8_t*>(slideHorizNormal);
        std::uint8_t* const corr = reinterpret_cast<std::uint8_t*>(slideCorr);
        store(h, load(plane));
        *reinterpret_cast<float*>(h + 4) = 0.0f;
        {
            const vec4f v = load(h);
            const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
            store(h, vec4f{v.x * q, v.y * q, v.z * q, v.w});
        }
        const vec4f hv = load(h), pv = load(plane);
        const float inv = ::vu0::ps2_div(1.0f, (hv.x * pv.x + hv.y * pv.y) + hv.z * pv.z);
        store(stepOut, vmulbc_x(load(h), qmtc2(inv * scale)));
        const float d = ::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(plane),
                                                             reinterpret_cast<const float*>(pt));
        store(corr, vmulbc_x(load(h), qmtc2((-d) * inv)));
        store(corr, vadd_xyz(load(corr), load(stepOut)));
        store(pt, vadd_xyz(load(pt), load(corr)));
    };

    res->bossInfo.found = 0;
    std::memcpy(startPos, rayStart, 16);
    std::memcpy(endPoint, rayEnd, 16);
    store(moveDelta, vsub(load(endPoint), load(startPos)));
    store(targetPos, vadd_xyz(load(endPoint), load(offset)));
    targetPos[1] = endPoint[1];

    std::int32_t firstHit;
    if (t1 != 0) {
        firstHit = ::manager::ClipCollisionFinderWithKeep4DSlopeLimitCB(
            firstHitRec, reinterpret_cast<std::uint8_t*>(startPos), reinterpret_cast<const std::uint8_t*>(targetPos),
            ctx, nullptr, t1, t2, t3_cb2, f23);
    } else {
        firstHit = ::manager::ClipCollisionFinderWithKeep4DSlopeLimit(f23, firstHitRec, startPos,
                                                                      reinterpret_cast<const std::uint8_t*>(targetPos),
                                                                      reinterpret_cast<const float*>(finder), nullptr);
    }

    std::uint8_t* const secondHit = secondHitRec;
    std::uint8_t* const slideTargetBytes = reinterpret_cast<std::uint8_t*>(slideTarget);
    if (firstHit == 0) {
        store(outResult, load(targetPos));
    } else {
        std::uint8_t* const n0 = reinterpret_cast<std::uint8_t*>(firstHit_->plane);
        ::manager::GetNormalPlane(reinterpret_cast<float*>(n0), reinterpret_cast<const float*>(n0));
        const float startDist = ::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(n0), startPos);
        if (startDist < 0.0f) {
            const vec4f n = load(n0);
            const float lenSq = (n.x * n.x + n.y * n.y) + n.z * n.z;
            store(spB0_0, vmulbc_xyz_x(n, qmtc2(-::vu0::ps2_div(startDist, lenSq))));
            store(moveDelta, vadd_xyz(load(moveDelta), load(spB0_0)));
        }

        std::uint8_t* const collResultOut = reinterpret_cast<std::uint8_t*>(res->collResult);
        res->collResult[0] = firstHit_->collResult[0];
        res->collResult[1] = firstHit_->collResult[1];
        std::memcpy(res->plane, n0, 16);
        {
            const std::int32_t cur = layoutOrder(static_cast<std::uint32_t>(firstHit_->collResult[0]));
            res->minCollisionDepth = cur;
            res->maxCollisionDepth = cur;
        }
        ::manager::getBossDBInfo(block, firstHitRec);

        const float ny0 = firstHit_->plane[1];
        if (steep(ny0, slopeRatio(n0))) {
            std::uint8_t* const h = reinterpret_cast<std::uint8_t*>(horizNormal);
            store(h, load(n0));
            horizNormal[1] = 0.0f;
            {
                const vec4f v = load(h);
                const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
                store(h, vec4f{v.x * q, v.y * q, v.z * q, v.w});
            }
            const vec4f hv = load(h), nv = load(n0);
            const float inv = ::vu0::ps2_div(1.0f, (hv.x * nv.x + hv.y * nv.y) + hv.z * nv.z);
            store(spB0_0, vmulbc_x(load(h), qmtc2(f22 * inv)));
            const float d = ::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(n0), targetPos);
            store(planeCorr, vmulbc_x(load(h), qmtc2((-d) * inv)));
            store(planeCorr, vadd_xyz(load(planeCorr), load(spB0_0)));
            store(slideTargetBytes, vadd_xyz(load(targetPos), load(planeCorr)));
            store(endPos, vadd_xyz(load(firstHitRec), load(spB0_0)));
        } else {
            ::manager::GetPlaneFittingPointForUnnormalizedPlane(reinterpret_cast<float*>(slideTargetBytes),
                                                                reinterpret_cast<const float*>(n0), targetPos);
            std::memcpy(endPos, firstHitRec, 16);
        }

        std::int32_t slide;
        if (t1 != 0) {
            slide =
                ::manager::ClipCollisionFinderWithKeepSlopeLimitCB(secondHit, reinterpret_cast<std::uint8_t*>(endPos),
                                                                   slideTargetBytes, ctx, nullptr, t1, t2, t3_cb2, f23);
        } else {
            slide = static_cast<std::int32_t>(::manager::ClipCollisionFinderWithKeepSlopeLimit(
                f23, reinterpret_cast<std::uint32_t*>(secondHit), endPos,
                reinterpret_cast<const std::uint32_t*>(slideTargetBytes), ctx, nullptr));
        }

        if (slide == 0) {
            store(outResult, load(slideTargetBytes));
        } else {
            std::uint8_t* const n1 = reinterpret_cast<std::uint8_t*>(secondHit_->plane);
            ::manager::GetNormalPlane(reinterpret_cast<float*>(n1), reinterpret_cast<const float*>(n1));
            clampOrder(layoutOrder(static_cast<std::uint32_t>(secondHit_->collResult[0])));
            ::manager::getBossDBInfo(block, secondHit);

            const float ny1 = secondHit_->plane[1];
            const float ratio1 = slopeRatio(n1);
            bool fitPlane = true;
            if (sp0_secondHitJudge == 0u ||
                aomcc_hslide_execSecondHitJudge(sp0_secondHitJudge, reinterpret_cast<std::int32_t*>(collResultOut),
                                                secondHit_->collResult) == 0) {
                if (steep(ny1, ratio1)) {
                    std::uint8_t* const wallA = reinterpret_cast<std::uint8_t*>(wallPlaneA);
                    if (::manager::GetVirtualVerticalPlane(reinterpret_cast<float*>(wallA), res->plane,
                                                           reinterpret_cast<const float*>(n1),
                                                           reinterpret_cast<const float*>(secondHit), 0) != 0) {
                        std::memcpy(slideTargetBytes, firstHitRec, 16);
                        std::memcpy(endPos, firstHitRec, 16);
                    } else if (!(0.949999988079071f < wallPlaneA[1])) {
                        std::uint8_t* const wallB = reinterpret_cast<std::uint8_t*>(wallPlaneB);
                        ::manager::GetVirtualVerticalPlane(reinterpret_cast<float*>(wallB), res->plane,
                                                           reinterpret_cast<const float*>(n1),
                                                           reinterpret_cast<const float*>(secondHit), 1);
                        if (!(0.949999988079071f < wallPlaneB[1])) {
                            fitPlane = false;
                            // 0x4025BD6C scales by f2, still the 0.0 of 0x4025BCD4: the first step is zero.
                            if (0.0f <= res->plane[1] && 0.0f <= ny1)
                                horizontalSlide(wallB, 0.0f, reinterpret_cast<std::uint8_t*>(slideStep),
                                                slideTargetBytes);
                            horizontalSlide(wallA, f22, reinterpret_cast<std::uint8_t*>(slideStep), slideTargetBytes);
                            store(endPos, vadd_xyz(load(secondHit), load(slideStep)));
                        }
                    }
                }
            }
            if (fitPlane) {
                ::manager::GetNormalPlane(reinterpret_cast<float*>(n1), reinterpret_cast<const float*>(n1));
                ::manager::GetPlaneFittingPoint(reinterpret_cast<::vu0::vec4f*>(slideTargetBytes),
                                                *reinterpret_cast<const ::vu0::vec4f*>(n1),
                                                *reinterpret_cast<const ::vu0::vec4f*>(slideTargetBytes));
                store(slideStep, vmulbc_xyz_x(load(n1), qmtc2(f22)));
                store(slideTargetBytes, vadd_xyz(load(slideTargetBytes), load(slideStep)));
                store(endPos, vadd_xyz(load(endPos), load(slideStep)));
            }

            if (t1 != 0) {
                slide = ::manager::ClipCollisionFinderWithKeepSlopeLimitCB(
                    secondHit, reinterpret_cast<std::uint8_t*>(endPos), slideTargetBytes, ctx, nullptr, t1, t2, t3_cb2,
                    f23);
            } else {
                slide = static_cast<std::int32_t>(::manager::ClipCollisionFinderWithKeepSlopeLimit(
                    f23, reinterpret_cast<std::uint32_t*>(secondHit), endPos,
                    reinterpret_cast<const std::uint32_t*>(slideTargetBytes), ctx, nullptr));
            }
            if (slide == 0) {
                store(outResult, load(slideTargetBytes));
            } else {
                clampOrder(layoutOrder(static_cast<std::uint32_t>(secondHit_->collResult[0])));
                ::manager::getBossDBInfo(block, secondHit);
                store(outResult, load(secondHit));
            }
        }
    }

    const vec4f o = load(outResult), d = load(moveDelta);
    store(reinterpret_cast<std::uint8_t*>(res->prevPos), vec4f{o.x - d.x, o.y - d.y, o.z - d.z, o.w});
    return firstHit;
}

}  // namespace manager
