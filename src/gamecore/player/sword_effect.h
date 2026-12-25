#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f/load/quat_mul (swordFxBegin VU0 block)
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/particle/particle_effect_struct.h"

// playSwordSoundCached's MANAGER callees: sePlay3D 0x402D12F0 (manager/audio/se_request.h) and
// seSetVol 0x402D1708 (manager/audio/se_bd_file.h).
namespace manager {
inline std::int32_t sePlay3D(std::int32_t soundHandle, std::uint32_t tickParamSrc, std::uint32_t deleteHookArg,
                             std::uint32_t deleteHook);
inline void seSetVol(std::int32_t* sfx, float volume);
}
#include "../effects/sprite_object_array.h"
#include "sword_fx_emitter_slot_struct.h"
#include "weapon_list_struct.h"

extern "C" std::uint32_t SeList_sword_test;

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
}

namespace gamecore {
namespace swordfx_teardown_re {

// --- the 5 boot-linked particle-sheet imports (defined zero-init in
//     link_globals.cpp; address-taken here exactly as the EE does). ---
extern "C" std::uint32_t SParticleSheetData_S_GLOW[8];       // sym idx 2825 (sect0/addr0)
extern "C" std::uint32_t SParticleSheetData_S_AURA[8];       // sym idx 2011
extern "C" std::uint32_t SParticleSheetData_S_FLARE[8];      // sym idx 223
extern "C" std::uint32_t SParticleSheetData_S_LINE[8];       // sym idx 1059
extern "C" std::uint32_t SParticleSheetData_S_LINE_BOSS[8];  // sym idx 2332

// --- resolved sect5 .data cell addresses (absolute PS2 addrs, 1:1 model) ---
static constexpr std::uintptr_t kHandleTable = cell::gamecore::swordFxSpriteHandles;  // sect5 +0x1738 (stride 8)
static constexpr std::uintptr_t kTailFlag7D0 = cell::gamecore::swordFxCleanupDone;    // sect5 +0x1660 (=1 on exit)

// Exact port of cleanupSpriteObjectArray (PREVIEW GAMECORE 0x401AB7D0)
// Name invented: not in the binary
// UPGRADED: mods -- cleanupSpriteObjectArray is hookable
inline void cleanupSpriteObjectArray(int useBoss) {
    AOM_MOD_HOOK(cleanupSpriteObjectArray, useBoss);
    // 11-word scratch of the words AT the named imports.
    namespace X = ::kernel::xff_import;
    std::uint32_t scratch[11];
    scratch[0] = X::rd32(X::resolveImport("SParticleSheetData_S_GLOW"));   // a2  lw a2,0(v0)
    scratch[1] = X::rd32(X::resolveImport("SParticleSheetData_S_AURA"));   // a3  lw a3,0(v1)
    scratch[2] = X::rd32(X::resolveImport("SParticleSheetData_S_FLARE"));  // v0  lw v0,0(a1)
    const std::uint32_t lineSheet = (useBoss == 0)
                                        ? X::rd32(X::resolveImport("SParticleSheetData_S_LINE"))        // 0x401ab81c lw
                                        : X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401ab814 lw
    for (int i = 3; i < 11; ++i)
        scratch[i] = lineSheet;  // 8 line slots

    // s2 = 10 .. 0  (bgez -> 11 iterations); s1 = handle table; s0 = scratch.
    std::uintptr_t emitterSlot = kHandleTable;         // 0x4020A528
    for (int i = 0; i <= 10; ++i, emitterSlot += 8) {  // s1 += 8 each iter
        const std::int32_t handle = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)->emitterId);  // lw v0,0(s1)
        if (handle == 0)
            continue;  // beql v0,zero
        std::int32_t sheet =
            static_cast<std::int32_t>(::manager::get_particle_effect_id_from_sheet(scratch[i]));  // a0=*s0
        if (::manager::is_loop_particle(
                reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sheet)))) == 0)
            continue;                                                                                 // beql
        sheet = static_cast<std::int32_t>(::manager::get_particle_effect_id_from_sheet(scratch[i]));  // re-fetch
        ::manager::end_particle_emitter(sheet, handle, 0);                                            // a2=0
    }

    *::kernel::ps2mem::ps2ptr<std::uint32_t>(kTailFlag7D0) = 1;  // *(0x4020A450) = 1
}

