#pragma once
#include "../sscript_work_struct.h"
#include "../../stage/stage_layout_struct.h"
#include "../scr_mode_status_struct.h"
#include "script_conditions_path_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../character_work_struct.h"

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(std::uint8_t* obj, int bitIndex);
inline int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                                      const float* posParam);
}

namespace gamecore {

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);

// Exact port of SCRConditoinPoseidonPlayerRayChack (RETAIL GAMECORE 0x40193120)
// UPGRADED: mods -- SCRConditoinPoseidonPlayerRayChack is hookable
inline uint32_t SCRConditoinPoseidonPlayerRayChack(void* param1, int32_t param2) {
    AOM_MOD_HOOK(SCRConditoinPoseidonPlayerRayChack, param1, param2);
    // gcGlobalVar -- GAMECORE sect-5 global block; canonical spelling, definition is
    // link/link_globals.cpp `extern std::uint8_t* const gcGlobalVar`.
    extern std::uint8_t* const gcGlobalVar;

    ::gamecore::SCRDataCtrlWork* poseidonObj = ::gamecore::getSCRDataCtrlWork(param1);  // 40193138

    // 40193148: f0 = *(poseidonObj + 0x40A4)
    float modeTime = poseidonObj->modeTime;
    if (param2 == 0) {
        return 0;
    }
    int32_t modeFrames = static_cast<int32_t>(modeTime);  // 40193158/5c cvt.w.s + mfc1

    if ((modeFrames % param2) > 0) {
        return 0;
    }

    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(param1));
    // +0x134 is a 4-byte PS2 pointer field (`lw`): a host 8-byte read would carry the
    // neighbouring field in its upper word.
    float* playerPos = reinterpret_cast<float*>(static_cast<uintptr_t>(  // 4019317c
        layoutClass->posPtr.addr));

    // 40193184 `lw v0,16508(s2)` -- also a 4-byte PS2 pointer.  This read was an 8-byte host
    // `void**`, which fuses +0x407C with +0x4080 into one wild pointer; it feeds a2, so it is
    // part of this call's argument chain.
    ::manager::LayoutClass* subObj = poseidonObj->playerLayout.get();
    float* subObjPos = reinterpret_cast<float*>(static_cast<uintptr_t>(  // 40193190
        subObj->posPtr.addr));

    int32_t clipOut[20];
    // 40193178/80: a3 = gcGlobalVar + 0x244 (R_MIPS_HI16/LO16 pair, truetarget 0x4022C734).
    const int32_t collParams = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&gcGlobal()->bossPathColiGroup));

    int64_t result = ::manager::ClipCollisionDirect(clipOut, playerPos, subObjPos, collParams);
    return (result == 0) ? 1 : 0;  // 40193194 sltiu v0,v0,1
}

extern int DldSysUndefSymbol;
inline int getSScriptWork();  // 0x4022c0a4 reloc names it, and it reads no a0

// Exact port of SCREventConditionVolumeCheckByGameObj (RETAIL GAMECORE 0x4022C090)
// UPGRADED: mods -- SCREventConditionVolumeCheckByGameObj is hookable
// Reads only t3 (4022c098) and the first incoming stack word (4022c0a8 `lw s1,144(sp)`); a0-t2 are
// never read, so a dispatcher passes those two slots.
inline uint32_t SCREventConditionVolumeCheckByGameObj(void* volumeObjRef, void* volumeRef) {
    AOM_MOD_HOOK(SCREventConditionVolumeCheckByGameObj, volumeObjRef, volumeRef);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t objA = static_cast<uint32_t>(getSScriptWork());  // 4022c0a4

    uint32_t objB_data = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(volumeObjRef));  // 4022c0b4
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            objB_data = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;  // 4022c0ec
    }

    uint8_t posVec[16];
    std::memcpy(
        posVec,
        ps2ptr<uint8_t>(ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(ps2ptr<SScriptWork>(objA)->playerLayout))
                            ->posPtr.addr),
        16);  // 4022c0f4..4022c104

    if (objB_data == 0)
        return 0;
    const uint32_t volume1 = ps2ptr<::gamecore::GameObject>(objB_data)->loadedObj;  // 4022c108
    if (volume1 == 0)
        return 0;

    uint32_t volume2 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(volumeRef));  // 4022c114
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            volume2 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (volume2 == 0)
        return 0;

    int32_t resultBuf[24];
    int32_t result = ::manager::CheckPositionInsideOfJudgeVolumeObject(
        resultBuf, static_cast<int32_t>(volume1), static_cast<const uint32_t*>(volumeRef),
        reinterpret_cast<const float*>(posVec));  // 4022c17c
    return result ? 1 : 0;
}

