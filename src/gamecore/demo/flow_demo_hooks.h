#pragma once
#include "demo_common_decls.h"
#include "../../manager/input/pad_manager_data.h"

namespace gamecore {

// Exact port of getDemoEnableFlag (PREVIEW GAMECORE 0x401109C8):
// UPGRADED: mods -- getDemoEnableFlag is hookable
inline uint32_t* getDemoEnableFlag() {
    AOM_MOD_HOOK(getDemoEnableFlag);
    return ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::demoEnableFlag));
}

// Exact port of StartLwsDemoManager (RETAIL GAMECORE 0x4011CDC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40119A78 -- setup word 3 is 4 (was 3)
// UPGRADED: mods -- StartLwsDemoManager is hookable
int StartLwsDemoManager(uint32_t orientTable, uint32_t posAddr, uint32_t ctxObj) {
    AOM_MOD_HOOK(StartLwsDemoManager, orientTable, posAddr, ctxObj);
    // The setup block is the binary's frame at sp+0x00..0x2B (a0 = sp at 0x40119AA4, a2 = sp at
    // 0x40119AC4). The manager reads it through a 4-byte pointer, so it lives in a low-4GB arena block.
    static std::uint32_t* const setup = static_cast<std::uint32_t*>(::kernel::ps2mem::mallocAlign(0, 0x30, 0x10));
    std::memset(setup, 0, 36);
    setup[4] = ctxObj;
    setup[9] = orientTable;
    setup[10] = posAddr;
    setup[0] = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scriptFiberMainLoopEmpty2);
    setup[2] = 0x1000u;
    setup[3] = 4u;
    return ::manager::CreateLwsDemoOrientManagerObj(
        static_cast<int32_t>(::kernel::rootPtn), 0,
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(setup))));
}

// Exact port of _SCRStartLwsDemoOrient (PREVIEW GAMECORE 0x40111AE0)
// UPGRADED: mods -- _SCRStartLwsDemoOrient is hookable
// Starts an LWS demo manager with params 2..4, links the returned task
// handle to param 1 through isysAddGroupWithLinkParam, then returns it.
inline int _SCRStartLwsDemoOrient(uint32_t groupLinkParam, uint32_t orientTable, uint32_t posAddr, uint32_t ctxObj) {
    AOM_MOD_HOOK(_SCRStartLwsDemoOrient, groupLinkParam, orientTable, posAddr, ctxObj);
    extern void isysAddGroupWithLinkParam(int obj, uint32_t groupId, int caller, int linkParam);

    int taskHandle = StartLwsDemoManager(orientTable, posAddr, ctxObj);
    isysAddGroupWithLinkParam(taskHandle, groupLinkParam, 0, 0);
    return taskHandle;
}

// Exact port of demoscrCheckDemoFinish (PREVIEW GAMECORE 0x40111B38)
// the decoded 0x400201F8 is stale. a0 is unread.
// UPGRADED: mods -- demoscrCheckDemoFinish is hookable
inline bool demoscrCheckDemoFinish(uint32_t unread) {
    AOM_MOD_HOOK(demoscrCheckDemoFinish, unread);
    uint32_t pad = ::manager::padManagerData()->state.pressed;
    return (pad & ::kernel::kIosPadStart) != 0;
}

// Exact port of demoscrCheckDemoCutSkip (PREVIEW GAMECORE 0x40111B50):
// UPGRADED: mods -- demoscrCheckDemoCutSkip is hookable
inline bool demoscrCheckDemoCutSkip() {
    AOM_MOD_HOOK(demoscrCheckDemoCutSkip);
    return false;
}

// Exact port of endingflowDemoEnd (PREVIEW GAMECORE 0x40111F10).
// UPGRADED: mods -- endingflowDemoEnd is hookable
inline void endingflowDemoEnd() {
    AOM_MOD_HOOK(endingflowDemoEnd);
    // sect 5 base 0x40208DF0 + addend 0x6E8.
    ::endingFlag() |= 1u;
}

