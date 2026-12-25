// Exact port of getCollisionDebugGraphMode (PREVIEW MANAGER 0x402a34c8)
// UPGRADED: mods -- getCollisionDebugGraphMode is hookable
inline void* getCollisionDebugGraphMode() {
    AOM_MOD_HOOK(getCollisionDebugGraphMode);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::manager::collisionDebugGraphMode));
}

// Exact port of SetColDebug (PREVIEW MANAGER 0x402A3A50)
// UPGRADED: mods -- SetColDebug is hookable
inline void SetColDebug(int32_t value) {
    AOM_MOD_HOOK(SetColDebug, value);
    colDebug() = value;
}
