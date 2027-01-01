#include "character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "script_class_struct.h"
extern "C" void aomcc_big_head_apply(std::uint8_t* cc, int step);  // link_bridges.h
// Exact port of CharacterClassMalloc (RETAIL MANAGER 0x40242198)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023E020 -- character class offsets, option-node block re-laid out (0x178/0x128 per node)
// UPGRADED: mods -- CharacterClassMalloc is hookable
inline int32_t CharacterClassMalloc(uint64_t partition, uint8_t* charClassRaw, int32_t nodeCount,
                                    int32_t optionNodeCount) {
    AOM_MOD_HOOK(CharacterClassMalloc, partition, charClassRaw, nodeCount, optionNodeCount);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    // Forward-declare the ps2mem-arena allocator (keeps int32 sub-pointers in low-4GB).
    // iosMallocAlign is a KERNEL import, NOT a MANAGER symbol (MANAGER.XFF R_MIPS_26 sym 'iosMallocAlign' sym.addr=0x00003848 sect=0). Call ::kernel:: directly.

    if (nodeCount != 0) {
        // Allocate nodeCount * 0x108 bytes total, carve into sub-buffers
        int32_t base = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(partition)),
                                     static_cast<size_t>(nodeCount * 0x108), 0x10))));
        int32_t nodeSize16 = nodeCount * 0x10;
        int32_t nodeSize64 = nodeCount * 0x40;
        int32_t ptr = base;

        // Store int32 sub-pointers into CharacterClass struct
        charClass->fkNodeQuaternions = ptr;
        ptr += nodeSize16;
        charClass->defaultMotionNodeMatrices = ptr;
        ptr += nodeSize64;
        charClass->defaultMotionNodeQuaternions = ptr;
        ptr += nodeSize16;
        charClass->initialInverseMatrices.addr = ptr;
        ptr += nodeSize64;
        charClass->unused_nodeQuatBuffer = ptr;
        ptr += nodeSize16;
        charClass->snapNodeQuaternions = ptr;
        ptr += nodeSize16;
        charClass->interpNodeQuaternions = ptr;
        ptr += nodeSize16;
        charClass->syncAddNodeQuaternions = ptr;
        ptr += nodeSize16;
        charClass->motionFrameQuaternions = ptr;
        ptr += nodeSize16;

        {
            float* q = reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<int32_t>(charClass->motionFrameQuaternions))));
            for (int32_t i = 0; i < nodeCount; ++i) {
                q[i * 4 + 0] = 0.0f;
                q[i * 4 + 1] = 0.0f;
                q[i * 4 + 2] = 0.0f;
                q[i * 4 + 3] = 1.0f;  // sqc2 vf0 = (0,0,0,1)
            }
        }

        charClass->ikNodeTargetQuaternions = ptr;
        ptr += nodeSize16;
        charClass->ikNodeInterpWeights = ptr;
        charClass->ikNodeInterpFrames = ptr + nodeCount * 4;
    }

    // Copy working pointers (Ghidra lines 42-44)
    charClass->curNodeQuaternions = charClass->interpNodeQuaternions;
    charClass->motionNodeMatrices = charClass->defaultMotionNodeMatrices;
    charClass->motionNodeQuaternions = charClass->defaultMotionNodeQuaternions;

    if (optionNodeCount != 0) {
        const int32_t n = optionNodeCount;
        // The class def (cls+p_1068) +0x38 bit 6 adds the 0x50-per-node block at p_328.
        const uint32_t classDef = charClass->classDef;
        const bool wide =
            ((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(classDef)->charFlags >> 6) & 1u) != 0;
        int32_t optPtr = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(partition)),
                                     static_cast<size_t>(n * (wide ? 0x178 : 0x128)), 0x10))));

        charClass->ikInfos = optPtr;
        optPtr += n * 0xD0;
        charClass->interpNodePositionsBuf0 = optPtr;
        optPtr += n * 0x10;
        charClass->interpNodePositionsBuf1 = optPtr;
        optPtr += n * 0x10;
        if (wide) {
            charClass->legIkBlocks = optPtr;
            optPtr += n * 0x50;
        } else {
            charClass->legIkBlocks = 0;
        }
        charClass->optionNodeLocalPositions = optPtr;
        optPtr += n * 0x10;
        charClass->optionNodeLocalQuaternions = optPtr;
        optPtr += n * 0x10;
        charClass->optionNodeQuaternions = optPtr;
        optPtr += n * 0x10;
        charClass->expressionLocalHeightDiffs = optPtr;
        optPtr += n * 4;
        charClass->optionNodeParentInfos = optPtr;
        optPtr += n * 3;
        charClass->legIkStates = optPtr;

        uint8_t* dest2ec =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charClass->optionNodeLocalPositions));
        uint8_t* dest2e8 =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charClass->optionNodeLocalQuaternions));
        static const float kVf0[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        for (int32_t i = n - 1; i != -1; --i) {
            std::memcpy(dest2e8, kVf0, 16);
            dest2e8 += 16;
            std::memcpy(dest2ec, &::ZeroPoint, 16);
            dest2ec += 16;
        }
    }

    return 1;  // Ghidra: return 1
}

