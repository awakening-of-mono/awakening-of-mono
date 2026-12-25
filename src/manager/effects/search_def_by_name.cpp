#include "../geometry/geometry_pointer_struct.h"
#include <cstdint>
#include <cstring>  // std::strcmp / std::memcpy for the primitives below

#include "../../kernel/memory/ps2_memory.h"  // ps2lowp: PS2 low RAM is a real mapped region there, not page zero
#include "../../kernel/isys/sheet_header_struct.h"
#include "../particle/particle_effect_struct.h"
#include "../camera/s_camera_lws_animation_param_struct.h"
#include "wind_emitter_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "animation_effect_def_struct.h"

// DldSysUndefSymbol — the null-container sentinel value word.  One storage: ::manager::DldSysUndefSymbol
// (link_globals.cpp).
namespace manager {
extern int32_t DldSysUndefSymbol;
int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h
}

// Exact port of SearchLayoutObjDefByName (PREVIEW MANAGER 0x4027e4c0)
// UPGRADED: mods -- SearchLayoutObjDefByName is hookable
extern "C" int64_t SearchLayoutObjDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(SearchLayoutObjDefByName, param1, param2);
    uint32_t* p1 = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(param1));
    const int32_t sentinel = ::manager::DldSysUndefSymbol;
    uint32_t backOfs = *p1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int defSheet = (backOfs != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) - backOfs) : 0;
    int entryCount;
    if (defSheet == 0 || defSheet == sentinel)
        entryCount = 0;
    else
        entryCount =
            static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(defSheet))->count);
    backOfs = *p1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int defSheetAgain =
        (backOfs != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) - backOfs) : 0;
    uint32_t entry =
        (defSheetAgain == 0 || defSheetAgain == sentinel)
            ? 0u
            : ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(defSheetAgain))->dataAdrs;
    int remaining = entryCount - 1;
    if (entryCount != 0)
        do {
            if (::manager::strcmp(::kernel::ps2mem::ps2ptr<const char>(
                                      ::kernel::ps2mem::ps2ptr<::manager::LayoutObjDef>(entry)->name),
                                  ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2))) == 0)
                return static_cast<int64_t>(entry);
            --remaining;
            entry += sizeof(::manager::LayoutObjDef);
        } while (remaining != -1);
    return 0;
}

// Skip anim_binding_table.h's bottom `#include ../animation/animation.h` (see header note above):
// this TU only needs the wind/binding bodies, and animation.h is not standalone-compilable.
#define AOM_GWED_SKIP_TAIL 1
#include "anim_binding_table.h"

// Force COMDAT emission of the inline buildAnimBindingTable body in THIS TU.
namespace manager {
extern void buildAnimBindingTable(int32_t*, uint32_t*);
}
void* aom_force_emit_buildAnimBindingTable =
    reinterpret_cast<void*>(static_cast<void (*)(int32_t*, uint32_t*)>(&::manager::buildAnimBindingTable));

// Exact port of is_eternal_wind (RETAIL MANAGER 0x402CD670)
// UPGRADED: mods -- is_eternal_wind is hookable
extern "C" int64_t is_eternal_wind(uint32_t* param) {
    AOM_MOD_HOOK(is_eternal_wind, param);
    const float duration =
        ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param)))
            ->duration;
    return (duration < 0.0f) ? 1 : 0;
}

// Exact port of SearchScriptLayoutObjDefByName (PREVIEW MANAGER 0x4027e5c0)
// UPGRADED: mods -- SearchScriptLayoutObjDefByName is hookable
extern "C" uint32_t SearchScriptLayoutObjDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(SearchScriptLayoutObjDefByName, param1, param2);
    uint32_t* p1 = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(param1));
    const int32_t sentinel = ::manager::DldSysUndefSymbol;
    uint32_t backOfs = *p1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int defSheet = (backOfs != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) - backOfs) : 0;
    int entryCount;
    if (defSheet == 0 || defSheet == sentinel)
        entryCount = 0;
    else
        entryCount =
            static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(defSheet))->count);
    backOfs = *p1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int defSheetAgain =
        (backOfs != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) - backOfs) : 0;
    uint32_t entry =
        (defSheetAgain == 0 || defSheetAgain == sentinel)
            ? 0u
            : ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(defSheetAgain))->dataAdrs;
    int remaining = entryCount - 1;
    if (entryCount != 0)
        do {
            if (::manager::strcmp(::kernel::ps2mem::ps2ptr<const char>(
                                      ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObjDef>(entry)->name),
                                  ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2))) == 0)
                return entry;
            --remaining;
            entry += sizeof(::manager::ScriptLayoutObjDef);
        } while (remaining != -1);
    return 0;
}

