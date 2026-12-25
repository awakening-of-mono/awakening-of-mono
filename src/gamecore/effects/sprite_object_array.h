#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"

// Particle sheet data arrays (NOBITS symbols, runtime-linked)
// These are already declared in player/sword_effect.h
extern "C" std::uint32_t SParticleSheetData_S_GLOW[8];       // sym idx 2825
extern "C" std::uint32_t SParticleSheetData_S_AURA[8];       // sym idx 2011
extern "C" std::uint32_t SParticleSheetData_S_FLARE[8];      // sym idx 223
extern "C" std::uint32_t SParticleSheetData_S_LINE_BOSS[8];  // sym idx 2332
extern "C" std::uint32_t SParticleSheetData_S_LINE[8];       // sym idx 1059

// Particle-system callees.  Each declaration below is copied from the ONE host definition of
// that PS2 address, so it BINDS instead of minting a fresh overload that nothing defines.
namespace manager {
std::uint64_t get_particle_effect_id_from_sheet(std::uint64_t sheetId);
std::int32_t get_particle_emitter_from_emitter_id(std::int32_t emitterId);
}

extern "C" std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                              std::int32_t subLink);

namespace gamecore {

// Exact port of initSpriteObjectArray (PREVIEW GAMECORE 0x401AB020), unnamed FUN_401ab020
// Name invented: not in the binary
// UPGRADED: mods -- initSpriteObjectArray is hookable
inline void initSpriteObjectArray(std::uint32_t useBoss) {
    AOM_MOD_HOOK(initSpriteObjectArray, useBoss);
    namespace X = ::kernel::xff_import;  // each sheet word is read through its relocation NAME
    std::uint32_t v0, v1, a2, a3;
    std::uint32_t handleCursor, slotsLeft, sheetCursor, refCounts, zeroBlock;
    // Stack frame of 224 bytes, in the low-4GB arena: the body keeps its slot addresses in
    // 32-bit registers (s2/s4).
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(224, 0x10);
    std::uint32_t* const sp = reinterpret_cast<std::uint32_t*>(s_sp);

    // Load base particle sheet pointers (0x401AB020-0x401AB038)
    // These are relocated addresses, using direct pointer access
    a2 = X::rd32(X::resolveImport("SParticleSheetData_S_GLOW"));   // 0x401AB02C-0x401AB030
    a3 = X::rd32(X::resolveImport("SParticleSheetData_S_AURA"));   // 0x401AB030
    v0 = X::rd32(X::resolveImport("SParticleSheetData_S_FLARE"));  // 0x401AB038

    // Store the three base pointers (0x401AB058-0x401AB064)
    sp[48 / 4] = a2;  // 0x401AB058
    sp[52 / 4] = a3;  // 0x401AB05C
    sp[56 / 4] = v0;  // 0x401AB064

    // Conditional loads for 8 LINE variants (0x401AB060-0x401AB160)
    // Pattern repeats 8 times: if useBoss, load from LINE_BOSS, else from LINE

    // Slot 0 (0x401AB060-0x401AB084)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB068-0x401AB070
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB078-0x401AB07C
    }
    sp[60 / 4] = v0;  // 0x401AB084

