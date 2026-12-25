#include "../../geometry/layout_class_struct.h"
#include "../collision_db_header_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
int32_t rayGeomIntersectionTest(float, uint8_t*, uint8_t*, uint8_t*, uint8_t*, const int32_t*);

inline int32_t rayGeomIntersectionTest(float, uint8_t*, uint8_t*, uint8_t*, uint8_t*, const int32_t*);
// Exact port of ClipCollisionFinderWithKeep4D (RETAIL MANAGER 0x402AD228)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0DC0 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderWithKeep4D is hookable
inline int32_t ClipCollisionFinderWithKeep4D(uint8_t* outBlock, uint8_t* rayCtx, uint8_t* startPos, float endDist,
                                             uint8_t* finderRaw) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeep4D, outBlock, rayCtx, startPos, endDist, finderRaw);
    const int32_t* finder = reinterpret_cast<const int32_t*>(finderRaw);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count) {
        count = finderObj->capacity;
    }

    if (count != 0) {
        const int32_t* entry =
            reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(finderObj->entryArray.addr)));
        bool found = false;

        uint32_t* outResult = reinterpret_cast<uint32_t*>(outBlock);
        const uint32_t* srcPos = reinterpret_cast<const uint32_t*>(startPos);
        outResult[0] = srcPos[0];
        outResult[1] = srcPos[1];
        outResult[2] = srcPos[2];
        outResult[3] = srcPos[3];

        for (int32_t i = count - 1; i != -1; --i, entry += 2) {
            if (entry[0] != 0) {
                uint8_t hitBuf[80];
                uint8_t keepBuf[16];
                // 400f0e3c..e50: a0=sp+16, a1=sp, a2=rayCtx, a3=outBlock, t0=entry, f12=endDist.
                // a3 is the running best position the worker re-reads each pass, which is why it
                // is the same buffer the stores below update.
                if (rayGeomIntersectionTest(endDist, hitBuf, keepBuf, rayCtx, outBlock, entry) != 0) {
                    found = true;
                    const uint32_t* hitWords = reinterpret_cast<const uint32_t*>(hitBuf);
                    const uint32_t* keepWords = reinterpret_cast<const uint32_t*>(keepBuf);
                    outResult[0] = hitWords[16];
                    outResult[1] = hitWords[17];
                    outResult[2] = hitWords[18];
                    outResult[3] = hitWords[19];
                    outResult[4] = keepWords[0];
                    outResult[5] = keepWords[1];
                    outResult[6] = keepWords[2];
                    outResult[7] = keepWords[3];
                    outResult[8] = static_cast<uint32_t>(entry[0]);
                    outResult[9] = static_cast<uint32_t>(entry[1]);
                }
            }
        }

        if (found) {
            return 1;
        }
    }

    return 0;
}

inline uint32_t collisionMultiDepSurfBoundary(float scaleLimit, uint8_t* hitOutA, uint8_t* outB, uint8_t* basis,
                                              uint8_t* rayDesc, uint8_t* entry, uint8_t* keyDB);  // 0x40299028

// Exact port of ClipCollisionFinderWithKeepSlopeLimit (RETAIL MANAGER 0x402AD580)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1000 -- slope entries clip against a local copy of endPos that a code 5/6 hit advances; finder entries at +0xC
// UPGRADED: mods -- ClipCollisionFinderWithKeepSlopeLimit is hookable
inline uint32_t ClipCollisionFinderWithKeepSlopeLimit(float slope, uint32_t* outResult, const float* endPos,
                                                      const uint32_t* startPos, const int32_t* finder,
                                                      const uint8_t* slopeLimit) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeepSlopeLimit, slope, outResult, endPos, startPos, finder, slopeLimit);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    uint32_t found = 0;
    outResult[0] = startPos[0];
    outResult[1] = startPos[1];
    outResult[2] = startPos[2];
    outResult[3] = startPos[3];

    if (slopeLimit != nullptr) {
        const ::manager::CollisionEdgeLinkDB* const slopeDB =
            reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(slopeLimit);
        int32_t slopeCount = slopeDB->entryCount;
        if (slopeCount != 0) {
            const int32_t* slopeEntry = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(slopeDB->entries.addr));
            alignas(16) uint8_t hitBuf[80] = {};   // sp+0x20
            alignas(16) uint8_t keepBuf[16] = {};  // sp+0x10
            alignas(16) float endLocal[4];         // sp+0x00
            std::memcpy(endLocal, endPos, 16);
            for (int32_t i = slopeCount - 1; i != -1; --i, slopeEntry += 5) {
                uint32_t hit = collisionMultiDepSurfBoundary(
                    slope, hitBuf, keepBuf, reinterpret_cast<uint8_t*>(endLocal), reinterpret_cast<uint8_t*>(outResult),
                    reinterpret_cast<uint8_t*>(const_cast<int32_t*>(slopeEntry)), const_cast<uint8_t*>(slopeLimit));
                if (hit != 0) {
                    if (hit - 5u < 2u)
                        std::memcpy(endLocal, hitBuf + 0x40, 16);
                    const uint32_t* hitWords = reinterpret_cast<const uint32_t*>(hitBuf);
                    const uint32_t* keepWords = reinterpret_cast<const uint32_t*>(keepBuf);
                    outResult[0] = hitWords[16];
                    outResult[1] = hitWords[17];
                    outResult[2] = hitWords[18];
                    outResult[3] = hitWords[19];
                    outResult[4] = keepWords[0];
                    outResult[5] = keepWords[1];
                    outResult[6] = keepWords[2];
                    outResult[7] = keepWords[3];
                    outResult[8] = static_cast<uint32_t>(slopeEntry[0]);
                    outResult[9] = static_cast<uint32_t>(slopeEntry[1]);
                    found = hit;
                }
            }
        }
    }

    int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count) {
        count = finderObj->capacity;
    }

    if (count != 0) {
        const int32_t* entry =
            reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(finderObj->entryArray.addr)));
        for (int32_t i = count - 1; i != -1; --i, entry += 2) {
            if (entry[0] != 0) {
                uint8_t hitBuf[80];
                uint8_t keepBuf[16];
                uint32_t current[4] = {outResult[0], outResult[1], outResult[2], outResult[3]};

                int32_t hit = static_cast<int32_t>(testSegmentGeometryIntersection(
                    slope, reinterpret_cast<int32_t*>(hitBuf), reinterpret_cast<int32_t*>(keepBuf), endPos,
                    reinterpret_cast<const float*>(current), *reinterpret_cast<const uint64_t*>(entry)));
                if (hit == 1) {
                    const uint32_t* hitWords = reinterpret_cast<const uint32_t*>(hitBuf);
                    current[0] = hitWords[16];
                    current[1] = hitWords[17];
                    current[2] = hitWords[18];
                    current[3] = hitWords[19];
                }

                bool accepted = static_cast<uint32_t>(hit == 1);
                if (hit == 0 && collConstraintSolver(slope, reinterpret_cast<uint32_t*>(hitBuf),
                                                     reinterpret_cast<uint32_t*>(keepBuf), endPos, current,
                                                     static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry))) != 0) {
                    accepted = true;
                }

                if (accepted) {
                    const uint32_t* hitWords = reinterpret_cast<const uint32_t*>(hitBuf);
                    const uint32_t* keepWords = reinterpret_cast<const uint32_t*>(keepBuf);
                    outResult[0] = hitWords[16];
                    outResult[1] = hitWords[17];
                    outResult[2] = hitWords[18];
                    outResult[3] = hitWords[19];
                    outResult[4] = keepWords[0];
                    outResult[5] = keepWords[1];
                    outResult[6] = keepWords[2];
                    outResult[7] = keepWords[3];
                    outResult[8] = static_cast<uint32_t>(entry[0]);
                    outResult[9] = static_cast<uint32_t>(entry[1]);
                    found = accepted;
                }
            }
        }
    }

    return found;
}

