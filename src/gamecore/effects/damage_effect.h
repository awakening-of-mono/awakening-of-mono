#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/isys/xff_import_backend.h"  // kernel::xff_import (NICO data imports by name)
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../manager/tex/nto_header_struct.h"
#include "effect_damage_work_struct.h"
#include "../boot/gc_global_var_struct.h"

extern std::uint8_t* const gcGlobalVar;

// Callees of effect_blood_set and filmBurnTest, declared with the ABI their reloc-named bodies define.
namespace manager {
void GetGeometryPointerPosition(float* out,
                                ::manager::GeometryPointer* geo);  // 0x402ABC88
inline void* texSearchMopByName(const char* name);                 // tex/tex_object.h
inline void texClutReset(intptr_t texHolder);                      // tex/tex_clut.h
inline int32_t texClutScrollOne(int32_t, int32_t texHeader, int32_t params, int32_t state, int32_t step,
                                int32_t gate);   // tex/tex_clut.h
inline int32_t sePlaySystemSound(int32_t seId);  // audio/se_bd_file.h
inline void fsEffectSetParam(int32_t newParam);  // effects/fs_effect_manager.h
}  // namespace manager
namespace nico {
inline void scrRunM(int count);  // gamecore/nico/fiber_scheduler.h
}
extern "C" inline void _SCRStartLWSIgnorePause(std::uint64_t handle, std::int32_t frame, std::int32_t mode,
                                               std::int32_t flags);  // player/scr_start_lws.h
namespace gamecore {
void matrixInterpDistanceThreshold(uint8_t* outBuf, ::manager::CharacterClass* obj, uint8_t* state,
                                   const uint8_t* refPos, int32_t arg5, int16_t arg6, float threshold, float speedMul);
inline uint32_t _SCRSetupLWSIgnorePause(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4,
                                        uint32_t p5);            // script/scr_chara.h
void PauseGame(int bits);                                        // boot/game_pause.h
void ReleaseGame(int bits);                                      // boot/game_pause.h
inline void fadeOut(float duration, int wait, int releaseGame);  // fade/fade_in_out.h
inline void fadeIn(float speed, int wait, int releaseGame);      // fade/fade_in_out.h
inline int32_t fadeCheck();                                      // fade/fade.h
inline void scrRun();                                            // script/scr_condition.h
}  // namespace gamecore

namespace gamecore {

// Exact port of getTriggerPointEffectIntensity (PREVIEW GAMECORE 0x40147B30)
// 0x40147b48 `lwc1 f0,26388(at)` -> +0x6714, i.e. entry[weakPointIndex + 3] + 0x14 of the 0x40216100
// array — NOT its first float.
// UPGRADED: mods -- getTriggerPointEffectIntensity is hookable
inline float getTriggerPointEffectIntensity(int weakPointIndex) {
    AOM_MOD_HOOK(getTriggerPointEffectIntensity, weakPointIndex);
    const uint32_t addr = cell::gamecore::weakPointEffectIntensity + static_cast<uint32_t>(weakPointIndex + 3) * 0x78u;
    return *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(addr));
}

// Exact port of effectGetDamageWork (RETAIL GAMECORE 0x4014DD80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40148020 -- the count sits at +0x2A8 of the retail work
// `sw v1,0(a0)` is a 4-byte store of the work base, so the out-cell is one PS2 word.
// UPGRADED: mods -- effectGetDamageWork is hookable
inline uint32_t effectGetDamageWork(uint32_t* outWorkPtr) {
    AOM_MOD_HOOK(effectGetDamageWork, outWorkPtr);
    *outWorkPtr = cell::gamecore::effectDamageWorkArea;  // 0x40148028
    return reinterpret_cast<const uint32_t&>(effectDamageWork());
}