// Exact port of gameflowJumpOp2DemoSkip (RETAIL GAMECORE 0x40118898)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401159C8 -- the camera warp is skipped when no camera object exists
// UPGRADED: mods -- gameflowJumpOp2DemoSkip is hookable
inline void gameflowJumpOp2DemoSkip() {
    AOM_MOD_HOOK(gameflowJumpOp2DemoSkip);
    void* playerObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    void* cameraObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));

    uint8_t matrix[16];
    float playerPos[4] = {
        -300.0f,  // 0xc3960000 (negated)
        11.0f,    // 0x41300000
        -278.0f,  // 0xc38b0000 (negated)
        1.0f      // 0x3f800000
    };

    // Player position
    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(matrix), 0.0f, -0.0f, 0.0f);
    DebugSetObjectGeometry(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(playerObj)), matrix, playerPos);

    if (cameraObj == nullptr)
        return;
    float cameraPos[4] = {
        -292.0f,  // 0xc3920000 (negated)
        10.0f,    // 0x41200000
        -290.0f,  // 0xc3910000 (negated)
        1.0f      // 0x3f800000
    };

    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(matrix), 0.0f, -0.0f, 0.0f);
    DebugSetObjectGeometry(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(cameraObj)), matrix, cameraPos);
}

// Exact port of gameflowJumpOp2DemoNoSkip (PREVIEW GAMECORE 0x40115EC0)
// UPGRADED: mods -- gameflowJumpOp2DemoNoSkip is hookable
// Warps ONE object -- the HORSE (Agro) -- for the OP2 demo when the demo is NOT skipped.
inline void gameflowJumpOp2DemoNoSkip() {
    AOM_MOD_HOOK(gameflowJumpOp2DemoNoSkip);
    void* horseObj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));

    uint8_t matrix[16];
    float horsePos[4] = {
        -292.0f,  // 0xc3920000 (negated)
        10.0f,    // 0x41200000
        -290.0f,  // 0xc3910000 (negated)
        1.0f      // 0x3f800000
    };

    ::kernel::GetQuaternionByDegEulerYXZ(reinterpret_cast<float*>(matrix), 0.0f, -0.0f, 0.0f);
    DebugSetObjectGeometry(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(horseObj)), matrix, horsePos);
}

// Exact port of jumphokoraflowDemoStart (PREVIEW GAMECORE 0x40117BD0)
// UPGRADED: mods -- jumphokoraflowDemoStart is hookable
// Flags word 0x40209768 (sect5 .data +0x978); param word beside it at 0x4020976C.
inline uint32_t jumphokoraflowDemoStart() {
    AOM_MOD_HOOK(jumphokoraflowDemoStart);
    return ::jumphokoraFlag() & 1;
}

// Exact port of jumphokoraflowDemoEnd (PREVIEW GAMECORE 0x40117BE0)
// UPGRADED: mods -- jumphokoraflowDemoEnd is hookable
inline void jumphokoraflowDemoEnd(uint32_t demoEndArg) {
    AOM_MOD_HOOK(jumphokoraflowDemoEnd, demoEndArg);
    uint32_t* const flags = &::jumphokoraFlag();
    const uint32_t v = flags[0];
    flags[1] = demoEndArg;
    flags[0] = v | 2;
}

// Exact port of jumphokoraGetDemoInfo (PREVIEW GAMECORE 0x40117C00)
// UPGRADED: mods -- jumphokoraGetDemoInfo is hookable
// Reads the .bss pair 0x402143C0 / 0x402143C4 (sect 11 + 0x49C0 / 0x49C4), not the flags above.
inline void jumphokoraGetDemoInfo(uint32_t* outDemoInfo, uint32_t* outDemoArg) {
    AOM_MOD_HOOK(jumphokoraGetDemoInfo, outDemoInfo, outDemoArg);
    *outDemoInfo = jumpHokoraDemoInfo();
    *outDemoArg = jumpHokoraDemoArg();
}
}  // namespace gamecore