// Exact port of ClipCollisionFinderFarPlane (RETAIL MANAGER 0x402AD9D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1670 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderFarPlane is hookable
inline int32_t ClipCollisionFinderFarPlane(int32_t rayCtx, const float* startPos, const float* endPos,
                                           const int32_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderFarPlane, rayCtx, startPos, endPos, finder);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    if (finderObj->capacity < count)
        count = finderObj->capacity;
    if (count == 0)
        return 0;
    const int32_t* entries = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr));
    const uintptr_t rayCtxP = static_cast<uintptr_t>(static_cast<uint32_t>(rayCtx));
    float bestPos[4];
    std::memcpy(bestPos, startPos, 16);
    int32_t hitCount = 0;
    for (int i = 0; i < count; i++) {
        if (entries[i * 2] != 0) {
            if (::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(rayCtxP), bestPos, endPos,
                                           const_cast<std::int32_t*>(&entries[i * 2]))) {
                hitCount++;
                std::memcpy(bestPos, reinterpret_cast<const ::manager::CollisionPoint*>(rayCtxP)->hitPoint, 16);
            }
        }
    }
    return hitCount > 0 ? 1 : 0;
}

// Exact port of ClipCollisionFinderFarPlane4D (RETAIL MANAGER 0x402ADAB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1750 -- the entry array is finder+0x0C
// UPGRADED: mods -- ClipCollisionFinderFarPlane4D is hookable
inline int32_t ClipCollisionFinderFarPlane4D(int32_t rayCtx, const float* startPos, const float* endPos,
                                             const int32_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderFarPlane4D, rayCtx, startPos, endPos, finder);
    extern int32_t transformCollisionPoint(float*, const int32_t*, const float*, int32_t);
    using ::kernel::ps2mem::ps2ptr;
    int32_t count = finder[0];
    if (finder[1] < count)
        count = finder[1];  // 402adae4 slt / movn
    if (count == 0)
        return 0;
    uint32_t entry = static_cast<uint32_t>(finder[3]);  // 402adaf0 lw s0,12(a3)
    uint8_t* const ctx = ps2ptr<uint8_t>(static_cast<uint32_t>(rayCtx));
    alignas(16) float pos[4];        // sp+0
    alignas(16) float local[4];      // sp+16
    std::memcpy(pos, startPos, 16);  // 402adaf4 lq / 402adb00 sq
    int32_t hitCount = 0;            // s4
    uint32_t last = 0;               // s3
    for (int32_t n = count; n > 0; --n, entry += 8u) {
        const int32_t* const e = ps2ptr<int32_t>(entry);
        if (e[0] == 0)
            continue;
        transformCollisionPoint(local, e, pos, 1);                                           // 402adb1c
        if (::manager::ClipCollisionDB(ctx, local, endPos, const_cast<int32_t*>(e)) != 0) {  // 402adb30
            ++hitCount;
            last = entry;
            std::memcpy(pos, ctx + 0x40, 16);  // 402adb40 lq v0,64(s2)
        }
    }
    if (last != 0) {
        reinterpret_cast<int32_t*>(ctx)[0] = ps2ptr<int32_t>(last)[0];  // 402adb64..68
        reinterpret_cast<int32_t*>(ctx)[1] = ps2ptr<int32_t>(last)[1];  // 402adb6c..70
    }
    return hitCount != 0 ? 1 : 0;  // sltu v0,zero,s4
}

inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionEdgePointerVertexPoint (RETAIL MANAGER 0x402AECC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A24A0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionEdgePointerVertexPoint is hookable
inline void GetCollisionEdgePointerVertexPoint(int32_t* out, const int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgePointerVertexPoint, out, edgeInfo);
    uint32_t packed = static_cast<uint32_t>(edgeInfo[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // 400f24a4/24ac/24d8 and s1 = s1 & 0x00ffffff
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) &
                        ::manager::kCollisionSurfGroupMask;  // 400f24d4 srl s0,s1,24 ; 400f24dc andi 0x7f
    int32_t edgeIdx = edgeInfo[2];                           // 400f24e4 lw s4,8(s2)
    ::manager::LayoutClass* lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])))));  // 400f24e0 jal ; a0 = lw 0(s2)

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {  // 400f2514 bgez v0 (plain BGEZ, rt=1)
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
        uint32_t surfTable = collData->groups.get()[groupIdx].multiDepSurfaceSlots.addr;
        // 400f24e8 t5 = surfIdx<<2 ; 400f255c addu v0,t5,v0 ; 400f2560 lw t3,0(v0)
        int32_t vertSurfIdx = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(surfIdx * 4u + surfTable));
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }
    out[0] = vertPtrs[edgeIdx];
    out[1] = vertPtrs[kEdgeNextVertex[edgeIdx]];
}

// Exact port of GetCollisionEdgePointerOtherSideCollisionEdge (PREVIEW MANAGER 0x402A26F8):
// UPGRADED: mods -- GetCollisionEdgePointerOtherSideCollisionEdge is hookable
inline int32_t GetCollisionEdgePointerOtherSideCollisionEdge(int32_t* out, const int32_t* edgeInfo) {
    AOM_MOD_HOOK(GetCollisionEdgePointerOtherSideCollisionEdge, out, edgeInfo);
    int32_t otherSide[4];  // sp+0
    int32_t midEntry[4];   // sp+16
    int32_t nextOther[4];  // sp+32

    if (GetCollisionEdgePointerOtherSideDBData(otherSide, edgeInfo)) {
        int32_t edgeIdx = 0;
        int32_t nextIdx = 0;
        do {
            midEntry[0] = otherSide[0];
            midEntry[1] = otherSide[1];
            midEntry[2] = edgeIdx;  // 0x400F2748 sw s2,8(s1): the edge OtherSideDBData reads at +8
            nextIdx = edgeIdx + 1;

            if (GetCollisionEdgePointerOtherSideDBData(nextOther, midEntry) && nextOther[0] == edgeInfo[0] &&
                nextOther[1] == edgeInfo[1]) {
                out[2] = edgeIdx;
                out[0] = midEntry[0];
                out[1] = midEntry[1];
                return 1;
            }
            edgeIdx = nextIdx;
        } while (nextIdx < 3);
    }

    out[0] = edgeInfo[0];
    out[1] = edgeInfo[1];
    out[2] = edgeInfo[2];
    return 0;
}

inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of GetCollisionEdgePositionWithS (RETAIL MANAGER 0x402AF2A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2A98 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionEdgePositionWithS is hookable
inline void GetCollisionEdgePositionWithS(float* outPos, const int32_t* edgeInfo, float s) {
    AOM_MOD_HOOK(GetCollisionEdgePositionWithS, outPos, edgeInfo, s);
    uint32_t packed = static_cast<uint32_t>(edgeInfo[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;  // 400f2ae8 and s1,s1,0x00ffffff
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) &
                        ::manager::kCollisionSurfGroupMask;  // 400f2ae4 srl s0,s1,24 ; 400f2aec andi 0x7f
    int32_t edgeIdx = edgeInfo[2];                           // 400f2af4 lw s4,8(s2)
    ::manager::LayoutClass* lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])))));  // 400f2af0 jal ; a0 = lw 0(s2)

    alignas(16) int32_t vertPtrs[4] = {};
    if (static_cast<int32_t>(packed) < 0) {  // 400f2b24 bgez v1 (plain BGEZ, rt=1)
        collGetVertexPoints3Comp(vertPtrs, nullptr, lc, groupIdx, surfIdx);
    } else {
        ::manager::CollisionDbHeader* collData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
        uint32_t surfTable = collData->groups.get()[groupIdx].multiDepSurfaceSlots.addr;
        // 400f2af8 t5 = surfIdx<<2 ; 400f2b6c addu v0,t5,v0 ; 400f2b70 lw t3,0(v0)
        int32_t vertSurfIdx = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(surfIdx * 4u + surfTable));
        collGetVertexPoints3Full(
            vertPtrs, nullptr,
            static_cast<int>(static_cast<int32_t>(lc->collisionWork) +
                             static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints))),
            static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(lc->collisionWork)->groups),
            static_cast<int>(static_cast<int32_t>(lc->nodeMatrices4.addr)),
            static_cast<int>(static_cast<int32_t>(collData->groups.addr)),
            static_cast<int>(static_cast<int32_t>(collData->vertexGroupLists.addr)),
            static_cast<int>(static_cast<int32_t>(collData->cornerSurfaces.addr) +
                             static_cast<int32_t>(vertSurfIdx) * 0x40));
    }

    const float* edgeStart = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vertPtrs[edgeIdx]));
    const float* edgeEnd =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(vertPtrs[kEdgeNextVertex[edgeIdx]]));

    // 400f2bb8..400f2bd0: vf7.x = s; vsubbc.w.x vf8,vf0,vf7; vmulabc.x ACC,vf5,vf7; vmaddbc.w vf9,vf6,vf8.
    const ::vu0::vec4f vf7 = {s, 0.0f, 0.0f, 0.0f};
    ::vu0::vec4f vf8 = {0.0f, 0.0f, 0.0f, 0.0f};
    vf8.w = ::vu0::vsubbc_x(::vu0::VF00, vf7).w;
    ::vu0::store(outPos, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(edgeStart), vf7), ::vu0::load(edgeEnd), vf8));
}

// Exact port of GetCollisionVariableXZSurfPosition (PREVIEW MANAGER 0x402A2C18)
// UPGRADED: mods -- GetCollisionVariableXZSurfPosition is hookable
inline void GetCollisionVariableXZSurfPosition(float* out, const int32_t* collResult) {
    AOM_MOD_HOOK(GetCollisionVariableXZSurfPosition, out, collResult);
    ::manager::LayoutClass* layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])))));
    const float* mat = ::kernel::ps2mem::ps2ptr<const float>(layoutClass->nodeMatrices2.addr);
    const float* localPos = reinterpret_cast<const float*>(collResult + 4);
    // 400f2c54..400f2c64: vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w vf10 ; sqc2
    ::vu0::store(out, ::vu0::mat4_mul_vec4(::vu0::load(mat), ::vu0::load(mat + 4), ::vu0::load(mat + 8),
                                           ::vu0::load(mat + 12), ::vu0::load(localPos)));
}

// Exact port of MakeGeometryPointerCollisionInfo (PREVIEW MANAGER 0x402A2C90):
// UPGRADED: mods -- MakeGeometryPointerCollisionInfo is hookable
// UNRECOVERABLE: the cross-pool ARGUMENT ORDER.  PS2 EABI draws the three GPR slots (a0/a1/a2)
//   and the two FP slots (f12/f13) from independent register pools, so (floats..., pointers...)
//   and (pointers..., floats...) compile to byte-identical PS2 code.  Which operand is which is
//   NOT ambiguous and was read from the image, 0x400F2C98..0x400F2CF8 -- only their ORDER is.
//   CHOICE (a choice, not a derivation): floats FIRST.  Tie-breaker: it is the order this
//   definition and its sibling declaration already use, and the
//   order the tree's other cross-pool imports settled on (DebugDispCollisionDBColor and
//   DebugDispCollisionDBShine in clip_finder/slide_collision_finder.h, SendCharaAttackMsg).  The
//   floats-last spelling that stood in gamecore/script/scr_condition/scr_condition_decls.h:197
//   was retired onto this one 2026-09-11; every call site must agree with this choice, because
//   the two pools are NOT independent on the x64 host.
inline void MakeGeometryPointerCollisionInfo(float param1, float param2, ::manager::GeometryPointer* out,
                                             const float* localPos, const int32_t* collResult) {
    AOM_MOD_HOOK(MakeGeometryPointerCollisionInfo, param1, param2, out, localPos, collResult);
    using namespace vu0;

    out->s = param1;
    out->t = param2;
    out->object = collResult[0];
    out->parentNodeId = collResult[1];

    if (collResult[1] < 0) {
        ::manager::LayoutClass* layoutClass = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(collResult[0])))));  // 400f2cd0 jal; a0 = lw 0(s1)
        out->state = 2;

        const uint8_t* resultBytes = reinterpret_cast<const uint8_t*>(collResult);
        uint8_t nodeIndex = resultBytes[7] & ::manager::kCollisionSurfGroupMask;

        // v0 = GetLayoutClass result, live from 400f2cd0 through 400f2d20 (400f2ce8 only reads it).
        ::manager::LayoutClass* const lcAddr = layoutClass;
        const ::kernel::Mat4* const nodeMat = &lcAddr->nodeMatrices10.get()[nodeIndex];

        // VU0 matrix×vector: worldPos = nodeMatrix × localPos
        vec4f vf8 = load(localPos);
        vec4f vf14 = load(nodeMat->m[0]);
        vec4f vf15 = load(nodeMat->m[1]);
        vec4f vf16 = load(nodeMat->m[2]);
        vec4f vf17 = load(nodeMat->m[3]);

        vec4f acc = vmulabc_x(vf14, vf8);        // 400f2d0c vmulabc.xyzw.x  ACC,vf14,vf8
        acc = vmaddabc_y(acc, vf15, vf8);        // 400f2d10 vmaddabc.xyzw.y ACC,vf15,vf8
        acc = vmaddabc_z(acc, vf16, vf8);        // 400f2d14 vmaddabc.xyzw.z ACC,vf16,vf8
        vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // 400f2d18 vmaddbc.xyzw.w  vf10,vf17,vf8
        store(out->position, vf10);              // 400f2d1c sqc2 vf10,0(a0)

        vec4f vf5 = load(out->position);     // 400f2d24 lqc2 vf5,0(a0)
        vec4f vf6 = load(lcAddr->invScale);  // 400f2d28 lqc2 vf6,0(v0)
        vf6 = vmul(vf5, vf6);                // 400f2d2c vmul.xyz
        vf5.x = vf6.x;
        vf5.y = vf6.y;
        vf5.z = vf6.z;
        store(out->position, vf5);  // 400f2d30 sqc2 vf5,0(a0)
    } else {
        out->state = 3;
    }
}

