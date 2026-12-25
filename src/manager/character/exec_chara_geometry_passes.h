#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "character_class_struct.h"
#include "../motion/motion_ik_struct.h"

// Exact port of ExecCharaGeometryPostprocess (RETAIL MANAGER 0x40245FA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241b50 -- character class offsets
// UPGRADED: mods -- ExecCharaGeometryPostprocess is hookable
//   Post-process: gets CharacterClass, clears motion flag at cc+0x19C→+0x8C.
//   If demo cut finish flag at cc+0xFD0 is set, calls SetCharacterObjDemoCutFinishFlag(obj, 0) and sets flag back to 1.
inline void ExecCharaGeometryPostprocess(int64_t objHandle) {
    AOM_MOD_HOOK(ExecCharaGeometryPostprocess, objHandle);
    int32_t obj = static_cast<int32_t>(objHandle);
    // 40091b68 `lbu a1,8(v0)` is unconditional. objHandle is 0 for a fiber whose psObj was
    // never published; the console reads low RAM, gets 0, and neither type test matches.
    uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;
    int32_t cc = 0;
    ::manager::CharacterClass* ccObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));

    if (type == ::kernel::kScriptCharObj) {
        cc = obj + 0x90;
        ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    } else if (type == ::kernel::kScriptLwsOrientObj) {
        cc = obj + 0x90;
        ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    }

    if (cc == 0)
        return;

    int32_t dynPtr = static_cast<int32_t>(ccObj->layout.geoDynamics.addr);
    ::manager::GeoDynamics* const dynObj = ccObj->layout.geoDynamics.get();
    if (dynPtr != 0) {
        dynObj->warped = 0;  // Clear motion flag
    }

    if (static_cast<uint8_t>(ccObj->demoCutFinishFlag) != 0) {
        SetCharacterObjDemoCutFinishFlag(objHandle, 0);  // Demo cut finish handler
        if (dynPtr != 0) {
            dynObj->warped = 1;  // Restore motion flag
        }
    }
}

// Exact port of ExecCharaGeometryPreprocess (RETAIL MANAGER 0x40245EF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241aa0 -- character class offsets
// UPGRADED: mods -- ExecCharaGeometryPreprocess is hookable
inline int64_t ExecCharaGeometryPreprocess(float val1, float dt, float val3, intptr_t obj) {
    AOM_MOD_HOOK(ExecCharaGeometryPreprocess, val1, dt, val3, obj);
    // 40091acc `lbu v1,8(a0)` is unconditional; obj is 0 for a fiber with no published psObj,
    // and the console's low-RAM read then leaves cc at 0 and returns on the arm below.
    uint8_t type =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(static_cast<uintptr_t>(obj)))->type;
    intptr_t cc = 0;
    ::manager::CharacterClass* ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) {
        cc = obj + 0x90;
        ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    }
    if (cc == 0)
        return 0;

    // c.eq.s f20,0.0 ; bc1t -> return 0.  Else lw v0,36(cc+0x1c0)=*(cc+0x1e4);
    //   beq v0,zero -> RUN (the call); v0 != 0 -> return 0. So bail when flag != 0.
    if (dt == 0.0f)
        return 0;
    if (ccObj->animation.animationStopped != 0) {
        return 0;
    }

    extern int processAnimationIK(uint8_t* base, float f12, float f13);  // 0x4023da58
    int result = processAnimationIK(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)), dt, val3);
    if (result == 0)
        return 0;

    ccObj->preprocessInvDeltaTime = val3;
    ccObj->preprocessDone = 1;
    ccObj->preprocessTime = val1;
    ccObj->preprocessDeltaTime = dt;

    return 1;
}