static constexpr std::uintptr_t kFxScaleCur = cell::gamecore::swordLineWidthCur;  // sect5 +0x16DC (channel 1 current)
static constexpr std::uintptr_t kFxScaleTarget =
    cell::gamecore::swordLineWidthTarget;  // sect5 +0x16E0 (channel 1 target)
static constexpr std::uintptr_t kFxScaleRate = cell::gamecore::swordLineChangeSpeed;  // sect5 +0x16C4 (channel 1 rate)
static constexpr std::uintptr_t kChan2Target = cell::gamecore::maxFogMulVal;    // sect5 +0x16B8 (channel 2 target)
static constexpr std::uintptr_t kChan2Rate = cell::gamecore::fogChangeSpeed;    // sect5 +0x16BC (channel 2 rate)
static constexpr std::uintptr_t kChan2Cur = cell::gamecore::fogMulCur;          // sect5 +0x16D4 (channel 2 current)
static constexpr std::uintptr_t kChan2Scratch = cell::gamecore::fogMulScratch;  // sect5 +0x16D8 (channel 2 write-only)

static constexpr std::uintptr_t kFxQuatCellDefault = cell::gamecore::fxQuatCellDefault;
static constexpr std::uintptr_t kFxPosCellDefault = cell::gamecore::fxPosCellDefault;