// Exact port of GetGeometryPointerCollisionSurfSTPosition (PREVIEW MANAGER 0x402A2D90)
// UPGRADED: mods -- GetGeometryPointerCollisionSurfSTPosition is hookable
inline int32_t GetGeometryPointerCollisionSurfSTPosition(float* sOut, float* tOut, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(GetGeometryPointerCollisionSurfSTPosition, sOut, tOut, geo);
    if (!CheckLegalCollisionGP(reinterpret_cast<::manager::GeometryPointer*>(geo)))
        return -1;
    *sOut = geo->s;
    *tOut = geo->t;
    return 0;
}

extern "C" void aomcc_collGroup_execCallback(std::uint32_t ps2CodeWord, std::int32_t entry,
                                             std::int32_t param);  // link_bridges.h
// Exact port of GetCollisionDBOneObjCallBack (RETAIL MANAGER 0x402AF600)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2DF8 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBOneObjCallBack is hookable
// The group count is re-read only after a group that was not skipped (0x400F2ECC / 0x400F2F04
// `lw v1,4(s4)`; the +4 == 0 skip at 0x400F2E6C branches past both); the independent count is
// re-read after every callback (0x400F2EB4).
inline void GetCollisionDBOneObjCallBack(int32_t objHandle, std::uint32_t cbWord, int32_t cbParam) {
    AOM_MOD_HOOK(GetCollisionDBOneObjCallBack, objHandle, cbWord, cbParam);
    // The callback word is a PS2 code address (`jalr ra,s8`); its a0 records at sp / sp+0x10 are
    // handed on as 32-bit addresses, so they live in the low-4GB arena.
    static thread_local const std::uintptr_t s_entry = ::kernel::ps2mem::createPartition(0x20, 0x10);
    int32_t* const entryA = reinterpret_cast<int32_t*>(s_entry);         // sp
    int32_t* const entryB = reinterpret_cast<int32_t*>(s_entry + 0x10);  // sp+0x10

    ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // 400f2e2c
    if (static_cast<int8_t>(lc->collisionActive) == 0)
        return;  // 400f2e38 / 400f2e3c beql
    if (lc->collisionEnable == 0)
        return;  // 400f2e44 / 400f2e48 beq

    ::manager::CollisionDbHeader* const collData =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
    int32_t groupCount = static_cast<int32_t>(static_cast<uint32_t>(collData->groupCount));  // 400f2e58
    if (groupCount <= 0)
        return;                                                             // 400f2e5c blez
    const ::manager::CollisionDbGroup* surfGroup = collData->groups.get();  // 400f2e60

    int32_t gi = 0;
    do {
        if (surfGroup->vertices.addr != 0) {    // 400f2e68 / 400f2e6c beql
            if (surfGroup->surfaceCount > 0) {  // 400f2e74..400f2e80
                int32_t si = 0;
                do {
                    entryA[0] = objHandle;  // 400f2ea0
                    entryA[1] =
                        static_cast<int32_t>(::manager::kCollisionSurfInGroup |
                                             (static_cast<uint32_t>(gi) << ::manager::kCollisionSurfGroupShift) |
                                             static_cast<uint32_t>(si));  // 400f2e88..400f2e9c
                    ++si;                                                 // 400f2e98
                    aomcc_collGroup_execCallback(
                        cbWord,
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entryA))),
                        cbParam);  // 400f2eac (a0 = sp)
                } while (si < surfGroup->surfaceCount);  // 400f2eb4
            }

            const int32_t depCount = surfGroup->multiDepSurfaceCount;  // 400f2ec4
            for (int32_t si = 0; si < depCount; ++si) {
                entryB[0] = objHandle;  // 400f2eec
                entryB[1] = static_cast<int32_t>((static_cast<uint32_t>(gi) << ::manager::kCollisionSurfGroupShift) |
                                                 static_cast<uint32_t>(si));  // 400f2edc
                aomcc_collGroup_execCallback(
                    cbWord,
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entryB))),
                    cbParam);  // 400f2ef0 (a0 = sp+16)
            }
            groupCount = static_cast<int32_t>(static_cast<uint32_t>(collData->groupCount));  // 400f2ecc / 400f2f04
        }
        ++gi;         // 400f2f08 / 400f2e70
        ++surfGroup;  // 400f2f14
    } while (gi < groupCount);  // 400f2f0c / 400f2f10
}

// Exact port of GetCollisionDBGroupCallBack (RETAIL MANAGER 0x402AF750)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2F48 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBGroupCallBack is hookable
inline void GetCollisionDBGroupCallBack(int32_t groupHead, std::uint32_t cbWord, int32_t cbParam) {
    AOM_MOD_HOOK(GetCollisionDBGroupCallBack, groupHead, cbWord, cbParam);
    // The callback word is a PS2 code address, run through the link seam. Its a0 is the 8-byte
    // collision result at sp / sp+0x10, which the callbacks hand to GetCollisionDBAttributeAdr as
    // a 32-bit address, so the two records live in the low-4GB arena.
    static thread_local const std::uintptr_t s_entry = ::kernel::ps2mem::createPartition(0x20, 0x10);
    int32_t* const entryA = reinterpret_cast<int32_t*>(s_entry);         // sp
    int32_t* const entryB = reinterpret_cast<int32_t*>(s_entry + 0x10);  // sp+0x10

    int32_t node = ::kernel::isysGroupForFirst(static_cast<uint32_t>(groupHead));  // 400f2f7c jal
    int32_t lastObj = 0;                                                           // 400f2f8c sw zero,32(sp)
    while (node != 0) {                                                            // 400f2f88 beq / 400f30a4 bnel
        // 400f2f90 / 400f30a8 lw v0,0(s6), stashed to sp+32 at 400f2fa0: node->obj, folded into the host iterator
        lastObj = node;
        ::manager::LayoutClass* lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastObj)))));  // 400f2f9c jal
        if (static_cast<int8_t>(lc->collisionActive) != 0 && lc->collisionEnable != 0) {
            ::manager::CollisionDbHeader* collData =
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr));
            int32_t groupCount =
                static_cast<int32_t>(static_cast<uint32_t>(collData->groupCount));  // 400f2fcc lw v1,4(s4)
            const ::manager::CollisionDbGroup* surfGroup = collData->groups.get();  // 400f2fd4 lw s2,8(s4)

            for (int32_t groupIdx = 0; groupIdx < groupCount; ++groupIdx, ++surfGroup) {
                if (surfGroup->vertices.addr == 0)
                    continue;

                if (surfGroup->surfaceCount > 0) {
                    int32_t surfIdx = 0;
                    do {
                        int32_t* const entry = entryA;
                        entry[0] = lastObj;  // 400f3024 sw v0,0(sp)
                        entry[1] = static_cast<int32_t>(
                            ::manager::kCollisionSurfInGroup |
                            (static_cast<uint32_t>(groupIdx) << ::manager::kCollisionSurfGroupShift) |
                            static_cast<uint32_t>(surfIdx));
                        ++surfIdx;  // 400f3008 addiu s0,s0,1
                        aomcc_collGroup_execCallback(cbWord,
                                                     static_cast<std::int32_t>(static_cast<std::uint32_t>(
                                                         reinterpret_cast<std::uintptr_t>(entry))),
                                                     cbParam);  // 400f3020 jalr ra,s8 (a0 = sp)
                    } while (surfIdx < surfGroup->surfaceCount);
                }

                int32_t fullCount = surfGroup->multiDepSurfaceCount;
                for (int32_t surfIdx = 0; surfIdx < fullCount; ++surfIdx) {
                    int32_t* const entry = entryB;
                    entry[0] = lastObj;               // 400f3070 sw v0,16(sp)
                    entry[1] = static_cast<int32_t>(  // 400f304c sll s3,s5,24 ; or
                        (static_cast<uint32_t>(groupIdx) << ::manager::kCollisionSurfGroupShift) |
                        static_cast<uint32_t>(surfIdx));
                    aomcc_collGroup_execCallback(
                        cbWord,
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),
                        cbParam);  // 400f306c jalr ra,s8 (a0 = sp+16)
                }
                groupCount = static_cast<int32_t>(static_cast<uint32_t>(collData->groupCount));  // 400f3080 / 400f3040
            }
        }
        node = ::kernel::isysGroupForNext(node);  // 400f3098 jal, a1 = 0
    }

    if (lastObj != 0) {                       // 400f30b0 beq v0,zero
        ::kernel::isysGroupForExit(lastObj);  // 400f30b8 jal, a1 = 0
    }
}

