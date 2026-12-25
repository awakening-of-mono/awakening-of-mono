#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>  // std::memcpy -- exact float bit patterns (bgmScriptThreadEntry's 0x3E4CCCCC)
#include "../../link/extern_c_forward_decls.h"          // canonical unresolved helper decls
#include "../../manager/audio/adpcm_channel_control.h"  // manager::adpcmOpenChkComplete (0x402D0468)
#include "../../kernel/kernel_decls.h"  // kernel::Mat4, iosApplyRotMatrix, iosGetStabXZVector, soundGetRevMode
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "adpcm_orient_struct.h"
#include "adpcm_package_struct.h"

// envBgmAttributeDispatch's candidate pick: the jal at 0x4012F248 relocates to the MANAGER import 'rand'.
namespace manager {
std::uint32_t rand();
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);  // game_util/extend.h
}  // MANAGER 0x402E6330

namespace gamecore {

extern int32_t gBgmScriptFieldShift;                // GAMECORE .bss+0x4BB0 (link_globals.cpp)
inline uint64_t SCRGetFirstObj(uint32_t listAddr);  // script/scr_get_obj_and_geo.h (0x4013C3A0)
extern int bgm_script_slots[3][14];                 // BGM script slot array (3 slots, 14 ints each = 0x38 bytes)

// Exact port of initBgmScript (PREVIEW GAMECORE 0x4012C760):
// UPGRADED: mods -- initBgmScript is hookable
inline void initBgmScript() {
    AOM_MOD_HOOK(initBgmScript);
    int64_t value = 0x1800000000000000LL;
    gBgmScriptFieldShift = 0;
    int32_t count = 0;

    do {
        value >>= 1;
        count += 1;
    } while ((value & 1) == 0);

    gBgmScriptFieldShift = count;
}

extern void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);

// Exact port of bossNormalHook (RETAIL GAMECORE 0x401308D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C7F8 -- the next-voice hook only counts the loop; the
// voice record is no longer switched here
// UPGRADED: mods -- bossNormalHook is hookable
inline void bossNormalHook(std::int32_t hookArg) {
    AOM_MOD_HOOK(bossNormalHook, hookArg);
    ++::kernel::ps2mem::ps2ptr<BgmChannel>(static_cast<std::uint32_t>(hookArg))->loopCount;
}

// Exact port of bgmStopChk (PREVIEW GAMECORE 0x4012CFD0).
// UPGRADED: mods -- bgmStopChk is hookable
inline std::int32_t bgmStopChk(uint32_t handle) {
    AOM_MOD_HOOK(bgmStopChk, handle);
    return static_cast<std::int32_t>(handle);
}

// Exact port of bgmStopAllAttr (RETAIL GAMECORE 0x40130FD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012CFD8 -- 0x34-byte slots
// UPGRADED: mods -- bgmStopAllAttr is hookable
inline void bgmStopAllAttr(uint32_t attrMask, int32_t fadeTime) {
    AOM_MOD_HOOK(bgmStopAllAttr, attrMask, fadeTime);
    BgmSlot* slot = bgmSlots();
    for (int32_t i = 2; i >= 0; --i, ++slot) {
        if (slot->state == kBgmSlotFree)
            continue;
        if ((slot->attr & attrMask) == 0)
            continue;
        uint32_t flags = static_cast<uint32_t>(slot->flags);
        slot->stopCallback = 0;
        slot->flags = static_cast<int32_t>(flags | 4u);
        slot->fadeTime = static_cast<float>(fadeTime);
    }
}

// Exact port of bgmStartGameOver (PREVIEW GAMECORE 0x4012D050).
// UPGRADED: mods -- bgmStartGameOver is hookable

inline void bgmStartGameOver() {
    AOM_MOD_HOOK(bgmStartGameOver);
}

// Exact port of bgmEndGameOver (PREVIEW GAMECORE 0x4012D058):
// UPGRADED: mods -- bgmEndGameOver is hookable
//   Empty hook — body is `jr ra; nop`. The symbol is referenced by the
//   game-over flow as a placeholder for engine-specific BGM teardown.
inline void bgmEndGameOver() {
    AOM_MOD_HOOK(bgmEndGameOver);
}