extern int DldSysUndefSymbol;

// Exact port of SCRFuncFromHorceToPlayerSendKey (RETAIL GAMECORE 0x4015B978)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154D68 -- character work offsets
// UPGRADED: mods -- SCRFuncFromHorceToPlayerSendKey is hookable
inline void SCRFuncFromHorceToPlayerSendKey(void* scriptObj, void* a1, void* a2, void* a3, void* arg5) {
    AOM_MOD_HOOK(SCRFuncFromHorceToPlayerSendKey, scriptObj, a1, a2, a3, arg5);
    // 4015b98c jal (the callee reads no argument -- a0 is just the register pass-through).
    // The declaration visible here returns the AI-work base as an integer, so keep it integral:
    // assigning it to a `void*` was a hard error in every TU this file was activated into.
    const std::uintptr_t horseWorkAddr = reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(scriptObj));
    // 4015b994/9c/a0 -- reloc 'gcGlobalVar' +0x2B0.
    // The visible declaration returns the object as an integer handle, so keep it integral.
    const std::uintptr_t ret = static_cast<std::uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));

    const uint32_t encoded = *reinterpret_cast<uint32_t*>(arg5);             // 4015b9a4 lw a2,0(s0)
    const uint32_t offset = encoded & ::kernel::ps2mem::kBackRefOffsetMask;  // 4015b9ac/b0/b4
    uint32_t block = 0;                                                      // 4015b9c8 daddu a0,zero,zero
    if (offset != 0) {                                                       // 4015b9b8 beq v0,zero
        block = *reinterpret_cast<uint32_t*>(                                // 4015b9bc subu / 4015b9c4 lw
            reinterpret_cast<uint8_t*>(arg5) - offset);
    }

    uint32_t record = 0;                                                    // 4015ba00
    if (block != 0 && block != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 4015b9d0/d4 reloc 'DldSysUndefSymbol'
        const uint32_t index = (encoded >> ::kernel::ps2mem::kBackRefIndexShift) &
                               ::kernel::ps2mem::kBackRefIndexMask;  // 4015b9dc srl / 4015b9e4 andi
        const uint32_t base = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(block)->dataAdrs;  // 4015b9e8
        const uint32_t stride =                                                                  // 4015b9e0/ec
            ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(
                reinterpret_cast<::kernel::SheetHeader*>(static_cast<uintptr_t>(block))->type.addr)
                ->recordSize;
        // 4015b9f0 `mult v0,v0,v1` is the R5900 THREE-operand form: v0 receives LO, i.e. the
        // product. 4015b9f8 `addu a0,a0,v0` then adds index*stride, NOT index.
        record = base + index * stride;
    }

    float* const timer = &reinterpret_cast<::gamecore::HorseWork*>(horseWorkAddr)->stillnessTimer;
    float t = *timer;                               // 4015ba04 lwc1 f1
    if (0.0f < t) {                                 // 4015ba0c c.olt.s f2,f1 / bc1f
        const float delta = gcGlobal()->gameDelta;  //   gcGlobalVar+0x180 frame delta
        const float dec = t - delta;                // 4015ba1c sub.s f0,f1,f0
        // 4015ba28 `swc1 f0,16960(s1)` is the DELAY SLOT of the PLAIN bc1f at 4015ba24, so the
        // decremented value is stored on BOTH arms before the clamp arm overwrites it.
        *timer = dec;
        if (dec < 0.0f) {   // 4015ba20 c.olt.s f0,f2
            *timer = 0.0f;  // 4015ba2c swc1 f2
            t = 0.0f;       // 4015ba34 mov.s f1,f2
        } else {
            t = dec;  // 4015ba38 mov.s f1,f0
        }
    }

    if (t <= 0.0f && record != 0) {  // 4015ba40 c.ole.s / 4015ba4c beq
        const uint32_t key = ::kernel::ps2mem::ps2ptr<ScriptCtrlDef>(record)->statusBit;  // 4015ba54 lw a1,4(a0)
        ::manager::CharaCtrlSetOutsideScriptCtrlStatus(                                   // 4015ba58/60 a0 = a3, tail j
            reinterpret_cast<std::uint8_t*>(ret), static_cast<int>(key));
    }
}
}  // namespace gamecore
