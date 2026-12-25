#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../name_registry_backend.h"

#include <cstdint>
#include <cstdio>   // BANKED-GAP fprintf (AOM_DIAG_SCHAR)
#include <cstdlib>  // getenv
#include "../../manager/character/character_class_struct.h"

inline void CheckLetter(void* obj, void (*callback)(void*, void*));  // 0x402df430
// The GAMECORE bodies collisionSubtaskDispatch's row-handler jalr reaches (aomcc_csub_callHandler).
namespace gamecore {
inline void nico_timeSlow(std::int32_t obj);    // 0x40111718
inline void nico_timeResume(std::int32_t obj);  // 0x40111780
}
extern "C" {

// RecvCharacterObjMail (0x4024d328) leaf adapters (charactrl_wire_bridge.cpp TU).
int32_t aomcc_DeleteTwoWayLink(int32_t nodeAddr) {
    return ::manager::DeleteTwoWayLink(nodeAddr);  // 0x402c1328
}
int32_t aomcc_AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr) {
    return ::manager::AddTwoWayLinkNext(headAddr, nodeAddr);  // 0x402c1300
}
int32_t aomcc_RecvSubMsg(int32_t queue, void* buf, int32_t size) {
    return ::kernel::_isysRecvSubMsg(  // 0x4001bb60 (host-equiv: queue empty -> 0)
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(queue))), buf, size);
}
void aomcc_SetCharacterClassMotionAddSyncMode(uint8_t* charClass, uint8_t* param) {
    ::manager::SetCharacterClassMotionAddSyncMode(reinterpret_cast<::manager::CharacterClass*>(charClass),
                                                  param);  // 0x402426d8
}
void aomcc_RequestCharacterClassAdditionMotionChange(uint8_t* charClass, int32_t motionId) {
    ::manager::RequestCharacterClassAdditionMotionChange(charClass, motionId);  // 0x402533d0
}
void aomcc_ResetCharacterClassMailRelationalTriggerFlags(float lockDelta, uint8_t* ccRaw) {
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    ::manager::ResetCharacterClassMailRelationalTriggerFlags(lockDelta, cc);  // 0x4024d310
}
void aomcc_CheckLetter(int32_t obj, int32_t letterPtr) {
    ::CheckLetter(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),  // 0x402df430
                  reinterpret_cast<void (*)(void*, void*)>(static_cast<uintptr_t>(static_cast<uint32_t>(letterPtr))));
}
void aomcc_iosPadGetXZInputL(float* out, const void* padData) {
    ::kernel::iosPadGetXZInputL(out, padData);  // 0x40005870 -> host pad system
}
void aomcc_GetDifferencialQuaternionWithNoRegularize(void* out, const void* a1, const void* a2, const void* a3) {
    ::kernel::GetDifferencialQuaternionWithNoRegularize(
        reinterpret_cast<float*>(out), reinterpret_cast<const float*>(a1), reinterpret_cast<const float*>(a2),
        reinterpret_cast<const float*>(a3));
}
void aomcc_GetMainAnimation(int32_t obj, float dt) {
    ::manager::GetMainAnimation(obj, dt);
}
void aomcc_GetSubAnimation(int32_t obj, float dt) {
    // TEMP PROBE (AOM_DIAG_SCHAR): the drain entry's time step and the live reqCount.
    static int s_n = 0;
    if (AOM_DBG_ON(DiagSchar) && s_n < 8) {
        ++s_n;
        int32_t cc = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        ::manager::CharacterClass* const ccObj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
        int reqc = cc ? (int)ccObj->additionMotionChangeRequestCount : -1;
        std::fprintf(stderr,
                     "[drain-probe] GetSubAnimation obj=0x%08x dt=%.4f cc=0x%08x additionMotionChangeRequestCount=%d\n",
                     (unsigned)obj, (double)dt, (unsigned)cc, reqc);
    }
    static bool w = false;
    if (!w && AOM_DBG_ON(DiagSchar)) {
        w = true;
        std::fprintf(stderr,
                     "[controltarget] GetSubAnimation 0x40254150 drain is LIVE (subanim_drain_re.h; leaves un-banked "
                     "2026-07-10 — the old 'deep unported sub-anim subtree' 530a5d57 note is RETIRED).\n");
    }
}
void aomcc_ResetCharacterClassCtrlRelationInfos(uint8_t* charClass) {
    ::manager::ResetCharacterClassCtrlRelationInfos(charClass);  // 0x40242090
}
void aomcc_computeSecureParentLinkInfo(uint8_t* output, uint8_t* charClass, const float* param3) {
    ::manager::computeSecureParentLinkInfo(output, charClass, param3);
}