// Exact port of ChangeCollisionResourceAttribute (PREVIEW MANAGER 0x402A3108):
// UPGRADED: mods -- ChangeCollisionResourceAttribute is hookable
inline void ChangeCollisionResourceAttribute(int32_t obj, uint64_t mask1, uint64_t match1, uint64_t mask2,
                                             uint64_t match2, uint64_t clearMask, uint64_t setMask) {
    AOM_MOD_HOOK(ChangeCollisionResourceAttribute, obj, mask1, match1, mask2, match2, clearMask, setMask);
    uint8_t* objPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj));
    ::manager::CollisionDbHeader* const header = reinterpret_cast<::manager::CollisionDbHeader*>(objPtr);
    int32_t count = header->attributeCount;
    uint64_t* arrayPtr = ::kernel::ps2mem::ps2ptr<uint64_t>(  // 400f3118 lw t3,52(a0)
        static_cast<uint32_t>(header->attributes.addr));

    // Iterate from count-1 down to 0
    for (int i = count - 1; i >= 0; i--) {
        uint64_t* attrPtr = arrayPtr + (i * 2);  // stride = 2 x uint64 = 16 bytes
        uint64_t attr = *attrPtr;

        // Check both mask conditions
        if (((attr & mask1) == match1) && ((attr & mask2) == match2)) {
            // Apply clear mask and set mask
            *attrPtr = (attr & ~clearMask) | setMask;
        }
    }
}

// Exact port of CheckCollisionInsideOfObjectBoundary (RETAIL MANAGER 0x402AFC20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3418 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- CheckCollisionInsideOfObjectBoundary is hookable
inline int CheckCollisionInsideOfObjectBoundary(float margin, const uint8_t* obj, const float* position) {
    AOM_MOD_HOOK(CheckCollisionInsideOfObjectBoundary, margin, obj, position);
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutClass(const_cast<uint8_t*>(obj)))));

    if (lc->collisionEnable == 0)
        return 0;  // 400f3438 lb 440 ; 343c beq -> v0 = 0
    if (static_cast<int8_t>(lc->collisionActive) == 0)
        return 0;  // 400f3444 lb 443 ; 3448 beql -> v0 = 0

    const uint32_t colRes = lc->collisionData.addr;
    const float scale = lc->scale[0];  // 400f3454 lwc1 f1,144(a0)
    ::manager::CollisionDbHeader* const colData =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(colRes)->header20.addr));  // 400f3458 lw v0,32(v1)
    const uint32_t posPtr = lc->posPtr.addr;                                      // 400f345c lw a0,308(a0)
    const float bound = colData->boundRadius;                                     // 400f3460 lwc1 f0,44(v0)
    const float radius = ::vu0::ps2_fadd(::vu0::ps2_fmul(bound, scale), margin);  // 400f3464 mul.s ; 400f3468 add.s

    const float* origin = ::kernel::ps2mem::ps2ptr<const float>(posPtr);         // 400f3470 lqc2 vf6,0(a0)
    ::vu0::vec4f vf7 = ::vu0::vsub(::vu0::load(position), ::vu0::load(origin));  // 400f346c..3474 vsub.xyzw
    vf7 = ::vu0::vmul(vf7, vf7);                                                 // vmul.xyz
    vf7.x = ::vu0::vaddbc_y(vf7, vf7).x;                                         // vaddbc.x.y
    vf7.x = ::vu0::vaddbc_z(vf7, vf7).x;                                         // vaddbc.x.z
    return (vf7.x < ::vu0::ps2_fmul(radius, radius)) ? 1 : 0;  // 400f348c mul.s ; 3490 c.olt.s ; 3494 bc1t
}

inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group, unsigned int surf);
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2, int t3);
// Exact port of dispVuCollisionDB (RETAIL MANAGER 0x402AB358)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F048 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- dispVuCollisionDB is hookable
inline void dispVuCollisionDB(const int32_t* collData, int32_t* outVerts) {
    AOM_MOD_HOOK(dispVuCollisionDB, collData, outVerts);
    const int32_t packed = collData[1];  // lw s1,4(s2)
    const int32_t group = (static_cast<uint32_t>(packed) >> ::manager::kCollisionSurfGroupShift) &
                          ::manager::kCollisionSurfGroupMask;          // srl 24 / andi 0x7f
    const int32_t surf = packed & ::manager::kCollisionSurfIndexMask;  // and 0x00ffffff
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collData[0])));  // jal 0x4026f1a0 -> t1

    alignas(16) int32_t ptrs[4] = {};  // sp+0x00/04/08
    std::memset(ptrs, 0, sizeof(int32_t) * (4));

    if (packed >= 0) {                                                     // bgez v1 -> 0x400ef0d0
        const int32_t collWork = static_cast<int32_t>(lc->collisionWork);  // lw v0,32(t2)      (t2 = lc+0x154)
        ::manager::CollisionDbHeader* const collDb = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.addr);
        const int32_t multiDepVerts = collWork + 0x28;  // addiu a2,v0,40
        const int32_t workGroups =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(collWork))
                ->groups;
        const int32_t dbGroups = static_cast<int32_t>(collDb->groups.addr);
        const int32_t cornerSurfaces = static_cast<int32_t>(collDb->cornerSurfaces.addr);
        const int32_t nodeMatrices = static_cast<int32_t>(lc->nodeMatrices4.addr);
        const int32_t vertexGroupLists = static_cast<int32_t>(collDb->vertexGroupLists.addr);
        const int32_t row = static_cast<int32_t>(
            collDb->groups.get()[group].multiDepSurfaceSlots.addr);  // addu t3,t3,t1 ; lw v0,84(t3)
        const int32_t cornerSurface =
            cornerSurfaces + (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(surf * 4 + row))
                              << 6);  // lw t3,0(v0) ; sll 6 ; addu t4
        collGetVertexPoints3Full(ptrs, nullptr, multiDepVerts, workGroups, nodeMatrices, dbGroups, vertexGroupLists,
                                 cornerSurface);  // jal 0x40291798
    } else {
        collGetVertexPoints3Comp(ptrs, nullptr,
                                 lc,  // jal 0x40290300
                                 static_cast<unsigned int>(group), static_cast<unsigned int>(surf));
    }

    std::memcpy(outVerts, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptrs[0])),
                16);  // lq v0,0(v1) ; sq v0,0(s3)
    std::memcpy(outVerts + 4, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptrs[1])),
                16);  // lq v1,0(a0) ; sq v1,16(s3)
    std::memcpy(outVerts + 8, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ptrs[2])),
                16);  // lq v0,0(a1) ; sq v0,32(s3)
}