// Geometry-pipeline callees (all MANAGER, ported in sibling headers):
// GetMotionColSphereInfo (0x40235c90): a0=output, a1=chainPtr, f12=radius.
// UNRECOVERABLE: (void*, void*, float) vs (void*, float, void*) — both byte-identical
// on PS2 (independent GPR/FP pools). Chose first to match call sites.
uint64_t GetMotionColSphereInfo(void* output, uint32_t* chainPtr, float radius);
void resourceRot(int32_t a, void* quat, int32_t c, uint32_t d, int32_t e);  // resourceRot (0x40239298)
void SetCharacterObjColSphereOverrideFunc(int64_t obj, int32_t p2,
                                          int32_t p3);  // SetCharacterObjColSphereOverrideFunc (0x402438b0)
void GetCharaRootDynamics(uint32_t a, uint32_t b, uint32_t c, uint32_t d, int64_t obj, int32_t e, int32_t f, int32_t g,
                          void* h, uint8_t* i);  // GetCharaRootDynamics (0x4025a0b8)
// CalcNodeInterp (0x4023c530) — REAL ABI (leg-8, disasm 0x4008c530 + call site
// 0x40090d04: a0=base, a1=obj, a2=unused, f12=weight). The 4th arg is the FLOAT
// interpolation weight (f12), NOT a void* — was a leg-7b decl misport.
int32_t CalcNodeInterp(uint32_t base, int64_t obj, uint8_t* a2_unused, float deltaTime);  // CalcNodeInterp (0x4023c530)
// CalcRootFitting (0x40262150): three GPR and two FP arguments; a3 and t0 are never read.
void CalcRootFitting(uint32_t a, uint32_t b, uint8_t* obj, float deltaTime,
                     float invDeltaTime);  // CalcRootFitting (0x40262150)
void AddSubGeometry(uint32_t srcPos1, float rootMotionScale, float blendWeight, float crossfadeRatio, uint32_t srcPos2,
                    uint32_t outQuatArr, uint8_t* curAnimRef, uint32_t boneData, uint8_t* scaleVec, int32_t t2,
                    uint8_t* t3, uint8_t* sp0, int32_t sp1,
                    int32_t sp2);  // AddSubGeometry (0x402474d0)
void AddCharacterClassSubGeometries(uint8_t* srcPos1, uint32_t srcPos2, uint32_t outQuatArr,
                                    ::manager::CharacterClass* cc, uint32_t boneData, uint32_t targetNMO,
                                    float rootMotionScale);  // 0x40245970
// Real ABI (disasm 0x4008cd38) a0=charObj, a1, a2, a3, f12 (-> f20 ikBlend).
void CalcNodeQuaternionWithIK(int32_t charObj, uint32_t a1, uint8_t* a2, int32_t a3,
                              float ikBlend);  // 0x4023cd38
// LEG-FLOAT-ABI: real ABI (disasm 0x40085b10) a0=out, a1=chain, f12=FLOAT frame
//   (-> f20); tail-calls interpolateQuaternionKeyframes(frame, out, *(leaf+0x20)).
std::int32_t GetMotionGazeDirInfo(void* dirOut, int32_t chain, float frame);  // GetMotionGazeDirInfo (0x40235b10)
void GetCharaRootDynamicsAfter(uint8_t* cc, int32_t parentTypeTag, float dt, float blendFactor);  // 0x4025ae68
void GetCharacterClassGazeAddMotions(uint8_t* quat_array, ::manager::CharacterClass* charClass);  // 0x40247910
void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos,
                     uint8_t* rot);  // 0x402333e8
void AddCharacterClassSubGeometriesOfMatrix(float f12, ::kernel::Mat4* qd, uint32_t pd, ::manager::CharacterClass* cc,
                                            uint32_t s90, uint8_t* g, uint32_t m,
                                            int32_t targetNMO);  // AddCharacterClassSubGeometriesOfMatrix (0x40247718)
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* layoutClass);                // 0x40270260
void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* windVector);  // 0x40270388
int32_t GetClothDynamics(int32_t objHandle, float dt, float param2, int32_t targetParam,
                         int32_t flagParam);                                 // 0x402b1928