void sad_isysAddGroupWithLinkParam4(int32_t obj, int32_t group, int32_t /*a2*/, int32_t /*a3*/) {
    ::kernel::isysAddGroupWithLinkParam(obj, group, 0, 0);  // KERNEL 0x40018ad0
}
float GetMotionStretchRatio(int32_t m) {
    return ::manager::GetMotionStretchRatio(m);
}  // 0x40235020, returns FLOAT f0
int32_t GetMotionResourceOriginalFrames(int32_t m) {
    return static_cast<int32_t>(::manager::GetMotionResourceOriginalFrames(m));  // 0x40234ed8
}
int32_t sad_GetMotionResourceFrames(int32_t m) {
    return ::manager::GetMotionResourceFrames(m);
}
void sad_CallMotShiftCallBackElemEntryFunc(const int32_t* listBase, int32_t entry, int32_t arg) {
    (void)::manager::CallMotShiftCallBackElemEntryFunc(listBase, entry, static_cast<int64_t>(arg));  // 0x40243a28
}
void sad_CallMotShiftCallBackElemLeaveFunc(const int32_t* listBase, int32_t entry, int32_t arg) {
    (void)::manager::CallMotShiftCallBackElemLeaveFunc(listBase, entry, arg);  // 0x402439b8
}
void aomcc_ExecScriptAnimationObjClothGeometry(int32_t obj, float f12, float f13) {
    ::manager::ExecScriptAnimationObjClothGeometry(
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))), f12,
        f13);  // init_lws_demo_orient.cpp TU
}
int32_t sad_CreateScriptAnimationSequence(int32_t seqParams) {
    return static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::CreateScriptAnimationSequence(  // 0x40283f88
            reinterpret_cast<std::uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(seqParams))))));
}
void SetScariptAnimationObjMotSyncSlotId(int32_t o, int32_t s) {
    ::manager::SetScariptAnimationObjMotSyncSlotId(o, s);  // 0x40289148
}
int32_t PlayScriptAnimationSequence(int32_t c, int32_t cl, int32_t sf, int32_t m) {
    return ::manager::PlayScriptAnimationSequence(c, cl, sf, m);  // 0x40281240
}
void SetScriptAnimationObjChildEntryGroup(int32_t o, int32_t g) {
    ::manager::SetScriptAnimationObjChildEntryGroup(o, g);  // 0x40287ef8
}
void sad_ExecMotionSyncAnimation(int32_t o, float blendWeight, float timeDelta) {
    (void)::manager::ExecMotionSyncAnimation(  // 0x402879d8 (a0,a1,f12,f13) real ABI, a1=0 at this site)
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(o))), nullptr, blendWeight, timeDelta);
}
void sad_EntryScriptAnimationObjJudgeVolumeGroup(int32_t o, uint8_t* v) {
    ::manager::EntryScriptAnimationObjJudgeVolumeGroup(o, v);  // 0x40288ed8
}
int32_t sad_MotionKindAlways() {
    static uint32_t cachedAddr = 0;  // resolved import address (lazy, idempotent)
    if (cachedAddr == 0) {
        uint32_t a = 0;
        if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("MotionKind_ALWAYS"), a))
            cachedAddr = a;
    }
    if (cachedAddr == 0)
        return 0;                                                            // ALWAYSSTAY not yet streamed
    return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(cachedAddr));  // *(MotionKind_ALWAYS)
}

