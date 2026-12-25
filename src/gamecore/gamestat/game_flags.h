#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../boot/game_object_status_struct.h"

namespace gamecore {

// Exact port of _omakeGetFlagSet (PREVIEW GAMECORE 0x40113878)
// UPGRADED: mods -- _omakeGetFlagSet is hookable
// The byte index is the signed `id / 8` (slti/addiu 7/movn/sra); the bit is the unbiased id & 7.
inline void _omakeGetFlagSet(int32_t id) {
    AOM_MOD_HOOK(_omakeGetFlagSet, id);
    uint8_t* const p = omakeGetFlags() + (((id < 0) ? id + 7 : id) >> 3);  // kGcBss+0xB82
    *p = static_cast<uint8_t>(*p | (1u << (id & 7)));
}

// Exact port of _omakeGetFlagChk (PREVIEW GAMECORE 0x401138F8)
// UPGRADED: mods -- _omakeGetFlagChk is hookable
inline int _omakeGetFlagChk(uint32_t flag) {
    AOM_MOD_HOOK(_omakeGetFlagChk, flag);
    const int32_t id = static_cast<int32_t>(flag);
    const uint8_t* const p = omakeGetFlags() + (((id < 0) ? id + 7 : id) >> 3);
    return static_cast<int>((static_cast<uint32_t>(*p) >> (id & 7)) & 1u);
}

// Exact port of _omakeSelectFlagChk (PREVIEW GAMECORE 0x40113A08)
// `lbu v0,0xB8A(v0)` off a sect-11 HI16 of 0: kGcBss+0xB8A; the byte index is the signed id / 8.
// UPGRADED: mods -- _omakeSelectFlagChk is hookable
std::int32_t _omakeSelectFlagChk(int id) {
    AOM_MOD_HOOK(_omakeSelectFlagChk, id);
    const uint8_t* const p = omakeSelectFlags() + (((id < 0) ? id + 7 : id) >> 3);
    return static_cast<std::int32_t>((static_cast<uint32_t>(*p) >> (id & 7)) & 1u);
}
void _omakeSelectFlagSet(int flagId);
void _omakeSelectFlagCls(int flagId);

extern int32_t DldSysUndefSymbol;

inline std::int32_t _gameFlagChk(uint32_t id);
inline void _gameFlagCls(uint32_t id);
void _gameFlagSet(int bit_index);  // GAMECORE 0x40112EE0

// Exact port of gStatGobjDispGflagChk (PREVIEW GAMECORE 0x40116C30)
// UPGRADED: mods -- gStatGobjDispGflagChk is hookable
// Bit 1 of *(obj+0x10) inverts: 40116c68 jal _gameFlagChk / 40116c70 sltiu v0,v0,1.
// The obj==0 guard is the host addition the note above explains.
inline int32_t gStatGobjDispGflagChk(int statRecord) {
    AOM_MOD_HOOK(gStatGobjDispGflagChk, statRecord);
    if (statRecord == 0)
        return 0;
    const GameObjectStatus* obj = ::kernel::ps2mem::ps2ptr<GameObjectStatus>(static_cast<std::uint32_t>(statRecord));
    uint32_t flagId = obj->dispFlagId;  // 40116c3c lw a0,8(v1)
    if (flagId == 0)
        return 0;                                           // 40116c40 beq a0,zero (40116c44 daddu v0,zero,zero)
    uint32_t objFlags = obj->dispFlagMode;                  // 40116c48 lw v0,16(v1)
    if (((objFlags >> 1) & 1) == 0) {                       // 40116c4c srl / 40116c50 andi / 40116c54 bne
        return static_cast<int32_t>(_gameFlagChk(flagId));  // 40116c5c j _gameFlagChk (tail)
    }
    return _gameFlagChk(flagId) == 0 ? 1 : 0;  // 40116c68 jal + 40116c70 sltiu
}

// Exact port of gStatGobjDispGflagSet (PREVIEW GAMECORE 0x40116C80)
// UPGRADED: mods -- gStatGobjDispGflagSet is hookable
// Bit 1 of *(obj+0x10) picks the tail jump: j _gameFlagSet (40116cac) or j _gameFlagCls (40116cb8).
inline void gStatGobjDispGflagSet(int statRecord) {
    AOM_MOD_HOOK(gStatGobjDispGflagSet, statRecord);
    if (statRecord == 0)
        return;
    const GameObjectStatus* obj = ::kernel::ps2mem::ps2ptr<GameObjectStatus>(static_cast<std::uint32_t>(statRecord));
    uint32_t flagId = obj->dispFlagId;  // 40116c8c lw a0,8(v0)
    if (flagId == 0)
        return;                                  // 40116c90 beq a0,zero -> jr ra
    uint32_t objFlags = obj->dispFlagMode;       // 40116c98 lw v0,16(v0)
    if (((objFlags >> 1) & 1) == 0) {            // 40116c9c srl / 40116ca0 andi / 40116ca4 bne
        _gameFlagSet(static_cast<int>(flagId));  // 40116cac j _gameFlagSet (tail)
    } else {
        _gameFlagCls(flagId);  // 40116cb8 j _gameFlagCls (tail, inverted)
    }
}

// Exact port of chkGameFlagForGameObj (PREVIEW GAMECORE 0x4013DF48):
// UPGRADED: mods -- chkGameFlagForGameObj is hookable
//   Resolves game object flag data and checks if the flag is set.
//   Returns 1 if flag is set, 0 otherwise.
//   Uses complex pointer chasing through object structure to find flag data.
inline uint64_t chkGameFlagForGameObj(uint64_t obj) {
    AOM_MOD_HOOK(chkGameFlagForGameObj, obj);
    uint32_t relOffset;
    int gameObj;
    std::int32_t layoutProbe;
    uint32_t* statRef;

    layoutProbe = reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    if (layoutProbe == 0) {
        gameObj = 0;
    } else {
        int layoutAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr))->ownerObj.addr);
    }

    statRef = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(gameObj) +
                                                 static_cast<std::uint32_t>(offsetof(GameObject, gobjStatRef)));
    relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int statSheet;
    if (relOffset == 0) {
        statSheet = 0;
    } else {
        statSheet = *::kernel::ps2mem::ps2ptr<int>(
            static_cast<std::uint32_t>(static_cast<int>(reinterpret_cast<std::uintptr_t>(statRef)) - relOffset));
    }

    int statRecord;
    if ((statSheet == 0) || (statSheet == DldSysUndefSymbol)) {
        statRecord = 0;
    } else {
        statRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))->dataAdrs) +
            ((*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))
                                     ->type->recordSize);
    }

    if (statRecord != 0) {
        relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int statSheetNow;
        if (relOffset == 0) {
            statSheetNow = 0;
        } else {
            statSheetNow = *::kernel::ps2mem::ps2ptr<int>(
                static_cast<std::uint32_t>(static_cast<int>(reinterpret_cast<std::uintptr_t>(statRef)) - relOffset));
        }

        int statRecordNow;
        if ((statSheetNow == 0) || (statSheetNow == DldSysUndefSymbol)) {
            statRecordNow = 0;
        } else {
            statRecordNow =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheetNow))
                        ->dataAdrs) +
                ((*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheetNow))
                            ->type->recordSize);
        }

        return gStatGobjDispGflagChk(statRecordNow);
    }
    return 0;
}

