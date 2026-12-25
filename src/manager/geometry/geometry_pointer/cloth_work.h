#include "../../../kernel/math/ios_math_constants.h"
#include "../../../debug/debug_hooks_backend.h"
#include "../layout_class_struct.h"
// Cloth-simulation subsystem. PURE BODY FRAGMENT: no #pragma once / namespace / includes —
// included by geometry_pointer.h inside namespace manager.

// Cross-file callees (declarations; canonical definitions listed):
int32_t meshCreate(int32_t partition, int32_t rows, int32_t cols, int32_t textured, int32_t mscalSel,
                   int32_t fog);                // model/mesh.h
inline MeshWork* GetMeshClass(int32_t objPtr);  // effects/wind_emitter_dynamic_cast.h
extern "C" int64_t SearchLayoutObjDefByName(int32_t packedRef, uint32_t name);
// cfg+0x10 create-callback dispatch (PS2 GAMECORE address -> ported handler), link_bridges.h.
extern "C" int aomcc_cloth_createCb(uint32_t fnAddr, int32_t obj);

// KERNEL isys group helpers (same-signature redeclarations so this header stays free of the
// heavy kernel include):
}  // namespace manager (reopened below — kernel decls need ::kernel scope)
namespace kernel {
void isysInitGroup(int32_t groupId);                                                                       // 0x40019BD8
inline int32_t isysAddGroupWithLinkParam(int32_t objPtr, int32_t groupId, int linkParam, int32_t caller);  // 0x40018AD0
}
namespace manager {
// Exact port of InitClothChains (RETAIL MANAGER 0x402BF488)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B21A0 -- a type-1 chain's child objects are CreateClothChildLayoutObj's; the fixed flag is the byte +0x70; finder at +0x10 (0x14 bytes), mesh +0x24, layout class +0x28
// UPGRADED: mods -- InitClothChains is hookable
inline uint32_t InitClothChains(::manager::ClothChain* const chObj, int32_t allocator,
                                ::manager::ClothChainDef* const chainDef, int32_t obj) {
    AOM_MOD_HOOK(InitClothChains, chObj, allocator, chainDef, obj);
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x4026f1a0
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&chObj->childGroup)));
    chObj->dispFlag = 1;
    bool retFlag = false;
    chObj->skipDrawOnce = 1;
    chObj->clothDef = static_cast<int32_t>(reinterpret_cast<uintptr_t>(chainDef));
    chObj->meshObject = 0;
    chObj->layoutClass.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lcObj));

    const int32_t rows = chainDef->strandCount;
    const int32_t cols = chainDef->nodeCount;
    int32_t nodeCount;

    if (chainDef->chainType != 1) {
        int32_t meshObj = meshCreate(::kernel::rootPtn, rows, cols, 1, 1, 1);
        chObj->meshObject = meshObj;
        const ::manager::ClothStrandAnchorDef* const rowTable =
            ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(
                static_cast<uint32_t>(chainDef->strandAnchorTable));
        for (int32_t b = 0; b < 2; b++) {  // both display-list buffers
            for (int32_t r = 0; r < rows; r++) {
                const ::manager::ClothStrandAnchorDef* const rowEnt = rowTable + r;
                const uint8_t* rgba = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rowEnt->colors));
                const float* uv = reinterpret_cast<const float*>(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rowEnt->uvs)));
                for (int32_t c = 0; c < cols; c++) {
                    // rec = buf[b] + r*(cols*0x40+0x10) + c*0x40 (+0xB0 header); the binary
                    // re-derives work/cols through GetMeshClass for every word — identical result.
                    ::manager::MeshWork* const work = ::kernel::ps2mem::ps2ptr<::manager::MeshWork>(
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetMeshClass(meshObj))));
                    uint8_t* buf = ::kernel::ps2mem::ps2ptr<uint8_t>(work->buffers[b]);
                    int32_t wCols = static_cast<int32_t>(work->cols);
                    uint8_t* rec = buf + r * (wCols * 0x40 + 0x10) + c * 0x40;
                    float* st = reinterpret_cast<float*>(rec + 0xD0);  // record+0x20 (ST)
                    st[0] = uv[c * 2 + 0];
                    st[1] = uv[c * 2 + 1];
                    st[2] = 1.0f;  // Q
                    *reinterpret_cast<uint32_t*>(rec + 0xDC) = 0;
                    float* col4 = reinterpret_cast<float*>(rec + 0xE0);  // record+0x30 (RGBA float)
                    col4[0] = static_cast<float>(rgba[c * 4 + 0]);
                    col4[1] = static_cast<float>(rgba[c * 4 + 1]);
                    col4[2] = static_cast<float>(rgba[c * 4 + 2]);
                    col4[3] = static_cast<float>(rgba[c * 4 + 3]);
                }
            }
        }
        nodeCount = rows * cols;
    } else {
        // A type-1 chain's child layout objects are CreateClothChildLayoutObj's (after the init).
        const int16_t subtype = chainDef->chainSubType;
        chObj->leafFixed = 0;
        retFlag = subtype == 0;
        nodeCount = rows * cols;
    }

    // ---- strand-record allocation: nodeCount*0x40 node data + rows*0x18 rec table ----
    int32_t mem = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(allocator)),
                                 static_cast<uint32_t>(nodeCount * 0x40 + rows * 0x18), 0x10)));
    chObj->strands = mem + nodeCount * 0x40;  // rec table after node data
    {
        int32_t cursor = mem;
        for (int32_t r = 0; r < rows; r++) {
            ::manager::ClothStrand* const rec =
                ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chObj->strands)) + r;
            rec->posBufA = cursor;
            cursor += cols * 0x10;  // bufA
            rec->posBufB = cursor;
            cursor += cols * 0x10;  // bufB
            rec->velocities = cursor;
            cursor += cols * 0x10;  // vel
            rec->normals = cursor;
            cursor += cols * 0x10;                // normals
            for (int32_t c = 0; c < cols; c++) {  // splat ZeroVector into vel + normals
                std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rec->velocities + c * 0x10)),
                            ::ZeroVector, 16);
                std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rec->normals + c * 0x10)),
                            ::ZeroVector, 16);
            }
        }
    }
    chObj->bufFlip = 0;
    chObj->bufFlip = 1;  // bufFlip byte (binary stores 0 then 1)
    {
        ::manager::ClothStrand* rec =
            ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chObj->strands));
        for (int32_t r = rows - 1; r != -1; r--) {
            rec->curPositions = rec->posBufB;   // cur  = bufB
            rec->prevPositions = rec->posBufA;  // prev = bufA
            ++rec;
        }
    }

    // Warm-up force pass (pulls the skin-anchored root nodes into place), then collapse
    // every strand onto its root node (node[i] = node[0], 128-bit copies).
    ClothForceDrive(0.0f, reinterpret_cast<uint8_t*>(chObj), lcObj, 1);  // 0x402B1010 (f12=0, f13=0 unused)
    {
        const ::manager::ClothChainDef* const d =
            ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chObj->clothDef));
        const int32_t dRows = d->strandCount;
        const int32_t dCols = d->nodeCount;
        const ::manager::ClothStrand* rec =
            ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chObj->strands));
        for (int32_t r = dRows - 1; r != -1; r--) {
            uint8_t* cur = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(rec->curPositions));
            for (int32_t c = 1; c < dCols; c++)
                std::memcpy(cur + c * 0x10, cur, 16);
            ++rec;
        }
    }
    std::memcpy(&chObj->collisionFinder, InitialCollisionFinder, sizeof(::manager::CollisionFinder));
    return retFlag;
}

