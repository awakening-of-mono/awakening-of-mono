#pragma once
#include "gameflow_scr_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/vu0_intrinsics.h"
#include "../audio/ending_adpcm.h"  // EndingAdpcmSlot, the slot and tick cells
#include "../script/scr_mode_status_struct.h"

void iosInverseMatrix(uint8_t* dst, const uint8_t* src);  // KERNEL, kernel/math/ios_matrix.h

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
inline void adpcmSetPan(int32_t channel, float pan);
}  // namespace manager

namespace gamecore {

void scrInit(void* self);
void scrRun();
void PauseStageBoundaryManager(int pause);
void SetStageManagerAreaPreload(int32_t areaIdx);
void setDemoBar(float target, float duration);
void gameModeSet(int bits);
void gameModeCls(int bits);
void PauseSeamlessStageManager(int32_t pause);
void PauseCamFinalizer(int32_t flag);
void gameflowSheetMgrAllReqWait();
int32_t gStatGetHorseDemoStageIndex();
void stagemanager_loadstagecore(uint64_t rootPtn, uint64_t stage, uint64_t flags, uint64_t mode);
void stagemanager_unloadstagecore(uint64_t stage);
void ReleaseGame(int bits);
void PauseGame(int bits);
void setDefaultFsEffect();
int32_t SeamlessStageLoadComplete();
void fadeIn(float speed, int wait, int releaseGame);
void fadeOut(float duration, int wait, int releaseGame);
void setNowLoadingMessageDisplayFlag(int flag);
inline void setPlayerStatusDisableFadeCompareSwitch(int32_t disable);
inline void PlayerSprStatusBegin();
inline void PlayerSprStatusEnd();
inline void setSelectWeapon(std::int32_t weapon);
inline void SCRPlayerGetWeapon(std::int32_t weaponId);
inline std::int32_t _gameFlagChk(uint32_t id);
inline void* testGetCamPos(void* outQuad, uint8_t* matDst);
inline int bgmStandby(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
inline void bgmPlay(float vol, char* bgmWork);
inline void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);
inline void bgmChangeVol(float target, float rate, char* bgmWork);
int _gcCreateChildScriptObj(std::uint32_t entry, void* parent, std::uint32_t pool, std::uint32_t stackSize,
                            int extraSize, int priority, std::uint32_t name, void* parentThread);

// Exact port of endingNoWeaponChangeTask (RETAIL GAMECORE 0x40113C98), unnamed FUN_40113c98
// Name invented: not in the binary
// UPGRADED: mods -- endingNoWeaponChangeTask is hookable
// The field segment's child of st_endingflow: holds the player's no-weapon-change control every frame
// until st_endingflow deletes it.
inline void endingNoWeaponChangeTask() {
    AOM_MOD_HOOK(endingNoWeaponChangeTask);
    using ::kernel::xff_import::rd32;
    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    for (;;) {
        const uint64_t obj = SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0
        if (obj != 0)
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)),
                static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                     rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerNoWeaponchange")))
                                     ->statusBit));
        scrRun();
    }
}