// Exact port of setGameFlagForGameObj (PREVIEW GAMECORE 0x4013DE30):
// UPGRADED: mods -- setGameFlagForGameObj is hookable
inline uint32_t setGameFlagForGameObj(uint64_t obj) {
    AOM_MOD_HOOK(setGameFlagForGameObj, obj);
    uint32_t relOffset;
    int gameObj;
    std::int32_t layoutProbe;
    uint32_t* statRef;

    layoutProbe = reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    if (layoutProbe == 0) {
        gameObj = 0;
    } else {
        int layoutAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        gameObj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr))->ownerObj.addr);
    }

    statRef = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(gameObj) +
                                                 static_cast<std::uint32_t>(offsetof(GameObject, gobjStatRef)));
    relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int statSheet;
    if (relOffset == 0) {
        statSheet = 0;
    } else {
        statSheet = *::kernel::ps2mem::ps2ptr<int>(
            static_cast<std::uint32_t>(static_cast<int>(reinterpret_cast<std::uintptr_t>(statRef)) - relOffset));
    }

    int statRecord;
    if ((statSheet == 0) || (statSheet == DldSysUndefSymbol)) {
        statRecord = 0;
    } else {
        statRecord =
            static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))->dataAdrs) +
            ((*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheet))
                                     ->type->recordSize);
    }

    if (statRecord == 0) {
        return 0;
    } else {
        relOffset = *statRef & ::kernel::ps2mem::kBackRefOffsetMask;
        int statSheetNow;
        if (relOffset == 0) {
            statSheetNow = 0;
        } else {
            statSheetNow = *::kernel::ps2mem::ps2ptr<int>(
                static_cast<std::uint32_t>(static_cast<int>(reinterpret_cast<std::uintptr_t>(statRef)) - relOffset));
        }

        int statRecordNow;
        if ((statSheetNow == 0) || (statSheetNow == DldSysUndefSymbol)) {
            statRecordNow = 0;
        } else {
            statRecordNow =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheetNow))
                        ->dataAdrs) +
                ((*statRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(statSheetNow))
                            ->type->recordSize);
        }

        gStatGobjDispGflagSet(statRecordNow);
        return 1;
    }
}