// Exact port of GetCharacterClassNodeMatQuaternionPos (RETAIL MANAGER 0x40248758)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243FC8 -- character class offsets
// UPGRADED: mods -- GetCharacterClassNodeMatQuaternionPos is hookable
inline void GetCharacterClassNodeMatQuaternionPos(int32_t* outMat, int32_t* outQuat, int32_t* outPos, int32_t ccRaw,
                                                  int node, int32_t useInterp) {
    AOM_MOD_HOOK(GetCharacterClassNodeMatQuaternionPos, outMat, outQuat, outPos, ccRaw, node, useInterp);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    ::manager::CharacterClass* charClass = cc;
    int32_t matBase;
    if (useInterp == 0) {
        if (charClass->motionMatrixValid == 0) {
            GetMotionMatrix(charClass->motionNodeMatrices, charClass->motionNodeQuaternions, charClass->skeleton,
                            charClass->curNodeQuaternions, reinterpret_cast<uint8_t*>(&charClass->layout.rootPos[0]),
                            reinterpret_cast<uint8_t*>(&charClass->layout.scale[0]));
            charClass->motionMatrixValid = 1;
        }
        *outQuat = charClass->motionNodeQuaternions + node * 0x10;
        matBase = charClass->motionNodeMatrices;
    } else {
        *outQuat = static_cast<int32_t>(charClass->layout.nodeQuats.addr) + node * 0x10;
        matBase = static_cast<int32_t>(charClass->layout.nodeMatrices2.addr);
    }
    *outPos = matBase + node * 0x40 + 0x30;
    *outMat = matBase + node * 0x40;
}

// Exact port of AddCharacterClassSubGeometries (RETAIL MANAGER 0x4024A0A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40245970 -- character class offsets
// UPGRADED: mods -- AddCharacterClassSubGeometries is hookable
// UNRECOVERABLE: f12 rides its own register pool, so its place among the GPR arguments is not in
// the binary. Choice: last, after the six GPRs (a0,a1,a2,a3,t0,t1); every caller here agrees.
inline void AddCharacterClassSubGeometries(uint8_t* srcPos1, uint32_t srcPos2, uint32_t outQuatArr,
                                           ::manager::CharacterClass* cc, uint32_t boneData, uint32_t targetNMO,
                                           float rootMotionScale) {
    AOM_MOD_HOOK(AddCharacterClassSubGeometries, srcPos1, srcPos2, outQuatArr, cc, boneData, targetNMO,
                 rootMotionScale);
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const int32_t slotCount = static_cast<int32_t>(static_cast<const uint32_t>(cc->additionMotionCount));
    uint32_t slot = static_cast<const uint32_t>(cc->additionMotions);

    int32_t activeCount = 0;
    if (slotCount != 0) {
        for (int32_t k = slotCount - 1; k != -1; --k, slot += 0x80) {
            if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(slot)->state != ::manager::kAdditionMotionFree)
                ++activeCount;
        }
    }
    if (activeCount == 0)
        return;

    float weight = 1.0f;
    if (static_cast<const uint32_t>(cc->averageAdditionMotions) != 0)
        weight = ::vu0::ps2_div(1.0f, static_cast<float>(activeCount));

    slot = static_cast<const uint32_t>(cc->additionMotions);
    for (int32_t i = 0; i < slotCount; ++i, slot += 0x80) {
        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(slot)->state < 0)
            continue;  // 0x40095A44 bltz
        const uint32_t sub =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(slot)->curAnimation);
        {
            const uint32_t ref = sub + 8u;
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            uint32_t rowChara = 0;
            if (base != 0 && base != undef)
                rowChara = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (rowChara != targetNMO)
                continue;  // 0x40095AA4 bnel v0,s4
        }
        const uint32_t row = static_cast<const uint32_t>(cc->additionMotions) + static_cast<uint32_t>(i) * 0x80;
        const float slotWeight = ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(row)->blendRatio;  // lwc1 f14,84
        uint32_t skel1 = 0;
        if (sub != 0) {  // 0x40095AE0 beq t3,zero
            const uint32_t ref = sub + 0x28u;
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                skel1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        ::manager::skelAnimTransformBlend(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(srcPos1)), rootMotionScale, weight, slotWeight, srcPos2,
            outQuatArr, slot + 4, static_cast<const uint32_t>(cc->skeleton),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&cc->layout.scale[0]))),
            boneData, sub, skel1, row + 0x60, row + 0x70,
            *::kernel::ps2mem::ps2ptr<uint32_t>(cc->additionMotionNodeBuffers + static_cast<uint32_t>(i) * 4),
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::MotRootDyn>(targetNMO)->flags & 1));
    }
}