extern "C" {
extern uint32_t MotOriKind_TURN, MotOriKind_GLOBAL_XP, MotOriKind_GLOBAL_XM, MotOriKind_GLOBAL_ZP, MotOriKind_GLOBAL_ZM,
    MotOriKind_SLOPEHEAD_TURN, MotOriKind_WINDDIR, MotOriKind_WINDINVDIR, MotOriKind_WINDINVDIR_NATIVESPEED,
    MotOriKind_ADD_ROOTPOS_OFFSET, MotOriKind_SLOPETAIL_TURN, MotOriKind_RADICON_TURN,
    MotOriKind_FORCE_RADICON_MAXLEFTTURN, MotOriKind_FORCE_RADICON_MAXRIGHTTURN, MotOriKind_RADICON_TURN_INVERSE,
    MotOriKind_MOTPLAYSPEEDUP, MotOriKind_MOTPLAYSPEEDDOWN, MotOriKind_MOTPLAYSPEEDDOWN2, MotOriKind_AIRRESIST_MOVE,
    MotOriKind_SLIP, MotOriKind_NOCLIMBABLESLIP, MotOriKind_CTRLCHANGE, MotOriKind_WALLAVOIDTURN,
    MotOriKind_WALLATTACKTURN, MotOriKind_CURRENTOBJECTSELECTOR;
int32_t ccp_evalCharaCtrlConditionRow(int32_t obj, uint8_t* cc, int32_t def, uint32_t row);
}

int32_t aomcc_csub_evalCharaCtrlConditionRow(int32_t p1, int32_t p2, int32_t p3, uint32_t childData) {
    return ::ccp_evalCharaCtrlConditionRow(p1, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p2)), p3,
                                           childData);  // wire_evalCharaCtrlConditionRow row eval
}
void aomcc_csub_RequestCharacterClassMotionDirection(int32_t cc, const void* dir) {
    ::manager::RequestCharacterClassMotionDirection(cc, reinterpret_cast<const float*>(dir));
}
void aomcc_csub_RequestCharacterClassMotionDirectionByGPTop(int32_t cc) {
    ::manager::RequestCharacterClassMotionDirectionByGPTop(cc);
}
void aomcc_csub_RequestCharacterClassMotionDirectionByGPTail(int32_t cc) {
    ::manager::RequestCharacterClassMotionDirectionByGPTail(cc);
}
void aomcc_csub_RequestCharacterClassRootOffset(int32_t cc, const float* off) {
    ::manager::RequestCharacterClassRootOffset(cc, off);
}
void aomcc_csub_RequestCharacterClassMotionTurnLevel(float level, int32_t cc) {
    ::manager::RequestCharacterClassMotionTurnLevel(cc, level);  // ABI SWAP (body: level,cc)
}
void aomcc_csub_RequestCharacterClassMotionPlaySpeedUp(int32_t cc) {
    ::manager::RequestCharacterClassMotionPlaySpeedUp(cc);
}
void aomcc_csub_RequestCharacterClassMotionPlaySpeedDown(int32_t cc) {
    ::manager::RequestCharacterClassMotionPlaySpeedDown(cc);
}
void aomcc_csub_RequestCharacterClassMotionPlaySpeedDown2(int32_t cc) {
    ::manager::RequestCharacterClassMotionPlaySpeedDown2(cc);
}
void aomcc_csub_RequestCharacterClassWindForceMove(int32_t cc) {
    ::manager::RequestCharacterClassWindForceMove(cc);
}
void aomcc_csub_RequestCharacterClassSlip(int32_t cc) {
    ::manager::RequestCharacterClassSlip(cc);
}
void aomcc_csub_RequestCharacterClassNoClimbableSlip(int32_t cc) {
    ::manager::RequestCharacterClassNoClimbableSlip(cc);
}
void aomcc_csub_RequestCharacterClassMotionChangeWithParam(float f, int32_t cc, uint32_t handler, uint32_t data) {
    ::manager::RequestCharacterClassMotionChangeWithParam(cc, static_cast<int32_t>(handler), static_cast<int32_t>(data),
                                                          f);
}
// aomcc_csub_callHandler — collisionSubtaskDispatch's per-row handler jalr (0x4009B628): after the motion
// request, *(node+4) runs with a0 = the walker's object (0x4009B62C `lw a0,16(sp)`).  The words
// are the ones the _MotOriKind (retail type 26) fn slot +4 resolves to.
void aomcc_csub_callHandler(uint32_t fnAddr, int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::nico_timeSlow:
        ::gamecore::nico_timeSlow(obj);
        return;
    case fn::gamecore::nico_timeResume:
        ::gamecore::nico_timeResume(obj);
        return;
    default:
        ::kernel::name_registry::missingFunction("motion-orient row handler", fnAddr, "(obj=0x%08x)",
                                                 static_cast<unsigned>(obj));
        return;
    }
}
// NB: the cloth-callback dispatch bridges (aomcc_cloth_execCustomSim / _constraintCb / _surfDetect)
// are defined in link_bridges.h's UNGATED tail (not here) — GetClothDynamics references them in the
// DEFAULT build too, but this wire header is AOM_PLAYER1-gated.  See link_bridges.h.