// Exact port of GetAttributeRelationEffectDefByName (PREVIEW MANAGER 0x402DFAB8)
// UPGRADED: mods -- GetAttributeRelationEffectDefByName is hookable
// Every load goes through ps2ptr: an unresolved nested ref leaves s0 = 0 and the binary still
// reads *(s0+4) for the strcmp (0x4012FBE0 -> 0x4012FBE4 `lw a0,4(s0)`).
extern "C" uint32_t* GetAttributeRelationEffectDefByName(uint32_t* out, int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(GetAttributeRelationEffectDefByName, out, param1, param2);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(::manager::DldSysUndefSymbol);
    const uint32_t ref = static_cast<uint32_t>(param1);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;  // 0x4012FAE8..B08
    int32_t count = (base == 0 || base == sentinel)
                        ? 0
                        : static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);  // 0x4012FB24 lw a0,12(a0)
    if (count == 0)
        return nullptr;                                                 // 0x4012FB30
    base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;  // 0x4012FB38..B50
    uint32_t rel = (base == 0 || base == sentinel) ? 0u : ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;  // s1
    do {
        const uint32_t packedAt =
            rel + static_cast<uint32_t>(offsetof(::manager::AttributeRelationEffectDef, effectDefRef));
        const ::kernel::ps2mem::BackRef<void> packed =
            ps2ptr<::manager::AttributeRelationEffectDef>(rel)->effectDefRef;  // 0x4012FBA0 lw a2,0(v1)
        const uint32_t cls = packed.back() != 0 ? *ps2ptr<uint32_t>(packedAt - packed.back()) : 0u;
        uint32_t def = 0;  // s0
        if (cls != 0 && cls != sentinel)
            def = ps2ptr<::kernel::SheetHeader>(cls)->dataAdrs +
                  packed.index() * ps2ptr<::kernel::SheetHeader>(cls)->type->recordSize;
        if (::manager::strcmp(  // 0x4012FBE8 jal strcmp
                ::kernel::ps2mem::ps2ptr<const char>(
                    static_cast<std::uint32_t>(ps2ptr<::manager::AnimationEffectDef>(def)->name)),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2))) == 0) {
            *out = ps2ptr<::manager::AttributeRelationEffectDef>(rel)->nodeName;  // 0x4012FB70 / 0x4012FB7C
            return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(def));
        }
        rel += sizeof(::manager::AttributeRelationEffectDef);
    } while (--count != 0);  // 0x4012FBF4 / 0x4012FBF8
    return nullptr;
}

// Exact port of SearchLwsOrientObjDefByName (PREVIEW MANAGER 0x4027E6C0)
// UPGRADED: mods -- SearchLwsOrientObjDefByName is hookable
extern "C" uint32_t SearchLwsOrientObjDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(SearchLwsOrientObjDefByName, param1, param2);
    uint32_t* objHandle = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(param1));
    const char* name = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2));
    uint32_t offset = objHandle[0] & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t count = 0;
    uint32_t arrayPtr = 0;
    if (offset != 0) {
        const int32_t inner = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) - offset);  // 400ce6f8
        if (inner != 0 && inner != ::manager::DldSysUndefSymbol) {  // 400ce704 / 400ce710
            const ::kernel::SheetHeader* hdr =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(inner));
            count = static_cast<int32_t>(hdr->count);  // 400ce71c lw a1,12(a1)
            arrayPtr = hdr->dataAdrs;                  // 400ce75c lw v0,16(a0)
        }
    }
    if (count > 0 && arrayPtr != 0) {
        for (int32_t i = 0; i < count; i++) {
            const char* entryName = ::kernel::ps2mem::ps2ptr<const char>(*::kernel::ps2mem::ps2ptr<uint32_t>(arrayPtr));
            if (::manager::strcmp(entryName, name) == 0)
                return arrayPtr;
            arrayPtr += 24;  // 24-byte stride
        }
    }
    return 0;
}