// Exact port of SetCharacterClassGazeAdditionChannelInfo (RETAIL MANAGER 0x4024BAE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40247380 -- character class offsets
// UPGRADED: mods -- SetCharacterClassGazeAdditionChannelInfo is hookable
inline void SetCharacterClassGazeAdditionChannelInfo(float param1, float param2, int32_t charClassAddrRaw,
                                                     const uint32_t* bonePtr) {
    AOM_MOD_HOOK(SetCharacterClassGazeAdditionChannelInfo, param1, param2, charClassAddrRaw, bonePtr);
    ::manager::CharacterClass* const charClassAddr =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassAddrRaw));
    uint32_t offset = (*bonePtr >> 14) & 0xFFF0;
    float* dest = ::kernel::ps2mem::ps2ptr<float>(
        static_cast<std::uint32_t>(charClassAddr->gazeAddChannelDefs + offset));  // was 0x334 (retail)
    dest[0] = param1;
    dest[1] = param2;
}

// Exact port of ChangeCharacterObjControlTarget (RETAIL MANAGER 0x40250FC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024C738 -- character class offsets
// UPGRADED: mods -- ChangeCharacterObjControlTarget is hookable
void ChangeCharacterObjControlTarget(int32_t obj, int32_t target) {
    AOM_MOD_HOOK(ChangeCharacterObjControlTarget, obj, target);
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    cc->controlTarget = target;
}

// Exact port of DebugResetCharacterObjControlTarget (RETAIL MANAGER 0x40246718)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242268 -- character class offsets
// UPGRADED: mods -- DebugResetCharacterObjControlTarget is hookable
inline void DebugResetCharacterObjControlTarget(int32_t objA, int32_t objB) {
    AOM_MOD_HOOK(DebugResetCharacterObjControlTarget, objA, objB);
    // GetCharacterClass, inlined by the compiler at all three sites: lbu 8(obj), beq 9 / xor 22 / movz.
    const uint8_t clsA = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(objA))->type;  // 40092284-ac
    ::manager::CharacterClass* const ccA =
        (clsA == ::kernel::kScriptCharObj || clsA == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objA))
                   ->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    const uint8_t clsB = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(objB))->type;  // 400922b0-cc
    ::manager::CharacterClass* const ccB =
        (clsB == ::kernel::kScriptCharObj || clsB == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objB))
                   ->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);

    const int32_t target =
        *static_cast<int32_t*>(static_cast<void*>(reinterpret_cast<uint8_t*>(&ccA->controlTarget)));  // 400922d0
    const uint8_t clsT =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(target))->type;  // 400922d4-f4
    ::manager::CharacterClass* const ccT =
        (clsT == ::kernel::kScriptCharObj || clsT == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(target))
                   ->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    *static_cast<int32_t*>(static_cast<void*>(reinterpret_cast<uint8_t*>(&ccT->controlledTarget))) =
        target;                                              // 400922fc (jal delay)
    ::manager::ChangeCharacterObjControlTarget(objA, objB);  // 400922f8

    *static_cast<int32_t*>(static_cast<void*>(reinterpret_cast<uint8_t*>(&ccB->controlledTarget))) =
        objA;                                                                       // 4009230c (beq delay)
    if (objA != objB) {                                                             // 40092308
        *static_cast<uint8_t*>(static_cast<void*>(&ccB->hasControlledTarget)) = 1;  // 40092318
        ::manager::CopyGeometryPointer(
            &ccB->controlledTargetGeometryPointer,
            reinterpret_cast<::manager::GeometryPointer*>(                                  // 40092300
                static_cast<uint8_t*>(static_cast<void*>(&ccA->layout.geometryPointer))));  // 40092304 / 4009232c
    }
}