void aom_resolveMotOriKindMarkers() {
    struct E {
        const char* name;
        uint32_t* cell;
    };
    const E tab[] = {
        {"MotOriKind_TURN", &MotOriKind_TURN},
        {"MotOriKind_GLOBAL_XP", &MotOriKind_GLOBAL_XP},
        {"MotOriKind_GLOBAL_XM", &MotOriKind_GLOBAL_XM},
        {"MotOriKind_GLOBAL_ZP", &MotOriKind_GLOBAL_ZP},
        {"MotOriKind_GLOBAL_ZM", &MotOriKind_GLOBAL_ZM},
        {"MotOriKind_SLOPEHEAD_TURN", &MotOriKind_SLOPEHEAD_TURN},
        {"MotOriKind_WINDDIR", &MotOriKind_WINDDIR},
        {"MotOriKind_WINDINVDIR", &MotOriKind_WINDINVDIR},
        {"MotOriKind_WINDINVDIR_NATIVESPEED", &MotOriKind_WINDINVDIR_NATIVESPEED},
        {"MotOriKind_ADD_ROOTPOS_OFFSET", &MotOriKind_ADD_ROOTPOS_OFFSET},
        {"MotOriKind_SLOPETAIL_TURN", &MotOriKind_SLOPETAIL_TURN},
        {"MotOriKind_RADICON_TURN", &MotOriKind_RADICON_TURN},
        {"MotOriKind_FORCE_RADICON_MAXLEFTTURN", &MotOriKind_FORCE_RADICON_MAXLEFTTURN},
        {"MotOriKind_FORCE_RADICON_MAXRIGHTTURN", &MotOriKind_FORCE_RADICON_MAXRIGHTTURN},
        {"MotOriKind_RADICON_TURN_INVERSE", &MotOriKind_RADICON_TURN_INVERSE},
        {"MotOriKind_MOTPLAYSPEEDUP", &MotOriKind_MOTPLAYSPEEDUP},
        {"MotOriKind_MOTPLAYSPEEDDOWN", &MotOriKind_MOTPLAYSPEEDDOWN},
        {"MotOriKind_MOTPLAYSPEEDDOWN2", &MotOriKind_MOTPLAYSPEEDDOWN2},
        {"MotOriKind_AIRRESIST_MOVE", &MotOriKind_AIRRESIST_MOVE},
        {"MotOriKind_SLIP", &MotOriKind_SLIP},
        {"MotOriKind_NOCLIMBABLESLIP", &MotOriKind_NOCLIMBABLESLIP},
        {"MotOriKind_CTRLCHANGE", &MotOriKind_CTRLCHANGE},
        {"MotOriKind_WALLAVOIDTURN", &MotOriKind_WALLAVOIDTURN},
        {"MotOriKind_WALLATTACKTURN", &MotOriKind_WALLATTACKTURN},
        {"MotOriKind_CURRENTOBJECTSELECTOR", &MotOriKind_CURRENTOBJECTSELECTOR},
    };
    const bool diag = AOM_DBG_ON(DiagSchar);
    int resolved = 0;
    for (const auto& e : tab) {
        uint32_t a = 0;
        if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(e.name), a)) {
            // The import resolves to the resident object's address; *(import) is what the
            // dispatch compares (matching the binary's `lw v1,0(import)`).  Store *that*.
            *e.cell = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a));
            if (*e.cell)
                ++resolved;
        } else if (diag) {
            std::fprintf(stderr, "[motorikind]   UNRESOLVED %s (e10 not registered?)\n", e.name);
        }
    }
    if (diag)
        std::fprintf(stderr,
                     "[motorikind] resolved %d/25 MotOriKind_* dispatch markers "
                     "(TURN=0x%08x CTRLCHANGE=0x%08x SLIP=0x%08x)%s\n",
                     resolved, MotOriKind_TURN, MotOriKind_CTRLCHANGE, MotOriKind_SLIP,
                     resolved == 25 ? "" : "  [INCOMPLETE -- an exporting module is not resident]");
}

}  // extern "C"

