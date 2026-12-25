#include "../character/character_class_struct.h"
// Exact port of charrootdyn_getRegularColFinderPosition (RETAIL MANAGER 0x40263680)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DF08 -- character class offsets
// UPGRADED: mods -- charrootdyn_getRegularColFinderPosition is hookable
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* objRaw, const float* quat, const float* pos) {
    AOM_MOD_HOOK(charrootdyn_getRegularColFinderPosition, output, objRaw, quat, pos);
    ::manager::CharacterClass* const obj = reinterpret_cast<::manager::CharacterClass*>(objRaw);
    using namespace vu0;

    vec4f vf12{};
    vf12.x = 1.0f;
    vf12.y = 1.0f;
    vf12.z = 1.0f;
    vec4f vf11 = load(quat);  // 400adf14 lqc2 vf11,0(a2)

    // 400adf18/1c/20 4a2e033d / 4a2f033d / 4a30033d vmr32.w vfNN,vf0 — dest .w ONLY, so this sets
    // vfNN.w = vf0.x = 0.0f.  The old `vmr32(VF00)` wrote all four lanes ({0,0,1,0}).
    vec4f vf14{};
    vec4f vf15{};
    vec4f vf16{};
    vec4f vf17{};

    vec4f ACC = vopmula(vf11, vf12);  // 400adf24 vopmula.xyz ACC,vf11,vf12
    {
        vec4f t = vmadd(ACC, VF00, VF00);
        vf11.x = t.x;
        vf11.y = t.y;
        vf11.z = t.z;
    }
    vec4f vf10{};
    {
        vec4f t = vmadd(ACC, vf11, vf12);
        vf10.x = t.x;
        vf10.y = t.y;
        vf10.z = t.z;
    }
    vec4f vf13{};
    {
        vec4f t = vmul(vf11, vf10);
        vf13.x = t.x;
        vf13.y = t.y;
        vf13.z = t.z;
    }

    ACC = vopmula(vf11, vf10);  // 400adf34 vopmula.xyz ACC,vf11,vf10
    {
        vec4f t = vmaddbc_w(ACC, vf10, vf11);
        vf15.x = t.x;
        vf15.y = t.y;
        vf15.z = t.z;
    }
    {
        vec4f t = vmsubbc_w(ACC, vf10, vf11);
        vf16.x = t.x;
        vf16.y = t.y;
        vf16.z = t.z;
    }

    ACC = vopmula(vf13, vf12);  // 400adf40 vopmula.xyz ACC,vf13,vf12
    {
        vec4f t = vmadd(ACC, vf13, vf12);
        vf17.x = t.x;
        vf17.y = t.y;
        vf17.z = t.z;
    }

    ACC = vopmula(vf15, vf12);  // 400adf48 vopmula.xyz ACC,vf15,vf12
    {
        vec4f t = vmadd(ACC, VF00, VF00);
        vf15.x = t.x;
        vf15.y = t.y;
        vf15.z = t.z;
    }

    {
        vec4f t = vsub(vf12, vf17);
        vf14.x = t.x;
        vf14.y = t.y;
        vf14.z = t.z;
    }

    vf17.y = vf14.y;
    vf17.z = vf14.z;
    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17.y;
    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17.z;

    // Store matrix to stack
    float stack[16];
    store(stack + 0, vf14);
    store(stack + 4, vf15);
    store(stack + 8, vf16);
    // Position row with w=1 — 400adf7c lqc2 vf4,0(a3) + 400adf80 4a24033c vmove.w vf4,vf0
    vec4f vf4 = load(pos);
    vf4.w = VF00.w;
    store(stack + 12, vf4);  // 400adf84 sqc2 vf4,48(v0)

    vec4f vf8 = load(obj->regularColFinderPos);

    // Matrix × vector multiply
    vec4f row0 = load(stack + 0);
    vec4f row1 = load(stack + 4);
    vec4f row2 = load(stack + 8);
    vec4f row3 = load(stack + 12);

    ACC = vmulabc_x(row0, vf8);        // vmulabc.x ACC, vf14, vf8
    ACC = vmaddabc_y(ACC, row1, vf8);  // vmaddabc.y ACC, vf15, vf8
    ACC = vmaddabc_z(ACC, row2, vf8);  // vmaddabc.z ACC, vf16, vf8
    vf10 = vmaddbc_w(ACC, row3, vf8);  // vmaddbc.w vf10, vf17, vf8

    store(output, vf10);
}

// Exact port of GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion (PREVIEW MANAGER 0x402acac0):
// UPGRADED: mods -- GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion is hookable
inline void GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion(uint8_t* output,
                                                                    const ::manager::GeometryPointer* input) {
    AOM_MOD_HOOK(GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion, output, input);
    using namespace vu0;

    uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);

    // Stack frame: 64 bytes
    alignas(16) float yDir[4];
    alignas(16) float zDir[4];

    uint32_t dispatchValue;
    std::memcpy(&dispatchValue, &input->state, sizeof(uint32_t));

    // 400fcad4-f4: sltiu v0,v1,9 / jr through the 9-entry table (see banner) — a 2-way selector.
    //   400fcafc `daddu a0,a1,zero` for 2..5; 400fcb00 `daddu a0,zero,zero` otherwise.
    const uint8_t* collGp =
        (dispatchValue >= 2 && dispatchValue <= 5) ? reinterpret_cast<const uint8_t*>(input) : nullptr;

    const uint8_t* plane = (collGp == nullptr) ? reinterpret_cast<const uint8_t*>(::YUnitVector)
                                               : GetCollisionDBPlane(const_cast<uint8_t*>(collGp));

    // 400fcb1c/20/24: jal GetPlaneTopDir(a0 = sp, a1 = s0)
    GetPlaneTopDir(yDir, reinterpret_cast<const float*>(plane));

    // 400fcb28-34: at = 0xbf800000 (-1.0f); mfc1 v0,f0; qmtc2 v0,vf6 — only vf6.x is defined.
    const uint32_t neg1Bits = 0xbf800000;
    float neg1;
    std::memcpy(&neg1, &neg1Bits, sizeof(float));

    vec4f vf5 = load(plane);
    vec4f vf6 = qmtc2(neg1);
    vf5 = vmulbc_xyz_x(vf5, vf6);

    store(zDir, vf5);

    // 400fcb48/4c/50: jal GetQuaternionByAxisDirZY(a0 = s1 = out, a1 = sp+0x10, a2 = sp)
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(output), zDir, yDir);
}