// Exact port of ChangeCharacterObjControlledTarget (RETAIL MANAGER 0x40250FF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024C760 -- character class offsets
// UPGRADED: coop -- a horse with a driver keeps it when a second player mounts
// UPGRADED: mods -- ChangeCharacterObjControlledTarget is hookable
void ChangeCharacterObjControlledTarget(int32_t obj, int32_t target, uint8_t* geoPtr, int32_t flag) {
    AOM_MOD_HOOK(ChangeCharacterObjControlledTarget, obj, target, geoPtr, flag);
    if (::aom_coopPillion(target, obj))
        return;
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::CharacterClass* p = cc;
    p->controlledTarget = target;  // 4009c7a0, PLAIN beq delay slot: both paths
    if (obj != target) {
        p->hasControlledTarget = 1;  // 4009c7ac, jal delay slot -> lands BEFORE the call
        ::manager::CopyGeometryPointer(&p->controlledTargetGeometryPointer,
                                       reinterpret_cast<::manager::GeometryPointer*>(geoPtr));
        p->controlledTargetFlag = flag;  // 4009c7b0
    }
}

// Exact port of ResetCharacterClassMailRelationalTriggerFlags (PREVIEW MANAGER 0x4024D310)
// UPGRADED: mods -- ResetCharacterClassMailRelationalTriggerFlags is hookable
// Six words, no FPU instruction: f12 passes through to the tail call, whose `sub.s f0,f0,f12`
// (0x4012F6F8) reads it.
// UNRECOVERABLE: the order of a0 and f12 -- the EABI draws them from separate pools. Choice:
// the float first, as in the callee DecreaseDamageLockTime(float, int32_t*).
inline void ResetCharacterClassMailRelationalTriggerFlags(float lockDelta, ::manager::CharacterClass* cc) {
    AOM_MOD_HOOK(ResetCharacterClassMailRelationalTriggerFlags, lockDelta, cc);
    DecreaseDamageLockTime(lockDelta, reinterpret_cast<int32_t*>(&cc->damageClass));
}

// Exact port of ResetCharacterClassAnimeFrameTableInfo (PREVIEW MANAGER 0x4024DE78):
// UPGRADED: mods -- ResetCharacterClassAnimeFrameTableInfo is hookable
inline void ResetCharacterClassAnimeFrameTableInfo(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(ResetCharacterClassAnimeFrameTableInfo, charClass);
    // @0x4024de80: lw a2,448(a0); @0x4024de84: beq a2,zero,0x4024df60 -> bare return.
    int32_t animCtx = static_cast<int32_t>(charClass->animation.curAnimation.addr);
    if (animCtx == 0) {
        return;
    }

    uint32_t raw1 =
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(animCtx))->eventTableA.word;
    uint32_t offset1 = raw1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t container1 = 0;
    if (offset1 != 0) {
        container1 = *::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<std::uint32_t>((animCtx + static_cast<int32_t>(offsetof(::manager::MotionKind, eventTableA))) -
                                       static_cast<int32_t>(offset1)));
    }

    // @0x4024deb4: beq a0,zero,0x4024dee8 ; @0x4024debc/c0: lw v1,12180(0x40030000) =
    // *(0x40032f94) (the DldSysUndefSymbol sentinel), beq a0,v1,0x4024dee8.  Both bail to a3 = 0.
    int32_t resolved1 = 0;
    extern int32_t DldSysUndefSymbol;
    if (container1 != 0 && container1 != DldSysUndefSymbol) {
        // @0x4024dec4-0x4024dee0: v0 = (a3>>18)&0xFFF; a1 = *(a0+8); a0 = *(a0+0x10);
        // v1 = *(a1+0xc); a3 = a0 + v0*v1
        resolved1 =
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container1))->dataAdrs) +
            static_cast<int32_t>((raw1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container1))
                        ->type->recordSize);
    }

    // Second back-reference, at animCtx+0x4c -- the same shape at 0x4024deec-0x4024df40.
    uint32_t raw2 =
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(animCtx))->eventTableB.word;
    uint32_t offset2 = raw2 & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t container2 = 0;
    if (offset2 != 0) {
        container2 = *::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<std::uint32_t>((animCtx + static_cast<int32_t>(offsetof(::manager::MotionKind, eventTableB))) -
                                       static_cast<int32_t>(offset2)));
    }

    int32_t resolved2 = 0;
    if (container2 != 0 && container2 != DldSysUndefSymbol) {
        resolved2 =
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container2))->dataAdrs) +
            static_cast<int32_t>((raw2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container2))
                        ->type->recordSize);
    }

    // @0x4024df58 `j 0x402e1a00` is a TAIL CALL: a0 = t0 = charClass+0x1f0 (latched at
    // 0x4024dea0, in a branch delay slot), a1 = a3 = resolved1, a2 = resolved2.
    ResetAnimeFrameTableInfo(reinterpret_cast<int32_t*>(&charClass->animation.animeFrameTableInfo.eventTableA),
                             resolved1, resolved2);
}