// Exact port of InitClothWork (RETAIL MANAGER 0x402BFC58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B2818 -- header 0x18 (+0x8 byte set to 1, callbacks at +0xC/+0x10/+0x14), cloth def table lc+0x180, four-argument InitClothChains
// UPGRADED: mods -- InitClothWork is hookable
inline int32_t InitClothWork(int32_t allocator, int32_t obj, int32_t clothCfg) {
    AOM_MOD_HOOK(InitClothWork, allocator, obj, clothCfg);
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x4026f1a0
    int32_t defData = static_cast<int32_t>(layout->clothDefs.addr);
    int32_t chainCount = 0;
    if (defData != 0) {
        const ::manager::ClothChainDef* scan =
            ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(defData));
        while (scan->chainType >= 0) {
            ++scan;
            chainCount++;
        }
    }
    int32_t workHeader = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(static_cast<uint32_t>(allocator)), sizeof(::manager::ClothWork), 4)));
    int32_t chainArray = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(allocator)),
                                 static_cast<uint32_t>(chainCount * 0x90), 0x10)));
    ::manager::ClothWork* const hdrObj =
        ::kernel::ps2mem::ps2ptr<::manager::ClothWork>(static_cast<uint32_t>(workHeader));
    hdrObj->chainCount = static_cast<int16_t>(chainCount);
    hdrObj->chains.addr = static_cast<uint32_t>(chainArray);
    hdrObj->systemAccessSwitch = 1;
    hdrObj->chainExist = 0;
    hdrObj->accessSwitch = 1;
    layout->clothWork.addr = workHeader;
    ::manager::ClothChainDef* chainDef =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(defData));
    ::manager::ClothChain* chainPtr =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChain>(static_cast<uint32_t>(chainArray));
    for (int32_t i = chainCount; i > 0; i--) {
        uint32_t f = InitClothChains(chainPtr, allocator, chainDef, obj);
        hdrObj->chainExist |= static_cast<uint8_t>(f);
        ++chainDef;
        ++chainPtr;
    }
    if (clothCfg != 0) {
        const uint32_t cfgU = static_cast<uint32_t>(clothCfg);
        ::manager::ClothCfgRec* const cfg = ::kernel::ps2mem::ps2ptr<::manager::ClothCfgRec>(cfgU);
        if (AOM_DBG_ON(DiagClothcfg)) {
            static int s_dc = 0;
            if (s_dc < 8) {
                ++s_dc;
                AOM_DBG_ERR("[cloth-cfg] obj=0x%08x cfg=0x%08x slots %u/%u/%u/%u path=0x%08x\n",
                            static_cast<unsigned>(static_cast<uint32_t>(obj)), cfgU,
                            static_cast<unsigned>(cfg->callbacks[0]), static_cast<unsigned>(cfg->callbacks[1]),
                            static_cast<unsigned>(cfg->callbacks[2]), static_cast<unsigned>(cfg->callbacks[3]),
                            static_cast<unsigned>(cfg->path));
            }
        }
        {
            uint32_t pathPtr = cfg->path;
            if (pathPtr >= 0x10010u) {
                uint32_t arrayBase = pathPtr - 0x10;  // 4 hash slots [pathPtr-0x10 .. pathPtr-0x4]
                for (int slotIdx = 0; slotIdx < 4; ++slotIdx) {
                    const int slotOff = 0x10 + slotIdx * 4;
                    uint32_t* const slot = &cfg->callbacks[slotIdx];
                    uint32_t idx = *slot;
                    if (idx < 1u || idx >= 4u)
                        continue;  // 0 = null, >=4 = already an address / OOB
                    uint32_t hash = *::kernel::ps2mem::ps2ptr<uint32_t>(
                        static_cast<std::uint32_t>(static_cast<uintptr_t>(arrayBase) + idx * 4));
                    uint32_t addr = 0;
                    if (hash != 0 && kernel::xff2sym::resolveExternal(hash, addr) && addr != 0) {
                        *slot = addr;
                        if (AOM_DBG_ON(DiagCloth))
                            AOM_DBG_ERR("[cloth-cfg-resolve] cfg=0x%08x +0x%02x idx=%u "
                                        "hash=0x%08x -> 0x%08x\n",
                                        cfgU, slotOff, idx, hash, addr);
                    }
                }
            }
        }
        uint32_t w10 = cfg->callbacks[0];
        uint32_t w14 = cfg->callbacks[1];
        uint32_t w18 = cfg->callbacks[2];
        uint32_t w1c = cfg->callbacks[3];
        if (w10 < 0x10000u)
            w10 = 0;
        if (w14 < 0x10000u)
            w14 = 0;
        if (w18 < 0x10000u)
            w18 = 0;
        if (w1c < 0x10000u)
            w1c = 0;
        if (AOM_DBG_ON(DiagCloth)) {
            static int s_cwi = 0;
            if (s_cwi < 12) {
                ++s_cwi;
                AOM_DBG_ERR("[cloth-work] obj=0x%08x cfg=0x%08x callbacks "
                            "create=0x%08x custom=0x%08x surf=0x%08x chain=0x%08x\n",
                            static_cast<unsigned>(static_cast<uint32_t>(obj)), cfgU, w10, w14, w18, w1c);
            }
        }
        if (w10 != 0) {
            // Binary: `(**(code**)(cfg+0x10))(obj)`.  w10 is a PS2 code address, so it is routed.
            aomcc_cloth_createCb(w10, obj);
        }
        hdrObj->customExecFunc = w14;
        hdrObj->overSurfDetectFunc = w18;
        hdrObj->chainDetectFunc = w1c;
    } else {
        hdrObj->customExecFunc = 0u;
        hdrObj->overSurfDetectFunc = 0u;
        hdrObj->chainDetectFunc = 0u;
    }
    if (AOM_DBG_ON(DiagCloth)) {
        static int s_cw = 0;
        if (s_cw < 40) {
            ++s_cw;
            AOM_DBG_ERR("[cloth-work] obj=0x%08x defTbl(lc+0x180)=0x%08x chains=%d hdr=0x%08x\n",
                        static_cast<unsigned>(static_cast<uint32_t>(obj)),
                        static_cast<unsigned>(static_cast<uint32_t>(defData)), static_cast<int>(chainCount),
                        static_cast<unsigned>(static_cast<uint32_t>(workHeader)));
        }
    }
    return workHeader;
}

