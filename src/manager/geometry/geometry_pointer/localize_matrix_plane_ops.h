// Exact port of CopyMultiQuatPos (PREVIEW MANAGER 0x402AF0D8)
// UPGRADED: mods -- CopyMultiQuatPos is hookable
inline void CopyMultiQuatPos(void* dst, const void* src, int32_t count) {
    AOM_MOD_HOOK(CopyMultiQuatPos, dst, src, count);
    uint64_t frame[8];  // 400ff0dc addiu sp,sp,-64
    for (int32_t i = 0; i < count; ++i) {
        const uint64_t* const s = reinterpret_cast<const uint64_t*>(static_cast<const uint8_t*>(src) +
                                                                    (i << 5));  // 400ff0f0 sll v1,t2,5 / 400ff0f8
        const uint64_t* const d = reinterpret_cast<const uint64_t*>(static_cast<const uint8_t*>(dst) + (i << 5));
        frame[4] = s[0];
        frame[5] = s[1];
        frame[6] = s[2];
        frame[7] = s[3];
        frame[0] = d[0];
        frame[1] = d[1];
        frame[2] = d[2];
        frame[3] = d[3];
        frame[0] = frame[4];
        frame[1] = frame[5];  // 400ff124 lq v0,32(sp) / 400ff14c sq v0,0(sp)
        frame[2] = frame[6];
        frame[3] = frame[7];  // 400ff138 lq v1,48(sp) / 400ff154 sq v1,16(sp)
    }
}

// Exact port of CopyQuatPos (PREVIEW MANAGER 0x402AFA48)
// UPGRADED: mods -- CopyQuatPos is hookable
inline void CopyQuatPos(const void* src) {
    AOM_MOD_HOOK(CopyQuatPos, src);
    const uint64_t* const q = static_cast<const uint64_t*>(src);
    uint64_t frame[4];  // only 32 bytes used
    frame[1] = q[1];
    frame[0] = q[0];
    frame[2] = q[2];
    frame[3] = q[3];
}

// Exact port of ConvertFromCollisionPointToDynamics (PREVIEW MANAGER 0x4029EDB0)
// UPGRADED: mods -- ConvertFromCollisionPointToDynamics is hookable
inline void ConvertFromCollisionPointToDynamics(void* outDynamics, const void* collisionPoint) {
    AOM_MOD_HOOK(ConvertFromCollisionPointToDynamics, outDynamics, collisionPoint);
    const uint8_t* point = static_cast<const uint8_t*>(collisionPoint);
    uint8_t* out = static_cast<uint8_t*>(outDynamics);

    // 400eedcc lq v0,64(s1) + 400eedd4 sq v0,0(s0) (the jal's delay slot).  Spelled as the
    // four 32-bit words of the quad rather than memcpy so this fragment needs no <cstring>
    // from its includer.
    {
        const int32_t* srcQuad =
            reinterpret_cast<const int32_t*>(reinterpret_cast<const ::manager::CollisionPoint*>(point)->hitPoint);
        int32_t* dstQuad = reinterpret_cast<int32_t*>(reinterpret_cast<::manager::CollisionFinderHit*>(out)->hitPos);
        dstQuad[0] = srcQuad[0];
        dstQuad[1] = srcQuad[1];
        dstQuad[2] = srcQuad[2];
        dstQuad[3] = srcQuad[3];
    }

    const float* const plane =
        GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(const_cast<uint8_t*>(point)));

    {
        const int32_t* srcQuad = reinterpret_cast<const int32_t*>(plane);
        int32_t* dstQuad = reinterpret_cast<int32_t*>(reinterpret_cast<::manager::CollisionFinderHit*>(out)->plane);
        dstQuad[0] = srcQuad[0];
        dstQuad[1] = srcQuad[1];
        dstQuad[2] = srcQuad[2];
        dstQuad[3] = srcQuad[3];
    }

    // 400eedec/f0 and 400eedf4/fc, both relative to a0 = s0+32
    ::manager::CollisionFinderHit* const hit = reinterpret_cast<::manager::CollisionFinderHit*>(out);
    const ::manager::GeometryPointer* const gp = reinterpret_cast<const ::manager::GeometryPointer*>(point);
    hit->collResult[0] = gp->object;
    hit->collResult[1] = gp->parentNodeId;
}