// Exact port of swordFxBegin (PREVIEW GAMECORE 0x401AB278)
// Name invented: not in the binary
// UPGRADED: mods -- swordFxBegin is hookable
// UNRECOVERABLE: the exact C-source parameter ORDER among the three GPR args (quatPtr,
// posPtr, bossFlag -> a0,a1,a2) interleaved with the three FP args (spreadAngleDeg,
// blendGlowAuraFlare, blendLine -> f12,f13,f14). PS2 EABI draws the two banks from
// independent pools, so any interleaving of these six params compiles to byte-identical
// PS2 code — only the a0/a1/a2/f12/f13/f14 REGISTER mapping is recoverable, not the
// declared order. CHOICE: GPR pointers/flags first, then floats in ascending register order;
// tie-breaker: this file's convention for every other multi-typed signature, which the
// call sites in collision/collision_lerp.h and player/direction_dot_products.h follow.
//
// Reads the SAME five boot-linked particle-sheet imports as cleanupSpriteObjectArray
// (SParticleSheetData_S_GLOW/_AURA/_FLARE fixed; _LINE/_LINE_BOSS selected once by
// bossFlag and reused for all 8 "line" slots — the 8 unrolled 0x401ab2fc-0x401ab3f0
// conditional blocks all test the SAME never-reassigned bossFlag register, so all 8
// resolve to the SAME value; modeled here as one scalar `lineVal` instead of an 8-copy
// array, which is behaviourally identical, not an approximation).
//
// Body, in disassembly order:
//   1. glowVal/auraVal/flareVal/lineVal = *(sheet)[0] for each import (0x401ab278-3f0).
//   2. mainLod/subLod = get_{main,sub}_particle_effect_lod_from_sheet(lineVal);
//      topMain/topSub = get_top_particle_effect_from_lod({mainLod,subLod})  (0x401ab454-4ac,
//      delay-slot-traced: 0x401ab4a0's `daddu s0,v0,zero` captures v0 from the PRECEDING
//      call (subLod), not the jal on the same line, per [[jal-delay-slot-captures-previous-v0]]).
//   3. Channel-1 ease-toward-target (0x401ab4b0-500): if (target==current) skip (bc1t);
//      else current += (target-current)*rate; write current*30.0f into topMain->+0x5C and
//      topSub->+0x5C (re-read from the cell, matching the disasm's second `lwc1`).
//   4. kHandleTable-driven GLOW/AURA/FLARE dispatch (0x401ab510-5b0): each of the 3 fixed
//      slots gates on handleTable[2i]!=0, then SetGeometryPointerGlobalState(handleTable[2i+1]
//      +0xD0, quat, pos) + set_npe_blend_ratio_particle_emitter(1-blendGlowAuraFlare,
//      glow/aura/flareVal, handleTable[2i]) — GLOW alone uses the fixed BSS quat/pos cells;
//      AURA/FLARE use the caller's quatPtr/posPtr directly.
//   5. Pre-loop constants (0x401ab5b4-628): s6 = a SECOND, loop-INVARIANT axis-rotate angle
//      derived from spreadAngleDeg (degrees -> BAM, negated int16) — computed ONCE, reused
//      by every iteration's second SetQuaternionByAxisRotateVWithNoRegularize call.
//   6. 8-iteration loop, slot 3..10 (0x401ab630-728): per slot, gated on handleTable[2i]!=0:
//        angle1 = negated-int16 BAM of (slotIndex * pi/4 * 32768 / pi)      (per-iteration)
//        quatZ  = SetQuaternionByAxisRotateVWithNoRegularize(angle1, ZUnitVector)
//        accum  = quat_mul(quatZ, load(quatPtr))            (first VU0 block, vf12=quatZ,vf11=*quatPtr)
//        quatY  = SetQuaternionByAxisRotateVWithNoRegularize(angle2/*=s6, loop-invariant*/, YUnitVector)
//        accum  = quat_mul(quatY, accum)                    (second VU0 block, vf12=quatY,vf11=accum)
//        SetGeometryPointerGlobalState(handleTable[2i+1]+0xD0, &accum, posPtr)
//        set_npe_blend_ratio_particle_emitter(1-blendLine, lineVal, handleTable[2i])
//   7. Tail channel-2 ease (0x401ab72c-780): if (*kTailFlag7D0==0) target'=1-blendGlowAuraFlare
//      *chan2Target; else target'=1.0f; write target' to kChan2Scratch (write-only cell, no
//      in-function reader); current += (target'-current)*chan2Rate; store current; tail-call
//      fogSetFogColorMulRatio(current).
//
// VU0: both blocks are the same sequence, the Hamilton product vu0::quat_mul(a=vf12, b=vf11):
// {A.w*B.xyz + B.w*A.xyz + cross3(B,A), A.w*B.w - dot3(A,B)} with A=vf11, B=vf12.
//
// FLOAT CONSTANTS (verified mechanically against the raw bit patterns, not by eye):
//   0x3c8efa34 = 0.017453290522f (pi/180, deg->rad)   0x47000000 = 32768.0f (BAM scale)
//   0x40490fda = 3.141592502594f (this binary's float32 pi -- one ULP below 0x40490FDB)
//   0x3f490fda = 0.785398125648f (pi/4)                0x41f00000 = 30.0f
// ----------------------------------------------------------------------------
inline void swordFxBegin(const std::uint32_t* quatPtr, const std::uint32_t* posPtr, std::int32_t bossFlag,
                         float spreadAngleDeg, float blendGlowAuraFlare, float blendLine) {
    AOM_MOD_HOOK(swordFxBegin, quatPtr, posPtr, bossFlag, spreadAngleDeg, blendGlowAuraFlare, blendLine);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;
    namespace X = ::kernel::xff_import;  // each sheet word through its relocation NAME
    const std::uint32_t glowVal = X::rd32(X::resolveImport("SParticleSheetData_S_GLOW"));
    const std::uint32_t auraVal = X::rd32(X::resolveImport("SParticleSheetData_S_AURA"));
    const std::uint32_t flareVal = X::rd32(X::resolveImport("SParticleSheetData_S_FLARE"));
    const std::uint32_t lineVal = (bossFlag == 0) ? X::rd32(X::resolveImport("SParticleSheetData_S_LINE"))
                                                  : X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));

    // --- get_main/get_sub/get_top particle-lod chain + channel-1 ease (0x401ab454-50c) ---
    ::manager::SParticleSheetData* const lineSheet = ps2ptr<::manager::SParticleSheetData>(lineVal);
    const std::uint32_t mainLod =
        static_cast<std::uint32_t>(::manager::get_main_particle_effect_lod_from_sheet(lineSheet));
    const std::uint32_t subLod =
        static_cast<std::uint32_t>(::manager::get_sub_particle_effect_lod_from_sheet(lineSheet));
    const std::uintptr_t topMain = reinterpret_cast<std::uintptr_t>(::manager::get_top_particle_effect_from_lod(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(mainLod))));
    const std::uintptr_t topSub = reinterpret_cast<std::uintptr_t>(::manager::get_top_particle_effect_from_lod(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(subLod))));

    float curScale = *ps2ptr<float>(kFxScaleCur);
    const float targetScale = *ps2ptr<float>(kFxScaleTarget);
    if (targetScale != curScale) {  // c.eq.s / bc1t skip-if-equal
        const float rate = *ps2ptr<float>(kFxScaleRate);
        curScale = curScale + (targetScale - curScale) * rate;
        *ps2ptr<float>(kFxScaleCur) = curScale;
    }
    reinterpret_cast<::manager::ParticleEffect*>(topMain)->sizeVelocity = *ps2ptr<float>(kFxScaleCur) * 30.0f;
    reinterpret_cast<::manager::ParticleEffect*>(topSub)->sizeVelocity = *ps2ptr<float>(kFxScaleCur) * 30.0f;

    // --- kHandleTable-driven GLOW / AURA / FLARE dispatch (0x401ab510-5b0) ---
    std::uintptr_t emitterSlot = kHandleTable;  // 0x4020A528

    if (const std::uint32_t h0 = ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)->emitterId;
        h0 != 0) {  // slot 0: GLOW
        std::uint32_t* geomBase = ps2ptr<std::uint32_t>(ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)->emitter +
                                                        offsetof(::manager::ParticleEmitter, geometryPointer));
        ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(geomBase),
                                                 ps2ptr<const std::uint32_t>(kFxQuatCellDefault),
                                                 ps2ptr<const std::uint32_t>(kFxPosCellDefault));
        ::manager::set_npe_blend_ratio_particle_emitter(1.0f - blendGlowAuraFlare, glowVal, h0);
    }
    if (const std::uint32_t h1 = ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)[1].emitterId;
        h1 != 0) {  // slot 1: AURA
        std::uint32_t* geomBase = ps2ptr<std::uint32_t>(ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)[1].emitter +
                                                        offsetof(::manager::ParticleEmitter, geometryPointer));
        ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(geomBase), quatPtr,
                                                 posPtr);
        ::manager::set_npe_blend_ratio_particle_emitter(1.0f - blendGlowAuraFlare, auraVal, h1);
    }
    if (const std::uint32_t h2 = ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)[2].emitterId;
        h2 != 0) {  // slot 2: FLARE
        std::uint32_t* geomBase = ps2ptr<std::uint32_t>(ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)[2].emitter +
                                                        offsetof(::manager::ParticleEmitter, geometryPointer));
        ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(geomBase), quatPtr,
                                                 posPtr);
        ::manager::set_npe_blend_ratio_particle_emitter(1.0f - blendGlowAuraFlare, flareVal, h2);
    }
    emitterSlot += 0x18;  // 0x401ab5cc, past 3 fixed slots

    // --- pre-loop constants (0x401ab5b4-628): angle2 is LOOP-INVARIANT ---
    const float rawAngle2f = ::vu0::ps2_div(
        ::vu0::ps2_fmul(::vu0::ps2_fmul(spreadAngleDeg, 0x1.1df468p-6f /*deg->rad*/), 32768.0f), 0x1.921fb4p+1f /*pi*/);
    const std::int32_t rawAngle2 = ::vu0::ps2_cvt_w_s(rawAngle2f);
    const std::int16_t angle2 =
        static_cast<std::int16_t>(-static_cast<std::int32_t>(static_cast<std::int16_t>(rawAngle2)));  // sll/subu/sra 16

    // --- 8-iteration loop, slot 3..10 (0x401ab630-728) ---
    for (std::int32_t slotIndex = 3; slotIndex < 11; ++slotIndex, emitterSlot += 8) {
        const std::uint32_t handle = ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)->emitterId;
        if (handle == 0)
            continue;  // beq v0,zero -> skip iter

        const float rawAngle1f = ::vu0::ps2_div(
            ::vu0::ps2_fmul(::vu0::ps2_fmul(static_cast<float>(slotIndex), 0x1.921fb4p-1f /*pi/4*/), 32768.0f),
            0x1.921fb4p+1f /*pi*/);
        const std::int32_t rawAngle1 = ::vu0::ps2_cvt_w_s(rawAngle1f);
        const std::int16_t angle1 =
            static_cast<std::int16_t>(-static_cast<std::int32_t>(static_cast<std::int16_t>(rawAngle1)));

        vec4f quatZ{};
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(&quatZ), angle1, ::ZUnitVector);
        vec4f accum = quat_mul(quatZ, load(quatPtr));  // vf12=quatZ, vf11=load(s7)

        vec4f quatY{};
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(&quatY), angle2, ::YUnitVector);
        accum = quat_mul(quatY, accum);  // vf12=quatY, vf11=load(s0)=accum

        std::uint32_t* geomBase = ps2ptr<std::uint32_t>(ps2ptr<::gamecore::SwordFxEmitterSlot>(emitterSlot)->emitter +
                                                        offsetof(::manager::ParticleEmitter, geometryPointer));
        ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(geomBase),
                                                 reinterpret_cast<const std::uint32_t*>(&accum), posPtr);
        ::manager::set_npe_blend_ratio_particle_emitter(1.0f - blendLine, lineVal, handle);
    }

    // --- tail channel-2 ease -> fogSetFogColorMulRatio (0x401ab72c-780) ---
    float chan2NewTarget = 1.0f;
    if (*ps2ptr<std::uint32_t>(kTailFlag7D0) == 0) {  // bne skips this update
        chan2NewTarget = 1.0f - blendGlowAuraFlare * *ps2ptr<float>(kChan2Target);
    }
    *ps2ptr<float>(kChan2Scratch) = chan2NewTarget;  // write-only cell (no reader here)
    const float chan2Rate = *ps2ptr<float>(kChan2Rate);
    float chan2Cur = *ps2ptr<float>(kChan2Cur);
    chan2Cur = chan2Cur + (chan2NewTarget - chan2Cur) * chan2Rate;
    *ps2ptr<float>(kChan2Cur) = chan2Cur;
    ::manager::fogSetFogColorMulRatio(chan2Cur);  // tail jal, f12 = chan2Cur
}