void ResetClothDynamics(int32_t objHandle);                                  // 0x402b34a0
void ExecAnimeTableInfo(float time, int32_t* tableWork, int32_t objHandle);  // 0x402e1778
void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);                  // 0x4026fde0
// sampleCharaOptionNodeMotion option-node sub-pass callees:
int32_t GetOptionNodePhysicalNodeId(int32_t skelPtr, int32_t motionResPtr, int32_t nodeParam);  // 0x402473a0
void GetMotionOptionNodeFloatFrame(void* posOut, void* quatOut, void* parentOut, int32_t chain, int32_t pid,
                                   float frame);  // GetMotionOptionNodeFloatFrame (0x402377a0)
void AddCharacterClassOptionNodeSubGeometries(void* posOut, void* quatOut, uint8_t* obj,
                                              int32_t idx);  // AddCharacterClassOptionNodeSubGeometries (0x40247428)
void AddCharacterClassOptionNodeSubGeometry(void* posOut, void* quatOut, ::manager::CharacterClass* obj, int32_t c60,
                                            int32_t idx);  // AddCharacterClassOptionNodeSubGeometry (0x40244318)
int32_t GetMotionVersion(uint32_t* refAddr);               // 0x40234d90
int GetMotionOptionNodePhysicalId(uint32_t* chain, uint64_t key);  // 0x40234bf0
void GetMotionOptionNodeBooleanInfoFloatFrame(void* out3, int32_t chain, int32_t pid, float frameStart,
                                              float frameEnd);  // GetMotionOptionNodeBooleanInfoFloatFrame (0x402348e8)
uint32_t GetMotionOptionNodeParentId(int32_t motData,
                                     int32_t idx);  // GetMotionOptionNodeParentId (0x40237510) — 2-arg accessor
void GetCharacterClassOptionNodeLocalQuaternionPos(
    void* quatOut, void* posOut, ::manager::CharacterClass* cc, int32_t idx,
    int32_t flag);  // GetCharacterClassOptionNodeLocalQuaternionPos (0x40242050)