extern int32_t g_nullSentinel;
extern std::int32_t DldSysUndefSymbol;
extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

extern int32_t g_nullSentinel;
extern std::int32_t DldSysUndefSymbol;
extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h
inline int bgmStandbyWithPri(std::uint32_t voice, std::uint32_t attr, std::uint32_t hook, std::uint32_t hookArg,
                             std::int32_t pri);  // gameflow/st_opflow_lws_and_omake.h

// Exact port of bgmStandbyWithPriority (RETAIL GAMECORE 0x4012E5B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A838 -- 0x40-byte channels, the 0x50-byte attribute record;
// the slot comes from bgmStandbyWithPri, and a full table fades or force-closes the lowest priority
// UPGRADED: mods -- bgmStandbyWithPriority is hookable
// UNRECOVERABLE: PS2 EABI draws integer and FP arguments from independent register pools, so the
// position of the float relative to the six integer arguments is not decidable from the code --
// f(int x6, float) and f(float, int x6) assemble identically.  CHOICE: float LAST, the order every
// host caller already uses.
inline int32_t bgmStandbyWithPriority(int32_t attr, int32_t pri, int32_t holdFlag, int32_t scriptCtxArg, int32_t hook,
                                      int32_t callback, float vol) {
    AOM_MOD_HOOK(bgmStandbyWithPriority, attr, pri, holdFlag, scriptCtxArg, hook, callback, vol);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kMinPri = cell::gamecore::bgmMinPriority;
    const uint32_t attrU = static_cast<uint32_t>(attr);

    if (bgmScriptStatus() != 0)
        return 0;
    const int32_t owner = ps2ptr<AdpcmOrient>(attrU)->channel;
    if (owner != 0)
        return owner;  // 4012e614: v0 still holds +0x40

    BgmChannel* chan = nullptr;
    for (int32_t i = 0; i < 3; ++i) {
        if (bgmChannels()[i].state == kBgmChannelFree) {
            chan = bgmChannels() + i;
            break;
        }
    }
    if (chan == 0) {
        for (int32_t i = 0; i < 3; ++i) {
            BgmChannel* const c = bgmChannels() + i;
            if (c->state == kBgmChannelStopping) {
                ::manager::adpcmCloseFadeSetVol(*ps2ptr<int32_t>(c->slot), 100.0f);
                return 0;
            }
        }
        int32_t best = pri;
        BgmChannel* victim = nullptr;
        for (int32_t i = 0; i < 3; ++i) {
            BgmChannel* const c = bgmChannels() + i;
            if (c->state != kBgmChannelFree && c->pri < best) {
                best = c->pri;
                victim = c;
            }
        }
        if (victim == 0)
            return 0;
        *reinterpret_cast<int32_t*>(&victim->fadeTime) = 0;
        if (static_cast<uint32_t>(victim->state - kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(victim->attr)->retryFlags &= ~3u;
            victim->state = kBgmChannelStop;
            ps2ptr<AdpcmOrient>(victim->attr)->channel = 0;
        }
        const uint32_t cb = victim->callback;
        if (cb != 0)
            aomcc_bgm_execSlotHook(cb, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(victim)));
        return 0;
    }

    uint32_t voice = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(attrU);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(attrU - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            voice = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t slot = bgmStandbyWithPri(voice, 0u, static_cast<uint32_t>(hook),
                                           static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(chan)), pri);
    chan->slot = static_cast<std::uint32_t>(slot);  // 4012e7c4, the beq's delay slot
    if (slot == 0)
        return 0;

    ps2ptr<AdpcmOrient>(attrU)->retryFlags &= ~3u;
    chan->pri = pri;
    chan->attr = static_cast<std::uint32_t>(attr);
    *reinterpret_cast<int32_t*>(&chan->cond1FalseTime) = 0;
    *reinterpret_cast<int32_t*>(&chan->cond2FalseTime) = 0;
    chan->callback = static_cast<std::uint32_t>(callback);
    chan->fadeTime = ps2ptr<AdpcmOrient>(attrU)->fadeTime;
    chan->state = kBgmChannelStandby;
    chan->standbyHold = holdFlag;
    chan->scriptCtx = static_cast<std::uint32_t>(scriptCtxArg);
    chan->loopCount = 0;
    const uint32_t sel = (ps2ptr<AdpcmOrient>(attrU)->retryFlags >> 1) & kAdpcmOrientAttrKeyOffset;
    chan->vol = vol;
    chan->attrKey = envBgmAttributeKeys()[sel / 8u];
    ps2ptr<AdpcmOrient>(attrU)->channel = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(chan));

    for (int32_t k = 0; k < 3; ++k) {  // the minimum-priority cell; its store is a delay slot
        const BgmChannel* const c = bgmChannels() + k;
        if (c->state == kBgmChannelFree) {
            *ps2ptr<int32_t>(kMinPri) = 0;
            break;
        }
        const int32_t p = c->pri;
        int32_t m = *ps2ptr<int32_t>(kMinPri);
        if (p < m)
            m = p;
        *ps2ptr<int32_t>(kMinPri) = m;
    }
    return static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(chan));
}