// Exact port of get_particle_effect_id_by_name (PREVIEW MANAGER 0x402b91f8)
// UPGRADED: mods -- get_particle_effect_id_by_name is hookable
extern "C" uint32_t* get_particle_effect_id_by_name(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(get_particle_effect_id_by_name, param1, param2);
    const uint32_t resource = static_cast<uint32_t>(param1);
    const char* name = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2));
    if (resource == 0)
        return nullptr;  // 0x40109220 beq s1,zero

    // 0x40109228..0x40109268: resolved ONCE, and only to seed the two cursors.
    uint32_t backRef0 = *::kernel::ps2mem::ps2ptr<uint32_t>(resource) & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t container0 = backRef0 ? *::kernel::ps2mem::ps2ptr<int32_t>(resource - backRef0) : 0;
    int32_t arrayBase = 0;
    if (container0 != 0 && container0 != ::manager::DldSysUndefSymbol)
        arrayBase = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container0))->dataAdrs);

    int32_t nameCursor = arrayBase + 0x24;  // s0, 0x40109284
    int32_t entryCursor = arrayBase;        // s2, 0x40109270
    int32_t i = 0;                          // s3

    for (;;) {
        // 0x401092A0..0x401092E8 -- the loop CONDITION, entered first via the `b` at 0x40109280.
        // It re-reads *resource, re-resolves the container through its back-ref and re-loads
        // count on EVERY iteration; none of that is hoisted in the binary.
        uint32_t backRef =
            *::kernel::ps2mem::ps2ptr<uint32_t>(resource) & ::kernel::ps2mem::kBackRefOffsetMask;  // 0x401092a0/a8
        int32_t container = backRef ? *::kernel::ps2mem::ps2ptr<int32_t>(resource - backRef) : 0;
        int32_t count = 0;                                                // 0x401092c0 / 0x401092e0
        if (container != 0 && container != ::manager::DldSysUndefSymbol)  // 0x401092c4 / 0x401092cc
            count =
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container))
                                         ->count);  // 0x401092d8
        if (i >= count)
            return nullptr;  // 0x401092e4/e8, 0x401092f0
        ++i;                 // 0x401092ec, delay slot

        // 0x40109288 `lw a0,0(s0)` -- a 4-BYTE load of a PS2 pointer field.
        const char* effectName = ::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(nameCursor))));
        nameCursor += 0x54;                            // 0x4010928c
        if (::manager::strcmp(effectName, name) == 0)  // 0x40109290 jal strcmp
            return reinterpret_cast<uint32_t*>(
                static_cast<uintptr_t>(static_cast<uint32_t>(entryCursor)));  // 0x4010929c
        entryCursor += 0x54;                                                  // 0x401092a4
    }
}

// Exact port of is_loop_particle (PREVIEW MANAGER 0x402B9000)
// UPGRADED: mods -- is_loop_particle is hookable
// The three callees are leaves (0x402BA040 returns a0; 0x402B9388 lw 0x48(a0); 0x402B9398
// lw 0xd4(a0)) whose bodies live only in main.cpp's TU; their loads are spelled here.
extern "C" int32_t is_loop_particle(uint32_t* sheet) {
    AOM_MOD_HOOK(is_loop_particle, sheet);
    if (sheet == nullptr)
        return 0;
    const uint32_t lod = ::kernel::ps2mem::ps2ptr<const ::manager::SParticleSheetData>(
                             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sheet)))
                             ->mainLod.addr;
    const uint32_t top = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(lod)->effects.addr;
    return (::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(top)->unlimited == 1) ? 1 : 0;
}

// Exact port of GetDamageDefByName (PREVIEW MANAGER 0x402DF9B8)
// UPGRADED: mods -- GetDamageDefByName is hookable
extern "C" uint32_t* GetDamageDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(GetDamageDefByName, param1, param2);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(::manager::DldSysUndefSymbol);
    const uint32_t ref = static_cast<uint32_t>(param1);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const int32_t count =
        (base == 0 || base == sentinel)
            ? 0
            : static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);  // 0x4012FA14 lw a1,12(a1)
    base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t entry = (base == 0 || base == sentinel) ? 0u : ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;  // s0
    if (count == 0)
        return nullptr;        // 0x4012FA68
    int32_t left = count - 1;  // s1; the loop ends at -1
    do {
        if (::manager::strcmp(  // 0x4012FA7C jal strcmp
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(*ps2ptr<uint32_t>(entry))),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2))) == 0)
            return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));
        entry += 0x2c;
    } while (--left != -1);  // 0x4012FA8C bne s1,s2
    return nullptr;
}

// Exact port of is_loop_camera_lws_animation (RETAIL MANAGER 0x402E8E80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAC88 -- the loop mode is bits 0..2 of +0x10
// UPGRADED: mods -- is_loop_camera_lws_animation is hookable
extern "C" int64_t is_loop_camera_lws_animation(uint32_t* param) {
    AOM_MOD_HOOK(is_loop_camera_lws_animation, param);
    const uint32_t a0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));
    return (::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(a0)->flags & 7u) != 0 ? 1 : 0;
}