namespace freshre_a_detail {
float fra_GetArbitraryDirectionInverseMatrix(float* outMat, float* temp, const float* dirA,
                                             const float* dirB);  // 0x402AD450
}  // namespace freshre_a_detail

// Exact port of CheckClothChainDetect (PREVIEW MANAGER 0x402B2968)
// UPGRADED: mods -- CheckClothChainDetect is hookable
inline int32_t CheckClothChainDetect(float radius, int32_t outGeo, int32_t clothObj, int32_t testPos) {
    AOM_MOD_HOOK(CheckClothChainDetect, radius, outGeo, clothObj, testPos);

    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(clothObj)));
    ::manager::ClothWork* const clothHeader = layout->clothWork.get();
    // 401029D0/401029DC read through the header unguarded; a char with no cloth work has
    // header 0, so both are page-0 reads.
    int16_t chainCount = clothHeader->chainCount;
    const ::manager::ClothChain* chain = clothHeader->chains.get();
    for (int32_t c = 0; c < chainCount; c++) {
        const ::manager::ClothChainDef* const chainDef =
            ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chain->clothDef));
        if (chainDef->chainType != 1) {
            ++chain;
            continue;
        }
        int32_t nodeCount = chainDef->nodeCount;
        float segLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(
                           static_cast<uint32_t>(chainDef->strandAnchorTable))
                           ->segmentLength;
        int32_t bestNode = -1;
        float bestZ = 0.0f;
        float bestDist = 0.0f;
        float testRadSq = (segLen * 0.5f + radius) * (segLen * 0.5f + radius);
        for (int32_t n = 0; n < nodeCount; n++) {
            const float* p0 = ::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chain->strands))->curPositions +
                n * 0x10));
            const float* p1 = p0 + 4;
            // Midpoint (VU0 lerp at t=0.5)
            float mid[4] = {(p0[0] + p1[0]) * 0.5f, (p0[1] + p1[1]) * 0.5f, (p0[2] + p1[2]) * 0.5f, 0};
            float distSq =
                GetDistanceSquare(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(testPos)), mid);
            if (distSq < testRadSq) {
                // Transform to segment local space + check bounds
                float invMat[16];
                float workMat[16];
                // Retargeted onto the surviving faithful body (float return = segment length).
                float segLenOut =
                    ::manager::freshre_a_detail::fra_GetArbitraryDirectionInverseMatrix(invMat, workMat, p0, p1);
                if (segLenOut >= 0.0f) {
                    // Mat4*vec4 in local space (VU0)
                    const float* pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(testPos));
                    float localX = invMat[0] * pos[0] + invMat[4] * pos[1] + invMat[8] * pos[2] + invMat[12] * pos[3];
                    float localY = invMat[1] * pos[0] + invMat[5] * pos[1] + invMat[9] * pos[2] + invMat[13] * pos[3];
                    float localZ = invMat[2] * pos[0] + invMat[6] * pos[1] + invMat[10] * pos[2] + invMat[14] * pos[3];
                    if (localZ >= -radius && localZ <= segLenOut + radius) {
                        if (localX * localX + localY * localY <= radius * radius) {
                            if (localZ >= 0.0f && localZ <= segLenOut) {
                                bestNode = n;
                                bestZ = localZ;
                                break;
                            }

                            float edgeDist;
                            if (localZ < 0.0f) {
                                edgeDist = -localZ;
                            } else if (localZ <= segLenOut) {
                                bestNode = n;
                                bestZ = localZ;
                                break;
                            } else {
                                edgeDist = localZ - segLenOut;
                            }

                            if (bestNode < 0 || edgeDist < bestDist) {
                                bestNode = n;
                                bestZ = localZ;
                                bestDist = edgeDist;
                            }
                        }
                    }
                }
            }
        }
        if (bestNode >= 0) {
            {
                float sParam = bestZ + static_cast<float>(bestNode) * segLen;
                SetGeometryPointerChainPos(
                    ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(outGeo)), sParam,
                    static_cast<uint32_t>(clothObj), static_cast<uint32_t>(c));
            }
            return 1;
        }
        ++chain;
    }
    return 0;
}