// Exact port of effectSetDamageWork (RETAIL GAMECORE 0x4014D190)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401476B0 -- ten slots (values at work+0x280, count +0x2A8), the 0x40-byte entries swapped through CopyGeometryPointer
// UPGRADED: mods -- effectSetDamageWork is hookable
// Keeps the largest damage values with their 0x40-byte entries, then sorts the live prefix ascending.
// UNRECOVERABLE: PS2 EABI draws GPR (a0 = obj) and FP (f12 = damage) argument registers from
// INDEPENDENT pools, so (void*,float) and (float,void*) compile to byte-identical PS2 code.
// (void* obj, float damage) is KEPT as the choice -- it matches the register-pool order and the
// call site in boss/boss_pre_process.h.
inline void effectSetDamageWork(void* obj, float damage) {
    AOM_MOD_HOOK(effectSetDamageWork, obj, damage);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kWork = cell::gamecore::effectDamageWorkArea;  // .bss+0x6BA0
    EffectDamageWork* const work = ps2ptr<EffectDamageWork>(kWork);
    float* const values = work->values;
    int32_t* const count = &work->count;

    // sp+0x00 of the 0xA0-byte frame, in the low-4GB arena.
    static thread_local const std::uintptr_t s_temp = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::GeometryPointer* const tempSlot = reinterpret_cast<::manager::GeometryPointer*>(s_temp);

    ::manager::GeometryPointer* const src = &::manager::GetDamageClass(static_cast<uint8_t*>(obj))->hitGeometryPointer;
    ::manager::CopyGeometryPointer(&work->lastHit, src);

    if (*count < 10) {
        values[*count] = damage;
        ::manager::CopyGeometryPointer(
            ps2ptr<::manager::GeometryPointer>(kWork + static_cast<uint32_t>(*count) * 0x40u), src);
        *count = *count + 1;
    } else if (values[0] <= damage) {
        values[0] = damage;
        ::manager::CopyGeometryPointer(ps2ptr<::manager::GeometryPointer>(kWork), src);
    }

    for (int32_t outer = 0; outer < *count; ++outer) {
        float* const outerVal = &values[outer];
        ::manager::GeometryPointer* const outerEntry =
            ps2ptr<::manager::GeometryPointer>(kWork + static_cast<uint32_t>(outer) * 0x40u);
        for (int32_t inner = outer; inner < *count; ++inner) {
            float* const innerVal = &values[inner];
            ::manager::GeometryPointer* const innerEntry =
                ps2ptr<::manager::GeometryPointer>(kWork + static_cast<uint32_t>(inner) * 0x40u);
            const float outerSaved = *outerVal;
            // cvt.w.s / cvt.s.w: the value moved down is truncated to an integer.
            const int32_t truncated = static_cast<int32_t>(outerSaved);
            if (*innerVal < outerSaved) {
                *outerVal = *innerVal;
                *innerVal = static_cast<float>(truncated);
                ::manager::CopyGeometryPointer(tempSlot, outerEntry);
                ::manager::CopyGeometryPointer(outerEntry, innerEntry);
                ::manager::CopyGeometryPointer(innerEntry, tempSlot);
            }
        }
    }
}

// Exact port of filmBurnTest (RETAIL GAMECORE 0x4014D348)
// Name invented: not in the binary
// UPGRADED: mods -- filmBurnTest is hookable
// Unreferenced in the retail binary.
inline void filmBurnTest(uint32_t owner) {
    AOM_MOD_HOOK(filmBurnTest, owner);
    using ::kernel::ps2mem::ps2ptr;
    namespace xi = ::kernel::xff_import;
    constexpr std::uint32_t kZeroPointPs2 = cell::kernel::ZeroPoint;
    constexpr std::uint32_t kIdentityQuaternionPs2 = cell::kernel::IdentityQuaternion;
    constexpr std::uint32_t kFilmBurnTexNameAddr =
        cell::gamecore::strFilmBurn;  // "film_burn", GAMECORE sect 8, no symbol

    const uint32_t lws = _SCRSetupLWSIgnorePause(xi::rd32(xi::resolveImport("ScriptAnimationObjDef_FILM_BURN_TEST")),
                                                 0u, kZeroPointPs2, kIdentityQuaternionPs2, owner);
    float elapsed = 0.0f;
    const uint32_t mop = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::texSearchMopByName(ps2ptr<const char>(kFilmBurnTexNameAddr))));
    const float fps = 30.0f;
    const uint32_t tex = ps2ptr<::manager::TexObject>(mop)->ntoHeader;
    const uint32_t clutState = ps2ptr<::manager::NtoHeader>(tex)->clutRecord;
    const uint32_t scroll = tex + 0x20u;
    ps2ptr<::manager::TexClutScrollParam>(scroll)->windowEndB = 255;
    ps2ptr<::manager::TexClutScrollParam>(scroll)->blend = 1;
    ps2ptr<::manager::TexClutScrollParam>(scroll)->period = 1;
    ps2ptr<::manager::TexClutScrollParam>(scroll)->windowEndA = 0;
    ps2ptr<::manager::TexClutRecord>(clutState)->scrollIndex = 0;
    ps2ptr<::manager::TexClutRecord>(clutState)->scrollPhase = 0;
    ::manager::texClutReset(static_cast<intptr_t>(mop));
    PauseGame(1);
    ::manager::sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_film_burn"))));
    _SCRStartLWSIgnorePause(static_cast<std::uint64_t>(lws), -1, 3, 0);

    const float* const frameDelta = &gcGlobal()->systemDelta;
    for (;;) {
        ::manager::fsEffectSetParam(static_cast<int32_t>(xi::rd32(xi::resolveImport("FsEffect_FILM_BURN"))));
        const int32_t before = static_cast<int32_t>(elapsed * fps);
        ps2ptr<::manager::TexClutScrollParam>(scroll)->indexStep = 16;
        elapsed = elapsed + *frameDelta;
        const int32_t after = static_cast<int32_t>(elapsed * fps);
        const int32_t step = static_cast<int32_t>(static_cast<float>(after) - static_cast<float>(before));
        const int32_t finished =
            ::manager::texClutScrollOne(static_cast<int32_t>(mop), static_cast<int32_t>(tex),
                                        static_cast<int32_t>(scroll), static_cast<int32_t>(clutState), step, 1);
        ps2ptr<::manager::TexClutScrollParam>(scroll)->indexStep = 0;
        if (finished != 0)
            break;
        scrRun();
    }
    fadeOut(1.0f, 0, 0);
    while (fadeCheck() != 0) {
        ::manager::fsEffectSetParam(static_cast<int32_t>(xi::rd32(xi::resolveImport("FsEffect_FILM_BURN"))));
        scrRun();
    }
    ::nico::scrRunM(90);
    fadeIn(0x1.999998p-2f, 1, 0);  // 0x3ECCCCCC, one ulp below 0.4f
    ReleaseGame(1);
}

