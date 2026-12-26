#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "demo_common_decls.h"
#include "demo_camera_orient_work_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../stage/stage_layout_struct.h"

namespace gamecore {

extern void opflowSetDemoFrame(float demoFrame);            // 0x4011A970 (game_util.h)
extern void setNowLoadingMessageDisplayFlag(int flag);      // 0x4015BA20 (game_util.h)
inline void demoManSkip(void* starterObj, void* demoTask);  // demo/demo_common.h
inline bool aom_bossRushSkipOp1();                          // ui/boss_rush_backend.h

// Exact port of demo_op1 (RETAIL GAMECORE 0x4016F4F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40165530 -- no delete callback; a skip pauses and cleans up before opflowOp1End, a finish after opflowOpDeleteReq
// UPGRADED: boss_rush -- back from a Boss Rush's end the opening skips as its Start skips it
// UPGRADED: mods -- demo_op1 is hookable
inline void demo_op1() {
    AOM_MOD_HOOK(demo_op1);
    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] demo_op1 fiber ENTERED (body running)\n");
    // 0x40165538 HI16 GameObject_DEMO_OP1_STARTER -> s6 = &sym; 0x40165560 `lw v0,0(s6)`;
    // 0x40165564 `lw s2,8(v0)` -> demoId = *( *(&OP1_STARTER) + 8 ): the OPDEMO1_STARTER object
    // loadObj cached in _GameObjectDEMO_OP1_STARTER+8 (the demo_common manager, not this object).
    int demoId = *reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8);
    uint64_t ctx =
        static_cast<uint64_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* demoData = reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3b))));  // rootPtn, size 59
    ::manager::ScriptLayoutClass* lc =
        ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));  // 0x4016558C sw s0,0x2d4
    SetScriptLayoutObjLetterProcMode(ctx, 1);                                          // 0x40165594
    lc = ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));  // 0x4016559C
    uint32_t* taskData = (uint32_t*)_SCRMallocAlign(demoData, 8, 0x10);       // 0x401655B0 (a1=8,a2=16)
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));  // 0x401655C4 sw s4,0x2d8

    demoManBootRequest(demoId);            // 0x401655C0
    while (demoManBootChk(demoId) != 1) {  // 0x401655D8/E0
        ::gamecore::scrRun();              // 0x401655D0
    }
    // 0x401655E4/E8 form gcGlobalVar (lui 0x4021 / addiu -28672 = 0x40209000) and
    // 0x401655EC reads +428, so the pause word is the raw cell, not a host storage.
    while (gcGlobal()->pauseGame != 0) {  // 0x40165608
        ::gamecore::scrRun();             // 0x40165600
    }

    opflowSetDemoFrame(0.0f);  // 0x40165628 (f12=0.0)

    void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();  // 0x40165630
    // The playback speed: +0x10 of the record GetScriptLayoutClass(starter)+0x2DC names, 1.0 when none.
    float orientSpeed = 1.0f;
    {
        using ::kernel::ps2mem::ps2ptr;
        const ::manager::ScriptLayoutClass* const starterLc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(
            static_cast<uint32_t>(*reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8))));
        const uint32_t ref = static_cast<const uint32_t>(starterLc->paramRef);
        if (ref != 0) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            uint32_t speedRec = 0;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                speedRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            orientSpeed = ps2ptr<::gamecore::SDemoStationedData>(speedRec)->playSpeed;
        }
    }
    ::manager::LayoutClass* dataObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));  // 0x4016563C
    uint8_t* data = reinterpret_cast<uint8_t*>(dataObj);
    ::manager::LayoutClass* dataLayout = reinterpret_cast<::manager::LayoutClass*>(data);
    int32_t demoDescr = static_cast<int32_t>(SDemoStationedMotOriData_OPDEMO1_CAMERA);
    int32_t orient = (int32_t)reinterpret_cast<uintptr_t>(
        PlayDemoCameraOrient(orientSpeed, cameraObj,
                             demoDescr + 4,  // a1 = SDemoStationedMotOriData_OPDEMO1_CAMERA + 4
                             static_cast<int32_t>(dataObj->posPtr.addr),            // a2 = *(layoutClass+0x134) (quat)
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)),  // a3 = self
                             // t0: 0x40165618 `addiu s3,s6,0` (s6 = &OP1_STARTER) / 0x40165648 `lw a2,0(s3)` /
                             // 0x40165658 `lw t0,8(a2)` -> *( *(&OP1_STARTER) + 8 ), i.e. the SAME word as demoId --
                             // NOT *(demoDescr+8) (demoDescr stands in for the OPDEMO1_CAMERA import feeding a1).
                             *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8)));
    *taskData = static_cast<uint32_t>(orient);  // 0x40165668 sw v0,0(s4)

    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] post-PlayDemoCameraOrient: orient=0x%08x demoDescr=0x%08x\n",
                    static_cast<uint32_t>(orient), static_cast<uint32_t>(demoDescr));
    void* cameraman = get_main_cameraman();                                    // 0x40165668
    void* camera = get_game_camera(cameraman);                                 // 0x40165670
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(camera));  // 0x40165678

    // Five participants, unrolled in the binary (0x40165680..0x4016580C): SCRGetFirstObj(0x40209268)
    // (player class), SCRGetFirstObj(0x4020926C) (horse class) and *(GameObject_{BIRD_B_DEMO,GIRL_B,OP1_LEAF}+8)
    // (relocs 0x40165724 / 0x40165774 / 0x401657c4), each seeded from its own SDemoStationedMotOriData_OPDEMO1_<ACTOR>.
    const uint32_t* const kActorObjCells[3] = {&GameObject_BIRD_B_DEMO, &GameObject_GIRL_B, &GameObject_OP1_LEAF};
    const uint32_t* const kStationed[5] = {
        &SDemoStationedMotOriData_OPDEMO1_PLAYER, &SDemoStationedMotOriData_OPDEMO1_HORSE,
        &SDemoStationedMotOriData_OPDEMO1_BIRD_B, &SDemoStationedMotOriData_OPDEMO1_GIRL_B,
        &SDemoStationedMotOriData_OPDEMO1_LEAF};
    for (int k = 0; k < 5; ++k) {
        void* const obj =
            (k < 2) ? reinterpret_cast<void*>(::gamecore::SCRGetFirstObj(
                          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)) +
                          4u * static_cast<uint32_t>(k)))
                    : reinterpret_cast<void*>(static_cast<uintptr_t>(
                          ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(*kActorObjCells[k - 2])->loadedObj));
        const int32_t demoDescrP = static_cast<int32_t>(*kStationed[k]);
        uintptr_t aiWork =
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj)));
        ::manager::ScriptCharacterClass* const aiWorkObj =
            ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(static_cast<uint32_t>(aiWork));
        aiWorkObj->externalControl = 1;  // 0x4016569C
        ::manager::LayoutClass* d2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        {
            SetCharacterObjDemoMotionMode(0, reinterpret_cast<uint64_t>(obj), demoDescrP + 4, d2->posPtr.addr);
            if (AOM_DBG_ON(DiagDemoop1)) {
                // cc = obj+0x90 (char-family); cc+p_FA0 = demo-motion-active (1 iff resolved -> seeded),
                // cc+0x1c0 = the seeded motion ptr.
                ::manager::CharacterClass* cc = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(
                                                     static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(obj)))
                                                     ->scriptCharacter20.character70;
                AOM_DBG_ERR("[setup-part] obj=0x%08x aiWork=0x%08x demoEntry(*(iRam)+4)=0x%08x "
                            "quat@(lc+0x134)=0x%08x -> cc+p_FA0(active)=%d cc+0x1c0(motion)=0x%08x\n",
                            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)), static_cast<uint32_t>(aiWork),
                            static_cast<uint32_t>(demoDescrP + 4), d2->posPtr.addr, cc->demoMotionMode,
                            cc->animation.curAnimation.addr);
                uint32_t np = cc->animation.curAnimation.addr;
                if (::kernel::ps2mem::isRegionReachable(np)) {
                    AOM_DBG_ERR("[np-struct] np=0x%08x: +0=0x%08x +0x10=0x%08x +0x40=0x%08x "
                                "+0x50=0x%08x +0x54=0x%08x +0x60=0x%08x\n",
                                np,
                                (::kernel::ps2mem::isRegionReachable((np) + (0))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0)))
                                     : 0xBADADD2u),
                                (::kernel::ps2mem::isRegionReachable((np) + (0x10))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x10)))
                                     : 0xBADADD2u),
                                (::kernel::ps2mem::isRegionReachable((np) + (0x40))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x40)))
                                     : 0xBADADD2u),
                                (::kernel::ps2mem::isRegionReachable((np) + (0x50))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x50)))
                                     : 0xBADADD2u),
                                (::kernel::ps2mem::isRegionReachable((np) + (0x54))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x54)))
                                     : 0xBADADD2u),
                                (::kernel::ps2mem::isRegionReachable((np) + (0x60))
                                     ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x60)))
                                     : 0xBADADD2u));
                    // [np-raw] raw word dump np-0x50 .. np+0x78 to spot the keyframe packed-ref /
                    // where a real motion node's +0x50 link would live (rows of 8 words).
                    for (int32_t row = -0x50; row < 0x80; row += 0x20)
                        AOM_DBG_ERR(
                            "[np-raw] np%+04x: %08x %08x %08x %08x %08x %08x %08x %08x\n", row,
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 4))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 4)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 8))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 8)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0xc))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0xc)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0x10))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0x10)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0x14))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0x14)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0x18))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0x18)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((np) + (row + 0x1c))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (row + 0x1c)))
                                 : 0xBADADD2u));
                    // follow np+0 and np+0x60 (backward ptrs) — do EITHER have a populated +0x50 (=the
                    // real keyframe motion node) or a recognizable type/def? P2 test.
                    uint32_t n0 = (::kernel::ps2mem::isRegionReachable((np) + (0))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0)))
                                       : 0xBADADD2u),
                             n60 = (::kernel::ps2mem::isRegionReachable((np) + (0x60))
                                        ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x60)))
                                        : 0xBADADD2u);
                    if (::kernel::ps2mem::isRegionReachable(n0))
                        AOM_DBG_ERR(
                            "[np-sub] *(np+0)=0x%08x: +0=0x%08x +0x8=0x%08x +0x10=0x%08x +0x50=0x%08x +0x60=0x%08x\n",
                            n0,
                            (::kernel::ps2mem::isRegionReachable((n0) + (0))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((n0) + (0)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n0) + (8))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((n0) + (8)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n0) + (0x10))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((n0) + (0x10)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n0) + (0x50))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((n0) + (0x50)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n0) + (0x60))
                                 ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((n0) + (0x60)))
                                 : 0xBADADD2u));
                    if (::kernel::ps2mem::isRegionReachable(n60))
                        AOM_DBG_ERR(
                            "[np-sub] *(np+0x60)=0x%08x: +0=0x%08x +0x8=0x%08x +0x10=0x%08x +0x50=0x%08x +0x60=0x%08x\n",
                            n60,
                            (::kernel::ps2mem::isRegionReachable((n60) + (0))
                                 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>((n60) + (0)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n60) + (8))
                                 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>((n60) + (8)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n60) + (0x10))
                                 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>((n60) + (0x10)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n60) + (0x50))
                                 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>((n60) + (0x50)))
                                 : 0xBADADD2u),
                            (::kernel::ps2mem::isRegionReachable((n60) + (0x60))
                                 ? *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>((n60) + (0x60)))
                                 : 0xBADADD2u));
                    uint32_t kfref =
                        (::kernel::ps2mem::isRegionReachable((np) + (0x50))
                             ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((np) + (0x50)))
                             : 0xBADADD2u);
                    if (kfref != 0 && kfref != 0xBADADD2u) {
                        uint32_t back = kfref & ::kernel::ps2mem::kBackRefOffsetMask;
                        uint32_t kidx = kfref >> 18;
                        uint32_t refAddr = np + 0x50;
                        uint32_t ca = back ? (refAddr - back) : 0;
                        uint32_t cont =
                            (ca >= 0x100000u && ::kernel::ps2mem::isEeResident(ca))
                                ? (::kernel::ps2mem::isRegionReachable((ca) + (0))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((ca) + (0)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t ctbl = (cont >= 0x100000u && ::kernel::ps2mem::isEeResident(cont))
                                            ? (::kernel::ps2mem::isRegionReachable((cont) + (0x10))
                                                   ? *::kernel::ps2mem::ps2ptr<uint32_t>(
                                                         static_cast<std::uint32_t>((cont) + (0x10)))
                                                   : 0xBADADD2u)
                                            : 0;
                        uint32_t cmod =
                            (cont >= 0x100000u && ::kernel::ps2mem::isEeResident(cont))
                                ? (::kernel::ps2mem::isRegionReachable((cont) + (8))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((cont) + (8)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t cstr =
                            (cmod >= 0x100000u && ::kernel::ps2mem::isEeResident(cmod))
                                ? (::kernel::ps2mem::isRegionReachable((cmod) + (0xc))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((cmod) + (0xc)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t ecnt =
                            (cont >= 0x100000u && ::kernel::ps2mem::isEeResident(cont))
                                ? (::kernel::ps2mem::isRegionReachable((cont) + (0xc))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((cont) + (0xc)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t node = (ctbl && cstr) ? (ctbl + kidx * cstr) : 0;  // 0x10-stride entry
                        // entry words + resolve the keyframe resource (entry+0xc -> res+0x20 hdr -> frames)
                        uint32_t e0 =
                            (node >= 0x100000u && ::kernel::ps2mem::isEeResident(node))
                                ? (::kernel::ps2mem::isRegionReachable((node) + (0))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((node) + (0)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t e4 =
                            (node >= 0x100000u && ::kernel::ps2mem::isEeResident(node))
                                ? (::kernel::ps2mem::isRegionReachable((node) + (4))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((node) + (4)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t e8 =
                            (node >= 0x100000u && ::kernel::ps2mem::isEeResident(node))
                                ? (::kernel::ps2mem::isRegionReachable((node) + (8))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((node) + (8)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t res =
                            (node >= 0x100000u && ::kernel::ps2mem::isEeResident(node))
                                ? (::kernel::ps2mem::isRegionReachable((node) + (0xc))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((node) + (0xc)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t hdr =
                            (res >= 0x100000u && ::kernel::ps2mem::isEeResident(res))
                                ? (::kernel::ps2mem::isRegionReachable((res) + (0x20))
                                       ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((res) + (0x20)))
                                       : 0xBADADD2u)
                                : 0;
                        uint32_t frames =
                            (hdr >= 0x100000u && ::kernel::ps2mem::isEeResident(hdr))
                                ? ((::kernel::ps2mem::isRegionReachable((hdr) + (4))
                                        ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>((hdr) + (4)))
                                        : 0xBADADD2u) &
                                   0xffff)
                                : 0;
                        AOM_DBG_ERR("[np-kf] obj=0x%08x kfref=0x%08x idx=%u/%u cont=0x%08x ctbl=0x%08x "
                                    "node=0x%08x entry[+0=%08x +4=%08x +8=%08x res=%08x] hdr=0x%08x frames=%u\n",
                                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)), kfref, kidx, ecnt, cont,
                                    ctbl, node, e0, e4, e8, res, hdr, frames);
                    }
                }
            }
        }
        isysAddGroupWithLinkParam(reinterpret_cast<uint64_t>(obj), *taskData, 0, 0);
    }

    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] participants done -> _SCRStartLwsDemoOrient\n");
    {
        if (AOM_DBG_ON(Op1LwsParent)) {
            // (decl above is namespace-gamecore-scoped with C linkage -> same symbol as the
            //  global extern "C" definition in link_bridges.h)
            aom_op1BindLwsPlayerParent(static_cast<std::int32_t>(::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
        }
        data = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx))));
        dataLayout = reinterpret_cast<::manager::LayoutClass*>(data);
        dataObj = dataLayout;  // 0x40165810
        int32_t lwsRec = static_cast<int32_t>(SDemoStationedMotOriData_OPDEMO1_LWS);
        uint32_t lwsOrientTable = static_cast<uint32_t>(lwsRec + 4);
        if (AOM_DBG_ON(DiagDemoop1))
            AOM_DBG_ERR("[demo-op1-trace] _SCRStartLwsDemoOrient: taskData[0]=0x%08x "
                        "*(iRam+4)=OpLwsOrient rec=0x%08x orientTable(rec+4)=0x%08x *(lc+0x134)=0x%08x ctx=0x%08x\n",
                        *taskData, static_cast<uint32_t>(lwsRec), lwsOrientTable, data ? dataObj->posPtr.addr : 0,
                        static_cast<uint32_t>(ctx));
        taskData[1] = (uint32_t)_SCRStartLwsDemoOrient(*taskData, lwsOrientTable, dataObj->posPtr.addr,
                                                       static_cast<uint32_t>(ctx));  // 0x4016582C
    }

    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] -> demoManStart\n");
    // 0x40165838 `lw v0,0(s3)` (s3 == s6 = &GameObject_DEMO_OP1_STARTER) then 0x40165840
    // `lw a0,8(v0)`: the starter's +8 is reloaded here, not taken from s2.
    demoManStart(static_cast<uint64_t>(
                     static_cast<uint32_t>(*reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8))),
                 *taskData);
    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] demoManStart done -> demoManChkStart wait\n");
    while (demoManChkStart(static_cast<uint64_t>(static_cast<uint32_t>(
               *reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8)))) != 0) {        // 0x4016585C/64
        ::gamecore::scrRun();                                                                          // 0x40165850
    }
    if (AOM_DBG_ON(DiagDemoop1))
        AOM_DBG_ERR("[demo-op1-trace] demoManChkStart PASSED -> setNowLoading/fadeIn/loop\n");

    setNowLoadingMessageDisplayFlag(0);  // 0x4016586C (a0=0)
    ::gamecore::fadeIn(1.0f, 0, 0);      // 0x40165880 (f12=1.0)
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u,
                                              static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    // ---- cooperative skip/finish loop (0x401658A8 .. 0x40165908) ----
    while (true) {
        // loop condition check (entered at 0x401658EC first via the `b` @0x4016589C):
        if (CheckDemoCameraOrientFinished(::kernel::ps2mem::ps2ptr<const char>(*taskData)) !=
            0) {  // 0x401658EC/F4 (orient+0x38)
            if (AOM_DBG_ON(DiagDemoop1))
                AOM_DBG_ERR("[demo-op1-trace] finish loop EXIT via CheckDemoCameraOrientFinished "
                            "(orient+0x38 = work+0x38 != 0) -> opflowOp1End (bit0)\n");
            break;
        }
        const bool skipped =
            demoscrCheckDemoFinish(0) || aom_bossRushSkipOp1();  // 0x401658FC (START bit; binary ignores a0)
        op1DemoSkipped() = skipped;
        if (skipped) {  // 0x40165904
            if (AOM_DBG_ON(DiagDemoop1))
                AOM_DBG_ERR("[demo-op1-trace] finish loop EXIT via demoscrCheckDemoFinish (pad-skip)\n");
            break;
        }
        // body @0x401658A8:
        opflowSetDemoFrame(
            ::kernel::ps2mem::ps2ptr<DemoCameraOrientWork>(static_cast<uint32_t>(*taskData))->clock);  // 0x401658A8/AC
        if (demoscrCheckDemoCutSkip() &&                                                               // 0x401658B4/BC
            demoManChkLoadFinish(static_cast<uint32_t>(
                *reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8))) != 0) {  // 0x401658C4/CC
            demoManSkip(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(
                            *reinterpret_cast<int*>(static_cast<uintptr_t>(g_demoStarterOp1) + 8))),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*taskData)));
        }
        ::gamecore::scrRun();  // 0x401658E4
    }

    using ::kernel::ps2mem::ps2ptr;
    const bool skipped = op1DemoSkipped() != 0;
    if (skipped) {
        opflowOpCancel() = 1;  // opflowOpCancel, the delay slot of the PauseGame jal
        PauseGame(1);
        fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
        cleanupDemoAndPauseGame(ctx, taskData);
    }
    opflowOp1End();
    while (opflowOpDeleteReq() == 0)  // opflowOpDeleteReq
        ::gamecore::scrRun();
    if (!skipped)
        cleanupDemoAndPauseGame(ctx, taskData);
}
}  // namespace gamecore