// Exact port of GetClothQuaternion (RETAIL MANAGER 0x402C00A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B3190 -- the result is the layout orientation (lc+0x13C) turned 0x4000 about X; the node-direction quaternion is still built, with the layout's -Z axis as up, and then overwritten
// UPGRADED: mods -- GetClothQuaternion is hookable
// UNRECOVERABLE: the position of the float `time` among the four integer arguments.  PS2 EABI
//   draws GPR and FP arguments from independent pools, so (out, obj, chain, node, time) and
//   (time, out, obj, chain, node) assemble identically.  CHOICE: out-first; tie-breaker: every
//   call site in the tree already uses it.
inline void GetClothQuaternion(float* outQ, int32_t obj, int32_t chainIdx, int32_t nodeIdx, float time) {
    AOM_MOD_HOOK(GetClothQuaternion, outQ, obj, chainIdx, nodeIdx, time);
    using namespace vu0;
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const ::manager::ClothChain* const chainWork = lc->clothWork->chains.get() + chainIdx;
    const ::manager::ClothChainDef* const chainInfo =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chainWork->clothDef));
    const float t = (time < 0.0f) ? 0.0f : time;
    const float frameLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(
                               static_cast<uint32_t>(chainInfo->strandAnchorTable))[nodeIdx]
                               .segmentLength;
    int32_t frame0 = ps2_cvt_w_s(ps2_div(t, frameLen));
    int32_t frame1 = frame0 + 1;
    const int32_t maxF = chainInfo->nodeCount - 1;
    if (maxF < frame0 || maxF < frame1) {
        frame0 = maxF;
        frame1 = maxF;
    }
    const int32_t data =
        ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chainWork->strands))[nodeIdx]
            .curPositions;
    const vec4f k1 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(data + frame1 * 16)));
    const vec4f k0 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(data + frame0 * 16)));
    vec4f d = vmove_xyz(k1, vsub(k1, k0));
    d = vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d))));
    float dir[4];
    store(dir, d);

    const vec4f q =
        load(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr))));
    const vec4f sq = vmul(q, q);
    vec4f r = vmr32(q);
    const vec4f rq1 = vmul(r, q);
    r = vmr32(r);
    const vec4f rq2 = vmul(r, q);
    vec4f zAxis;
    zAxis.x = ps2_fsub(rq2.x, rq2.y);
    zAxis.y = ps2_fadd(rq1.y, rq1.w);
    zAxis.z = ps2_fsub(ps2_fsub(VF00.z, sq.x), sq.y);
    zAxis.w = ps2_fsub(VF00.w, VF00.w);
    const float two = ps2_fadd(VF00.w, VF00.w);
    zAxis.x = ps2_fmul(zAxis.x, two);
    zAxis.y = ps2_fmul(zAxis.y, two);
    zAxis.z = ps2_fadd(ps2_fmul(zAxis.z, two), VF00.w);
    float up[4];
    store(up, vmove_xyz(zAxis, vmulbc_xyz_x(zAxis, qmtc2(-1.0f))));
    ::kernel::GetQuaternionByAxisDirZY(outQ, dir, up);

    const float* const orient =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr)));
    float turn[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(turn, 0x4000, ::XUnitVector);
    store(outQ, quat_mul(load(turn), load(orient)));
}