// Exact port of sampleCharaOptionNodeMotion (RETAIL MANAGER 0x402417C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023D648 -- character class offsets, byte sync mode, weight scales xyz only
// UPGRADED: mods -- sampleCharaOptionNodeMotion is hookable
inline void sampleCharaOptionNodeMotion(uint8_t* cc) {
    AOM_MOD_HOOK(sampleCharaOptionNodeMotion, cc);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    using namespace vu0;
    int32_t nodeCount = 0;
    int32_t motData = ccObj->skeleton;
    if (motData != 0) {
        nodeCount = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->ikCount;
    }

    int32_t i = 0;
    int32_t localPosOut = ccObj->optionNodeLocalPositions;
    int32_t localQuatOut = ccObj->optionNodeLocalQuaternions;
    int32_t parentInfo = ccObj->optionNodeParentInfos;  // 3-byte parent-info array

    if (nodeCount <= 0)
        return;

    uint8_t* layoutScale = reinterpret_cast<uint8_t*>(&ccObj->layout.scale[0]);  // per-node weight quat
    while (true) {
        int32_t skel = static_cast<int32_t>(ccObj->animation.curAnimation.addr);
        int32_t entry =
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->ikNodes) +
            i * 0x40;
        std::int32_t physNodeId = -1;
        if (skel != 0 && (skel + 0x50) != 0) {
            physNodeId = GetOptionNodePhysicalNodeId(motData, skel + 0x50, i);
        }

        if (physNodeId < 0) {
            // Copy local quat (entry+0x20) and pos (entry+0x10) straight through.
            ::vu0::vec4i* const quatOut =
                ::kernel::ps2mem::ps2ptr<::vu0::vec4i>(static_cast<std::uint32_t>(localQuatOut));
            ::vu0::vec4i* const posOut =
                ::kernel::ps2mem::ps2ptr<::vu0::vec4i>(static_cast<std::uint32_t>(localPosOut));
            quatOut->x = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->baseQuat)[0];
            quatOut->y = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->baseQuat)[1];
            quatOut->z = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->baseQuat)[2];
            quatOut->w = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->baseQuat)[3];
            posOut->x = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->localOffset)[0];
            posOut->y = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->localOffset)[1];
            posOut->z = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->localOffset)[2];
            posOut->w = reinterpret_cast<const int32_t*>(
                ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(static_cast<std::uint32_t>(entry))->localOffset)[3];
        } else {
            uint32_t parentBuf[5];
            GetMotionOptionNodeFloatFrame(reinterpret_cast<void*>(static_cast<uintptr_t>(localQuatOut)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(localPosOut)), parentBuf,
                                          skel + 0x50, static_cast<int32_t>(physNodeId),
                                          ccObj->animation.animationFrame);  // GetMotionOptionNodeFloatFrame
        }
        char overrideFlag = ccObj->additionMotionEnable;

        if (overrideFlag != '\0') {
            AddCharacterClassOptionNodeSubGeometries(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(localQuatOut)),
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(localPosOut)), cc,
                i);  // AddCharacterClassOptionNodeSubGeometries
            if (ccObj->syncMode == ::manager::kSyncModeAdd &&
                (ccObj->syncAddAnimation.curAnimation.addr != 0 || ccObj->syncCrossfadeRatio < 1.0f)) {
                AddCharacterClassOptionNodeSubGeometry(
                    reinterpret_cast<void*>(static_cast<uintptr_t>(localQuatOut)),
                    reinterpret_cast<void*>(static_cast<uintptr_t>(localPosOut)), ccObj,
                    static_cast<int32_t>(
                        reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&ccObj->syncAddAnimation.curAnimation))),
                    i);  // AddCharacterClassOptionNodeSubGeometry
            }
        }

        // Scale the resolved quat by the per-node weight at obj+0x90.
        vec4f q = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(localPosOut)));
        vec4f w = load(layoutScale);
        q = vmove_xyz(q, vmul(q, w));
        store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(localPosOut)), q);

        int32_t skel2 = static_cast<int32_t>(ccObj->animation.curAnimation.addr);
        int32_t* skelRec = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(ccObj->skeleton)));
        *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(parentInfo + 2)) = 0;
        int32_t skelOpt = 0;
        if (skel2 != 0)
            skelOpt = skel2 + 0x50;
        *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(parentInfo + 1)) = 0;
        *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(parentInfo + 0)) = 0;
        if (skelOpt != 0 && *skelRec > 0) {
            std::int32_t ver =
                GetMotionVersion(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(skelOpt))));
            if (ver > 4) {
                std::int32_t pid = GetMotionOptionNodePhysicalId(
                    reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(skelOpt))),
                    static_cast<uint64_t>(static_cast<uint32_t>(i)));
                if (pid > -1) {
                    GetMotionOptionNodeBooleanInfoFloatFrame(
                        reinterpret_cast<void*>(static_cast<uintptr_t>(parentInfo)), skelOpt, static_cast<int32_t>(pid),
                        ccObj->animation.animationFrame,
                        ccObj->animation.pastAnimationFrame);  // GetMotionOptionNodeBooleanInfoFloatFrame
                }
            }
        }

        i++;
        localPosOut += 0x10;
        localQuatOut += 0x10;
        parentInfo += 3;
        if (nodeCount <= i)
            break;
        motData = ccObj->skeleton;
    }
}

