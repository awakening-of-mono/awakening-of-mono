#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "character_class_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"

// The faithful wire_evalCharaCtrlConditionRow row evaluator, exported from the main TU
// (check_control_def.h).  Returns 0 = sub-row fails (abort the node's
// sub-row loop), nonzero = pass.
extern "C" std::int32_t ccp_evalCharaCtrlConditionRow(std::int32_t obj, std::uint8_t* cc, std::int32_t def,
                                                      std::uint32_t row);
extern "C" void aomcc_RequestCharacterClassAdditionMotionChange(std::uint8_t* charClass,
                                                                std::int32_t motionId);  // charactrl_wire_adapters.h

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE

namespace manager {

// Exact port of requestChildConditionAdditionMotions (RETAIL MANAGER 0x4024EF08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024A730 -- character class offsets
// UPGRADED: mods -- requestChildConditionAdditionMotions is hookable
inline void requestChildConditionAdditionMotions(std::int32_t p1, std::uint8_t* charClass, std::int32_t data,
                                                 std::uint8_t flag) {
    AOM_MOD_HOOK(requestChildConditionAdditionMotions, p1, charClass, data, flag);
    ::manager::CharacterClass* const charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(charClass)));
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    ::manager::CharacterClass* const obj = charClassObj;  // s5
    ::manager::CharacterClass* const cc = obj;
    const std::uint32_t dat = static_cast<std::uint32_t>(data);  // s6

    const std::uint32_t childList = cc->controlMode;
    if (childList == 0)
        return;

    const std::uint32_t listRef = childList + 4u;  // a1
    std::uint32_t tag = *ps2ptr<std::uint32_t>(listRef);
    std::uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                             ? *ps2ptr<std::uint32_t>(listRef - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                             : 0u;
    const std::int32_t count =
        (base != 0 && base != undef) ? static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;  // a2

    tag = *ps2ptr<std::uint32_t>(listRef);  // the same ref again, for the element base
    base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
               ? *ps2ptr<std::uint32_t>(listRef - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
               : 0u;
    std::uint32_t node =
        (base != 0 && base != undef)  // s2
            ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
            : 0u;

    const std::int64_t mask = ps2ptr<::manager::CharaControlInput>(dat)->scriptCtrlStatus |
                              ps2ptr<::manager::CharaControlInput>(dat)->outsideScriptCtrlStatus;  // sp+8
    if (count <= 0)
        return;

    std::int32_t remaining = count;  // s4
    do {
        tag = *ps2ptr<std::uint32_t>(node);
        base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                   ? *ps2ptr<std::uint32_t>(node - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                   : 0u;
        std::uint32_t row =
            (base != 0 && base != undef)  // s0
                ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                : 0u;

        bool pass;  // a2
        if (*ps2ptr<std::int32_t>(row) == 1) {
            pass = true;
        } else {
            for (;;) {
                const std::uint32_t cur = row;
                row += 0x30u;
                if (ccp_evalCharaCtrlConditionRow(p1, charClass, data, cur) == 0) {
                    pass = false;
                    break;
                }
                if (*ps2ptr<std::int32_t>(row) == 1) {
                    pass = true;
                    break;
                }
            }
        }

        if (flag != 0) {
            const std::uint32_t ref = node + 4u;
            tag = *ps2ptr<std::uint32_t>(ref);
            base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                       ? *ps2ptr<std::uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                       : 0u;
            const std::uint32_t ent =
                (base != 0 && base != undef)
                    ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                              ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                    : 0u;
            if (ent != 0) {
                const ::gamecore::ScriptCtrlDef* const ctrl = ps2ptr<::gamecore::ScriptCtrlDef>(ent);
                const std::int64_t hit = mask & static_cast<std::int64_t>(UINT64_C(1) << (ctrl->statusBit & 63u));
                if (static_cast<std::int32_t>(ctrl->statusBitMode) == ::gamecore::kScrCtrlStatusProhibit) {
                    if (hit != 0)
                        pass = false;
                } else if (hit != 0) {
                    pass = true;
                }
            }
        }

        if (pass) {
            const std::uint32_t ref = node + 8u;
            tag = *ps2ptr<std::uint32_t>(ref);
            base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                       ? *ps2ptr<std::uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                       : 0u;
            const std::uint32_t motion =
                (base != 0 && base != undef)
                    ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                              ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                    : 0u;
            aomcc_RequestCharacterClassAdditionMotionChange(charClass, static_cast<std::int32_t>(motion));
        }
        --remaining;
        node += 16u;  // the bne's delay slot
    } while (remaining != 0);
}

}  // namespace manager
