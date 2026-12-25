#pragma once
#include "../nico/nico_script_funcs_decls.h"
#include "../../kernel/kernel.h"  // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../../kernel/math/ios_math_constants.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"

inline std::uint32_t resolveSetupRecordScale(std::uintptr_t kite);  // 0x40198338
inline void initKiteAnimalWorkStructure(std::uintptr_t kiteAddr);   // 0x401986E8
inline void setupAnimalLayout(std::uintptr_t kite);                 // 0x40198520 same file

namespace gamecore {
inline void smallKiteFrameBody(std::uint8_t* work);  // 0x401980C0

// Exact port of nico_SmallKiteStart (RETAIL GAMECORE 0x401A8E88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401989D8 -- 0x920 kite work without a user path work (the leader allocates it); installs the Kite_FreeUserPathWork delete callback
// UPGRADED: mods -- nico_SmallKiteStart is hookable
inline void nico_SmallKiteStart() {
    AOM_MOD_HOOK(nico_SmallKiteStart);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    void* const selfp = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self));
    void* const handle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x953))));
    ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)))->ownedMemory =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(handle));
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(selfp);
    ::manager::ScriptCharacterClass* const container =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(handle, 0x920, 0x10));
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    container->aiWork.addr = static_cast<std::uint32_t>(work);
    ::manager::CharaCtrlResetCtrlStatus(selfp);
    std::int32_t* const kitePathWork = &workObj->kitePathWork.animalId;
    const std::uintptr_t scriptClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self))));
    const std::uint32_t initData = static_cast<std::uint32_t>(
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->editWorkDef));
    workObj->editWorkInitData.addr = initData;
    AI_InitAnimalWork(work, ::gamecore::kAnimalKite);
    ::initKiteAnimalWorkStructure(work);
    const float* const init =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(workObj->editWorkInitData.addr));
    Kite_InitKitePathWork(init[0xE8 / 4], init[0xE4 / 4], kitePathWork, self);
    Kite_SetAnimalID_KitePathWork(kitePathWork, ::gamecore::kAnimalKite);
    ::resolveSetupRecordScale(work);
    ::setupAnimalLayout(work);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::Kite_FreeUserPathWork),
        static_cast<std::uint32_t>(work));
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::smallKiteFrameBody))),
                                reinterpret_cast<void*>(work));
}

}  // namespace gamecore
