#pragma once
// Concept fragment of collision.h (reorg): envelope geometry/pointer accessors.
int meshGetWorkSize(int meshCount, int maxVerts);

// Exact port of CheckClothChainExist (PREVIEW MANAGER 0x402B3498)
// UPGRADED: mods -- CheckClothChainExist is hookable
//   Whole function is `jr ra` + `lb v0,6(a0)` in the delay slot -- a SIGNED byte load.
inline int8_t CheckClothChainExist(const uint8_t* obj) {
    AOM_MOD_HOOK(CheckClothChainExist, obj);
    return static_cast<int8_t>(obj[6]);
}

// Exact port of IsClusterCollision (PREVIEW MANAGER 0x402A2C80):
// UPGRADED: mods -- IsClusterCollision is hookable
//   image 0x400f2c80, 4 instructions, leaf, empty callee set --
//   lw v0,4(a0) / slti v0,v0,2 / jr ra / xori v0,v0,1  =>  return *(int*)(param+4) > 1;
inline bool IsClusterCollision(const int32_t* obj) {
    AOM_MOD_HOOK(IsClusterCollision, obj);
    return obj[1] > 1;
}

// Exact port of IsEnvelopeFogType (PREVIEW MANAGER 0x4026B620)
// UPGRADED: mods -- IsEnvelopeFogType is hookable
//   Binary takes the OBJECT and loads +0x40 (`lw v0,64(a0)`); this host body takes that field.
inline bool IsEnvelopeFogType(uint32_t flags_40) {
    AOM_MOD_HOOK(IsEnvelopeFogType, flags_40);
    return (flags_40 & kFogColEnvelope) != 0;
}

// Exact port of IsEnvelopeGameLightType (PREVIEW MANAGER 0x40274BE0)
// UPGRADED: mods -- IsEnvelopeGameLightType is hookable
//   Binary takes the OBJECT and loads +0x2C (`lw v0,44(a0)`); this host body takes that field.
inline bool IsEnvelopeGameLightType(uint32_t flags_2c) {
    AOM_MOD_HOOK(IsEnvelopeGameLightType, flags_2c);
    return (flags_2c & kGameLightEnvelope) != 0;
}

// Exact port of CreateSubLinkObj (PREVIEW MANAGER 0x4028FBB8):
// UPGRADED: mods -- CreateSubLinkObj is hookable
inline int64_t CreateSubLinkObj(int64_t parent, int32_t deleteFunc, int32_t setupFunc, int32_t geoSize) {
    AOM_MOD_HOOK(CreateSubLinkObj, parent, deleteFunc, setupFunc, geoSize);
    extern void InitTwoWayLink(uint8_t*, uint8_t*);

    // ::kernel::-qualified: the reloc targets kernel::_isysCreateObj, not the gamecore extern "C" homonym.
    int64_t obj =
        ::kernel::_isysCreateObj(static_cast<int32_t>(parent), ::kernel::kSubLinkObj, 48, geoSize + 32, 0, 16);
    if (obj == 0)
        return 0;

    ::kernel::isysSetObjImmediateDeleteFunc(
        static_cast<int32_t>(obj), reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                       ::kernel::name_registry::fn::manager::subLinkObjDelete))));

    uint8_t* objPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj));
    uint8_t* linkNode =
        (reinterpret_cast<const ::kernel::IsysObj*>(objPtr)->type == ::kernel::kSubLinkObj) ? (objPtr + 0x1C) : nullptr;

    // Step 4: init two-way list node (InitTwoWayLink writes 3 fields).
    InitTwoWayLink(linkNode, objPtr);

    // Step 5: allocate payload via the arena handle at *obj, store at +0x10.
    int32_t arena = *reinterpret_cast<int32_t*>(objPtr);
    void* payload = ::kernel::iosMallocAlign(arena, geoSize, 16);
    reinterpret_cast<::manager::SubLinkClass*>(linkNode)->deleteFuncInfo =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(payload));

    // Step 6: store deleteFunc at +0x0C (delay slot of beq — always executes).
    reinterpret_cast<::manager::SubLinkClass*>(linkNode)->deleteFunc = static_cast<uint32_t>(deleteFunc);

    // Step 7: optional setup call (only if setupFunc != 0).
    if (setupFunc != 0) {
        std::memcpy(payload,
                    reinterpret_cast<const void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(setupFunc))),
                    static_cast<std::size_t>(geoSize));
    }

    return obj;
}
