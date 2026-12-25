#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cstdio>                            // AOM_DIAG_SCHAR drain probes
#include <cstdlib>                           // getenv
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::createPartition (32-bit seq/geo scratch)
#include "../../manager/character/character_class_struct.h"

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE
// Non-inline: link/bridges/charactrl_wire_bridge.cpp includes this file without the manager bodies and links to
// the COMDATs main.cpp emits.
namespace manager {
void InitAnimationClass(int32_t* animSlotPtr, int32_t nextRes);            // 0x4023BB78
void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);  // 0x402E1A00
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);                 // 0x402ACB68
void ReleaseCharacterClassAddMotSyncAnim(uint64_t slotHandle);  // 0x402421E0
}

namespace gamecore {
namespace subanim_drain {

extern "C" {
float GetMotionStretchRatio(int32_t motionPlusOffset);          // 0x40235020 (returns FLOAT f0)
int32_t GetMotionResourceOriginalFrames(int32_t motionPlus50);  // 0x40234ed8
int32_t sad_GetMotionResourceFrames(int32_t motionPlus50);
// advanceSubAnimDrain heavy sub-geometry-creation leaves:
void sad_CallMotShiftCallBackElemEntryFunc(const int32_t* listBase, int32_t entry, int32_t arg);  // 0x40243a28
void sad_CallMotShiftCallBackElemLeaveFunc(const int32_t* listBase, int32_t entry, int32_t arg);  // 0x402439b8
// The motion-class enter/leave words and the _MotionOrient +0x14 word are PS2 code words;
// every `jalr` on one here goes through the motion seam (link_bridges.h).
// UNRECOVERABLE: a1 at those `jalr`s is whatever the preceding `jal` left in it (the callee
// is free to clobber a1).  Choice: 0, as startMotionTransition's enter/leave sites pass;
// the one mapped word that reads a1 is 0x40254038.
void aomcc_motion_execCallback(uint32_t ps2CodeWord, uint64_t a0, int32_t a1);
int32_t sad_CreateScriptAnimationSequence(int32_t seqParams);                                         // 0x40283f88
void SetScariptAnimationObjMotSyncSlotId(int32_t obj, int32_t slotId);                                // 0x40289148
int32_t PlayScriptAnimationSequence(int32_t ctx, int32_t cleanup, int32_t startFrame, int32_t mode);  // 0x40281240
void SetScriptAnimationObjChildEntryGroup(int32_t obj, int32_t group);                                // 0x40287ef8
void sad_ExecMotionSyncAnimation(int32_t obj, float blendWeight, float timeDelta);  // 0x402879d8 (a1=0 at drain sites)
void sad_EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volGroup);   // 0x40288ed8
void sad_isysAddGroupWithLinkParam4(int32_t obj, int32_t group, int32_t a2, int32_t a3);  // KERNEL 0x40018ad0
int32_t GetAnimationClassCurrentInfo(int32_t animClass, int32_t resPlus50, float frames,
                                     float deltaTime);  // 0x4023bc00 (true 4-arg ABI)
int32_t sad_MotionKindAlways();                         // *(MotionKind_ALWAYS)
}

inline void applyAnimationSlotState(int32_t slot, int32_t geoPtr);
inline void advanceSubAnimDrain(float dt, int32_t charId, ::manager::CharacterClass* cc, int32_t slotIdx,
                                int32_t geoPtr);
inline void startNewSubAnimSlot(float dt, int32_t charId, ::manager::CharacterClass* cc, int32_t entry);
inline int32_t updateExistingSubAnimSlot(float dt, int32_t charId, int32_t slotIdx, int32_t entry, int32_t geo);
inline void dispatchSubAnimation(float dt, int32_t charId, int32_t subAnimId);
inline void advanceSubAnimationSlots(int32_t charId, float dt);

// Exact port of applyAnimationSlotState (PREVIEW MANAGER 0x4024D770), unnamed FUN_4024d770
// Name invented: not in the binary
// UPGRADED: mods -- applyAnimationSlotState is hookable
inline void applyAnimationSlotState(int32_t slot, int32_t geoPtr) {
    AOM_MOD_HOOK(applyAnimationSlotState, slot, geoPtr);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::AdditionMotion* const rec = ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(slot));
    ::manager::InitAnimationClass(&rec->curAnimation, geoPtr);
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    // 0x4009D790 / 0x4009D7F4: the two refs are read off a1 (the motion resource), not the slot.
    const uint32_t refA = static_cast<uint32_t>(geoPtr) + offsetof(::manager::MotionKind, eventTableA);
    const ::kernel::ps2mem::BackRef<void> tagA = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refA);
    const uint32_t baseA = tagA.back() != 0 ? *ps2ptr<uint32_t>(refA - tagA.back()) : 0u;
    int32_t resA = 0;
    if (baseA != 0 && baseA != undef)
        resA = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(baseA)->dataAdrs +
                                    tagA.index() * ps2ptr<::kernel::SheetHeader>(baseA)->type->recordSize);
    const uint32_t refB = static_cast<uint32_t>(geoPtr) + offsetof(::manager::MotionKind, eventTableB);
    const ::kernel::ps2mem::BackRef<void> tagB = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refB);
    const uint32_t baseB = tagB.back() != 0 ? *ps2ptr<uint32_t>(refB - tagB.back()) : 0u;
    int32_t resB = 0;
    if (baseB != 0 && baseB != undef)
        resB = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(baseB)->dataAdrs +
                                    tagB.index() * ps2ptr<::kernel::SheetHeader>(baseB)->type->recordSize);
    ::manager::ResetAnimeFrameTableInfo(rec->animeFrameTableInfo, resA, resB);
    rec->state = ::manager::kAdditionMotionActive;  // ACTIVATE
}