// Exact port of _gameFlagXor (PREVIEW GAMECORE 0x40112F90).
// UPGRADED: mods -- _gameFlagXor is hookable
inline int32_t _gameFlagXor(int32_t id) {
    AOM_MOD_HOOK(_gameFlagXor, id);
    uint8_t* const flags = ::gameFlags();
    const int32_t bitPos = id & 7;                    // andi a0,a0,0x0007
    const int32_t biased = (id < 0) ? (id + 7) : id;  // slti/addiu/movn
    uint8_t* const p = flags + (biased >> 3);         // sra v1,v1,3 ; addu v1,at,v1
    const uint32_t val = static_cast<uint32_t>(*p) ^ (1u << bitPos);
    *p = static_cast<uint8_t>(val);  // sb v0,0(v1)
    return static_cast<int32_t>(((val & 0xffu) >> bitPos) & 1u);
}

// Exact port of _gameWorkCls (PREVIEW GAMECORE 0x40113020).
// UPGRADED: mods -- _gameWorkCls is hookable
inline void _gameWorkCls(int32_t index) {
    AOM_MOD_HOOK(_gameWorkCls, index);
    // sect 11 base 0x4020FA00 + addend 0x368.
    gameWork()[index] = 0;
}

// Exact port of _gameWorkSet (PREVIEW GAMECORE 0x40112FD8) — the WRITE sibling of _gameWorkCls above,
// UPGRADED: mods -- _gameWorkSet is hookable
inline void _gameWorkSet(int32_t index, int32_t value) {
    AOM_MOD_HOOK(_gameWorkSet, index, value);
    // sect 11 base 0x4020FA00 + addend 0x368.
    gameWork()[index] = value;
}

// Exact port of SCRFuncSetGameWork (RETAIL GAMECORE 0x40219CE0)
// UPGRADED: mods -- SCRFuncSetGameWork is hookable
inline void SCRFuncSetGameWork(int32_t unread /* scriptObj — overwritten at 0x40219ce4, unused */, int32_t index,
                               int32_t value) {
    AOM_MOD_HOOK(SCRFuncSetGameWork, unread, index, value);
    _gameWorkSet(index, value);  // 40219cf4 tail call
}

// Exact port of _gameWorkChk (PREVIEW GAMECORE 0x40113038) — the READ sibling of _gameWorkSet /
// UPGRADED: mods -- _gameWorkChk is hookable
inline std::int32_t _gameWorkChk(int index) {
    AOM_MOD_HOOK(_gameWorkChk, index);
    // sect 11 base 0x4020FA00 + addend 0x368 — the identical cell _gameWorkSet/_gameWorkCls use.
    return gameWork()[index];
}

// Exact port of _gameIWorkSet (PREVIEW GAMECORE 0x40113008).
// UPGRADED: mods -- _gameIWorkSet is hookable
inline void _gameIWorkSet(int32_t index, int32_t value) {
    AOM_MOD_HOOK(_gameIWorkSet, index, value);
    // The sect-5 pointer cell 0x402094F4 resolves to sect 11 base 0x4020FA00 + addend 0x368.
    gameWork()[index] = value;
}

// Exact port of _gameIWorkChk (PREVIEW GAMECORE 0x40113068) — the READ sibling of _gameIWorkSet above.
// UPGRADED: mods -- _gameIWorkChk is hookable
inline std::int32_t _gameIWorkChk(int index) {
    AOM_MOD_HOOK(_gameIWorkChk, index);
    // The sect-5 pointer cell 0x402094F4 resolves to sect 11 base 0x4020FA00 + addend 0x368.
    return gameWork()[index];
}

// Exact port of _gameFlagSet (PREVIEW GAMECORE 0x40112EE0). Fifteen instructions:
// UPGRADED: mods -- _gameFlagSet is hookable
void _gameFlagSet(int bit_index) {
    AOM_MOD_HOOK(_gameFlagSet, bit_index);
    uint8_t* const flags = ::gameFlags();
    const int32_t idSigned = static_cast<int32_t>(bit_index);  // slti/movn read a0 SIGNED
    const int32_t bitPos = idSigned & 7;                       // andi a0,a0,0x0007
    const int32_t biased = (idSigned < 0) ? (idSigned + 7) : idSigned;
    uint8_t* const p = flags + (biased >> 3);                               // sra v1,v1,3 ; addu v1,at,v1
    *p = static_cast<uint8_t>(static_cast<uint32_t>(*p) | (1u << bitPos));  // lbu / or / sb
}