namespace manager {
extern std::uint32_t MotRootDyn_FREEFALL, MotRootDyn_FREEFALL_FORCESTOP, MotRootDyn_DIRECTPLAY, MotRootDyn_XZ,
    MotRootDyn_XZFIT, MotRootDyn_FALL_WITH_MOTION, MotRootDyn_EDGEPOINT, MotRootDyn_PARENTPOINTXZFIT, MotRootDyn_EDGEXZ,
    MotRootDyn_CHAINHANG, MotRootDyn_CHARNODE_PARENT, MotRootDyn_PENDULUM, MotRootDyn_SWIM, MotRootDyn_MODECHANGE,
    MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB, MotRootDyn_NOROOTDYNAMICS_VEL, MotRootDyn_NOROOTDYNAMICS_POS_FREE,
    MotRootDyn_AFTERADD, MotRootDyn_AFTERPOSADD, MotRootDyn_AFTERPOSADD_NOSKEL, MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY;

inline void aom_resolveMotRootDynMarkers_impl() {
    struct E {
        const char* name;
        std::uint32_t* cell;
    };
    const E tab[] = {
        {"MotRootDyn_FREEFALL", &MotRootDyn_FREEFALL},
        {"MotRootDyn_FREEFALL_FORCESTOP", &MotRootDyn_FREEFALL_FORCESTOP},
        {"MotRootDyn_DIRECTPLAY", &MotRootDyn_DIRECTPLAY},
        {"MotRootDyn_XZ", &MotRootDyn_XZ},
        {"MotRootDyn_XZFIT", &MotRootDyn_XZFIT},
        {"MotRootDyn_FALL_WITH_MOTION", &MotRootDyn_FALL_WITH_MOTION},
        {"MotRootDyn_EDGEPOINT", &MotRootDyn_EDGEPOINT},
        {"MotRootDyn_PARENTPOINTXZFIT", &MotRootDyn_PARENTPOINTXZFIT},
        {"MotRootDyn_EDGEXZ", &MotRootDyn_EDGEXZ},
        {"MotRootDyn_CHAINHANG", &MotRootDyn_CHAINHANG},
        {"MotRootDyn_CHARNODE_PARENT", &MotRootDyn_CHARNODE_PARENT},
        {"MotRootDyn_PENDULUM", &MotRootDyn_PENDULUM},
        {"MotRootDyn_SWIM", &MotRootDyn_SWIM},
        {"MotRootDyn_MODECHANGE", &MotRootDyn_MODECHANGE},
        {"MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB", &MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB},
        {"MotRootDyn_NOROOTDYNAMICS_VEL", &MotRootDyn_NOROOTDYNAMICS_VEL},
        {"MotRootDyn_NOROOTDYNAMICS_POS_FREE", &MotRootDyn_NOROOTDYNAMICS_POS_FREE},
        {"MotRootDyn_AFTERADD", &MotRootDyn_AFTERADD},
        {"MotRootDyn_AFTERPOSADD", &MotRootDyn_AFTERPOSADD},
        {"MotRootDyn_AFTERPOSADD_NOSKEL", &MotRootDyn_AFTERPOSADD_NOSKEL},
        {"MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY", &MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY},
    };
    const bool diag = AOM_DBG_ON(DiagSchar) || AOM_DBG_ON(DiagWalk);
    int resolved = 0;
    for (const auto& e : tab) {
        std::uint32_t a = 0;
        if (::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(e.name), a)) {
            // The dispatch reads `lw v0,0(import)` -> store the DEREFERENCED value
            // (the resident root-dyn-kind def the import points at), matching the
            // MotOriKind pattern and the disasm at 0x400aa38c.
            *e.cell = *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(a));
            if (*e.cell)
                ++resolved;
        }
    }
    if (diag)
        std::fprintf(stderr,
                     "[motrootdyn] resolved %d/17 MotRootDyn_* dispatch markers "
                     "(XZ=0x%08x XZFIT=0x%08x DIRECTPLAY=0x%08x)%s\n",
                     resolved, MotRootDyn_XZ, MotRootDyn_XZFIT, MotRootDyn_DIRECTPLAY,
                     resolved >= 1 ? "" : "  [INCOMPLETE -- root-dyn def module not streamed?]");
}
}  // namespace manager

extern "C" void aom_resolveMotRootDynMarkers() {
    ::manager::aom_resolveMotRootDynMarkers_impl();
}
