// Exact port of CopyMultiMatrix (PREVIEW MANAGER 0x402ACDD0)
// UPGRADED: mods -- CopyMultiMatrix is hookable
inline void CopyMultiMatrix(char* dst, const char* src, int count) {
    AOM_MOD_HOOK(CopyMultiMatrix, dst, src, count);
    for (std::uint32_t n = static_cast<std::uint32_t>(count); n != 0; --n) {
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(dst), *reinterpret_cast<const ::kernel::Mat4*>(src));
        dst += 0x40;
        src += 0x40;
    }
}

// Exact port of GetArbitraryDirectionMatrix (RETAIL MANAGER 0x402BA5B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AD310 -- the basis quaternion is GetQuaternionByAxisDirZYExact
// UPGRADED: mods -- GetArbitraryDirectionMatrix is hookable
inline int GetArbitraryDirectionMatrix(float* outMat, const float* startPos, const float* endPos) {
    AOM_MOD_HOOK(GetArbitraryDirectionMatrix, outMat, startPos, endPos);
    using namespace vu0;
    alignas(16) float dir[4], up[4], quat[4];        // sp+0, sp+16, sp+32
    store(dir, vsub(load(endPos), load(startPos)));  // 402ba5d8 vsub.xyzw
    if (dir[0] == 0.0f && dir[0] == dir[1] && dir[1] == dir[2])
        return 0;  // 402ba5e8..604 c.eq.s chain

    vec4f d = load(dir);
    const vec4f sq = vmul(d, d);                                        // vmul.xyz vf7,vf5,vf5
    const float lenSq = VF00.w * sq.x + VF00.w * sq.y + VF00.w * sq.z;  // vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z
    const float q = vrsqrt(VF00.w, lenSq);                              // vrsqrt Q,vf0w,vf7w
    const vec4f dq = vmulq(d, q);                                       // vmulq.xyz: w keeps dir.w
    d = {dq.x, dq.y, dq.z, d.w};
    store(dir, d);

    ::kernel::iosGetArbitraryUpVectorElement(up, dir);       // 402ba638
    ::kernel::GetQuaternionByAxisDirZYExact(quat, dir, up);  // 402ba64c

    // vmr32.w vf14..16,vf0 zeroes the rows' w; every later op writes .xyz only.
    vec4f r0, r1, r2;
    quat_matrix_rows(load(quat), r0, r1, r2);  // 402ba654..6b0
    r0.w = r1.w = r2.w = 0.0f;
    store(outMat + 0, r0);  // 402ba6b4
    store(outMat + 4, r1);  // 402ba6b8
    store(outMat + 8, r2);  // 402ba6bc
    vec4f t = load(startPos);
    t.w = VF00.w;           // vmove.w vf4,vf0
    store(outMat + 12, t);  // 402ba6c8
    return 1;
}

// Exact port of iosRotMatrixAxis (PREVIEW MANAGER 0x402AD650)
// RE-PORTED against the binary.

// Exact port of GetQuaternionAxisRot (PREVIEW MANAGER 0x402AF748):
// UPGRADED: mods -- GetQuaternionAxisRot is hookable
inline void GetQuaternionAxisRot(float* outQuat, const float* axis, int32_t selector, float angleRad) {
    AOM_MOD_HOOK(GetQuaternionAxisRot, outQuat, axis, selector, angleRad);
    float scaled = angleRad * 32768.0f;
    float divided = scaled / 3.141592502593994f;  // 0x40490fda
    std::int16_t packedAngle = static_cast<std::int16_t>(-static_cast<std::int32_t>(divided));

    // 400ff75c / 400ff7a8 daddu a2,a1,zero -> the axis pointer becomes callee a2.
    if (selector != 0) {
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(outQuat, packedAngle, axis);
    } else {
        ::kernel::SetQuaternionByAxisRotateV(outQuat, packedAngle, axis);
    }
}