// Exact port of advanceSubAnimDrain (RETAIL MANAGER 0x40252118)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D878 -- five entry callbacks at geoPtr+0x94
// UPGRADED: mods -- advanceSubAnimDrain is hookable
inline void advanceSubAnimDrain(float dt, int32_t charId, ::manager::CharacterClass* cc, int32_t slotIdx,
                                int32_t geoPtr) {
    AOM_MOD_HOOK(advanceSubAnimDrain, dt, charId, cc, slotIdx, geoPtr);
    int32_t slot = cc->additionMotions + (slotIdx << 7);

    // *** ACTIVATE the slot (writes slot+0x44=0 + slot+0x4=geoPtr through InitAnimationClass). ***
    applyAnimationSlotState(slot, geoPtr);

    {
        const uint32_t* cb = ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(geoPtr))->entryCode;
        for (int i = 4; i >= 0; --i, ++cb) {
            int32_t fn = static_cast<int32_t>(*cb);
            if (fn != 0)
                aomcc_motion_execCallback(static_cast<uint32_t>(fn), static_cast<uint32_t>(charId), 0);
        }
    }

    // Two CallMotShiftCallBackElemEntryFunc(shift list, geoPtr, charId) calls (0x4024d918/0x4024d928).
    sad_CallMotShiftCallBackElemEntryFunc(&cc->motShiftCallBackMaxEntry, geoPtr, charId);
    sad_CallMotShiftCallBackElemEntryFunc(&cc->motShiftCallBackMaxEntry, geoPtr, charId);

    {
        using ::kernel::ps2mem::ps2ptr;
        const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
        uint32_t refSlot = static_cast<uint32_t>(geoPtr) + offsetof(::manager::MotionKind, syncAnimA);
        for (int syncRefLeft = 1; syncRefLeft >= 0; --syncRefLeft, refSlot += 4) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refSlot);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(refSlot - tag.back()) : 0u;
            int32_t geo = 0;
            if (base != 0 && base != undef)
                geo = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
            if (geo == 0)
                continue;  // 0x4024d994 beql s0,0 -> next (da78)
            ::manager::CharacterClass* const cc2 = ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));  // 0x4024d9a4
            // sp+0 geo-pointer block (0x40 bytes) — 32-bit-handle-backed scratch.
            static thread_local uintptr_t s_geoScratch = ::kernel::ps2mem::createPartition(0x40 + 0x40, 0x40);
            const int32_t geoBlock = static_cast<int32_t>(static_cast<uint32_t>(s_geoScratch));
            // IdentityQuaternion=(0,0,0,1) (arg4) + ZeroPoint=(0,0,0,1) (arg5); reloc-trap fix
            // (decoded 0x40033000 = NaN garbage, 0x40033080 = All1Vector; arena unwired -> back a
            //  ps2mem-addressable const block with the true values), see op1-camera-up-reloc-trap
            static thread_local uintptr_t s_idqZpConst = [] {
                uintptr_t p = ::kernel::ps2mem::createPartition(0x20, 0x10);
                float* f = reinterpret_cast<float*>(p);
                f[0] = 0.0f;
                f[1] = 0.0f;
                f[2] = 0.0f;
                f[3] = 1.0f;  // IdentityQuaternion @ +0x00
                f[4] = 0.0f;
                f[5] = 0.0f;
                f[6] = 0.0f;
                f[7] = 1.0f;  // ZeroPoint          @ +0x10
                return p;
            }();
            const int32_t idqZpPs2 = static_cast<int32_t>(static_cast<uint32_t>(s_idqZpConst));
            ::manager::SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(
                    ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(geoBlock))),
                static_cast<std::int32_t>(charId), -1,
                ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(idqZpPs2)),
                ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(idqZpPs2 + 0x10)));  // 0x402acb68
            static thread_local uintptr_t s_seqScratch = ::kernel::ps2mem::createPartition(0x30 + 0x10, 0x10);
            int32_t* seqParams = reinterpret_cast<int32_t*>(s_seqScratch);
            seqParams[0] = geo;
            seqParams[1] = ::kernel::rootPtn;
            seqParams[2] = geoBlock;
            seqParams[3] = 0;
            seqParams[4] = 0;
            seqParams[5] = 0;
            seqParams[6] = charId;
            seqParams[7] = cc2->animSequenceThreadEntry;
            seqParams[8] = 0;
            seqParams[9] = 0;
            seqParams[10] = -1;
            int32_t obj = sad_CreateScriptAnimationSequence(static_cast<int32_t>(static_cast<uint32_t>(s_seqScratch)));
            if (obj == 0)
                continue;                                       // 0x4024da08 beq s0,0 -> next (da74)
            SetScariptAnimationObjMotSyncSlotId(obj, slotIdx);  // 0x40289148
            PlayScriptAnimationSequence(obj, 0, -1, 2);         // 0x40281240
            SetScriptAnimationObjChildEntryGroup(obj, slot);    // 0x40287ef8
            // 0x4009DA44 div.s f13,f20(=1.0),f21 ; 0x4009DA50 mov.s f12,f21 — the pair is
            // (x, 1/x) of THIS function's incoming f13.  The div is unconditional; x==0 is
            // gated off upstream by GetSubAnimation's `c.eq.s f20,f0` on its own f13.
            sad_ExecMotionSyncAnimation(obj, dt, ::vu0::ps2_div(1.0f, dt));           // 0x402879d8
            sad_EntryScriptAnimationObjJudgeVolumeGroup(obj, cc2->judgeVolumeClass);  // 0x40288ed8
            sad_isysAddGroupWithLinkParam4(obj, slot, 0, 0);                          // KERNEL 0x40018ad0
        }
    }
}