// Exact port of RequestCharacterClassSlip (RETAIL MANAGER 0x40257F00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253378 -- character class offsets
inline void RequestCharacterClassSlip(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    if (cc->slipRequest == ::manager::kSlipRequestNone) {
        cc->slipRequest = ::manager::kSlipRequestSlip;
    }
}

// Exact port of RequestCharacterClassNoClimbableSlip (RETAIL MANAGER 0x40257F18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253390 -- character class offsets
inline void RequestCharacterClassNoClimbableSlip(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->slipRequest = ::manager::kSlipRequestNoClimbable;
}

// Exact port of RequestCharacterClassRootOffset (RETAIL MANAGER 0x40258018)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253490 -- character class offsets
inline void RequestCharacterClassRootOffset(int32_t ccRaw, const float* offset) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    std::memcpy(cc->requestedRootOffset, offset, 16);
}

// Exact port of RequestCharacterClassWindForceMove (RETAIL MANAGER 0x40258058)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402534D0 -- character class offsets
inline void RequestCharacterClassWindForceMove(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->windForceMoveRequest = 1;
}

inline void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* windVector);
inline void GetPlaneFittingVector(float* out, const float* a, const float* b);
// Exact port of SetCharacterClassWindDynamics (RETAIL MANAGER 0x40263208)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DA50 -- character class offsets
// UPGRADED: mods -- SetCharacterClassWindDynamics is hookable
inline void SetCharacterClassWindDynamics(::manager::CharacterClass* cc, const float* windVector) {
    AOM_MOD_HOOK(SetCharacterClassWindDynamics, cc, windVector);
    using namespace vu0;

    // 400ada60: a0 = the untouched incoming a0, a1 = the untouched incoming a1; v0 discarded.
    GetLayoutClassWindGeometry((&cc->layout), windVector);

    const float* qPtr = ::kernel::ps2mem::ps2ptr<const float>(cc->layout.quatPtr.addr);
    float i = qPtr[0], j = qPtr[1], k = qPtr[2], s = qPtr[3];
    float yx = 2.0f * (i * j + k * s);
    float yy = 1.0f - 2.0f * (i * i + k * k);
    float yz = 2.0f * (j * k - i * s);
    // 400adaa0 `sqc2 vf6,0(sp)` -- the Y column is the a1 of BOTH GetPlaneFittingVector calls.
    alignas(16) float yAxis[4] = {yx, yy, yz, 0.0f};
    alignas(16) float fittingVector16[4] = {};
    alignas(16) float fittingVector32[4] = {};

    // 400adaa4/400adab0/400adab4/400adab8: a2 = *(cc+0x19c) + 0x60, a1 = sp+0, a0 = sp+0x10.
    ::manager::GeoDynamics* windGeo = cc->layout.geoDynamics.get();
    GetPlaneFittingVector(fittingVector16, yAxis, windGeo->relativeWind);

    // 400adabc-400adae8: vmul.xyz + the .w-lane dot3 + `vsqrt Q,vf7w`, read back through
    // `cfc2 v0,vc22` -> *(cc+0x504) = |sp+0x10 .xyz|.
    cc->relativeWindOnPlane = vsqrt(fittingVector16[0] * fittingVector16[0] + fittingVector16[1] * fittingVector16[1] +
                                    fittingVector16[2] * fittingVector16[2]);

    // 400adae0/400adaec/400adaf0/400adaf4/400adaf8: a2 = *(cc+0x19c) + 0x70 (re-read),
    // a1 = sp+0 (delay slot), a0 = sp+0x20.
    windGeo = cc->layout.geoDynamics.get();
    GetPlaneFittingVector(fittingVector32, yAxis, windGeo->wind);

    // 400adafc-400adb14: vmul.xyz then `vaddbc.x.y` + `vaddbc.x.z` accumulate into lane .x and
    // `qmfc2 v0,vf7` reads that lane -- NO sqrt.  *(cc+0x508) = the raw sum of squares.
    cc->windOnPlaneSq = fittingVector32[0] * fittingVector32[0] + fittingVector32[1] * fittingVector32[1] +
                        fittingVector32[2] * fittingVector32[2];
}