// Exact port of _gameFlagCls (PREVIEW GAMECORE 0x40112F20).
// UPGRADED: mods -- _gameFlagCls is hookable
inline void _gameFlagCls(uint32_t id) {
    AOM_MOD_HOOK(_gameFlagCls, id);
    uint8_t* const flags = ::gameFlags();
    const int32_t idSigned = static_cast<int32_t>(id);  // slti/movn read a0 SIGNED
    const int32_t bitPos = idSigned & 7;                // andi a0,a0,0x0007
    const int32_t biased = (idSigned < 0) ? (idSigned + 7) : idSigned;
    uint8_t* const p = flags + (biased >> 3);  // sra v1,v1,3 ; addu v1,at,v1
    *p = static_cast<uint8_t>(static_cast<uint32_t>(*p) & ~(1u << bitPos));
}

// Exact port of _gameFlagChk (PREVIEW GAMECORE 0x40112F60) -- the READ of the same bit array as
// UPGRADED: mods -- _gameFlagChk is hookable
inline std::int32_t _gameFlagChk(uint32_t id) {
    AOM_MOD_HOOK(_gameFlagChk, id);
    const uint8_t* const flags = ::gameFlags();
    const int32_t idSigned = static_cast<int32_t>(id);  // slti/movn read a0 SIGNED
    const int32_t bitPos = idSigned & 7;                // andi a0,a0,0x0007
    const int32_t biased = (idSigned < 0) ? (idSigned + 7) : idSigned;
    const uint32_t byteVal = flags[biased >> 3];                 // sra ; addu ; lbu +0x340
    return static_cast<std::int32_t>((byteVal >> bitPos) & 1u);  // srav ; andi v0,v0,1
}

// Exact port of gameFlagCheckPointSave (RETAIL GAMECORE 0x40114B78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40112950 -- 0x50/0x68-byte first blocks, bits 626..632 masked, null-tested outputs
// UPGRADED: mods -- gameFlagCheckPointSave is hookable
inline void gameFlagCheckPointSave(void* param1, void* param2, void* param3, void* param4, void* param5, void* param6) {
    AOM_MOD_HOOK(gameFlagCheckPointSave, param1, param2, param3, param4, param5, param6);
    if (param1 != nullptr) {
        uint8_t* const flags = ::gameFlags();
        uint8_t stashed[0x50];
        std::memcpy(stashed, flags, 0x50);
        for (int32_t bit = 626; bit < 633; ++bit) {
            flags[bit >> 3] = static_cast<uint8_t>(flags[bit >> 3] & ~(1u << (bit & 7)));
        }
        std::memcpy(param1, flags, 0x50);
        std::memcpy(flags, stashed, 0x50);
    }
    if (param2 != nullptr)
        std::memcpy(param2, ::gameWork(), 0x68);
    if (param3 != nullptr)
        std::memcpy(param3, ::fruitsFlags(), 0x190);
    if (param4 != nullptr)
        std::memcpy(param4, ::tailsFlags(), 0x320);
    if (param5 != nullptr)
        std::memcpy(param5, ::gexsFlags(), 0x320);
    if (param6 != nullptr)
        std::memcpy(param6, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::omakeStat)),
                    0x70);
}

inline void omakeGetAndSelectCls(int flag_index);  // omake/omake_menu.h

// Exact port of gameFlagCheckPointLoad (RETAIL GAMECORE 0x40115620)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113280 -- 0x50/0x68-byte first blocks, then omakeGetAndSelectCls(16)
// UPGRADED: mods -- gameFlagCheckPointLoad is hookable
inline void gameFlagCheckPointLoad(const void* param1, const void* param2, const void* param3, const void* param4,
                                   const void* param5, const void* param6) {
    AOM_MOD_HOOK(gameFlagCheckPointLoad, param1, param2, param3, param4, param5, param6);
    std::memcpy(::gameFlags(), param1, 0x50);
    std::memcpy(::gameWork(), param2, 0x68);
    std::memcpy(::fruitsFlags(), param3, 0x190);
    std::memcpy(::tailsFlags(), param4, 0x320);
    std::memcpy(::gexsFlags(), param5, 0x320);
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::omakeStat)), param6, 0x70);
    omakeGetAndSelectCls(16);
}

}  // namespace gamecore

#include "game_f_work.h"
#include "../script/hint_work_start.h"
// === end transitional wrapper ===