extern std::uint64_t getPlayerLastAttrStatus();                     // 0x40171008
inline int32_t getPlayerLastParentObj();                            // player/player_hang_point_geometry.h
inline std::int32_t GetStageAreaNumberByPos(void* pos);             // stage/stage_area_queries.h
inline void bgmChangeVol(float target, float rate, char* bgmWork);  // 0x4012D038
extern void* testGetCamPos(void* outQuad, std::uint8_t* matDst);    // 0x4010A500 (return unused at this call site)

// Exact port of envBgmAttributeDispatch (RETAIL GAMECORE 0x4012EF78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012B110 -- the area from the player's layout position, 0x50-byte
// records, a hookless standby, and the volume held while the player rides one of two excluded objects
// UPGRADED: mods -- envBgmAttributeDispatch is hookable
inline void envBgmAttributeDispatch() {
    AOM_MOD_HOOK(envBgmAttributeDispatch);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kEnvChan = cell::gamecore::envBgmChannel;
    constexpr uint64_t kMask1 = 0x0600000000000000ULL;                     // 0xC000 << 43
    constexpr uint64_t kMask2 = 0x0000000D00000000ULL;                     // 0xD000 << 20
    constexpr uint64_t kMask3 = 0x1800000000000000ULL;                     // 0xC000 << 45
    constexpr uint64_t kClosingPri1 = (1ull << 32) | kBgmChannelStopping;  // `ld` of a channel's state and priority

    auto stopEnv = [](uint32_t addr) {  // 0x4012F708..0x4012F758
        BgmChannel* const chan = ps2ptr<BgmChannel>(addr);
        if (static_cast<uint32_t>(chan->state - kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(chan->attr)->retryFlags &= ~3u;
            chan->state = kBgmChannelStop;
            ps2ptr<AdpcmOrient>(chan->attr)->channel = 0;
        }
        const uint32_t cb = chan->callback;
        if (cb != 0)
            aomcc_bgm_execSlotHook(cb, static_cast<int32_t>(addr));
    };
    auto anyClosing = []() {
        for (int32_t i = 0; i < 3; ++i)
            if (*reinterpret_cast<uint64_t*>(&bgmChannels()[i].state) == kClosingPri1)
                return true;
        return false;
    };
    auto pastStart = [](uint32_t addr) {  // state 4 and more than one second since it started
        BgmChannel* const chan = ps2ptr<BgmChannel>(addr);
        if (chan->state != kBgmChannelPlaying)
            return false;
        return 1.0f < gcGlobal()->gameTime - chan->stateTime;
    };
    auto excludedParent = [](int32_t parent) {  // the two SCRGetFirstObj caches at 0x4022D340..4C
        if (cachedBossObjValid() == 0) {
            cachedBossObjValid() = 1;
            cachedBossObj() = static_cast<int32_t>(
                SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));
        }
        if (parent == cachedBossObj())
            return true;
        if (cachedHorseObjValid() == 0) {
            cachedHorseObjValid() = 1;
            cachedHorseObj() = static_cast<int32_t>(
                SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
        }
        return parent == cachedHorseObj();
    };

    const uint64_t attrStatus = ::gamecore::getPlayerLastAttrStatus();
    const uint64_t attrKey = attrStatus & kMask1;
    const uint64_t s5 = attrStatus & kMask2;
    const int32_t revMode = ::kernel::soundGetRevMode();
    const int32_t s7 = revMode & 2;

    if (bgmEnvTickMaskFlag() != 0) {
        const uint32_t chan = *ps2ptr<uint32_t>(kEnvChan);
        if (chan != 0)
            stopEnv(chan);
        return;
    }

    const uint32_t envChan = *ps2ptr<uint32_t>(kEnvChan);
    if (envChan == 0) {
        if (s7 != 0)
            return;
        const int32_t s2 = revMode & 1;
        int32_t candidates[64];  // sp+0..0xFF
        int32_t count = 0;
        const uint64_t player =
            SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
        int32_t area = 0;
        if (player != 0) {
            const ::manager::LayoutClass* const cls =
                ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(player)));
            area = GetStageAreaNumberByPos(ps2ptr<uint8_t>(cls->posPtr.addr));
            for (int32_t k = 0; k < 4; ++k) {
                const uint32_t setCell = cell::gamecore::adpcmPackageSlots2 + 4u * k;
                const uint32_t set = *ps2ptr<uint32_t>(setCell);
                if (set == 0 || ps2ptr<AdpcmPackage>(set)->area != area)
                    continue;
                int32_t n = 0;
                {
                    const uint32_t ref = set + offsetof(AdpcmPackage, orients);
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                        n = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);
                }
                uint32_t rec = 0;
                {
                    const uint32_t ref = *ps2ptr<uint32_t>(setCell) + offsetof(AdpcmPackage, orients);
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                        rec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                if (n <= 0 || !(count < 64))
                    continue;
                for (int32_t left = n - 1;; --left, rec += sizeof(AdpcmOrient)) {
                    const uint32_t flags = ps2ptr<AdpcmOrient>(rec)->retryFlags;
                    const bool match =
                        (s5 != 0) ? ((flags >> 4) & 7u) == 7u
                                  : attrKey == envBgmAttributeKeys()[((flags >> 1) & kAdpcmOrientAttrKeyOffset) / 8u];
                    if (match) {
                        const uint32_t v = (flags >> 2) & 3u;
                        const bool add = (s2 != 0) ? (v < 2u) : (v == 0u || v == 2u);
                        if (add)
                            candidates[count++] = static_cast<int32_t>(rec);
                    }
                    if (left <= 0 || !(count < 64))
                        break;
                }
            }
        }
        if (count == 0)
            return;
        const int32_t pick = static_cast<int32_t>(::manager::rand()) % count;
        const int32_t idx =
            static_cast<int32_t>(static_cast<int64_t>(attrStatus & kMask3) >> ::gamecore::gBgmScriptFieldShift);
        const uint32_t sel = static_cast<uint32_t>(candidates[pick]);
        const float vol = static_cast<float>(ps2ptr<AdpcmOrient>(sel)->attrVolumes[idx]);
        if (ps2ptr<AdpcmOrient>(sel)->channel != 0)
            return;
        *ps2ptr<int32_t>(kEnvChan) = bgmStandbyWithPriority(
            static_cast<int32_t>(sel), 1, 0, 0, 0,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearEnvBgmSlot), vol);
        return;
    }

    const uint32_t attr = ps2ptr<BgmChannel>(envChan)->attr;  // s3
    const int32_t idx =
        static_cast<int32_t>(static_cast<int64_t>(attrStatus & kMask3) >> ::gamecore::gBgmScriptFieldShift);
    const float level = static_cast<float>(ps2ptr<AdpcmOrient>(attr)->attrVolumes[idx]);
    const int32_t parent = getPlayerLastParentObj();
    if (ps2ptr<BgmChannel>(*ps2ptr<uint32_t>(kEnvChan))->vol != level && !excludedParent(parent)) {
        ps2ptr<BgmChannel>(*ps2ptr<uint32_t>(kEnvChan))->vol = level;
        const uint32_t chan = *ps2ptr<uint32_t>(kEnvChan);
        ::gamecore::bgmChangeVol(level, ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->volRate,
                                 ps2ptr<char>(ps2ptr<BgmChannel>(chan)->slot));
    }

    ::kernel::Mat4 camQuad{};    // sp+0
    ::kernel::Mat4 workMat{};    // sp+16
    ::kernel::Mat4 rotResult{};  // sp+80
    ::gamecore::testGetCamPos(&camQuad, reinterpret_cast<std::uint8_t*>(&workMat));
    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(&workMat), reinterpret_cast<const std::uint8_t*>(&workMat));
    ::kernel::iosApplyRotMatrix(rotResult, workMat, camQuad);
    ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(&rotResult), reinterpret_cast<const float*>(&rotResult));
    ::manager::adpcmSetPan(*ps2ptr<int32_t>(ps2ptr<BgmChannel>(*ps2ptr<uint32_t>(kEnvChan))->slot),
                           reinterpret_cast<const float*>(&rotResult)[0] * 0.5f);

    if (s7 != 0) {
        if (!pastStart(*ps2ptr<uint32_t>(kEnvChan)) || anyClosing())
            return;
        stopEnv(*ps2ptr<uint32_t>(kEnvChan));
        return;
    }
    const uint32_t chan = *ps2ptr<uint32_t>(kEnvChan);
    if (attrKey != ps2ptr<BgmChannel>(chan)->attrKey && s5 == 0) {
        if (!pastStart(chan))
            return;
        const int32_t p = getPlayerLastParentObj();
        if (p == 0 || excludedParent(p) || anyClosing())
            return;
        stopEnv(*ps2ptr<uint32_t>(kEnvChan));
        return;
    }
    const uint32_t mode = (ps2ptr<AdpcmOrient>(attr)->retryFlags >> 2) & 3u;
    if (::kernel::soundGetRevMode() == 0) {
        if (mode != 1u || !pastStart(*ps2ptr<uint32_t>(kEnvChan)) || anyClosing())
            return;
        stopEnv(*ps2ptr<uint32_t>(kEnvChan));
        return;
    }
    if (mode != 2u) {
        ::manager::adpcmSetPitch(*ps2ptr<int32_t>(ps2ptr<BgmChannel>(*ps2ptr<uint32_t>(kEnvChan))->slot), 100.0f, 5.0f);
        return;
    }
    ::manager::adpcmSetPitch(*ps2ptr<int32_t>(ps2ptr<BgmChannel>(*ps2ptr<uint32_t>(kEnvChan))->slot), 50.0f, 2.0f);
    if (!pastStart(*ps2ptr<uint32_t>(kEnvChan)) || anyClosing())
        return;
    stopEnv(*ps2ptr<uint32_t>(kEnvChan));
}