// Exact port of DebugDispCollisionEdge (RETAIL MANAGER 0x402A8DC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029CB18 -- layout class: collision data +0x17C -> +0x184 (in DebugDispCollisionDBEdge)
// UPGRADED: mods -- DebugDispCollisionEdge is hookable
inline void DebugDispCollisionEdge(const int32_t* edgeData, int count) {
    AOM_MOD_HOOK(DebugDispCollisionEdge, edgeData, count);
    if (!edgeData || count <= 0)
        return;
    for (int i = 0; i < count; i++) {
        const int32_t* edge = edgeData + i * 4;
        if (edge[0] == 0)
            continue;
        // Each edge: [handle, packed, edgeIdx, extra]
        // Delegate to DebugDispCollisionDBEdge for the actual line drawing
        DebugDispCollisionDBEdge(edge, edge[2]);
    }
}

// Exact port of ReleaseCollisionWork (PREVIEW MANAGER 0x4029F350):
// UPGRADED: mods -- ReleaseCollisionWork is hookable
inline void ReleaseCollisionWork(int32_t* work_ptr) {
    AOM_MOD_HOOK(ReleaseCollisionWork, work_ptr);
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*work_ptr)));
    *work_ptr = 0;  // 400ef368 sw zero,0(s0)
}

inline int32_t transformCollisionPoint(float*, const int32_t*, const float*, int32_t);
// Exact port of GetCollisionDBCurrentPointOnLastPlane (PREVIEW MANAGER 0x4029FEA8):
// UPGRADED: mods -- GetCollisionDBCurrentPointOnLastPlane is hookable
inline int32_t GetCollisionDBCurrentPointOnLastPlane(float* outPoint, const int32_t* collisionDB,
                                                     const float* currentPoint) {
    AOM_MOD_HOOK(GetCollisionDBCurrentPointOnLastPlane, outPoint, collisionDB, currentPoint);
    return transformCollisionPoint(outPoint, collisionDB, currentPoint, 0);
}

// Exact port of GetCollisionResource (PREVIEW MANAGER 0x402a3160):
// UPGRADED: mods -- GetCollisionResource is hookable
inline int GetCollisionResource(int collClassPtr) {
    AOM_MOD_HOOK(GetCollisionResource, collClassPtr);
    return static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetEntryLoadSlot>(
                                                               static_cast<std::uint32_t>(collClassPtr))
                                                               ->result))
                                ->header20.addr);
}

inline int32_t GetRayVolumeUncollisionPoint(float* outPoint, const float* startPos, const float* endPos,
                                            const float* refPos, float probeScale, int32_t fwd0, int32_t fwd1,
                                            int32_t fwd2, int32_t fwd3, int32_t fwd4, int32_t fwd5);

// Exact port of GetRayVolumeUncollisionPointForCamera (PREVIEW MANAGER 0x402A3170)
// UPGRADED: mods -- GetRayVolumeUncollisionPointForCamera is hookable
inline int32_t GetRayVolumeUncollisionPointForCamera(float* outPoint, const float* startPos, const float* endPos,
                                                     const float* refPos, float probeScale, int32_t fwd0,
                                                     int32_t userArg) {
    AOM_MOD_HOOK(GetRayVolumeUncollisionPointForCamera, outPoint, startPos, endPos, refPos, probeScale, fwd0, userArg);
    return GetRayVolumeUncollisionPoint(
        outPoint, startPos, endPos, refPos, probeScale, fwd0,
        static_cast<int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::objfilter)),  // t1: objfilter (PS2 word)
        0, 0,                                                   // t2/t3 @0x400f3184/8c
        static_cast<int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::cameraUncollisionJudge)),  // stack0 (jal delay @0x400f3198)
        userArg);                                                            // stack8 = incoming t1
}

inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);  // 0x402A0860, inlined by the judges

// Exact port of cameraUncollisionJudge (RETAIL MANAGER 0x402AA500)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E128 -- layout class: collision data +0x17C -> +0x184 (in GetCollisionDBAttributeAdr)
// UPGRADED: mods -- cameraUncollisionJudge is hookable
inline int32_t cameraUncollisionJudge(void* paramPtr, void* userArg) {
    AOM_MOD_HOOK(cameraUncollisionJudge, paramPtr, userArg);
    const int32_t* param = reinterpret_cast<const int32_t*>(paramPtr);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    uint64_t hi = mat & ::manager::kCollisionAttrEtcMask;      // 0xF800<<20
    uint64_t mid = mat & ::manager::kCollisionAttrActionMask;  // 0x7C00<<16
    if (hi == ::manager::kCollisionEtcHorseOnlyStop)
        return 0;  // 0x8000<<18 @0x400ee23c
    if (hi == ::manager::kCollisionEtcHorseStopPasThrough)
        return 0;  // 0xB800<<20 @0x400ee24c
    if (hi == ::manager::kCollisionEtcHorseAt)
        return 0;  // 0xC000<<18 @0x400ee25c
    if (hi == ::manager::kCollisionEtcHorseAt2)
        return 0;  // 0xA000<<19 @0x400ee26c
    if (hi == ::manager::kCollisionEtcArrowThrough)
        return 0;  // 0xE000<<18 @0x400ee27c
    if (mid == ::manager::kCollisionActHorseJump)
        return 0;  // lui 0x0400 @0x400ee284
    if (mid == ::manager::kCollisionActJumpWall)
        return 0;  // @0x400ee28c
    if (mid == ::manager::kCollisionActFallWall)
        return 0;  // @0x400ee294
    if (mid == ::manager::kCollisionActFlyWall)
        return 0;  // bne @0x400ee29c
    return 1;      // delay v0=1 @0x400ee2a0
}

// Exact port of CollisionPlaneJudgeCallbackParticle (RETAIL MANAGER 0x402AA6A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E2C8 -- layout class: collision data +0x17C -> +0x184 (in GetCollisionDBAttributeAdr)
// UPGRADED: mods -- CollisionPlaneJudgeCallbackParticle is hookable
inline bool CollisionPlaneJudgeCallbackParticle(const int32_t* param) {
    AOM_MOD_HOOK(CollisionPlaneJudgeCallbackParticle, param);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    return (mat & ::manager::kCollisionAttrEtcMask) != ::manager::kCollisionEtcArrowThrough;
}

