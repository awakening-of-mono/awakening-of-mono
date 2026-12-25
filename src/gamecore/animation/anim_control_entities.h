#pragma once
#include "anim_control_entities_decls.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../audio/adpcm_orient_struct.h"
#include "../audio/adpcm_vol_control_struct.h"

extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

// Exact port of processAnimControlEntities (RETAIL GAMECORE 0x4012FB08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012BB78 -- 0x40-byte channels, the 0x50-byte record; the curve
// position reads the data-control work's target distance
// UPGRADED: mods -- processAnimControlEntities is hookable
// The sound-script channel tick: standby, delay, play, volume curve, end test, stop, release.
inline void processAnimControlEntities() {
    AOM_MOD_HOOK(processAnimControlEntities);
    using ::kernel::ps2mem::ps2ptr;
    auto resolve = [](std::uint32_t ref) -> std::uint32_t {  // a packed record reference
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    auto cachedPlayer = []() -> std::int32_t {  // 0x4022D340 / 0x4022D348
        if (cachedBossObjValid() == 0) {
            cachedBossObjValid() = 1;
            cachedBossObj() = static_cast<std::int32_t>(::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));
        }
        return cachedBossObj();
    };
    auto stopAndCallback = [](::gamecore::BgmChannel* chan, std::uint32_t attr) {  // 0x40130084..0x401300D0
        if (static_cast<std::uint32_t>(chan->state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<::gamecore::AdpcmOrient>(attr)->retryFlags &= ~3u;
            chan->state = ::gamecore::kBgmChannelStop;
            ps2ptr<::gamecore::AdpcmOrient>(chan->attr)->channel = 0;
        }
        const std::uint32_t cb = chan->callback;
        if (cb != 0)
            aomcc_bgm_execSlotHook(cb, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(chan)));
    };
    const float* const now = &gcGlobal()->gameTime;

    for (std::int32_t i = 0; i < 3; ++i) {
        ::gamecore::BgmChannel* const chan = bgmChannels() + i;
        const std::int32_t state = chan->state;
        if (state == ::gamecore::kBgmChannelFree ||
            static_cast<std::uint32_t>(state - ::gamecore::kBgmChannelStandby) >= 6u)
            continue;
        char* const slot = ps2ptr<char>(chan->slot);
        switch (state) {  // the jump table at 0x4022F410
        case ::gamecore::kBgmChannelStandby:
            if (::gamecore::bgmChkStandbyComplete(reinterpret_cast<int*>(slot)) == 0)
                break;
            if (chan->standbyHold != 0) {
                chan->state = ::gamecore::kBgmChannelStandbyHold;
                break;
            }
            chan->state = ::gamecore::kBgmChannelStartDelay;
            chan->stateTime = *now;
            break;
        case ::gamecore::kBgmChannelStandbyHold:
            if (chan->standbyHold != 0)
                break;
            chan->state = ::gamecore::kBgmChannelStartDelay;
            chan->stateTime = *now;
            break;
        case ::gamecore::kBgmChannelStartDelay: {
            const std::uint32_t attr = chan->attr;
            const float delay = ps2ptr<::gamecore::AdpcmOrient>(attr)->startDelay;
            if (delay != 0.0f && *now - chan->stateTime < delay)
                break;
            chan->stateTime = *now;  // the jal's delay slot
            ::gamecore::bgmPlay(0.0f, slot);
            ::gamecore::bgmChangeVol(chan->vol, ps2ptr<::gamecore::AdpcmOrient>(attr)->volRate,
                                     ps2ptr<char>(chan->slot));
            chan->state = ::gamecore::kBgmChannelPlaying;
            std::uint32_t attrAddr = chan->attr;
            if (resolve(attrAddr + offsetof(::gamecore::AdpcmOrient, ref28)) != 0) {
                ::gamecore::execSCRBaseFunc(ps2ptr<void>(chan->scriptCtx),
                                            ps2ptr<void>(attrAddr + offsetof(::gamecore::AdpcmOrient, ref28)));
                attrAddr = chan->attr;
            }
            if (resolve(attrAddr + 4) == 0)
                break;
            const std::int32_t player = cachedPlayer();
            if (player == 0)
                break;
            ::gamecore::DisplayCaptionTableChild(chan->attr + 4u, ps2ptr<void>(static_cast<std::uint32_t>(player)), 1);
            break;
        }
        case ::gamecore::kBgmChannelPlaying: {
            std::uint32_t attr = chan->attr;
            const std::uint32_t curve = resolve(attr + offsetof(::gamecore::AdpcmOrient, ref2C));  // s2
            if (curve != 0) {
                float pos = 0.0f;  // f21
                if (ps2ptr<::gamecore::AdpcmVolControl>(curve)->distanceMode == 0) {
                    const std::int32_t player = cachedPlayer();
                    if (player == 0) {
                        stopAndCallback(chan, chan->attr);
                        break;
                    }
                    pos = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(
                              reinterpret_cast<const std::uint8_t*>(
                                  ::gamecore::getSCRDataCtrlWork(ps2ptr<void>(static_cast<std::uint32_t>(player)))))
                              ->distToPlayerWorldXZ;
                    attr = chan->attr;
                }
                if (resolve(attr + offsetof(::gamecore::AdpcmOrient, ref30)) != 0)
                    ::gamecore::execSCRBaseFunc(ps2ptr<void>(chan->scriptCtx),
                                                ps2ptr<void>(attr + offsetof(::gamecore::AdpcmOrient, ref30)));
                const float lo = ps2ptr<::gamecore::AdpcmVolControl>(curve)->nearDist;
                float scale = 1.0f;
                if (!(pos < lo)) {
                    const float hi = ps2ptr<::gamecore::AdpcmVolControl>(curve)->farDist;
                    scale = 0.0f;
                    if (!(hi <= pos))
                        scale = 1.0f - ::vu0::ps2_div(pos - lo, hi - lo);
                }
                std::uint32_t c = curve + offsetof(::gamecore::AdpcmVolControl, conditions);
                for (std::int32_t k = 2; k >= 0; --k, c += sizeof(::gamecore::AdpcmVolControlCondition)) {
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(c);
                    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(c - tag.back()) : 0u;
                    if (base == 0 || base == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
                        continue;
                    if (::gamecore::execCondition(static_cast<std::uint64_t>(chan->scriptCtx), c) != 0)
                        scale *= ps2ptr<::gamecore::AdpcmVolControlCondition>(c)->scale;
                }
                ::gamecore::bgmChangeVol(scale * static_cast<float>(ps2ptr<::gamecore::AdpcmVolControl>(curve)->volume),
                                         ps2ptr<::gamecore::AdpcmVolControl>(curve)->volRate, ps2ptr<char>(chan->slot));
                attr = chan->attr;
            }
            const float endValue = ps2ptr<::gamecore::AdpcmOrient>(attr)->endFadeTime;
            if (endValue == 0.0f)
                break;
            const std::int32_t type = ps2ptr<::gamecore::AdpcmOrient>(attr)->endType;
            if (type == ::gamecore::kAdpcmEndTime) {
                if (!(endValue <= *now - chan->stateTime))
                    break;
            } else if (type == ::gamecore::kAdpcmEndLoops) {
                if (!(endValue <= static_cast<float>(chan->loopCount)))
                    break;
            } else if (type == ::gamecore::kAdpcmEndFirstLoop) {
                if (chan->loopCount <= 0)
                    break;
            } else {
                break;
            }
            stopAndCallback(chan, attr);
            break;
        }
        case ::gamecore::kBgmChannelStop:
            ::gamecore::bgmStop(slot, &chan->stopDone, chan->fadeTime);
            chan->state = ::gamecore::kBgmChannelStopping;
            break;
        case ::gamecore::kBgmChannelStopping:
            if (chan->stopDone == 0)
                break;
            chan->pri = 0;
            chan->state = ::gamecore::kBgmChannelFree;
            chan->attr = 0;
            for (std::int32_t k = 0; k < 3; ++k) {
                const ::gamecore::BgmChannel* const c = bgmChannels() + k;
                if (c->state == ::gamecore::kBgmChannelFree) {
                    bgmMinPriority() = 0;
                    break;
                }
                const std::int32_t p = c->pri;
                std::int32_t m = bgmMinPriority();
                if (p < m)
                    m = p;
                bgmMinPriority() = m;
            }
            break;
        default:
            break;
        }
    }
}
