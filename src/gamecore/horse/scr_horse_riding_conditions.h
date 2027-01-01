#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "horse_common_decls.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../script/sscript_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace manager {
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                std::int32_t flags);
}

namespace gamecore {

extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* worldP);

// Exact port of SCRConditionPlayerRidingHorse (RETAIL GAMECORE 0x4021DC78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBC48 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerRidingHorse is hookable
inline bool SCRConditionPlayerRidingHorse(void* ctx) {
    AOM_MOD_HOOK(SCRConditionPlayerRidingHorse, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    std::int32_t horseObj = nico_GetPlayerCharacterRidingHorseObject(ctrl->playerObj.addr);
    return horseObj != 0;
}

// Exact port of SCRConditionLessHorseSpeed (PREVIEW GAMECORE 0x401FDA40)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRConditionLessHorseSpeed is hookable
inline uint64_t SCRConditionLessHorseSpeed(float speedLimit) {
    AOM_MOD_HOOK(SCRConditionLessHorseSpeed, speedLimit);
    std::int32_t horse = static_cast<std::int32_t>(::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))));
    bool slower = false;  // 0x401FDA60 early-out leaves v0 = 0
    if (horse != 0) {
        float horseSpeed = getHorseInterpSpeed(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(horse))));
        slower = true;                  // 0x401FDA78 (BC1T delay slot -- both arms)
        if (speedLimit < horseSpeed) {  // c.ole.s not taken -> fall through
            slower = false;             // 0x401FDA7C daddu v0,zero,zero
        }
    }
    return slower;
}

// Exact port of SCRConditionUnderWaterByBoneForHorse (PREVIEW GAMECORE 0x401FDDD0):
// UPGRADED: mods -- SCRConditionUnderWaterByBoneForHorse is hookable
// UNRECOVERABLE: the ORDER of `obj` (GPR a0) relative to the two floats (f12/f13) in the host
//   parameter list. PS2 EABI draws GPR and FP argument registers from independent pools, so
//   (int32_t, float, float, ...) and (float, float, int32_t, ...) compile to byte-identical PS2
//   code. CHOICE: `obj` first, matching the register order a0, f12, f13, <stack>. Tie-breaker:
//   the function has no call site anywhere in the tree, so nothing constrains it; the twin
//   SCRConditionUnderWaterByBone is spelled the same way.
inline bool SCRConditionUnderWaterByBoneForHorse(int32_t obj, float offsetLow, float offsetHigh, uint32_t* packedRef) {
    AOM_MOD_HOOK(SCRConditionUnderWaterByBoneForHorse, obj, offsetLow, offsetHigh, packedRef);
    using namespace vu0;

    extern int32_t DldSysUndefSymbol;

    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(packedRef));
    const uint32_t heapMeta = *::kernel::ps2mem::ps2ptr<uint32_t>(ref);
    const uint32_t offset = heapMeta & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t node = offset != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - offset) : 0u;
    uint32_t record = 0;  // 0x401FDE48 v0 = 0
    if (node != 0 && node != static_cast<uint32_t>(DldSysUndefSymbol))
        record = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                 ((heapMeta >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                     ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(node)->type->recordSize;

    // 0x401fde54: a0=sp+48, a1=sp+0, a2=this function's incoming a0, a3=*(record+8), t0=1.
    // The bone POSITION is the a1 buffer -- 0x401fde80 and 0x401feb4 both `lqc2 vf6,0(sp)`.
    // An unresolved record is 0 and 0x401FDE4C still loads *(0+8), a page-0 read.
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
        vec4f scaled = vmulbc_x(yAxis, vu0::vec4f{offsetLow, 0.0f, 0.0f, 0.0f});
        vec4f bonePos = load(bonePosBuf);
        pos1 = vadd_xyz(scaled, bonePos);
        pos1.w = 1.0f;  // Set W to 1.0
    }

    // Calculate second point: bone_pos + yAxis * offsetHigh
    vec4f pos2;
    {
        vec4f scaled = vmulbc_x(yAxis, vu0::vec4f{offsetHigh, 0.0f, 0.0f, 0.0f});
        vec4f bonePos = load(bonePosBuf);
        pos2 = vadd_xyz(scaled, bonePos);
        pos2.w = 1.0f;  // Set W to 1.0
    }

    // Check if segment between pos1 and pos2 is underwater
    uint8_t* worldParams = reinterpret_cast<uint8_t*>(&gcGlobal()->horseColiGroup);  // reloc 0x401fdec4 -> gcGlobalVar
    std::int64_t result = CheckUnderVariableXZSurface(nullptr,                       // 401fdec8 daddu a0,zero,zero
                                                      reinterpret_cast<const std::uint8_t*>(&pos1),
                                                      reinterpret_cast<const std::uint8_t*>(&pos2), worldParams);

    return result != 0;
}

inline int getSScriptWork();
// Exact port of SCREventConditionPlayerRidingHorse (PREVIEW GAMECORE 0x40208B00):
// UPGRADED: mods -- SCREventConditionPlayerRidingHorse is hookable
inline bool SCREventConditionPlayerRidingHorse() {
    AOM_MOD_HOOK(SCREventConditionPlayerRidingHorse);
    // Canonical signature matches the inline definition above (uint64_t obj);
    // the int argument (soundWork->playerObj) converts implicitly. A redundant (int) overload
    // here would be an undefined symbol at link time.
    const SScriptWork* const soundWork =
        ::kernel::ps2mem::ps2ptr<SScriptWork>(static_cast<std::uint32_t>(getSScriptWork()));
    bool riding = false;
    if (soundWork->playerObj != 0) {
        std::int32_t horseObj = nico_GetPlayerCharacterRidingHorseObject(soundWork->playerObj);
        riding = horseObj != 0;
    }
    return riding;
}
}  // namespace gamecore
