#pragma once


// Exact port of GetMeshClass (PREVIEW MANAGER 0x4021E3E8)
// UPGRADED: mods -- GetMeshClass is hookable
inline MeshWork* GetMeshClass(int32_t objPtr) {
    AOM_MOD_HOOK(GetMeshClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kMeshObject
               ? &::kernel::ps2mem::ps2ptr<MeshObject>(o)->mesh20
               : nullptr;
}

// Exact port of dynamic_cast_to_wind_emitter_box (PREVIEW MANAGER 0x402BFA58)
// UPGRADED: mods -- dynamic_cast_to_wind_emitter_box is hookable
// The discriminant is the 32-bit word at obj+0 (1 = box), and the result is obj itself.
// Retail 0x402BFA58 is a different function (CreateClothChildLayoutObj); this is the preview one.
inline int32_t dynamic_cast_to_wind_emitter_box(int32_t obj) {
    AOM_MOD_HOOK(dynamic_cast_to_wind_emitter_box, obj);
    if (obj == 0)
        return 0;         // 402bfa58 beq a0,zero
    const int32_t type =  // 402bfa60 lw a0,0(a0)
        *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(obj));
    return (type == 1) ? obj : 0;  // 402bfa64/68 addiu v1,zero,1 ; beq a0,v1 -> v0 = obj (else 0)
}

// Exact port of dynamic_cast_to_wind_emitter_judge_volume (PREVIEW MANAGER 0x402BFA80)
// UPGRADED: mods -- dynamic_cast_to_wind_emitter_judge_volume is hookable
//   As the box form, with the literal 2.
inline int32_t dynamic_cast_to_wind_emitter_judge_volume(int32_t obj) {
    AOM_MOD_HOOK(dynamic_cast_to_wind_emitter_judge_volume, obj);
    if (obj == 0)
        return 0;         // 402bfa80 beq a0,zero
    const int32_t type =  // 402bfa88 lw a0,0(a0)
        *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(obj));
    return (type == 2) ? obj : 0;  // 402bfa8c/90 addiu v1,zero,2 ; beq a0,v1 -> v0 = obj (else 0)
}

// Exact port of dynamic_cast_to_wind_emitter_sphere (PREVIEW MANAGER 0x402BFA38)
// UPGRADED: mods -- dynamic_cast_to_wind_emitter_sphere is hookable
//   The sphere type is 0, so the binary compares the word at obj+0 against $zero.
inline int32_t dynamic_cast_to_wind_emitter_sphere(int32_t obj) {
    AOM_MOD_HOOK(dynamic_cast_to_wind_emitter_sphere, obj);
    if (obj == 0)
        return 0;         // 402bfa38 beq a0,zero
    const int32_t type =  // 402bfa40 lw v1,0(a0)
        *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(obj));
    return (type == 0) ? obj : 0;  // 402bfa44 beq v1,zero -> v0 = obj (else 402bfa4c v0 = 0)
}
