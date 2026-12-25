int32_t GAMEUTIL_near_to_aim_yaw_dir(float* currentDir, int32_t p2, const float* targetDir, const float* aimDir,
                                     float yaw);

// NOTE: Renamed from GetBlendedMotionRoot - name collision with 0x40243078.
// Exact port of GetBlendedMotionRoot (PREVIEW MANAGER 0x40239770):
// UPGRADED: mods -- GetBlendedMotionRoot is hookable
//   VU0 lerp (xyz only, w preserved from "from"): out.xyz = lerp(from.xyz, to.xyz, t), out.w = from.w
//   Disassembly: mfc1->qmtc2(t)->lqc2(from,to)->vsubbc(1-t)->vmulabc(acc=from*t)->vmaddbc(xyz=acc+to*(1-t))->sqc2
inline void GetBlendedMotionRoot(float t, float* out, const float* from, const float* to) {
    AOM_MOD_HOOK(GetBlendedMotionRoot, t, out, from, to);
    using namespace ::vu0;
    const vec4f vf7 = qmtc2(t);
    const vec4f vf5 = load(from);
    store(out, vmove_xyz(vf5, vmaddbc_w(vmulabc_x(vf5, vf7), load(to), vsubbc_x(VF00, vf7))));
}