// Exact port of GetClothPosition (PREVIEW MANAGER 0x402b3310) — the CHAIN-NODE-BY-TIME variant
// UPGRADED: mods -- GetClothPosition is hookable
inline void GetClothPosition(float* outPos, int32_t obj, int32_t chainIdx, int32_t nodeIdx, float time) {
    AOM_MOD_HOOK(GetClothPosition, outPos, obj, chainIdx, nodeIdx, time);
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x26f1a0
    const ::manager::ClothChain* const chainWork = lc->clothWork->chains.get() + chainIdx;
    const ::manager::ClothChainDef* const chainInfo =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chainWork->clothDef));
    float t = (time < 0.0f) ? 0.0f : time;  // c.olt.s clamp
    float frameLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(
                         static_cast<uint32_t>(chainInfo->strandAnchorTable))[nodeIdx]
                         .segmentLength;
    int32_t frame0 = ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, frameLen));
    int32_t frame1 = static_cast<int32_t>(static_cast<uint32_t>(frame0) + 1u);  // addiu wraps past 0x7FFFFFFF
    int32_t maxF = chainInfo->nodeCount - 1;
    float frac;
    if (maxF < frame0 || maxF < frame1) {
        frame0 = maxF;
        frame1 = maxF;
        frac = 0.0f;
    } else {
        frac = ::vu0::ps2_div((t - static_cast<float>(frame0) * frameLen), frameLen);
    }
    int32_t data = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chainWork->strands))[nodeIdx]
                       .curPositions;
    const float* p0 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(data + frame0 * 0x10));
    if (frac == 0.0f) {  // c.eq.s frac,0
        outPos[0] = p0[0];
        outPos[1] = p0[1];
        outPos[2] = p0[2];
        outPos[3] = p0[3];
    } else {
        const float* p1 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(data + frame1 * 0x10));
        // ACC = p1 * frac (.x bc) ; out = ACC + p0 * (vf0.w - frac) — xyz lanes.
        outPos[0] = p1[0] * frac + p0[0] * (1.0f - frac);
        outPos[1] = p1[1] * frac + p0[1] * (1.0f - frac);
        outPos[2] = p1[2] * frac + p0[2] * (1.0f - frac);
    }
    outPos[3] = 1.0f;  // swc1 1.0,12(a0)
}