// Exact port of optionNodeQuatCombine (RETAIL MANAGER 0x402415C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023D450 -- character class offsets
// UPGRADED: mods -- optionNodeQuatCombine is hookable
inline void optionNodeQuatCombine(::manager::CharacterClass* cc) {
    AOM_MOD_HOOK(optionNodeQuatCombine, cc);
    using namespace vu0;
    int32_t motData = cc->skeleton;
    int32_t nodeCount = 0;
    if (motData != 0)
        nodeCount = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->ikCount;

    int32_t i = 0;
    if (nodeCount <= 0)
        return;

    do {
        std::int32_t parentId = GetMotionOptionNodeParentId(motData, i);  // GetMotionOptionNodeParentId
        if (parentId < 0) {
            float localQuat[4];  // sp
            float localPos[4];   // sp+16 (copied to sp+32)
            GetCharacterClassOptionNodeLocalQuaternionPos(reinterpret_cast<void*>(localQuat),
                                                          reinterpret_cast<void*>(localPos), cc, i,
                                                          1);  // GetCharacterClassOptionNodeLocalQuaternionPos

            // 0x4008D4FC/500 `vopmula ACC,vf12,vf11` / `vopmsub vf16,vf11,vf12`: the cross term
            // is node x root, so the product is node (x) root.
            vec4f root = load(cc->layout.rootQuat);
            vec4f node = load(localQuat);
            vec4f combined = quat_mul(node, root);

            float weight = cc->motInterpRatio;
            int32_t dstQuat = cc->optionNodeQuaternions + i * 0x10;
            int32_t dstPos = cc->motionInterpNodePositions + i * 0x10;

            if (!(weight < 1.0f)) {  // 0x4008D520 c.olt.s / bc1f
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstQuat)), combined);
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstPos)), load(localPos));
            } else {
                vec4f dq = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstQuat)));
                float dot = dot4(combined, dq);
                std::uint32_t dotBits;
                std::memcpy(&dotBits, &dot, 4);
                if (static_cast<std::int32_t>(dotBits) < 0) {  // 0x4008D570 bgez on the bits
                    dq = vmulbc_x(dq, qmtc2(-1.0f));
                }
                vec4f q = lerp(dq, combined, weight);
                {
                    const vu0::vec4f sq = vu0::vmul(q, q);
                    q = vu0::vmulq(q, vu0::vrsqrt(vu0::VF00.w,
                                                  vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(sq.x, sq.y), sq.z), sq.w)));
                }
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstQuat)), q);

                // 0x4008D5E0/E4 `vmulabc.xyz.x` / `vmaddbc.xyz.w`: w keeps the local position's w.
                vec4f dpos = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstPos)));
                vec4f lpos = load(localPos);
                vec4f p = lerp(dpos, lpos, weight);
                p.w = lpos.w;
                store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dstPos)), p);
            }
        }
        i++;
    } while (i < nodeCount);
}

