inline void* CreateGeoDispObj(void* partition, int32_t extraDataSize, uint32_t* dispDef);

// Exact port of initParticleObject (PREVIEW MANAGER 0x4027ED70)
// UPGRADED: mods -- initParticleObject is hookable
inline int32_t initParticleObject(int32_t allocator, int32_t priority) {
    AOM_MOD_HOOK(initParticleObject, allocator, priority);
    uint32_t tmpl[6];
    std::memcpy(tmpl, ::kernel::ps2mem::ps2ptr<uint8_t>(cell::manager::particleObjectTemplate), 24);
    void* obj = CreateGeoDispObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(allocator)), priority, tmpl);
    if (obj == nullptr) {
        obj = CreateGeoDispObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::rootPtn)), priority,
                               tmpl);
    }
    // sw zero,264(v0) is unconditional in the binary — not a missing null check.
    ::kernel::ps2mem::ps2ptr<::manager::GeoDispObj>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)))
        ->geoDisp20.emitterList = 0;
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
}

inline int32_t SequenceKickParticle(int32_t particleId, int32_t geoPtr);

// Exact port of kickParticle (PREVIEW MANAGER 0x40288B30)
// UPGRADED: mods -- kickParticle is hookable
inline int32_t kickParticle(int32_t particleId, int32_t a1, int32_t a2, int32_t a3, uint32_t* geoState) {
    AOM_MOD_HOOK(kickParticle, particleId, a1, a2, a3, geoState);
    return SequenceKickParticle(particleId, static_cast<int32_t>(reinterpret_cast<uintptr_t>(geoState)));
}