// Exact port of ResetClothDynamics (RETAIL MANAGER 0x402C0AA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B34A0 -- layout class: cloth def table +0x184 -> +0x180
// UPGRADED: mods -- ResetClothDynamics is hookable
inline void ResetClothDynamics(int32_t objHandle) {
    AOM_MOD_HOOK(ResetClothDynamics, objHandle);
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (static_cast<int32_t>(lc->clothDefs.addr) == 0)
        return;
    ::manager::ClothWork* const work = lc->clothWork.get();
    const int16_t chainCount = work->chainCount;
    if (chainCount <= 0)
        return;
    const ::manager::ClothChain* chain = work->chains.get();
    for (int32_t c = chainCount; c != 0; --c, ++chain) {
        const ::manager::ClothChainDef* const info =
            ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chain->clothDef));
        const ::manager::ClothStrand* strand =
            ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chain->strands));
        const int32_t strandCount = info->strandCount;
        for (int32_t sIdx = 0; sIdx < strandCount; ++sIdx, ++strand) {
            const int32_t nodeCount = info->nodeCount;
            uint8_t* node = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(strand->velocities));
            for (int32_t n = 0; n < nodeCount; ++n, node += 16) {
                std::memset(node, 0, 16);  // sq zero,0(a0)
            }
        }
    }
}