//   GAMECORE 0x40170C00 — end the player's sword-hoist animation on an object.
void nico_playerEndHoistSword(std::uint64_t obj);

// resolved sect5 .data cells for CancelSwordEffect (absolute PS2 addrs).
static constexpr std::uintptr_t kGuard1 = cell::gamecore::swordFxBossActive;   // sect5 +0x1730
static constexpr std::uintptr_t kGuard2 = cell::gamecore::swordFxFieldActive;  // sect5 +0x1734
static constexpr std::uintptr_t kTailFlagSW = cell::gamecore::swordHoisting;   // sect5 +0x17cc (=0 on exit)
static constexpr std::uintptr_t kFirstObjId =
    cell::gamecore::gcGlobalVar +
    offsetof(::gamecore::GcGlobalVar, playerGroup);  // gcGlobalVar+0x2B0, the player group

}  // namespace swordfx_teardown_re

// Forward declaration for CancelSwordEffect callee (GAMECORE 0x4010FBA8)
extern std::int32_t bossStatBootChk();

void nico_playerBeginHoistSword(void* playerObj);

}  // namespace gamecore

// Exact port of CancelSwordEffect (RETAIL GAMECORE 0x401C2670) — extern "C", no args.
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AD8B0 -- returns at once when the player group is empty
// UPGRADED: mods -- CancelSwordEffect is hookable
extern "C" inline void CancelSwordEffect() {
    AOM_MOD_HOOK(CancelSwordEffect);
    namespace S = ::gamecore::swordfx_teardown_re;
    using ::kernel::ps2mem::ps2ptr;

    if (::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(S::kFirstObjId)) == 0)
        return;

    bool doFunc = false;
    bool useBoss = false;

    if (*ps2ptr<std::uint32_t>(S::kGuard1) != 0) {
        useBoss = true;
        doFunc = true;
    } else if (*ps2ptr<std::uint32_t>(S::kGuard2) != 0) {
        useBoss = false;
        doFunc = true;
    }
    // else: both guards zero -> skip func call AND the free-list teardown.

    if (doFunc) {
        S::cleanupSpriteObjectArray(useBoss);

        const std::int32_t h1 = static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(cell::gamecore::swordSeHandle));
        if (h1 != 0) {
            ::manager::seStop(h1);
            *ps2ptr<std::uint32_t>(cell::gamecore::swordSeHandle) = 0;
        }
        const std::int32_t h2 = static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(cell::gamecore::swordBossSeHandle));
        if (h2 != 0) {
            ::manager::seStop(h2);
            *ps2ptr<std::uint32_t>(cell::gamecore::swordBossSeHandle) = 0;
        }
        const std::int32_t h3 = static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(cell::gamecore::swordWeakSeHandle));
        if (h3 != 0) {
            ::manager::seStop(h3);
            *ps2ptr<std::uint32_t>(cell::gamecore::swordWeakSeHandle) = 0;
        }
    }

    // end-hoist tail (always runs).
    const std::uint64_t obj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(S::kFirstObjId));
    S::nico_playerEndHoistSword(obj);
    *ps2ptr<std::uint32_t>(S::kTailFlagSW) = 0;
}