// Exact port of GetAnimationEffectDefByName (PREVIEW MANAGER 0x402DFC30): NMO name search, stride 8.
// UPGRADED: mods -- GetAnimationEffectDefByName is hookable
//   The packed reference resolves twice (count, then data base); each resolve yields 0 when the
//   container is 0 or the DldSysUndefSymbol sentinel (0x4012FC78 / 0x4012FCC0 `beql`).
extern "C" uint32_t* GetAnimationEffectDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(GetAnimationEffectDefByName, param1, param2);
    const uint32_t slot = static_cast<uint32_t>(param1);
    const char* name = ::kernel::ps2mem::ps2ptr<const char>(param2);
    const uint32_t raw = *::kernel::ps2mem::ps2ptr<uint32_t>(slot);
    const uint32_t back = raw & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t nmoBase = back != 0 ? *::kernel::ps2mem::ps2ptr<int32_t>(slot - back) : 0;
    const int32_t sentinel = ::manager::DldSysUndefSymbol;
    if (nmoBase == 0 || nmoBase == sentinel)
        return nullptr;
    int32_t count =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(nmoBase))->count);
    if (count == 0)
        return nullptr;
    uint32_t entry = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(nmoBase))->dataAdrs;
    do {
        const char* entryName =
            ::kernel::ps2mem::ps2ptr<const char>(::kernel::ps2mem::ps2ptr<::manager::AnimationEffectDef>(entry)->name);
        if (std::strcmp(entryName, name) == 0)
            return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));  // v0 = the PS2 entry address
        entry += sizeof(::manager::AnimationEffectDef);
    } while (--count != 0);
    return nullptr;
}

// Exact port of GetCollisionDetectEffectWaterOnlyDefByName (PREVIEW MANAGER 0x402DFD20): NMO name search, stride 8.
// UPGRADED: mods -- GetCollisionDetectEffectWaterOnlyDefByName is hookable
extern "C" uint32_t* GetCollisionDetectEffectWaterOnlyDefByName(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(GetCollisionDetectEffectWaterOnlyDefByName, param1, param2);
    const uint32_t* resourcePtr = ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(param1));
    const char* name = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(param2));
    uint32_t entry = *resourcePtr;
    uint32_t offset = entry & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t nmoBase =
        (offset != 0) ? *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(param1) - offset) : 0;
    if (nmoBase == 0 || nmoBase == ::manager::DldSysUndefSymbol)
        return nullptr;
    int32_t count =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(nmoBase))->count);
    int32_t dataBase =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(nmoBase))->dataAdrs);
    if (count == 0)
        return nullptr;
    for (int i = 0; i < count; i++) {
        const char* entryName = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimationEffectDef>(
                static_cast<uint32_t>(dataBase + i * static_cast<int32_t>(sizeof(::manager::AnimationEffectDef))))
                ->name));
        if (std::strcmp(entryName, name) == 0)
            return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
                static_cast<uint32_t>(dataBase + i * static_cast<int32_t>(sizeof(::manager::AnimationEffectDef)))));
    }
    return nullptr;
}

// Exact port of get_camera_region_resource_id_by_name (RETAIL MANAGER 0x402EABE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC5A8 -- the camera region record grew from 0x24 to 0x28 bytes
// UPGRADED: mods -- get_camera_region_resource_id_by_name is hookable
// A packed-ref name search; the count is re-resolved every pass.
extern "C" uint32_t* get_camera_region_resource_id_by_name(int32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(get_camera_region_resource_id_by_name, param1, param2);
    if (param1 == 0)
        return nullptr;
    uint32_t* refField = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(param1));
    uint32_t packedRef = *refField;
    int container = ((packedRef & ::kernel::ps2mem::kBackRefOffsetMask) != 0)
                        ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) -
                                                             (packedRef & ::kernel::ps2mem::kBackRefOffsetMask))
                        : 0;
    uint32_t entry = (container == 0 || container == ::manager::DldSysUndefSymbol)
                         ? 0u
                         : ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container))->dataAdrs;
    int entryIndex = 0;
    uint32_t nameCursor = entry;
    while (true) {
        int regionSheet = ((packedRef & ::kernel::ps2mem::kBackRefOffsetMask) != 0)
                              ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(param1) -
                                                                   (packedRef & ::kernel::ps2mem::kBackRefOffsetMask))
                              : 0;
        int entryCount;
        if (regionSheet == 0 || regionSheet == ::manager::DldSysUndefSymbol)
            entryCount = 0;
        else
            entryCount = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(regionSheet))->count);

        if (entryCount <= entryIndex)
            return nullptr;
        uint32_t entryName = *::kernel::ps2mem::ps2ptr<uint32_t>(nameCursor);
        nameCursor += 0x28;
        if (::manager::strcmp(::kernel::ps2mem::ps2ptr<const char>(entryName),
                              ::kernel::ps2mem::ps2ptr<const char>(param2)) == 0)
            break;
        packedRef = *refField;
        entry += 0x28;
        entryIndex++;
    }
    return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(entry));
}
