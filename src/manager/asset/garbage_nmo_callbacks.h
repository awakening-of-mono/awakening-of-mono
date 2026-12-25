int32_t modelReInitialize(int32_t unusedPartition, int32_t modelData);

// Exact port of debugCreateAnimObjSegmentDisp (PREVIEW MANAGER 0x4027F058): FAITHFUL EMPTY — the binary
// UPGRADED: mods -- debugCreateAnimObjSegmentDisp is hookable
inline void debugCreateAnimObjSegmentDisp() {
    AOM_MOD_HOOK(debugCreateAnimObjSegmentDisp);
}

// Exact port of debugDeleteAnimObjSegmentDisp (PREVIEW MANAGER 0x4027F060): FAITHFUL EMPTY — the binary is
// UPGRADED: mods -- debugDeleteAnimObjSegmentDisp is hookable
inline void debugDeleteAnimObjSegmentDisp() {
    AOM_MOD_HOOK(debugDeleteAnimObjSegmentDisp);
}

// Exact port of debugCreateAnimObjSegmentDefDisp (PREVIEW MANAGER 0x4027F068): FAITHFUL EMPTY — the binary is
// UPGRADED: mods -- debugCreateAnimObjSegmentDefDisp is hookable
inline void debugCreateAnimObjSegmentDefDisp() {
    AOM_MOD_HOOK(debugCreateAnimObjSegmentDefDisp);
}

// Exact port of debugDeleteAnimObjSegmentDefDisp (PREVIEW MANAGER 0x4027F070): FAITHFUL EMPTY — the
// UPGRADED: mods -- debugDeleteAnimObjSegmentDefDisp is hookable
inline void debugDeleteAnimObjSegmentDefDisp() {
    AOM_MOD_HOOK(debugDeleteAnimObjSegmentDefDisp);
}

// Exact port of garbageNmoCallBack (PREVIEW MANAGER 0x4027F1E0)
// UPGRADED: mods -- garbageNmoCallBack is hookable
inline void garbageNmoCallBack(int32_t obj, int32_t newAddr) {
    AOM_MOD_HOOK(garbageNmoCallBack, obj, newAddr);
    ::kernel::isysMoveModuleObj(obj, newAddr);  // 4027f1ec
    ::kernel::isysResolveOneModuleObj(obj);     // 4027f1f4
    const ::kernel::IsysModuleObj* const mod =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj));
    modelReInitialize(static_cast<int32_t>(mod->header.partition),  // 4027f1fc
                      static_cast<int32_t>(mod->entry));            // 4027f200, j
}

inline void shadowModelReInit(ShadowModel* obj);  // model/shadow_model_init.h

// Exact port of garbageNsoCallBack (PREVIEW MANAGER 0x4027F280)
// UPGRADED: mods -- garbageNsoCallBack is hookable
// Callees by reloc NAME: 0x4027F28C isysMoveModuleObj, 0x4027F294 isysResolveOneModuleObj,
// 0x4027F2A8 shadowModelReInit (tail `j`).
inline void garbageNsoCallBack(int32_t obj, int32_t newAddr) {
    AOM_MOD_HOOK(garbageNsoCallBack, obj, newAddr);
    // 400cf28c: the delay slot writes s0, so a1 is the garbage caller's new block address.
    ::kernel::isysMoveModuleObj(obj, newAddr);  // 400cf28c
    ::kernel::isysResolveOneModuleObj(obj);     // 400cf294, a0 = s0 = obj
    const uint32_t handle =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj))->entry;  // 400cf29c lw a0,32(s0)
    ::manager::shadowModelReInit(::kernel::ps2mem::ps2ptr<::manager::ShadowModel>(handle));    // 400cf2a8 tail j
}
