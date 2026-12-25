// Exact port of SetGeometryPointerGlobalState (PREVIEW MANAGER 0x402ac800):
// UPGRADED: mods -- SetGeometryPointerGlobalState is hookable
inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const uint32_t* quat,
                                          const uint32_t* pos) {
    AOM_MOD_HOOK(SetGeometryPointerGlobalState, geoPtr, quat, pos);
    geoPtr->state = ::manager::kGeoPtrGlobal;
    std::memcpy(geoPtr->quaternion, quat, 16);
    std::memcpy(geoPtr->position, pos, 16);
}