// Exact port of startNewSubAnimSlot (RETAIL MANAGER 0x40253560)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024ECA0 -- character class offsets
// UPGRADED: mods -- startNewSubAnimSlot is hookable
inline void startNewSubAnimSlot(float dt, int32_t charId, ::manager::CharacterClass* cc, int32_t entry) {
    AOM_MOD_HOOK(startNewSubAnimSlot, dt, charId, cc, entry);
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::MotionOrient* const ent = ps2ptr<::manager::MotionOrient>(static_cast<uint32_t>(entry));
    const uint32_t ref = static_cast<uint32_t>(entry) + offsetof(::manager::MotionOrient, toMotion);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t refBase = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    int32_t geoPtr = 0;
    if (refBase != 0 && refBase != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        geoPtr = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(refBase)->dataAdrs +
                                      tag.index() * ps2ptr<::kernel::SheetHeader>(refBase)->type->recordSize);

    int32_t slotBase = cc->additionMotions;
    int32_t count = cc->additionMotionCount;
    ::manager::AdditionMotion* const slots = ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(slotBase));

    // loop1: find an EXISTING slot (status != -2) whose subRef matches geoPtr.
    int32_t idx = -1;
    for (int32_t i = 0; i < count; ++i) {
        if (slots[i].state != ::manager::kAdditionMotionFree && slots[i].curAnimation == geoPtr) {
            idx = i;
            break;
        }
    }

    float blendLength = 0.0f, blendRatio = 1.0f;
    bool activate = false;

    if (idx >= 0) {
        // matched existing slot -> blend-timing test (0x4024edd0..ee14).
        const ::manager::AdditionMotion* const slot = &slots[idx];
        float shiftFrame = ent->shiftFrame;
        // 0x402536a0: v0 = slot + 4, so the reads are slot+0xC and slot+0x2C.
        float slotF2 = slot->animationFrame;
        if (!(shiftFrame < blendLength)) {  // c.olt.s f1,f20; bc1t skips the multiply
            shiftFrame = shiftFrame * slot->motionStretchRatio;
        }
        if (blendLength <= shiftFrame && shiftFrame < slotF2) {  // c.ole.s f20,f1 ; c.olt.s f1,f2
            blendLength = ent->interpFrames;
            blendRatio = 0.0f;
            activate = true;
        }
    } else {
        // loop2: find the first FREE slot (status == -2).
        idx = -1;
        for (int32_t i = 0; i < count; ++i) {
            if (slots[i].state == ::manager::kAdditionMotionFree) {
                idx = i;
                break;
            }
        }
        if (idx >= 0)
            activate = true;  // free slot found -> activate
    }

    if (activate && idx >= 0) {
        // 0x4009EE28.  This body never writes f12/f13 (f20/f21 are its own scratch), so the
        // caller's pair reaches advanceSubAnimDrain unchanged — forwarded, not dead.
        advanceSubAnimDrain(dt, charId, cc, idx, geoPtr);
        slots[idx].blendLength = blendLength;
        slots[idx].blendRatio = blendRatio;
    }
}