// Exact port of iosRotMatrixAxis (PREVIEW MANAGER 0x402AD650):
// UPGRADED: mods -- iosRotMatrixAxis is hookable
// UNRECOVERABLE: where angleRad sits. GPR and FP arguments come from independent PS2-EABI pools,
//    so (outMat a0, axis a1, selector a2, angleRad f12) assembles identically in any order.
//    CHOICE: object-first. TIE-BREAKER: every call site of this name already spells it so.
inline void iosRotMatrixAxis(float* outMat, const float* axis, int32_t selector, float angleRad) {
    AOM_MOD_HOOK(iosRotMatrixAxis, outMat, axis, selector, angleRad);
    using namespace vu0;

    alignas(16) float scratchQuat[4];
    GetQuaternionAxisRot(scratchQuat, axis, selector, angleRad);

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

    vec4f vf11 = load(scratchQuat);

    // 400fd670/674/678: vmr32.w vf14/vf15/vf16,vf0 -> writes ONLY lane .w, and
    //   vmr32(vf0).w = vf0.x = 0.0 (vmr32 rotates x<-y, y<-z, z<-w, w<-x).
    //   xyz are all written before any read below, so seeding them 0 is inert.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x + VF00.x * VF00.x;
    vf11.y = ACC.y + VF00.y * VF00.y;
    vf11.z = ACC.z + VF00.z * VF00.z;

    vec4f vf10;
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vf10.w = 0.0f;

    vec4f vf13 = vmul(vf11, vf10);

    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;

    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;

    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};  // .w never read below (vmove.yz/.y/.z only)
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;

    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x + VF00.x * VF00.x;
    vf15.y = ACC.y + VF00.y * VF00.y;
    vf15.z = ACC.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    vec4f vf17_copy = vf17;
    vf17_copy.y = vf14.y;
    vf17_copy.z = vf14.z;

    vf14.y = vf16.y;

    vf16.y = vf15.y;

    vf15.y = vf17_copy.y;

    vf14.z = vf15.z;

    vf15.z = vf16.z;

    vf16.z = vf17_copy.z;

    // 402ad6c8-6d4: Store matrix rows
    store(outMat + 0, vf14);
    store(outMat + 4, vf15);
    store(outMat + 8, vf16);
    store(outMat + 12, VF00);
}

// Exact port of iosRotMatrixFromDirection (PREVIEW MANAGER 0x402AD6F0):
// UPGRADED: mods -- iosRotMatrixFromDirection is hookable

inline void iosRotMatrixFromDirection(float* outMat, const float* fromDir, const float* toDir, int useAcos) {
    AOM_MOD_HOOK(iosRotMatrixFromDirection, outMat, fromDir, toDir, useAcos);
    using namespace vu0;

    alignas(16) float scratchQuat[4];
    GetQuaternionFromDir(scratchQuat, fromDir, toDir, useAcos);

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

    vec4f vf11 = load(scratchQuat);

    // 400fd710/714/718: vmr32.w vf14/vf15/vf16,vf0 -> writes ONLY lane .w, and
    //   vmr32(vf0).w = vf0.x = 0.0 (vmr32 rotates x<-y, y<-z, z<-w, w<-x).
    //   xyz are all written before any read below, so seeding them 0 is inert.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x + VF00.x * VF00.x;
    vf11.y = ACC.y + VF00.y * VF00.y;
    vf11.z = ACC.z + VF00.z * VF00.z;

    vec4f vf10;
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vf10.w = 0.0f;

    vec4f vf13 = vmul(vf11, vf10);

    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;

    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;

    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {0.0f, 0.0f, 0.0f, 0.0f};  // .w never read below (vmove.yz/.y/.z only)
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;

    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x + VF00.x * VF00.x;
    vf15.y = ACC.y + VF00.y * VF00.y;
    vf15.z = ACC.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    // 402ad74c-764: Complex component shuffling using vmove
    vec4f vf17_copy = vf17;
    vf17_copy.y = vf14.y;
    vf17_copy.z = vf14.z;

    vf14.y = vf16.y;
    vf16.y = vf15.y;
    vf15.y = vf17_copy.y;

    vf14.z = vf15.z;
    vf15.z = vf16.z;
    vf16.z = vf17_copy.z;

    // 402ad768-778: Store matrix rows
    store(outMat + 0, vf14);
    store(outMat + 4, vf15);
    store(outMat + 8, vf16);
    store(outMat + 12, VF00);
}