// Exact port of optionNodeParentChainAccum (RETAIL MANAGER 0x402419E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023D870 -- character class offsets
// UPGRADED: mods -- optionNodeParentChainAccum is hookable
inline void optionNodeParentChainAccum(::manager::CharacterClass* cc) {
    AOM_MOD_HOOK(optionNodeParentChainAccum, cc);
    using namespace vu0;
    int32_t nodeCount = 0;
    int32_t motData = cc->skeleton;
    if (motData != 0)
        nodeCount = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->ikCount;

    int32_t i = 0;
    if (nodeCount <= 0)
        return;

    do {
        std::int32_t parentId =
            static_cast<int32_t>(GetMotionOptionNodeParentId(motData, i));  // GetMotionOptionNodeParentId
        if (parentId > -1) {
            uint64_t ancestorId = static_cast<uint64_t>(
                static_cast<int64_t>(static_cast<int32_t>(GetMotionOptionNodeParentId(motData, i))));
            float accPos[4], parentPos[4];
            float nodeQuat[4], parentQuat[4];
            GetCharacterClassOptionNodeLocalQuaternionPos(reinterpret_cast<void*>(nodeQuat),
                                                          reinterpret_cast<void*>(accPos), cc, i,
                                                          1);  // GetCharacterClassOptionNodeLocalQuaternionPos
            vec4f acc = load(accPos);

            int32_t base;
            for (; static_cast<int64_t>(ancestorId) > 0;
                 ancestorId =
                     static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(GetMotionOptionNodeParentId(
                         motData,
                         static_cast<int32_t>(ancestorId & ~static_cast<uint64_t>(::manager::kMotionOptionNode))))))) {
                if ((ancestorId & ::manager::kMotionOptionNode) == 0)
                    break;
                GetCharacterClassOptionNodeLocalQuaternionPos(
                    reinterpret_cast<void*>(parentQuat), reinterpret_cast<void*>(parentPos), cc,
                    static_cast<int32_t>(ancestorId & ~static_cast<uint64_t>(::manager::kMotionOptionNode)), 1);
                // acc = rows of R(parentQuat) combined by acc's lanes (R^T acc) + parentPos (w forced to 1) * acc.w.
                const vec4f vf8 = acc;
                vec4f vf18 = load(parentPos);
                vf18.w = VF00.w;
                vec4f vf11 = load(parentQuat);
                vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
                vf12.x = VF00.x + VF00.w;
                vf12.y = VF00.y + VF00.w;
                vf12.z = VF00.z + VF00.w;
                vec4f ac = vopmula(vf11, vf12);
                {
                    const vec4f t = vmadd(ac, VF00, VF00);
                    vf11.x = t.x;
                    vf11.y = t.y;
                    vf11.z = t.z;
                }
                {
                    const vec4f t = vmadd(ac, vf11, vf12);
                    vf10.x = t.x;
                    vf10.y = t.y;
                    vf10.z = t.z;
                }
                {
                    const vec4f t = vmul(vf11, vf10);
                    vf13.x = t.x;
                    vf13.y = t.y;
                    vf13.z = t.z;
                }
                ac = vopmula(vf11, vf10);
                {
                    const vec4f t = vmaddbc_w(ac, vf10, vf11);
                    vf15.x = t.x;
                    vf15.y = t.y;
                    vf15.z = t.z;
                }
                {
                    const vec4f t = vmsubbc_w(ac, vf10, vf11);
                    vf16.x = t.x;
                    vf16.y = t.y;
                    vf16.z = t.z;
                }
                ac = vopmula(vf13, vf12);
                {
                    const vec4f t = vmadd(ac, vf13, vf12);
                    vf17.x = t.x;
                    vf17.y = t.y;
                    vf17.z = t.z;
                }
                ac = vopmula(vf15, vf12);
                {
                    const vec4f t = vmadd(ac, VF00, VF00);
                    vf15.x = t.x;
                    vf15.y = t.y;
                    vf15.z = t.z;
                }
                {
                    const vec4f t = vsub(vf12, vf17);
                    vf14.x = t.x;
                    vf14.y = t.y;
                    vf14.z = t.z;
                }
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);
                ac = vmulabc_x(vf14, vf8);
                ac = vmaddabc_y(ac, vf15, vf8);
                ac = vmaddabc_z(ac, vf16, vf8);
                acc = vmaddbc_w(ac, vf18, vf8);
                store(accPos, acc);
            }
            base = cc->motionInterpNodePositions;
            // Transform the 4x4 node matrix at cc+0x15c[ancestorId] by the accumulated position.
            // matAddr = (int32)ancestorId * 0x40 + *(cc+0x15c)  (binary 0x4008d9dc `sll v1,s0,6`).
            const ::kernel::Mat4* const matAddr = &cc->layout.nodeMatrices4.get()[static_cast<int32_t>(ancestorId)];
            acc = load(accPos);
            vec4f r0 = load(matAddr->m[0]);
            vec4f r1 = load(matAddr->m[1]);
            vec4f r2 = load(matAddr->m[2]);
            vec4f r3 = load(matAddr->m[3]);
            // out = r0*acc.x + r1*acc.y + r2*acc.z + r3*acc.w  (mat4·acc).
            vec4f ACC = vmulabc_x(r0, acc);
            ACC = vmaddabc_y(ACC, r1, acc);
            ACC = vmaddabc_z(ACC, r2, acc);
            vec4f outv = vmaddbc_w(ACC, r3, acc);
            store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(i * 0x10 + base)), outv);
        }
        i++;
    } while (i < nodeCount);
}