// Exact port of CollisionPlaneJudgeCallbackArrow (RETAIL MANAGER 0x402AA7D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E3F8 -- layout class: collision data +0x17C -> +0x184 (in GetCollisionDBAttributeAdr)
// UPGRADED: mods -- CollisionPlaneJudgeCallbackArrow is hookable
inline int32_t CollisionPlaneJudgeCallbackArrow(const int32_t* param) {
    AOM_MOD_HOOK(CollisionPlaneJudgeCallbackArrow, param);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    uint64_t hi = mat & ::manager::kCollisionAttrEtcMask;      // 0xF800<<20
    uint64_t cam = mat & ::manager::kCollisionAttrCamOptMask;  // 0xF000<<30
    uint64_t mid = mat & ::manager::kCollisionAttrActionMask;  // 0x7C00<<16

    if (hi == ::manager::kCollisionEtcArrowThrough)
        return 0;  // 0x400ee524
    if (mid == ::manager::kCollisionActGripWall)
        return 0;  // 0x400ee530
    if (mid == ::manager::kCollisionActJumpWall)
        return 0;  // 0x400ee538
    if (mid == ::manager::kCollisionActFallWall)
        return 0;  // 0x400ee540
    if (mid == ::manager::kCollisionActFlyWall)
        return 0;  // 0x400ee548 (beql)
    if (hi == ::manager::kCollisionEtcHorseAt)
        return 0;  // 0xC000<<18 @0x400ee558
    if (hi == ::manager::kCollisionEtcHorseAt2)
        return 0;  // 0xA000<<19 @0x400ee568
    if (hi == ::manager::kCollisionEtcHorseOnlyStop)
        return 0;  // 0x8000<<18 @0x400ee578
    if (hi == ::manager::kCollisionEtcHorseStopPasThrough)
        return 0;  // 0xB800<<20 @0x400ee588
    if (hi == ::manager::kCollisionEtcMizo)
        return 0;  // 0x8000<<16 @0x400ee598
    if (hi == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;  // 0xA000<<18 @0x400ee5a8 (v1 already 0)
    if (cam != ::manager::kCollisionCamOptLeave)
        return 1;  // 0x8000<<28 @0x400ee5b8
    return 0;      // 0x400ee5c0
}

// Exact port of CollisionPlaneJudgeCallbackCameraMove (RETAIL MANAGER 0x402AA9D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E5E8 -- also rejects camera class 0x8000<<30 and the 0x6C/0x24 attribute codes
// UPGRADED: mods -- CollisionPlaneJudgeCallbackCameraMove is hookable
inline int32_t CollisionPlaneJudgeCallbackCameraMove(void* paramPtr, void* userArg) {
    AOM_MOD_HOOK(CollisionPlaneJudgeCallbackCameraMove, paramPtr, userArg);
    const int32_t* param = reinterpret_cast<const int32_t*>(paramPtr);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    uint64_t hi = mat & ::manager::kCollisionAttrEtcMask;
    uint64_t mid = mat & ::manager::kCollisionAttrActionMask;
    uint64_t cam = mat & ::manager::kCollisionAttrCamOptMask;
    if (hi == ::manager::kCollisionEtcCameraOnlyStop)
        return 1;
    if (cam == ::manager::kCollisionCamOptCameraOnlyThrough)
        return 0;
    if (mid == ::manager::kCollisionActGripWall || mid == ::manager::kCollisionActJumpWall ||
        mid == ::manager::kCollisionActFallWall || mid == ::manager::kCollisionActFlyWall ||
        mid == ::manager::kCollisionActBirdWall || mid == ::manager::kCollisionActThruByRolling)
        return 0;
    if (hi == ::manager::kCollisionEtcHorseAt || hi == ::manager::kCollisionEtcHorseAt2 ||
        hi == ::manager::kCollisionEtcHorseOnlyStop || hi == ::manager::kCollisionEtcHorseStopPasThrough ||
        hi == ::manager::kCollisionEtcMizo)
        return 0;
    return (cam != ::manager::kCollisionCamOptLeave) ? 1 : 0;
}

// Exact port of CollisionPlaneJudgeCallbackCameraVisibility (RETAIL MANAGER 0x402AABD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E7D0 -- camera classes 0xD000<<30 and 0x8000<<30 and the 0x6C/0x24 codes occlude; 0xA000<<18 no longer accepts early
// UPGRADED: mods -- CollisionPlaneJudgeCallbackCameraVisibility is hookable
inline int32_t CollisionPlaneJudgeCallbackCameraVisibility(void* paramPtr, void* userArg) {
    AOM_MOD_HOOK(CollisionPlaneJudgeCallbackCameraVisibility, paramPtr, userArg);
    const int32_t* param = reinterpret_cast<const int32_t*>(paramPtr);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    uint64_t hi = mat & ::manager::kCollisionAttrEtcMask;      // 0xF800<<20
    uint64_t mid = mat & ::manager::kCollisionAttrActionMask;  // 0x7C00<<16
    uint64_t cam = mat & ::manager::kCollisionAttrCamOptMask;  // 0xF000<<30
    if (cam == ::manager::kCollisionCamOptRayThrough || cam == ::manager::kCollisionCamOptRayThroughLookAtOfstCut ||
        cam == ::manager::kCollisionCamOptCameraOnlyThrough)
        return 0;
    if (mid == ::manager::kCollisionActGripWall || mid == ::manager::kCollisionActJumpWall ||
        mid == ::manager::kCollisionActFallWall || mid == ::manager::kCollisionActFlyWall ||
        mid == ::manager::kCollisionActBirdWall || mid == ::manager::kCollisionActThruByRolling)
        return 0;
    if (hi == ::manager::kCollisionEtcHorseAt || hi == ::manager::kCollisionEtcHorseAt2 ||
        hi == ::manager::kCollisionEtcHorseOnlyStop || hi == ::manager::kCollisionEtcHorseStopPasThrough ||
        hi == ::manager::kCollisionEtcMizo || hi == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;
    return (cam != ::manager::kCollisionCamOptLeave) ? 1 : 0;
}

// Exact port of CollisionPlaneJudgeCallbackCameraLeave (RETAIL MANAGER 0x402AADF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029E9C8 -- layout class: collision data +0x17C -> +0x184 (in GetCollisionDBAttributeAdr)
// UPGRADED: mods -- CollisionPlaneJudgeCallbackCameraLeave is hookable
inline bool CollisionPlaneJudgeCallbackCameraLeave(const int32_t* param) {
    AOM_MOD_HOOK(CollisionPlaneJudgeCallbackCameraLeave, param);
    uint64_t mat = *::kernel::ps2mem::ps2ptr<uint64_t>(
        static_cast<uint32_t>(GetCollisionDBAttributeAdr(reinterpret_cast<const uint8_t*>(param))));
    return (mat & ::manager::kCollisionAttrCamOptMask) == ::manager::kCollisionCamOptLeave;
}

// Exact port of ClipEdgeLinkDBFinder (PREVIEW MANAGER 0x4029EAF8):

// Exact port of FilterCopyCollisionDynamics (PREVIEW MANAGER 0x4029ED38):
// UPGRADED: mods -- FilterCopyCollisionDynamics is hookable
inline void FilterCopyCollisionDynamics(uint8_t* dest, const uint8_t* src) {
    AOM_MOD_HOOK(FilterCopyCollisionDynamics, dest, src);
    using namespace vu0;

    // Copy first 16 bytes
    std::memcpy(dest, src, 16);

    // Load vector from src+16
    vec4f vf7 = load(src + 16);

    // Compute length squared: vf7 = vf7 · vf7
    float length = vsqrt(dot3(vf7, vf7));  // 0x4029ed58 vsqrt Q,vf7w

    // Normalize: scale = 1.0 / length
    float scale = ::vu0::ps2_div(1.0f, length);

    // Load original vector and scale it
    vec4f vf5 = load(src + 16);
    vec4f vf6 = qmtc2(scale);  // Broadcast scale to vf6
    vf5 = vmulbc_x(vf5, vf6);  // vf5 *= vf6.x

    // Store normalized vector at dest+16
    store(dest + 16, vf5);

    // Copy last 8 bytes (src+32 → dest+32)
    std::memcpy(dest + 32, src + 32, 8);
}

// Exact port of _CalcCollisionMultiDepSurfBoundary (PREVIEW MANAGER 0x4029F1E8)
// UPGRADED: mods -- _CalcCollisionMultiDepSurfBoundary is hookable
inline void _CalcCollisionMultiDepSurfBoundary(float* outBoundary, int32_t skeletonBase, int32_t boneArray,
                                               int32_t matrixArray, int32_t localPosArray, int32_t parentInfoArray,
                                               int32_t vertList) {
    AOM_MOD_HOOK(_CalcCollisionMultiDepSurfBoundary, outBoundary, skeletonBase, boneArray, matrixArray, localPosArray,
                 parentInfoArray, vertList);
    using namespace vu0;
    // sp+0: three vertex pointers.
    alignas(16) int32_t ptrs[8] = {};
    ::manager::collGetVertexPoints3Full(ptrs, nullptr, skeletonBase, boneArray, matrixArray, localPosArray,
                                        parentInfoArray, vertList);  // jal 0x40291798, a1=0
    constexpr uint32_t kThirdBits = 0x3eaaaaaau;                     // NOT (float)(1.0/3.0)
    float third;
    std::memcpy(&third, &kThirdBits, 4);
    const vec4f a =
        load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(ptrs[0])));  // lqc2 vf4 @0x400ef21c
    const vec4f b = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(ptrs[1])));  // vf5
    const vec4f c = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(ptrs[2])));  // vf6
    const float cx = (a.x + b.x + c.x) * third;  // vadd.xyz ×2 + vmulbc.xyz.x
    const float cy = (a.y + b.y + c.y) * third;
    const float cz = (a.z + b.z + c.z) * third;
    const float dA = (a.x - cx) * (a.x - cx) + (a.y - cy) * (a.y - cy) + (a.z - cz) * (a.z - cz);
    const float dB = (b.x - cx) * (b.x - cx) + (b.y - cy) * (b.y - cy) + (b.z - cz) * (b.z - cz);
    const float dC = (c.x - cx) * (c.x - cx) + (c.y - cy) * (c.y - cy) + (c.z - cz) * (c.z - cz);
    float maxSq = dA;  // vmaxbc.x.x chain
    if (dB > maxSq)
        maxSq = dB;
    if (dC > maxSq)
        maxSq = dC;
    outBoundary[0] = cx;  // sqc2 vf7 @0x400ef278:
    outBoundary[1] = cy;  // {centroid.xyz, maxDistSq}
    outBoundary[2] = cz;
    outBoundary[3] = maxSq;  // vmulbc.w.x vf7,vf0,vf8
}