// Exact port of effect_blood_set (PREVIEW GAMECORE 0x40147A20)
// UPGRADED: mods -- effect_blood_set is hookable
// UNRECOVERABLE: PS2 EABI takes GPR and FP argument registers from independent pools, so the
//   source ORDER of the two GPR args and the f12 float is undecidable -- both orders compile to
//   byte-identical PS2 code.  CHOICE: GPRs first, then the float, matching the order already
//   chosen for the callee; effect_blood_set has no in-tree call site to constrain it.
inline void effect_blood_set(int32_t obj, uint8_t* outBuf, float speedMul) {
    AOM_MOD_HOOK(effect_blood_set, obj, outBuf, speedMul);
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40147a40, a0 forwarded
    ::manager::DamageClass* const dmgClass = ::manager::GetDamageClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40147a4c, same a0

    if (static_cast<int32_t>(dmgClass->damageType) != ::manager::kDamageTypeLetter) {  // 0x40147a58 lw v1,0(v0)
        return;                                                                        // 0x40147a64 bne v1,v0
    }

    alignas(16) float pos[4];               // sp+0: a0 below, a3 at 0x40147a94
    ::manager::GetGeometryPointerPosition(  // 0x40147a6c
        pos, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(cell::gamecore::bloodGeometryPointer));

    ::manager::CharacterClass* const cc = charClass;
    const int32_t dispBlockAddr = static_cast<const int32_t>(cc->layout.dispBlock.addr);  // 0x40147a78 lw v1,324(s1)
    const ::manager::DispModelClass* const dispBlock =
        ::kernel::ps2mem::ps2ptr<const ::manager::DispModelClass>(static_cast<uint32_t>(dispBlockAddr));
    const int32_t modelAddr = static_cast<int32_t>(dispBlock->model.addr);      // 0x40147a90 lw v0,0(v1)
    const int32_t a2pre = static_cast<int32_t>(dispBlock->currentPacket.addr);  // 0x40147a88 lw a2,12(v1)

    ::gamecore::matrixInterpDistanceThreshold(
        outBuf,                                             // a0  0x40147a8c daddu a0,s2
        cc,                                                 // a1  0x40147a7c daddu a1,s1
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // a2  0x40147aa4 lw a2,32(v0)
            ::kernel::ps2mem::ps2ptr<const ::kernel::IsysModuleObj>(static_cast<std::uint32_t>(modelAddr))
                ->entry)),                      //     (jal delay slot)
        reinterpret_cast<const uint8_t*>(pos),  // a3  0x40147a94 daddu a3,sp
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::DispModelPacket>(  // t0  0x40147a98 lw t0,260(a2)
                static_cast<std::uint32_t>(a2pre))
                ->nodeMatrices),
        cc->layout.nbNodes,   // t1  0x40147a9c lh t1,436(a1)
        bloodEmitParamF15(),  // f12, lwc1 0x40147A80
        speedMul);            // f13 = f20 = incoming f12
}

}  // namespace gamecore
