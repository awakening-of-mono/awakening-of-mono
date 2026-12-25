int32_t ptclCounterGet();  // canonical inline def in particle.h (3-way dup removed here)

// Neither callee is in scope where this header is pulled in.
inline void skipBlur(int value);  // ::manager:: 0x4020F9C8
inline void solarFlareReset();    // ::manager:: 0x402245F8

// Exact port of fsEffectReset (PREVIEW MANAGER 0x4020d2a0):
// UPGRADED: mods -- fsEffectReset is hookable

inline void fsEffectReset() {
    AOM_MOD_HOOK(fsEffectReset);
    skipBlur(1);
    solarFlareReset();  // 4005d2b4 `j`, a tail call
}

struct SParticleSheetData;
int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);

// Exact port of get_particle_camera_data (PREVIEW MANAGER 0x402B94A8)
// UPGRADED: mods -- get_particle_camera_data is hookable
// Returns the ADDRESS sect13+0x2640 = 0x4031D840 (LO16 0x402B94B0).
inline void* get_particle_camera_data() {
    AOM_MOD_HOOK(get_particle_camera_data);
    return globalXformMatrix();
}

// Exact port of set_disp_particle_collisin_debug_flag (PREVIEW MANAGER 0x402B9D08):
// UPGRADED: mods -- set_disp_particle_collisin_debug_flag is hookable
//   Sets particle collision debug display flag.
inline void set_disp_particle_collisin_debug_flag(int32_t value) {
    AOM_MOD_HOOK(set_disp_particle_collisin_debug_flag, value);
    dispParticleCollisionDebugFlag() = value;
}