inline void FlushModifiedManager(int32_t* mgr);

// Exact port of FlushCollisionWorkByWorkStruct (PREVIEW MANAGER 0x4029F290)
// UPGRADED: mods -- FlushCollisionWorkByWorkStruct is hookable
inline int32_t FlushCollisionWorkByWorkStruct(int32_t workStruct, int32_t count, int32_t param3, int32_t param4) {
    AOM_MOD_HOOK(FlushCollisionWorkByWorkStruct, workStruct, count, param3, param4);
    ::manager::LayoutCollisionWork* const work =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(workStruct));
    ::manager::CollisionWorkGroup* group = ::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(
        static_cast<uint32_t>(work->groups));                                     // lw s0,36(s2) (blez delay — always)
    for (int32_t i = 0; i < count; ++i) {                                         // blez a1 @0x400ef2b8
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->vertexPoints));   // @0x400ef2cc
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->surfacePlanes));  // @0x400ef2d4
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->surfaceBoundaries));  // @0x400ef2dc
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->vertexNormals));      // @0x400ef2e4
        ++group;                                                                      // bne delay @0x400ef2f0
    }
    if (param4 != 0) {                                                                   // s3=a3 @0x400ef2f4
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepVertexPoints));   // @0x400ef2fc
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepVertexNormals));  // @0x400ef304
    }
    if (param3 != 0) {                                                                       // beql s4,zero @0x400ef30c
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepSurfacePlanes));      // @0x400ef314
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepSurfaceBoundaries));  // @0x400ef31c
    }
    work->moveBoundSphereValid = 0;  // BOTH paths (likely-delay / @0x400ef324)
    return 1;                        // @0x400ef328
}

// Exact port of CollisionObjectJudgeCallbackExceptOneObj (PREVIEW MANAGER 0x402A31A8)
// UPGRADED: mods -- CollisionObjectJudgeCallbackExceptOneObj is hookable
inline bool CollisionObjectJudgeCallbackExceptOneObj(int32_t obj, int32_t exceptObj) {
    AOM_MOD_HOOK(CollisionObjectJudgeCallbackExceptOneObj, obj, exceptObj);
    return obj != exceptObj;
}

inline int GetLayoutParentObj(uint8_t* layoutClassPtr);
// Exact port of CollisionObjectJudgeCallbackExceptDescendOneObj (PREVIEW MANAGER 0x402A31B8)
// old banner 0x402A31B0 had the same +8 skew
// UPGRADED: mods -- CollisionObjectJudgeCallbackExceptDescendOneObj is hookable
inline int32_t CollisionObjectJudgeCallbackExceptDescendOneObj(int32_t obj, int32_t exceptObj) {
    AOM_MOD_HOOK(CollisionObjectJudgeCallbackExceptDescendOneObj, obj, exceptObj);
    if (exceptObj == 0)
        return 1;  // 400f31c4 / 400f3210
    int32_t current = obj;
    if (current == 0)
        return 1;  // 400f31cc, v0=1 set in the delay slot
    while (current != 0) {
        if (current == exceptObj)
            return 0;  // 400f31d8, v0=0 in the delay slot
        ::manager::LayoutClass* const lcObj =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));  // 400f31e0
        uint8_t* lc = reinterpret_cast<uint8_t*>(lcObj);
        current = 0;  // 400f31ec, the beq's delay slot
        if (lc != 0) {
            current = static_cast<int32_t>(lcObj->aliasTarget.addr);
            if (current == 0) {
                current = GetLayoutParentObj(lc);  // 400f31fc, a0 = lc (400f3200 delay slot)
            }
        }
    }
    return 1;
}
