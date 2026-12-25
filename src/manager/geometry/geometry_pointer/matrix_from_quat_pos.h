// Exact port of GetMatrixFromQuatPos (PREVIEW MANAGER 0x402af648):
// UPGRADED: mods -- GetMatrixFromQuatPos is hookable
inline void GetMatrixFromQuatPos(float* outMatrix, const float* quatPos) {
    AOM_MOD_HOOK(GetMatrixFromQuatPos, outMatrix, quatPos);
    using namespace vu0;
    const float* srcQuat = quatPos;     // a1 + 0x00
    const float* srcPos = quatPos + 4;  // a1 + 0x10 (addiu v0,a1,16)
    float* dst = outMatrix;

    const vec4f vf0 = {0.0f, 0.0f, 0.0f, 1.0f};  // VU0 const reg
    vec4f vf12 = vf0;                            // vaddbc.xyz.w vf12,vf0,vf0
    vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};
    vec4f vf11 = {srcQuat[0], srcQuat[1], srcQuat[2], srcQuat[3]};  // lqc2 vf11,0(a1)
    vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;                       // vmr32.w vfN,vf0 -> .w = vf0.x = 0
    vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};
    vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};
    vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};

    // vopmula.xyz ACC,vf11,vf12 ; vmadd.xyz vf11,vf0,vf0 ; vmadd.xyz vf10,vf11,vf12
    vec4f acc = vopmula(vf11, vf12);
    {
        vec4f t = vmadd(acc, vf0, vf0);
        vf11 = {t.x, t.y, t.z, vf11.w};
    }
    vec4f vf10;
    {
        vec4f t = vmadd(acc, vf11, vf12);
        vf10 = {t.x, t.y, t.z, 0.0f};
    }

    // vmul.xyz vf13,vf11,vf10 ; vopmula.xyz ACC,vf11,vf10
    vec4f vf13;
    {
        vec4f t = vmul(vf11, vf10);
        vf13 = {t.x, t.y, t.z, 0.0f};
    }
    acc = vopmula(vf11, vf10);
    {
        vec4f t = vmaddbc_w(acc, vf10, vf11);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }
    {
        vec4f t = vmsubbc_w(acc, vf10, vf11);
        vf16 = {t.x, t.y, t.z, vf16.w};
    }

    // vopmula.xyz ACC,vf13,vf12 ; vmadd.xyz vf17,vf13,vf12
    acc = vopmula(vf13, vf12);
    vec4f vf17;
    {
        vec4f t = vmadd(acc, vf13, vf12);
        vf17 = {t.x, t.y, t.z, 0.0f};
    }
    acc = vopmula(vf15, vf12);
    {
        vec4f t = vmadd(acc, vf0, vf0);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }
    {
        vec4f t = vsub(vf12, vf17);
        vf14 = {t.x, t.y, t.z, vf14.w};
    }

    // field-permute block (build the 3 matrix rows):
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // sqc2 vf14,0(a0) ; vf15,16(a0) ; vf16,32(a0)
    dst[0] = vf14.x;
    dst[1] = vf14.y;
    dst[2] = vf14.z;
    dst[3] = vf14.w;
    dst[4] = vf15.x;
    dst[5] = vf15.y;
    dst[6] = vf15.z;
    dst[7] = vf15.w;
    dst[8] = vf16.x;
    dst[9] = vf16.y;
    dst[10] = vf16.z;
    dst[11] = vf16.w;
    // lqc2 vf4,0(v0) ; vmove.w vf4,vf0 ; sqc2 vf4,48(a0)   (row3 = pos, w := 1)
    vec4f vf4 = {srcPos[0], srcPos[1], srcPos[2], srcPos[3]};
    vf4 = vmove_w(vf4, vf0);
    dst[12] = vf4.x;
    dst[13] = vf4.y;
    dst[14] = vf4.z;
    dst[15] = vf4.w;
}

// Exact port of SetGeometryPointerChainPos (PREVIEW MANAGER 0x402acbb8):
// UPGRADED: mods -- SetGeometryPointerChainPos is hookable
inline void SetGeometryPointerChainPos(::manager::GeometryPointer* geomPtr, float s, uint32_t objId, uint32_t nodeId) {
    AOM_MOD_HOOK(SetGeometryPointerChainPos, geomPtr, s, objId, nodeId);
    geomPtr->s = s;
    geomPtr->state = ::manager::kGeoPtrChainPos;
    geomPtr->object = static_cast<std::int32_t>(objId);
    geomPtr->parentNodeId = static_cast<std::int32_t>(nodeId);
}

// Exact port of GetDistanceSquare (PREVIEW MANAGER 0x402AFAA0)
// UPGRADED: mods -- GetDistanceSquare is hookable
inline float GetDistanceSquare(const float* a, const float* b) {
    AOM_MOD_HOOK(GetDistanceSquare, a, b);
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    float dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}