// Exact port of ResetCharacterObjGeoDynamics (RETAIL MANAGER 0x402621F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F310 -- character class offsets; retail also clears p_FD1, p_BE6, p_BE5, the slide vector and p_9C0
// UPGRADED: mods -- ResetCharacterObjGeoDynamics is hookable
inline void ResetCharacterObjGeoDynamics(int32_t obj) {
    AOM_MOD_HOOK(ResetCharacterObjGeoDynamics, obj);
    ::manager::CharacterClass* const charClassObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::CharacterClass* charClass = charClassObj;

    reinterpret_cast<int32_t&>(charClassObj->relativeSpeed) = 0;
    charClass->slipApplied = 0;
    charClass->slipRequest = 0;
    std::memset(charClassObj->slideVector, 0, 16);
    charClass->windForceMoveRequest = 0;
    std::memset(charClassObj->windVelocity, 0, 16);

    reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[0]) = 0;
    reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[2]) = 0;

    ::manager::GeoDynamics* objGeo = charClassObj->layout.geoDynamics.get();
    *reinterpret_cast<uint64_t*>(&objGeo->groundVelocity[0]) =
        reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[0]);
    *reinterpret_cast<uint64_t*>(&objGeo->groundVelocity[2]) =
        reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[2]);
    *reinterpret_cast<uint64_t*>(&objGeo->lastGroundVelocity[0]) =
        reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[0]);
    *reinterpret_cast<uint64_t*>(&objGeo->lastGroundVelocity[2]) =
        reinterpret_cast<uint64_t&>(charClassObj->layout.velocity[2]);

    uint8_t flag = reinterpret_cast<const uint8_t&>(charClassObj->layout.hasGeometryPointer);  // lbu
    objGeo->lastHasGeometryPointer = static_cast<int8_t>(flag);

    std::memcpy(objGeo->groundVelocityDelta, ::ZeroVector, 16);

    objGeo->groundVelocityDeltaLen = 0.0f;

    std::memset(&charClassObj->controlDef.groundVelocityDirX, 0, 16);
    std::memset(&charClassObj->controlDef.groundVelocityDeltaDirX, 0, 16);
    std::memset(&charClassObj->controlDef.localGroundVelocityX, 0, 16);
    std::memset(&charClassObj->controlDef.negLocalWindX, 0, 16);
}