    // Slot 1 (0x401AB080-0x401AB0A4)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB088-0x401AB090
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB098-0x401AB09C
    }
    sp[64 / 4] = v0;  // 0x401AB0A4

    // Slot 2 (0x401AB0A0-0x401AB0C4)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB0A8-0x401AB0B0
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB0B8-0x401AB0BC
    }
    sp[68 / 4] = v0;  // 0x401AB0C4

    // Slot 3 (0x401AB0C0-0x401AB0E4)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB0C8-0x401AB0D0
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB0D8-0x401AB0DC
    }
    sp[72 / 4] = v0;  // 0x401AB0E4

    // Slot 4 (0x401AB0E0-0x401AB104)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB0E8-0x401AB0F0
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB0F8-0x401AB0FC
    }
    sp[76 / 4] = v0;  // 0x401AB104

    // Slot 5 (0x401AB100-0x401AB124)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB108-0x401AB110
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB118-0x401AB11C
    }
    sp[80 / 4] = v0;  // 0x401AB124

    // Slot 6 (0x401AB120-0x401AB144)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB128-0x401AB130
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB138-0x401AB13C
    }
    sp[84 / 4] = v0;  // 0x401AB144

    // Slot 7 (0x401AB140-0x401AB160)
    if (useBoss) {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE_BOSS"));  // 0x401AB148-0x401AB150
    } else {
        v0 = X::rd32(X::resolveImport("SParticleSheetData_S_LINE"));  // 0x401AB158-0x401AB15C
    }
    sp[88 / 4] = v0;  // 0x401AB160

    // Set up s4 pointing to sp+96 (buffer area) (0x401AB164-0x401AB168)
    zeroBlock = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&sp[96 / 4]));

    // Copy the 10 uint32 values using unaligned loads/stores
    // The ldl/ldr and sdl/sdr pairs (0x401AB170-0x401AB1C4) do unaligned 64-bit copies
    // Copying sp[48..88] to sp[0..40]
    std::memcpy(&sp[0], &sp[48 / 4], 44);  // Copy 11*4 = 44 bytes

    // Zero out 64-byte buffer at s4 (sp+96) (0x401AB1C8-0x401AB1CC)
    std::memset(reinterpret_cast<void*>(static_cast<std::uintptr_t>(zeroBlock)), 0, 64);

    // Initialize constants (0x401AB1D0-0x401AB1F8)
    float f0 = 1.0f;                                       // 0x401AB1D0-0x401AB1D4
    sp[124 / 4] = *reinterpret_cast<std::uint32_t*>(&f0);  // 0x401AB1E0
    sp[108 / 4] = *reinterpret_cast<std::uint32_t*>(&f0);  // 0x401AB1E8

    // s3 points to global counter array at 0x4020A580 (0x401AB1D8-0x401AB1E4)
    refCounts = static_cast<int>(cell::gamecore::swordFxRefCount);

    // s0 points to global emitter array at 0x4020A528 (0x401AB1D8-0x401AB1EC)
    handleCursor = static_cast<int>(cell::gamecore::swordFxSpriteHandles);

    // s2 = sp (points to the copied array at sp[0]) (0x401AB1F4)
    sheetCursor = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&sp[0]));

    // Loop 10 times (0x401AB1F8-0x401AB250)
    slotsLeft = 10;  // 0x401AB1F8

    // Loop structure: for each iteration, either skip (if v0!=0) or initialize (if v0==0)
    // Either path decrements s1 by 1, then checks s1 >= 0 to continue
    for (;;) {  // 0x401AB200-0x401AB250
        std::uint32_t* emitterSlot = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(handleCursor));
        v0 = *emitterSlot;  // 0x401AB200: lw v0,0(s0)

        if (v0 != 0) {
            slotsLeft = slotsLeft - 1;  // 0x401AB208: delay slot of bnel (executed when branch taken)
        } else {
            // If emitter is not initialized, initialize it
            // Load sheet ID from local array (0x401AB210: lw a0,0(s2))
            std::uint32_t* localArray = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sheetCursor));
            std::uint32_t sheetId = *localArray;

            // Get particle effect ID from sheet (0x401AB20C: jal 0x400B9320)
            std::uint64_t effectId = ::manager::get_particle_effect_id_from_sheet(sheetId);

            std::int32_t handle =
                ::boot_particle_emitter(static_cast<std::int32_t>(effectId), static_cast<std::int32_t>(zeroBlock),
                                        static_cast<std::int32_t>(::kernel::name_registry::handleOf(
                                            ::kernel::name_registry::fn::gamecore::releaseSharedResources)),
                                        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(emitterSlot)));

            // Increment global counter (0x401AB228-0x401AB23C)
            std::uint32_t* counter = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(refCounts));
            v1 = *counter;  // 0x401AB228: lw v1,0(s3)
            v1 = v1 + 1;    // 0x401AB234: addiu v1,v1,1
            *counter = v1;  // 0x401AB23C: sw v1,0(s3)

            // 0x401AB230 `sw v0,0(s0)` -- v0 here is boot_particle_emitter's RETURN, not the
            // effect id (which last lived in v0 back at 0x401AB218, before the second jal).  This
            // line read `*emitterSlot = effectId;` while the return was thrown away.
            *emitterSlot = static_cast<std::uint32_t>(handle);

            // 0x401AB238 `jal 0x400b9370` with a0 set at 0x401AB22C `daddu a0,v0,zero` -- again the
            // emitter HANDLE, not the effect id.
            std::int32_t emitterId = ::manager::get_particle_emitter_from_emitter_id(handle);

            // Store result at emitterSlot+4 (0x401AB240: sw v0,4(s0))
            emitterSlot[1] = static_cast<std::uint32_t>(emitterId);

            slotsLeft = slotsLeft - 1;  // 0x401AB244: addiu s1,s1,-1
        }

        // Increment pointers (0x401AB248-0x401AB250)
        sheetCursor = sheetCursor + 4;  // 0x401AB248: addiu s2,s2,4

        handleCursor = handleCursor + 8;  // 0x401AB250: addiu s0,s0,8 (delay slot, always executes)

        if (static_cast<std::int32_t>(slotsLeft) < 0)
            break;  // bgez: a SIGNED test; s1 is a uint32_t lane
    }

    // Function returns (0x401AB254-0x401AB274: restore registers and jr ra)
}

}  // namespace gamecore