// Exact port of bgmChkStandbyComplete (PREVIEW GAMECORE 0x4012CF58), all 17 instructions:
// UPGRADED: mods -- bgmChkStandbyComplete is hookable
inline int bgmChkStandbyComplete(int* bgmSlot) {
    AOM_MOD_HOOK(bgmChkStandbyComplete, bgmSlot);
    if (bgmSlot[2] == 1) {
        // Standby complete
        return 0;
    }
    // Standby in progress -- tail call to adpcmOpenChkComplete (0x402D0468).
    return ::manager::adpcmOpenChkComplete(bgmSlot[0]);
}

inline void bgmScriptTickProc();                    // ../stage/stage_manager.h   (0x4012C5C8)
inline uint64_t SCRGetFirstObj(uint32_t listAddr);  // ../script/scr_get_obj_and_geo.h:15 (0x4013C3A0)
inline void scrRun();                               // ../script/scr_condition.h:38 (0x40187200)

// Exact port of bgmScriptThreadEntry (RETAIL GAMECORE 0x40130A48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012CA30 -- no longer a thread: CreateBgmThread stores it in
// adpcmScriptTickProc and the ADPCM task calls it once per pass; 0x34-byte slots
// UPGRADED: mods -- bgmScriptThreadEntry is hookable
inline void bgmScriptThreadEntry() {
    AOM_MOD_HOOK(bgmScriptThreadEntry);
    initBgmScript();
    bgmScriptTickProc();
    for (int32_t i = 0; i < 3; ++i) {
        BgmSlot* const slot = &bgmSlots()[i];
        int32_t* const pState = &slot->state;
        int32_t* const pFlags = &slot->flags;
        int32_t* const pChannel = &slot->adpcm;
        int32_t* const pCfg = reinterpret_cast<int32_t*>(&slot->attr);

        int32_t state = *pState;
        if (state == kBgmSlotFree)
            continue;
        if (state != kBgmSlotOpenRequest && ((static_cast<uint32_t>(*pFlags) >> 1) & 1u) != 0u) {
            ::manager::adpcmSetVol(*pChannel, slot->volTarget, slot->volRate);
            state = *pState;
            *pFlags = *pFlags & -3;
        }
        const uint32_t sel = static_cast<uint32_t>(state - 1);
        if (sel >= 9u)
            continue;
        switch (sel) {  // the jump table at 0x4022F430
        case kBgmSlotOpenRequest - 1: {
            const int32_t opened = ::manager::_adpcmOpenReq(
                static_cast<int32_t>(slot->voiceSetup), static_cast<int32_t>(*reinterpret_cast<uint8_t*>(&slot->attr)),
                static_cast<int32_t>(slot->hook), static_cast<int32_t>(slot->hookArg));
            *pState = kBgmSlotOpening;
            *pChannel = opened;
            break;
        }
        case kBgmSlotOpening - 1:
            if (::manager::adpcmOpenChkComplete(*pChannel) != 0)
                *pState = ((*pCfg & kBgmSlotAttrAutoPlay) != 0) ? kBgmSlotPlayRequest : kBgmSlotStandby;
            break;
        case kBgmSlotStandby - 1: {
            const int32_t flags = *pFlags;
            if ((flags & 1) != 0)
                *pState = kBgmSlotPlayRequest;
            if (((static_cast<uint32_t>(flags) >> 2) & 1u) != 0u) {
                *pState = kBgmSlotCloseRequest;
                break;
            }
            if ((*pCfg & kBgmSlotAttrBossBound) == 0)
                break;
            if (::gamecore::SCRGetFirstObj(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))) != 0)
                break;
            *pState = kBgmSlotCloseRequest;
            break;
        }
        case kBgmSlotPlayRequest - 1:
            ::manager::adpcmPlay(*pChannel, slot->playVol);
            *pState = kBgmSlotPlaying;
            break;
        case kBgmSlotPlaying - 1: {
            if ((*pCfg & kBgmSlotAttrBossBound) != 0 &&
                ::gamecore::SCRGetFirstObj(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))) == 0) {
                const uint32_t kBits = 0x3E4CCCCCu;
                float fadeVol;
                std::memcpy(&fadeVol, &kBits, sizeof(fadeVol));
                slot->fadeTime = fadeVol;
                *pFlags = *pFlags | 4;
            }
            if (((static_cast<uint32_t>(*pFlags) >> 2) & 1u) == 0u)
                break;
            *pState = (slot->fadeTime != 0.0f) ? kBgmSlotFadeCloseRequest : kBgmSlotCloseRequest;
            break;
        }
        case kBgmSlotFadeCloseRequest - 1:
            ::manager::adpcmCloseFadeReq(slot->fadeTime, *pChannel, &slot->closeComplete);
            *pState = kBgmSlotClosing;
            break;
        case kBgmSlotCloseRequest - 1:
            ::manager::adpcmCloseReq(*pChannel, &slot->closeComplete);
            *pState = kBgmSlotClosing;
            break;
        case kBgmSlotClosing - 1:
            if (!::manager::adpcmCloseChkComplete(slot->closeComplete))
                break;
            *pState = kBgmSlotClosed;
            [[fallthrough]];  // 0x40130C70 runs on into the state-9 body
        case kBgmSlotClosed - 1: {
            const std::uint32_t doneAddr = slot->stopCallback;
            if (doneAddr != 0)
                *::kernel::ps2mem::ps2ptr<std::int32_t>(doneAddr) = 1;
            *pState = kBgmSlotFree;
            break;
        }
        default:
            break;
        }
    }
}

}  // namespace gamecore

#include "../stage/stage_manager.h"
#include "bgm_play.h"

#include "../boss/boss_common.h"
#include "../demo/demo_common.h"
// === end transitional wrapper ===