// Exact port of GetMultiLocalizeMatrix (RETAIL MANAGER 0x402B9FC8)
// UPGRADED: mods -- GetMultiLocalizeMatrix is hookable
inline void GetMultiLocalizeMatrix(float* outMatrices, const float* inMatrices, int32_t count) {
    AOM_MOD_HOOK(GetMultiLocalizeMatrix, outMatrices, inMatrices, count);
    for (int32_t i = count - 1; i != -1; i--) {
        // Callers pass out == in; the binary holds the whole matrix in registers before storing.
        float in[16];
        std::memcpy(in, inMatrices, sizeof in);
        const float negPos[3] = {-in[12], -in[13], -in[14]};
        float tx = in[0] * negPos[0] + in[1] * negPos[1] + in[2] * negPos[2];
        float ty = in[4] * negPos[0] + in[5] * negPos[1] + in[6] * negPos[2];
        float tz = in[8] * negPos[0] + in[9] * negPos[1] + in[10] * negPos[2];
        outMatrices[0] = in[0];
        outMatrices[1] = in[4];
        outMatrices[2] = in[8];
        outMatrices[3] = 0;
        outMatrices[4] = in[1];
        outMatrices[5] = in[5];
        outMatrices[6] = in[9];
        outMatrices[7] = 0;
        outMatrices[8] = in[2];
        outMatrices[9] = in[6];
        outMatrices[10] = in[10];
        outMatrices[11] = 0;
        outMatrices[12] = tx;
        outMatrices[13] = ty;
        outMatrices[14] = tz;
        outMatrices[15] = 1.0f;
        inMatrices += 16;
        outMatrices += 16;
    }
}

// Exact port of GetPointDistanceFromPlane (PREVIEW MANAGER 0x402ae0a0)
// UPGRADED: mods -- GetPointDistanceFromPlane is hookable
inline float GetPointDistanceFromPlane(const float* plane, const float* point) {
    AOM_MOD_HOOK(GetPointDistanceFromPlane, plane, point);
    const float vf7x = ::vu0::ps2_fadd(0.0f, 1.0f);       // vaddbc.x.w vf7,vf0,vf0
    const float x = ::vu0::ps2_fmul(plane[0], point[0]);  // vmul.xyz vf6,vf5,vf6
    const float y = ::vu0::ps2_fmul(plane[1], point[1]);
    const float z = ::vu0::ps2_fmul(plane[2], point[2]);
    float acc = ::vu0::ps2_fadd(0.0f, x);                            // vaddabc.x.x ACC,vf0,vf6
    acc = ::vu0::ps2_fadd(acc, ::vu0::ps2_fmul(vf7x, y));            // vmaddabc.x.y ACC,vf7,vf6
    const float d = ::vu0::ps2_fadd(acc, ::vu0::ps2_fmul(vf7x, z));  // vmaddbc.x.z vf6,vf7,vf6
    return ::vu0::ps2_fadd(d, plane[3]);                             // vaddbc.x.w vf6,vf6,vf5
}

// Exact port of GetNormalPlane (PREVIEW MANAGER 0x402ae658):
// UPGRADED: mods -- GetNormalPlane is hookable
inline void GetNormalPlane(float* outPlane, const float* inPlane) {
    AOM_MOD_HOOK(GetNormalPlane, outPlane, inPlane);
    const ::vu0::vec4f v = ::vu0::load(inPlane);
    const float len = ::vu0::vsqrt(::vu0::dot3(v, v));                 // 400fe66c vsqrt Q,vf7w
    const float invLen = ::vu0::ps2_div(1.0f, len);                    // 400fe68c div.s (unconditional)
    ::vu0::store(outPlane, ::vu0::vmulbc_x(v, ::vu0::qmtc2(invLen)));  // 400fe69c vmulbc.xyzw.x
}