// Exact port of dispatchSubAnimation (RETAIL MANAGER 0x40253980)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024F0D0 -- the time step arrives in f12 (preview f13); no request counter in MANAGER .data
// UPGRADED: mods -- dispatchSubAnimation is hookable
inline void dispatchSubAnimation(float dt, int32_t charId, int32_t subAnimId) {
    AOM_MOD_HOOK(dispatchSubAnimation, dt, charId, subAnimId);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    uint8_t* const cc = ps2ptr<uint8_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const uint32_t listHead = static_cast<uint32_t>(ccObj->subAnimationListRef);
    int32_t nullSent = sad_MotionKindAlways();
    bool handled = false;

    int32_t cnt = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(listHead);
        const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(listHead - tag.back()) : 0u;
        if (node != 0 && node != undef)
            cnt = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(node)->count);
    }
    uint32_t base = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(listHead);
        const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(listHead - tag.back()) : 0u;
        if (node != 0 && node != undef)
            base = ps2ptr<::kernel::SheetHeader>(node)->dataAdrs;
    }

    if (AOM_DBG_ON(DiagSchar)) {
        static int s_dn = 0;
        if (s_dn++ < 3)
            AOM_DBG_ERR("[dispatch] charId=0x%08x subAnimId=0x%08x cc=0x%08x listHead=0x%08x "
                        "cnt=%d base=0x%08x\n",
                        (unsigned)charId, (unsigned)subAnimId, (unsigned)reinterpret_cast<std::uintptr_t>(cc),
                        (unsigned)listHead, cnt, (unsigned)base);
    }

    // loop1: refresh a matching ACTIVE slot.
    {
        uint32_t ent = base;
        for (int32_t i = 0; i < cnt; ++i, ent += 0x1c) {
            int32_t geo = 0;
            {
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ent);
                const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(ent - tag.back()) : 0u;
                if (node != 0 && node != undef)
                    geo = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(node)->type->recordSize);
            }
            if (geo == nullSent)
                continue;
            int32_t sub = 0;
            {
                const uint32_t ref = ent + 4u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (node != 0 && node != undef)
                    sub = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(node)->type->recordSize);
            }
            if (sub != subAnimId)
                continue;
            int32_t slotCnt = ccObj->additionMotionCount;
            const ::manager::AdditionMotion* const slots =
                ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(ccObj->additionMotions));
            int32_t idx = -1;
            for (int32_t j = 0; j < slotCnt; ++j) {
                if (slots[j].state != ::manager::kAdditionMotionFree && slots[j].curAnimation == geo) {
                    idx = j;
                    break;
                }
            }
            if (idx >= 0) {
                handled = true;
                // a3 at 0x4009F2F4 is the entry[0] geo formed at 0x4009F22C, untouched since.
                if (updateExistingSubAnimSlot(dt, charId, idx, static_cast<int32_t>(ent), geo) != 0)
                    return;
            }
        }
    }
    if (handled)
        return;

    // loop2: take a FREE slot for a not-yet-bound request.
    {
        uint32_t ent = base;
        for (int32_t i = 0; i < cnt; ++i, ent += 0x1c) {
            int32_t geo0 = 0;
            {
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ent);
                const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(ent - tag.back()) : 0u;
                if (node != 0 && node != undef)
                    geo0 = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                                                tag.index() * ps2ptr<::kernel::SheetHeader>(node)->type->recordSize);
            }
            if (geo0 != nullSent)
                continue;
            int32_t sub = 0;
            {
                const uint32_t ref = ent + 4u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t node = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (node != 0 && node != undef)
                    sub = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(node)->type->recordSize);
            }
            if (sub != subAnimId)
                continue;
            if (AOM_DBG_ON(DiagSchar)) {
                static int s_en = 0;
                if (s_en++ < 8)
                    AOM_DBG_ERR("[dispatch-ent] i=%d ent=0x%08x sub=0x%08x <SUB MATCH>\n", i, (unsigned)ent,
                                (unsigned)sub);
            }
            startNewSubAnimSlot(dt, charId, ccObj, static_cast<int32_t>(ent));
        }
    }
}