// Exact port of st_endingflow (RETAIL GAMECORE 0x40112E20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111B70 -- the ending ADPCM sequencer and its skip sequences, the endingReady handshake with demo_end2/demo_end3, the WIND and IZUMI field segments (stages 221/222) with the no-weapon-change child, and the demo stages renumbered 7/8/9
// UPGRADED: mods -- st_endingflow is hookable
inline void st_endingflow() {
    AOM_MOD_HOOK(st_endingflow);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    namespace fn = ::kernel::name_registry::fn;
    volatile uint32_t* const endingFlowShamanStat = &::endingFlowShamanStat();
    uint32_t* const skipSeq = &endingAdpcmSkipSeq();
    volatile uint32_t* const skipHandle = reinterpret_cast<uint32_t*>(&endingAdpcmSkipHandle());
    volatile uint32_t* const endingReady = &::endingReady();
    volatile uint32_t* const endingFlag = &::endingFlag();
    volatile const float* const gameClock = &gcGlobal()->gameTime;  // gcGlobalVar+0x178
    const uint64_t rootPtn = ::kernel::rootPtn;
    auto bgm = [](uint32_t handle) { return reinterpret_cast<char*>(static_cast<std::uintptr_t>(handle)); };
    auto standby = [](const char* seq) {
        for (;;) {
            const int h = bgmStandby(rd32(resolveImport(seq)), 0u, 0u, 0u);
            if (h != 0)
                return static_cast<uint32_t>(h);
            scrRun();
        }
    };
    // 0x40113170, 0x40113498, 0x401136D8: a stop task for every slot whose record never ends.
    auto stopOpenEndedSlots = []() {
        EndingAdpcmSlot* const slots = ps2ptr<EndingAdpcmSlot>(kEndingAdpcmSlots);
        for (int i = 0; i < 3; ++i) {
            EndingAdpcmSlot* const s = &slots[i];
            if (s->handle == 0 || !(99998 < s->endCut) || s->threadFlag != 0)
                continue;
            s->threadFlag = 1;
            gcCreateScriptObj(
                ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(fn::gamecore::endingAdpcmStopTask)), s,
                static_cast<int>(::kernel::rootPtn), 0x1000, 0, 4,
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strEndingAdpcmTaskName)));
        }
    };

    void* const self =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    scrInit(self);
    *skipSeq = 0;
    *skipHandle = 0;
    *endingFlowShamanStat = 0;
    _gcCreateChildScriptObj(::kernel::name_registry::handleOf(fn::gamecore::endingAdpcmSeqTask), nullptr,
                            static_cast<uint32_t>(rootPtn), 0x4000u, 0, 4,
                            cell::gamecore::strEndingflowCreateAdpcmTickProc, self);
    PauseStageBoundaryManager(1);
    SetStageManagerAreaPreload(0);
    setDemoBar(1.0f, 2.0f);
    gameModeSet(1);
    PauseSeamlessStageManager(1);
    PauseCamFinalizer(1);
    *endingFlag = 0;
    gameflowSheetMgrAllReqWait();

    // demo_end
    *skipSeq = rd32(resolveImport("AdpcmSeq_ED_PLAY1_SKIP"));
    int32_t demoStage = gStatGetHorseDemoStageIndex();
    stagemanager_loadstagecore(rootPtn, static_cast<uint64_t>(static_cast<int64_t>(demoStage)), 45, 0);
    stagemanager_loadstagecore(rootPtn, 7, 0, 0);
    gameflowSheetMgrAllReqWait();
    PauseSeamlessStageManager(0);
    ReleaseGame(1);
    setNowLoadingMessageDisplayFlag(0);
    fadeIn(3.0f, 0, 0);
    setPlayerStatusDisableFadeCompareSwitch(1);
    while ((*endingFlag & 1) == 0)
        scrRun();
    setPlayerStatusDisableFadeCompareSwitch(0);
    stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(demoStage)));
    stagemanager_unloadstagecore(7);

    // stage 221, until the shaman reaches his last point
    setDefaultFsEffect();
    setDemoBar(0.0f, 2.0f);
    gameModeCls(1);
    PlayerSprStatusBegin();
    uint32_t field = standby("AdpcmSeq_ED_PLAY1_WIND");
    if (*skipHandle != 0) {
        bgmPlay(0.0f, bgm(*skipHandle));
        bgmChangeVol(100.0f, 0.19999999f, bgm(*skipHandle));  // f13 = 0x3E4CCCCC
    }
    stagemanager_loadstagecore(rootPtn, 221, 0, 0);
    bgmPlay(100.0f, bgm(field));
    setNowLoadingMessageDisplayFlag(0);
    setSelectWeapon(8);
    fadeIn(1.0f, 0, 0);
    while (*endingFlowShamanStat == 0)
        scrRun();
    while (*endingFlowShamanStat != 2)
        scrRun();
    if (*skipHandle != 0)
        bgmStop(bgm(*skipHandle), nullptr, 0.7f);
    {
        const float startClock = *gameClock;
        if (startClock - startClock < 6.0f) {
            do
                scrRun();
            while (*gameClock - startClock < 6.0f);
        }
    }
    bgmStop(bgm(field), nullptr, 0.7f);
    stopOpenEndedSlots();
    fadeOut(1.0f, 1, 0);
    setNowLoadingMessageDisplayFlag(1);
    PauseGame(1);
    stagemanager_unloadstagecore(221);
    ReleaseGame(1);
    PlayerSprStatusEnd();

    // demo_end2
    *endingReady = 0;
    setDemoBar(1.0f, 2.0f);
    gameModeSet(1);
    *endingFlag = 0;
    *skipSeq = rd32(resolveImport("AdpcmSeq_ED_PLAY2_SKIP"));
    demoStage = gStatGetHorseDemoStageIndex();
    stagemanager_loadstagecore(rootPtn, static_cast<uint64_t>(static_cast<int64_t>(demoStage)), 45, 0);
    stagemanager_loadstagecore(rootPtn, 8, 0, 0);
    while (SeamlessStageLoadComplete() == 0)
        scrRun();
    *endingReady |= 1;
    while (*endingReady != 3)
        scrRun();
    setNowLoadingMessageDisplayFlag(0);
    fadeIn(1.0f, 0, 0);
    while ((*endingFlag & 1) == 0)
        scrRun();
    stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(demoStage)));
    int32_t state = 0;  // s3
    stagemanager_unloadstagecore(8);

    // stage 222, the fountain
    setDefaultFsEffect();
    setDemoBar(0.0f, 2.0f);
    const int task =
        _gcCreateChildScriptObj(::kernel::name_registry::handleOf(fn::gamecore::endingNoWeaponChangeTask), nullptr,
                                static_cast<uint32_t>(rootPtn), 0x4000u, 0, 4, cell::gamecore::strStEndingflow, self);
    gameModeCls(1);
    PlayerSprStatusBegin();
    field = standby("AdpcmSeq_ED_PLAY2_IZUMI");
    const float one = 1.0f;  // f20
    stagemanager_loadstagecore(rootPtn, 222, 0, 0);
    SCRPlayerGetWeapon(8);
    fadeIn(one, 0, 0);
    bgmPlay(0.0f, bgm(field));
    if (*skipHandle != 0)
        bgmPlay(100.0f, bgm(*skipHandle));
    for (;;) {
        if (state == 0) {
            if (_gameFlagChk(0x210) != 0) {
                bgmStop(bgm(field), nullptr, 3.0f);
                if (*skipHandle != 0)
                    bgmStop(bgm(*skipHandle), nullptr, 3.0f);
                stopOpenEndedSlots();
                *skipHandle = 0;
                field = 0;
                state = 1;
            }
        } else if (state == 1) {
            const float startClock = *gameClock;
            if (startClock - startClock < 14.5f) {
                do
                    scrRun();
                while (*gameClock - startClock < 14.5f);
            }
            break;
        }
        if (field != 0) {
            using namespace ::vu0;
            ::kernel::Mat4 src{};     // sp+0
            ::kernel::Mat4 diff{};    // sp+16
            ::kernel::Mat4 camPos{};  // sp+32
            ::kernel::Mat4 cam{};     // sp+48
            ::kernel::Mat4 pan{};     // sp+112
            std::memcpy(&src, ps2ptr<uint8_t>(cell::gamecore::endingFountainPos),
                        16);  // the fountain {2700, 14, -2777, 0}
            testGetCamPos(&camPos, reinterpret_cast<uint8_t*>(&cam));
            vec4f vf5 = load(&src);
            const float w = vf5.w;
            vf5 = vsub(vf5, load(&camPos));
            vf5.w = w;  // vsub.xyz
            store(&diff, vf5);
            vec4f vf7 = load(&diff);
            vf7 = vmul(vf7, vf7);
            vf7.x = vaddbc_y(vf7, vf7).x;
            vf7.x = vaddbc_z(vf7, vf7).x;
            const float d2 = vf7.x;
            float vol = 0.0f;
            if (!(9000.0f < d2)) {
                vol = 1.0f;
                if (!(d2 < 50.0f))
                    vol = ps2_div(one, ps2_div(d2 - 50.0f, 1950.0f) + one);
            }
            bgmChangeVol(vol * 100.0f, 3.0f, bgm(field));
            ::iosInverseMatrix(reinterpret_cast<uint8_t*>(&cam), reinterpret_cast<const uint8_t*>(&cam));
            ::kernel::iosApplyRotMatrix(pan, cam, diff);
            ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(&pan), reinterpret_cast<const float*>(&pan));
            ::manager::adpcmSetPan(*ps2ptr<int32_t>(field), pan.m[0][0]);
        }
        scrRun();
    }
    PlayerSprStatusEnd();
    if (field != 0)
        bgmStop(bgm(field), nullptr, 100.0f);
    if (*skipHandle != 0)
        bgmStop(bgm(*skipHandle), nullptr, 1.0f);
    stopOpenEndedSlots();
    fadeOut(1.0f, 1, 0);
    PauseGame(1);
    stagemanager_unloadstagecore(222);
    ReleaseGame(1);
    ::kernel::isysRequestDeleteObj(task);

    // demo_end3
    *endingReady = 0;
    setDemoBar(1.0f, 2.0f);
    gameModeSet(1);
    *endingFlag = 0;
    demoStage = gStatGetHorseDemoStageIndex();
    stagemanager_loadstagecore(rootPtn, static_cast<uint64_t>(static_cast<int64_t>(demoStage)), 45, 0);
    stagemanager_loadstagecore(rootPtn, 9, 0, 0);
    *endingReady |= 1;
    while (*endingReady != 3)
        scrRun();
    fadeIn(1.0f, 0, 0);
    while ((*endingFlag & 1) == 0)
        scrRun();
    stagemanager_unloadstagecore(static_cast<uint64_t>(static_cast<int64_t>(demoStage)));
    stagemanager_unloadstagecore(9);
    setDemoBar(0.0f, 2.0f);
    setDefaultFsEffect();
    PauseStageBoundaryManager(0);
    gameModeCls(1);
    *ps2ptr<int32_t>(kEndingAdpcmTick) = -2;
}

}  // namespace gamecore