// Exact port of GetCharacterClassOptionNodeBasePos (RETAIL MANAGER 0x402673D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40261E88 -- character class offsets
// UPGRADED: mods -- GetCharacterClassOptionNodeBasePos is hookable
inline void GetCharacterClassOptionNodeBasePos(float* out, const float* nodeQuats, const float* rootPos,
                                               const float* rootQuat, ::manager::CharacterClass* cc,
                                               int32_t optionIdx) {
    AOM_MOD_HOOK(GetCharacterClassOptionNodeBasePos, out, nodeQuats, rootPos, rootQuat, cc, optionIdx);
    const uint8_t* motData =
        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(cc->skeleton)));
    const ::vu0::vec4f scale = ::vu0::load(cc->layout.scale);
    const int32_t parent = static_cast<int32_t>(
        GetMotionOptionNodeParentId(static_cast<int32_t>(reinterpret_cast<uintptr_t>(motData)), optionIdx));
    alignas(16) float localQuat[4];
    alignas(16) float localPos[4];
    GetCharacterClassOptionNodeLocalQuaternionPos(localQuat, localPos, cc, optionIdx, 1);
    if (parent < 0) {
        {  // out = rows(q) . p + t * p.w
            const ::vu0::vec4f vf8 = ::vu0::vmove_xyz(::vu0::load(localPos), ::vu0::vmul(::vu0::load(localPos), scale));
            ::vu0::vec4f vf18 = ::vu0::load(rootPos);
            vf18.w = ::vu0::VF00.w;
            ::vu0::vec4f r0, r1, r2;
            ::vu0::quat_matrix_rows(::vu0::load(rootQuat), r0, r1, r2);
            ::vu0::vec4f acc = ::vu0::vmulabc_x(r0, vf8);
            acc = ::vu0::vmaddabc_y(acc, r1, vf8);
            acc = ::vu0::vmaddabc_z(acc, r2, vf8);
            ::vu0::store(out, ::vu0::vmaddbc_w(acc, vf18, vf8));
        }
        return;
    }
    alignas(16) float baseQuat[4];
    alignas(16) float basePos[4];
    GetMotionNodeBaseQuaternion(baseQuat, motData, nodeQuats, parent);
    GetMotionNodeBasePos(basePos, motData, nodeQuats, parent);
    {  // out = rows(q) . p + t * p.w
        const ::vu0::vec4f vf8 = ::vu0::load(localPos);
        ::vu0::vec4f vf18 = ::vu0::load(basePos);
        vf18.w = ::vu0::VF00.w;
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(baseQuat), r0, r1, r2);
        ::vu0::vec4f acc = ::vu0::vmulabc_x(r0, vf8);
        acc = ::vu0::vmaddabc_y(acc, r1, vf8);
        acc = ::vu0::vmaddabc_z(acc, r2, vf8);
        ::vu0::store(out, ::vu0::vmaddbc_w(acc, vf18, vf8));
    }
    {  // out = rows(q) . p + t * p.w
        const ::vu0::vec4f vf8 = ::vu0::vmove_xyz(::vu0::load(out), ::vu0::vmul(::vu0::load(out), scale));
        ::vu0::vec4f vf18 = ::vu0::load(rootPos);
        vf18.w = ::vu0::VF00.w;
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(rootQuat), r0, r1, r2);
        ::vu0::vec4f acc = ::vu0::vmulabc_x(r0, vf8);
        acc = ::vu0::vmaddabc_y(acc, r1, vf8);
        acc = ::vu0::vmaddabc_z(acc, r2, vf8);
        ::vu0::store(out, ::vu0::vmaddbc_w(acc, vf18, vf8));
    }
}

// Exact port of GetScriptCharacterClass (PREVIEW MANAGER 0x40289F28)
// UPGRADED: mods -- GetScriptCharacterClass is hookable
inline ScriptCharacterClass* GetScriptCharacterClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetScriptCharacterClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    return (reinterpret_cast<const ::kernel::IsysObj*>(o)->type == ::kernel::kScriptCharObj)
               ? &reinterpret_cast<ScriptCharObj*>(o)->scriptCharacter20
               : nullptr;
}

// Exact port of SetScriptCharacterObjReleaseCallBackFunc (RETAIL MANAGER 0x40292600)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A078 -- script class tail +0xE0
inline void SetScriptCharacterObjReleaseCallBackFunc(int32_t obj, int32_t callbackFunc, int32_t callbackArg) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    // movn: any type but 9 leaves the base 0, so the two stores land in page 0.
    ::manager::ScriptCharacterClass* const classBase =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptCharObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(o)->scriptCharacter20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(0u);
    classBase->releaseCallbackArg = callbackArg;
    classBase->releaseCallback = callbackFunc;
}