namespace gamecore {

// Exact port of wrapTailCall (PREVIEW GAMECORE 0x401AF500)
// Name invented: not in the binary
// UPGRADED: mods -- wrapTailCall is hookable
// UNRECOVERABLE: the parameter list.  The body writes no argument register and its callee
//   ignores a0 (0x401ad8cc/0x401ad8e0 both SET a0 before use), so nothing in the bytes decides
//   arity, and the single reference STORES the address instead of calling it.  CHOICE: 0-arg
//   void, matching CancelSwordEffect's own 0-arg form; tie-breaker is that no call site exists
//   to disagree with.
inline void wrapTailCall() {
    AOM_MOD_HOOK(wrapTailCall);
    ::CancelSwordEffect();  // 0x401af50c tail jump to 0x401AD8B0
}

// Exact port of playSwordSoundCached (RETAIL GAMECORE 0x401BF8A8), unnamed FUN_401bf8a8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AABA8 -- a voice that failed to start is not given a volume
// UPGRADED: mods -- playSwordSoundCached is hookable
// Cache (.data+0x1858): +0 position, +4 base voice, +8 voice A, +0xC voice B. a2 is the 3D position handed to
// sePlay3D. A request whose slot is already playing stops it.
inline void playSwordSoundCached(uint32_t seA, uint32_t seB, uint32_t pos, int32_t a3) {
    AOM_MOD_HOOK(playSwordSoundCached, seA, seB, pos, a3);
    namespace S = ::gamecore::swordfx_teardown_re;
    uint32_t* const cache = &swordSeCache();

    if (cache[1] == 0) {
        cache[0] = pos;
        cache[1] =
            static_cast<uint32_t>(::manager::sePlay3D(static_cast<std::int32_t>(::kernel::xff_import::rd32(
                                                          ::kernel::xff_import::resolveImport("SeList_sword_test"))),
                                                      pos, 0u, 0u));
    }
    if (seA != 0 && cache[2] == 0) {
        cache[2] = static_cast<uint32_t>(::manager::sePlay3D(static_cast<std::int32_t>(seA), pos, 0u, 0u));
        if (cache[2] != 0)
            ::manager::seSetVol(::kernel::ps2mem::ps2ptr<std::int32_t>(cache[2]), 0.0f);
    } else {
        if (cache[2] != 0)
            ::manager::seStop(static_cast<std::int32_t>(cache[2]));
        cache[2] = 0;
    }
    if (seB != 0 && cache[3] == 0) {
        cache[3] = static_cast<uint32_t>(::manager::sePlay3D(static_cast<std::int32_t>(seB), pos, 0u, 0u));
        if (cache[3] != 0)
            ::manager::seSetVol(::kernel::ps2mem::ps2ptr<std::int32_t>(cache[3]), 0.0f);
    } else {
        if (cache[3] != 0)
            ::manager::seStop(static_cast<std::int32_t>(cache[3]));
        cache[3] = 0;
    }
    if (cache[1] != 0)
        ::manager::seSetVol(::kernel::ps2mem::ps2ptr<std::int32_t>(cache[1]), 0.0f);  // tail j
}

inline int getSelectWeapon();
inline void initSpriteObjectArray(std::uint32_t param);
// Exact port of beginPlayerHoistSwordState (PREVIEW GAMECORE 0x401AD968), unnamed FUN_401ad968
// Name invented: not in the binary
// UPGRADED: mods -- beginPlayerHoistSwordState is hookable
inline void beginPlayerHoistSwordState() {
    AOM_MOD_HOOK(beginPlayerHoistSwordState);
    namespace S = ::gamecore::swordfx_teardown_re;
    namespace X = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;

    const std::int32_t weapon = getSelectWeapon();  // 0x401AD97C
    if (weapon >= ::gamecore::kWeaponBow || weapon <= ::gamecore::kWeaponNone) {
        *ps2ptr<std::uint32_t>(S::kTailFlagSW) = 0;  // 0x401AD9A4
        return;
    }
    if (*ps2ptr<std::uint32_t>(S::kTailFlagSW) != 0) {
        *ps2ptr<std::uint32_t>(S::kTailFlagSW) = 1;  // 0x401ADAA0
        return;
    }
    if (*ps2ptr<std::uint32_t>(S::kGuard1) == 0 && *ps2ptr<std::uint32_t>(S::kGuard2) == 0) {
        if (::gamecore::bossStatBootChk() > 0) {  // 0x401AD9DC
            if (*ps2ptr<std::uint32_t>(S::kGuard1) == 0) {
                initSpriteObjectArray(1u);               // 0x401AD9F8
                *ps2ptr<std::uint32_t>(S::kGuard1) = 1;  // 0x401ADA20
                playSwordSoundCached(X::rd32(X::resolveImport("SeList_sword_boss_test")),
                                     X::rd32(X::resolveImport("SeList_sword_weak_test")),
                                     cell::gamecore::swordNodeMatrix,
                                     1);                                             // 0x401ADA1C
                reinterpret_cast<std::uint32_t&>(swordWeakFxScale()) = 0x3F800000u;  // 1.0f
                swordWeakFxTime() = 0;
                swordWeakFxParamA() = 0;
                swordWeakFxParamB() = 0;
            }
        } else if (*ps2ptr<std::uint32_t>(S::kGuard2) == 0) {
            initSpriteObjectArray(0u);               // 0x401ADA58
            *ps2ptr<std::uint32_t>(S::kGuard2) = 1;  // 0x401ADA7C
            playSwordSoundCached(X::rd32(X::resolveImport("SeList_sword_boss_test")), 0,
                                 cell::gamecore::swordNodeMatrix,
                                 0);  // 0x401ADA78
        }
    }

    reinterpret_cast<std::uint32_t&>(swordIndicateAimPoint()) = 0;                                      // 0x401ADA90
    const std::uint64_t obj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(S::kFirstObjId));   // 0x401ADA8C
    ::gamecore::nico_playerBeginHoistSword(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));  // 0x401ADA94
    *ps2ptr<std::uint32_t>(S::kTailFlagSW) = 1;                                                         // 0x401ADAA0
}

}  // namespace gamecore