// Exact port of updateExistingSubAnimSlot (RETAIL MANAGER 0x40253710)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024EE50 -- leave callbacks at res+0xA8
// UPGRADED: mods -- updateExistingSubAnimSlot is hookable
inline int32_t updateExistingSubAnimSlot(float dt, int32_t charId, int32_t slotIdx, int32_t entry, int32_t geo) {
    AOM_MOD_HOOK(updateExistingSubAnimSlot, dt, charId, slotIdx, entry, geo);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const cc = ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));  // 0x4009EE98
    const ::manager::MotionOrient* const ent = ps2ptr<::manager::MotionOrient>(static_cast<uint32_t>(entry));
    const uint32_t ref = static_cast<uint32_t>(entry) + offsetof(::manager::MotionOrient, toMotion);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t refBase = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    int32_t res = 0;
    if (refBase != 0 && refBase != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        res = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(refBase)->dataAdrs +
                                   tag.index() * ps2ptr<::kernel::SheetHeader>(refBase)->type->recordSize);
    int32_t slotBase = cc->additionMotions;
    int32_t slot = slotBase + slotIdx * 0x80;
    ::manager::AdditionMotion* const rec = ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(slot));

    float shiftFrame = ent->shiftFrame;
    int32_t status = rec->state;
    bool doUpdate = false;
    if (shiftFrame < 0.0f) {
        if (status == ::manager::kAdditionMotionEnded)
            doUpdate = true;  // 0x4024ef58 region (negative timing -> pending-free)
    } else {
        float frac = shiftFrame * rec->motionStretchRatio;
        if (frac < rec->animationFrame)
            doUpdate = true;
    }
    if (!doUpdate)
        return 0;

    // cbFn = *(entry+0x14) is fetched BEFORE the rebuild (decompile order).
    int32_t cbFn = static_cast<int32_t>(ent->shiftCallback);

    if (geo == res) {
        // same-resource: reset slot in place (re-activates +0x44=0 via applyAnimationSlotState).
        applyAnimationSlotState(slot, rec->curAnimation);
    } else {
        // different resource: tear down + rebuild fresh (decompile order: -2 first).
        ::manager::CharacterClass* const cc2 = ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));  // 0x4009EF8C
        int32_t oldRes = rec->curAnimation;
        rec->state = ::manager::kAdditionMotionFree;
        const uint32_t* cbSlot = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(oldRes))->leaveCode;
        for (int i = 1; i >= 0; --i, ++cbSlot) {
            const int32_t fn = static_cast<int32_t>(*cbSlot);
            if (fn != 0)
                aomcc_motion_execCallback(static_cast<uint32_t>(fn), static_cast<uint32_t>(charId), 0);
        }
        sad_CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, oldRes, charId);
        sad_CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, oldRes, charId);
        ::manager::ReleaseCharacterClassAddMotSyncAnim(static_cast<uint64_t>(slot));
        advanceSubAnimDrain(dt, charId, cc, slotIdx, res);  // 0x4009F00C, f13=f21 in the delay slot
    }

    // entry callback at entry+0x14 (run if present), then blend fields slot+0x50/+0x54.
    if (cbFn != 0)
        aomcc_motion_execCallback(static_cast<uint32_t>(cbFn), static_cast<uint32_t>(charId), 0);
    float blend = ent->interpFrames;
    if (blend == 0.0f) {
        rec->blendLength = 0.0f;
        rec->blendRatio = 1.0f;
    } else {
        if (res != 0)
            (void)GetMotionResourceOriginalFrames(res + 0x50);
        float frac = rec->motionStretchRatio;
        rec->blendRatio = 0.0f;
        rec->blendLength = blend * frac;
    }
    return doUpdate;
}