void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

// Exact port of SetClothSingleFixedChainLeafFixGeometryPointer (RETAIL MANAGER 0x402C0B50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B3548 -- the fixed flag is a byte (+0x70) and the leaf node offset (+0x71) is cleared after the copy
inline void SetClothSingleFixedChainLeafFixGeometryPointer(::manager::ClothChain* clothChain, uint8_t* geoPtr) {
    clothChain->leafFixed = 1;
    CopyGeometryPointer(&clothChain->leafFixGeometryPointer, reinterpret_cast<::manager::GeometryPointer*>(geoPtr));
    clothChain->leafFixNodeOffset = 0;
}

// Exact port of getClothDynamics (PREVIEW MANAGER 0x402B3568)
// UPGRADED: mods -- getClothDynamics is hookable
inline int32_t getClothDynamics(float dt, float param2, uint8_t* node, uint8_t* objData, int32_t forceDriveFlag,
                                uint32_t constraintCallback, void* clothParams) {
    AOM_MOD_HOOK(getClothDynamics, dt, param2, node, objData, forceDriveFlag, constraintCallback, clothParams);
    ::manager::LayoutClass* const objDataObj = reinterpret_cast<::manager::LayoutClass*>(objData);
    if (dt == 0.0f)
        return 1;
    ::manager::ClothChain* const chain = reinterpret_cast<::manager::ClothChain*>(node);
    int32_t rows =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(chain->clothDef))->strandCount;
    uint8_t bufFlag = static_cast<uint8_t>((chain->bufFlip + 1) & 1);
    chain->bufFlip = bufFlag;
    ::manager::ClothStrand* sr =
        ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(chain->strands));
    for (int32_t n = rows - 1; n != -1; --n) {
        int32_t bufA = sr->posBufA;
        int32_t bufB = sr->posBufB;
        if (bufFlag != 0) {
            sr->curPositions = bufB;   // cur = bufB
            sr->prevPositions = bufA;  // prev = bufA
        } else {
            sr->curPositions = bufA;   // cur = bufA
            sr->prevPositions = bufB;  // prev = bufB
        }
        ++sr;
    }
    ClothForceDrive(dt, node, objDataObj,
                    forceDriveFlag);  // 0x402b1010
    if (constraintCallback == 0 || !aomcc_cloth_constraintCb(constraintCallback, node, objData, clothParams)) {
        ClothConstraintSolve(node,
                             objData);  // 0x402b1718
    }
    ClothVelocityIntegrate(param2,
                           node);  // 0x402b1568
    return 1;
}
