#pragma once
#include "player_loop_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
namespace player_start_re {

// Exact port of checkXZDistanceThresholds (RETAIL GAMECORE 0x40174A40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016CDE0 -- horse group gcGlobalVar +0x2B4, thresholds +0x50 / +0x4C, and a dead or dying horse sends HorseDead
// UPGRADED: mods -- checkXZDistanceThresholds is hookable
inline void checkXZDistanceThresholds(std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(checkXZDistanceThresholds, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    namespace L = plh_link;
    using namespace vu0;
    const std::uint64_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    std::int64_t horse = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    if (horse == 0) {  // no horse -> HorseFar
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerHorseFar", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    ::manager::LayoutClass* objLC = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::LayoutClass* horseLC = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse)))));
    vec4f hp = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(horseLC->posPtr.addr)));
    vec4f op = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(objLC->posPtr.addr)));
    vec4f d = vsub(hp, op);                       // vsub.xyzw
    const vec4f sq = vmul(d, d);                  // vmul.xz, then vaddbc.x.z
    float horseDist = vsqrt(vaddbc_z(sq, sq).x);  // vsqrt Q,vf7x

    ::gamecore::PlayerEditWorkInitData* pd = aiwork->editWorkInitData.get();
    float nearThr = pd->horseChkMidLength;
    float midThr = pd->horseChkLength;
    if (horseDist <= nearThr) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerHorseNear", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else if (horseDist <= midThr) {
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
                                                importedRecordField("ScriptCtrlDef_SCRPlayerHorseMiddleDistance",
                                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerHorseFar", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }

    const std::uint32_t defCell = resolveImport("ControlMode_HORSE_DEFAULT");
    const std::uint32_t deathCell = resolveImport("ControlMode_HORSE_DEATH");
    const std::uint32_t downCell = resolveImport("ControlMode_HORSE_DEATH_DOWN");
    if (horseDist < 3.0f) {
        ::manager::CharacterClass* hcc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse))))));
        if (hcc->controlMode == (defCell ? rd32(defCell) : 0)) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
                importedRecordField("ScriptCtrlDef_SCRPlayerHorsePat", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
    }
    ::manager::CharacterClass* hcc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse))))));
    bool dead = hcc->controlMode == (deathCell ? rd32(deathCell) : 0);
    if (!dead) {
        hcc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse))))));
        dead = hcc->controlMode == (downCell ? rd32(downCell) : 0);
    }
    if (dead) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerHorseDead",
                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // tail
    }
}
}  // namespace player_start_re
}  // namespace gamecore