// Exact port of ResetCharacterObj4DDynamicsInfo (RETAIL MANAGER 0x40248140)
// UPGRADED: big_head -- scales the head's palette entry while the cheat is on
// UPGRADED: mods -- ResetCharacterObj4DDynamicsInfo is hookable
inline void ResetCharacterObj4DDynamicsInfo(void* obj) {
    AOM_MOD_HOOK(ResetCharacterObj4DDynamicsInfo, obj);
    using namespace vu0;
    // Get character class pointer from object
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;

    void* charClass = nullptr;
    ::manager::LayoutClass* charClassLayout = reinterpret_cast<::manager::LayoutClass*>(charClass);
    ::manager::CharacterClass* charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);

    // Type 0x09 (CHARACTER_1) has char class at +0x90
    if (objType == ::kernel::kScriptCharObj) {
        charClass = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(obj) +
                                            offsetof(::manager::ScriptCharObj, scriptCharacter20.character70));
        charClassLayout = reinterpret_cast<::manager::LayoutClass*>(charClass);
        charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    }
    // Type 0x16 (CHARACTER_2) also has char class at +0x90
    else if (objType == ::kernel::kScriptLwsOrientObj) {
        charClass = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(obj) +
                                            offsetof(::manager::ScriptLwsOrientObj, scriptLwsOri20.character70));
        charClassLayout = reinterpret_cast<::manager::LayoutClass*>(charClass);
        charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    }

    if (charClass == nullptr) {
        return;
    }

    // Load vec4 from pointer at +0x138, store to +0x500
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* ptr138 = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charClassObj->layout.prevPosPtr.addr));
    vec4f vec138 = load(ptr138);
    store(charClassObj->prevPrevPos, vec138);

    UpdateLayoutClassPastGeometry(charClassLayout);

    // Copy vec4 from +0x4c0 to +0x4d0
    vec4f vec4c0 = load(charClassObj->collisionFinderPos);
    store(charClassObj->prevCollisionFinderPos, vec4c0);

    // Call function 0x40277bf8
    UpdateLayoutClassGeometry(charClassLayout);

    // Load flags at +0x1bc
    uint8_t flags = charClassObj->layout.matrixFlags;

    if ((flags & ::manager::kLayoutNodeSkin) != 0) {
        // Load count from +0x1b4
        int16_t count = charClassObj->layout.nbNodes;

        if (count > 0) {
            // Get pointers to three arrays
            void* array15c = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(charClassObj->layout.nodeMatrices4.addr));  // source matrices
            void* array160 = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(charClassObj->layout.nodeMatrices8.addr));  // dest matrices
            void* array2d8 = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(charClassObj->initialInverseMatrices.addr));  // transform matrices

            // Loop over count
            for (int i = 0; i < count; i++) {
                uintptr_t offset = i * 64;  // 4x4 matrix = 64 bytes

                // Load 4x4 transform matrix from array15c
                vec4f vf14 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array15c) + offset + 0));
                vec4f vf15 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array15c) + offset + 16));
                vec4f vf16 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array15c) + offset + 32));
                vec4f vf17 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array15c) + offset + 48));

                // Load 4x4 source matrix from array2d8
                vec4f vf24 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array2d8) + offset + 0));
                vec4f vf25 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array2d8) + offset + 16));
                vec4f vf26 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array2d8) + offset + 32));
                vec4f vf27 = load(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array2d8) + offset + 48));

                // VU0 matrix multiply: result = transform * source
                // For each column of source matrix:
                vec4f result24, result25, result26, result27;
                vec4f acc;
                acc = vmulabc_x(vf14, vf24);
                acc = vmaddabc_y(acc, vf15, vf24);
                acc = vmaddabc_z(acc, vf16, vf24);
                result24 = vmaddbc_w(acc, vf17, vf24);

                acc = vmulabc_x(vf14, vf25);
                acc = vmaddabc_y(acc, vf15, vf25);
                acc = vmaddabc_z(acc, vf16, vf25);
                result25 = vmaddbc_w(acc, vf17, vf25);

                acc = vmulabc_x(vf14, vf26);
                acc = vmaddabc_y(acc, vf15, vf26);
                acc = vmaddabc_z(acc, vf16, vf26);
                result26 = vmaddbc_w(acc, vf17, vf26);

                acc = vmulabc_x(vf14, vf27);
                acc = vmaddabc_y(acc, vf15, vf27);
                acc = vmaddabc_z(acc, vf16, vf27);
                result27 = vmaddbc_w(acc, vf17, vf27);

                // Store result matrix to array160
                store(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array160) + offset + 0), result24);
                store(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array160) + offset + 16), result25);
                store(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array160) + offset + 32), result26);
                store(reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(array160) + offset + 48), result27);
            }
        }
    }

    // Reload flags (may have changed)
    flags = charClassObj->layout.matrixFlags;

    if ((flags & ::manager::kLayoutNodeQuats) != 0) {
        // Load vec4 from pointer at +0x154, store to +0x450
        void* ptr154 = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charClassObj->layout.nodeQuats.addr));
        vec4f vec154 = load(ptr154);
        store(charClassObj->node0Quat, vec154);
    }
    aomcc_big_head_apply(reinterpret_cast<std::uint8_t*>(charClassObj), 0);

    optionNodeParentChainAccum(charClassObj);
}