// Exact port of advanceSubAnimationSlots (RETAIL MANAGER 0x40252358)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024DAC0 -- leave callbacks at res+0xA8, a finished slot parks on its last frame
// UPGRADED: mods -- advanceSubAnimationSlots is hookable
inline void advanceSubAnimationSlots(int32_t charId, float dt) {
    AOM_MOD_HOOK(advanceSubAnimationSlots, charId, dt);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    if (cc->additionMotionCount <= 0)
        return;
    int32_t slotBase = cc->additionMotions;
    for (int32_t i = 0;; ++i) {
        int32_t slot = slotBase + (i << 7);
        ::manager::AdditionMotion* const rec =
            ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(slot));
        int32_t status = rec->state;
        if (status == ::manager::kAdditionMotionEnded) {
            ::manager::CharacterClass* const cc2 =
                ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
            int32_t res = rec->curAnimation;
            rec->state = ::manager::kAdditionMotionFree;
            const uint32_t* cbSlot =
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(res))->leaveCode;
            for (int32_t k = 1; k >= 0; --k, ++cbSlot) {
                int32_t fn = static_cast<int32_t>(*cbSlot);
                if (fn != 0)
                    aomcc_motion_execCallback(static_cast<uint32_t>(fn), static_cast<uint32_t>(charId), 0);
            }
            sad_CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, res, charId);
            sad_CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, res, charId);
            ::manager::ReleaseCharacterClassAddMotSyncAnim(static_cast<uint64_t>(slot));
            status = rec->state;
        }
        if (status >= 0) {
            int32_t res = rec->curAnimation;
            rec->pastAnimationFrame = rec->animationFrame;
            const ::manager::MotionKind* const motion =
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(res));
            float frames = static_cast<float>(motion->frameRate);
            if ((motion->playSpeedFlags >> 1 & 1u) != 0) {
                frames = frames * cc->motionSpeedScale * cc->motionPlaySpeedRatio;
            }
            if (GetAnimationClassCurrentInfo(slot + 4, res + 0x50, frames, dt) != 0) {
                rec->state = ::manager::kAdditionMotionEnded;
                rec->animationFrame = static_cast<float>(sad_GetMotionResourceFrames(res + 0x50));
            }
            float blendLen = rec->blendLength;
            float* ratio = &rec->blendRatio;
            if (blendLen == 0.0f) {
                *ratio = 1.0f;
            } else {
                float cur = rec->animationFrame;
                if (blendLen < cur)
                    *ratio = 1.0f;
                else
                    *ratio = ::vu0::ps2_div(cur, blendLen);
            }
        }
        if (i + 1 >= cc->additionMotionCount)
            break;
        slotBase = cc->additionMotions;
    }
}

// Exact port of GetSubAnimation (RETAIL MANAGER 0x40258D28)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254150 -- one time step in f12 (preview f13); no request counter in MANAGER .data; the request count and array are read once
// UPGRADED: mods -- GetSubAnimation is hookable
inline int GetSubAnimation(int32_t charId, float dt) {
    AOM_MOD_HOOK(GetSubAnimation, charId, dt);
    if (dt == 0.0f)
        return 0;
    advanceSubAnimationSlots(charId, dt);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charId)))));
    int32_t n = cc->additionMotionChangeRequestCount;
    const uint32_t* req = ::kernel::ps2mem::ps2ptr<uint32_t>(cc->additionMotionChangeRequests);
    for (--n; n != -1; --n)
        dispatchSubAnimation(dt, charId, static_cast<int32_t>(*req++));
    cc->additionMotionChangeRequestCount = 0;
    return 1;
}

}
}  // namespace gamecore::subanim_drain
