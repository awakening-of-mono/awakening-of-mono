#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow

namespace gamecore {
// Exact port of SCRConditionUnderWaterByBone (PREVIEW GAMECORE 0x401FDCB0):
// UPGRADED: mods -- SCRConditionUnderWaterByBone is hookable
// UNRECOVERABLE: the ORDER of `obj` (GPR a0) relative to the two floats (f12/f13) in the host
//   parameter list. PS2 EABI draws GPR and FP argument registers from independent pools, so
//   (int32_t, float, float, ...) and (float, float, int32_t, ...) compile to byte-identical PS2
//   code. CHOICE: `obj` first, matching the register order a0, f12, f13, <stack>. Tie-breaker:
//   the function has no call site anywhere in the tree, so nothing constrains it.
inline bool SCRConditionUnderWaterByBone(int32_t obj, float offsetLow, float offsetHigh, uint32_t* stackArg) {
    AOM_MOD_HOOK(SCRConditionUnderWaterByBone, obj, offsetLow, offsetHigh, stackArg);
    using namespace vu0;
    // CheckUnderVariableXZSurface declared at namespace scope above

    const ::kernel::ps2mem::BackRef<void> tag = *reinterpret_cast<const ::kernel::ps2mem::BackRef<void>*>(stackArg);
    uint32_t sheetWord = 0;
    if (tag.back() != 0)
        sheetWord = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(stackArg) - tag.back());

    // 0x401FDD2C reads +8 of the result with no null test: page 0 on an unresolved ref.
    uint32_t record = 0;
    if (sheetWord != 0 && sheetWord != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {  // lw at 0x401FDCFC
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(sheetWord);
        record = sheet->dataAdrs + tag.index() * sheet->type->recordSize;
    }

    // 0x401fdd34: a0=sp+48, a1=sp+0, a2=this function's incoming a0, a3=*(record+8), t0=1.
    // The bone POSITION is the a1 buffer -- 0x401fdd60 and 0x401fdd94 both `lqc2 vf6,0(sp)`.
    uint32_t boneIdx = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(record)->focusNode);
    alignas(16) uint8_t boneQuat[16];    // a0 = sp+48, written by the callee, not read here
    alignas(16) uint8_t bonePosBuf[16];  // a1 = sp+0
    ::manager::GetMotionNodeQuaternionPos(
        reinterpret_cast<float*>(boneQuat), reinterpret_cast<float*>(bonePosBuf),
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))), static_cast<int32_t>(boneIdx),
        1);

    vec4f yAxis = load(::YUnitVector);

    // Calculate first point: bone_pos + yAxis * offsetLow
    vec4f pos1;
    {
        vec4f scaled = vmulq(yAxis, offsetLow);
        vec4f bonePos = load(bonePosBuf);
        pos1 = vadd_xyz(scaled, bonePos);
        pos1.w = 1.0f;  // Set W to 1.0
    }

    // Calculate second point: bone_pos + yAxis * offsetHigh
    vec4f pos2;
    {
        vec4f scaled = vmulq(yAxis, offsetHigh);
        vec4f bonePos = load(bonePosBuf);
        pos2 = vadd_xyz(scaled, bonePos);
        pos2.w = 1.0f;  // Set W to 1.0
    }

    // Check if segment between pos1 and pos2 is underwater
    uint8_t* worldParams = reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup);  // reloc 0x401fdda4 -> gcGlobalVar
    std::int64_t result = CheckUnderVariableXZSurface(nullptr,      // 401fdda8 daddu a0,zero,zero
                                                      reinterpret_cast<const std::uint8_t*>(&pos1),
                                                      reinterpret_cast<const std::uint8_t*>(&pos2), worldParams);

    return result != 0;
}

}  // namespace gamecore
