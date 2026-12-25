#include "../character/character_class_struct.h"
#include "../collision/collision_point_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../geometry/layout_class_struct.h"
// Exact port of dispCollisionFinderFlag (PREVIEW MANAGER 0x40243B08)
// UPGRADED: mods -- dispCollisionFinderFlag is hookable

inline uint8_t* dispCollisionFinderFlag() {
    AOM_MOD_HOOK(dispCollisionFinderFlag);
    return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::collisionFinderDispFlag));
}

inline void kColor(float r, float g, float b, float a, int32_t alpha);
inline void kPrintf(int32_t x, int32_t y, const char* fmt, ...);
static_assert(sizeof(static_cast<void (*)(float, float, float, float, int32_t)>(&::manager::kColor)) > 0,
              "disp_debug_utility: kColor must be ::manager");
static_assert(sizeof(static_cast<void (*)(int32_t, int32_t, const char*, ...)>(&::manager::kPrintf)) > 0,
              "disp_debug_utility: kPrintf must be ::manager");

// Exact port of dispDebugUtilityText (RETAIL MANAGER 0x40200000)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40200000 -- the screen size comes from getDrawScreenWidth/Height
// UPGRADED: mods -- dispDebugUtilityText is hookable
inline void dispDebugUtilityText() {
    AOM_MOD_HOOK(dispDebugUtilityText);
    // 40200000..1c -- the frame is 192 bytes, but sp+144..191 is the register save area
    // (s0@144, s1@152, ra@160, f20@168, f21@176, f22@184), so the sprintf destination at
    // sp+16 runs to sp+143: 128 bytes, not 176.
    char nameBuf[13];
    char textBuf[128];

    // 40200018..3c -- s1 = (int)((float)(-screenWidth) * 0.5f).  0x3F000000 is 0.5f exactly.
    const int32_t halfW = static_cast<int32_t>(static_cast<float>(-::kernel::getDrawScreenWidth()) * 0x1.0p-1f);
    // 40200040..5c -- s0 = (int)((float)(-screenHeight) * 0.5f)
    const int32_t halfH = static_cast<int32_t>(static_cast<float>(-::kernel::getDrawScreenHeight()) * 0x1.0p-1f);

    // 40200060..bc -- yPos = (float)halfH + screenHeight * 0.45f.  0x3EE66666.
    const float yPos = static_cast<float>(halfH) + static_cast<float>(::kernel::getDrawScreenHeight()) * 0x1.ccccccp-2f;

    // 40200084 -- the mode flag, reloc sect 6 symBase 0x40319280 + 4.
    const int32_t mode = reinterpret_cast<const int32_t&>(debugCameraLockMode());

    // 40200090..b8 -- copy the 13-byte literal into the frame.  The binary uses unaligned
    // ldl/ldr + lwl/lwr + lb because the source is not 8-byte aligned; the bytes are the point.
    static const char kLiteral[13] = {'(',    '2',    'P',    '\xa5', '\xb9', '\xa5', '\xbf',
                                      '\xa1', '\xbc', '\xa5', '\xc8', ')',    '\0'};  // 0x40323808
    std::memcpy(nameBuf, kLiteral, 13);

    float xPos;
    if (mode != 0) {
        // 402000c8..108 -- xPos = (float)halfW + screenWidth * 0.16f.  0x3E23D70A.
        xPos = static_cast<float>(halfW) + static_cast<float>(::kernel::getDrawScreenWidth()) * 0x1.47ae14p-3f;
        static const char kFmtLock[] =  // 0x40323818
            "\xa5\xc7\xa5\xd0\xa5\xc3\xa5\xb0\xa5\xab\xa5\xe1\xa5\xe9\xa5\xed\xa5\xc3\xa5\xaf"
            ",\xa5\xc4\xa1\xbc\xa5\xeb\xb0\xdc\xc6\xb0\xb3\xab\xbb\xcf%s";
        ::kernel::iosSPrintf(textBuf, kFmtLock, nameBuf);
    } else {
        // 40200118..158 -- xPos = (float)halfW + screenWidth * 0.13f.  0x3E051EB8.
        xPos = static_cast<float>(halfW) + static_cast<float>(::kernel::getDrawScreenWidth()) * 0x1.0a3d70p-3f;
        static const char kFmtUnlock[] =  // 0x40323840
            "\xa5\xc4\xa1\xbc\xa5\xeb\xb0\xdc\xc6\xb0\xbd\xaa\xce\xbb"
            ",\xa5\xc7\xa5\xd0\xa5\xc3\xa5\xb0\xa5\xab\xa5\xe1\xa5\xe9\xa5\xa2\xa5\xf3"
            "\xa5\xed\xa5\xc3\xa5\xaf%s";
        ::kernel::iosSPrintf(textBuf, kFmtUnlock, nameBuf);
    }

    kColor(0x1.0p+0f, 0x1.999998p-2f, 0x1.999998p-2f, 0x1.0p+0f, 0);

    // 40200184..a0 -- kPrintf((int)xPos, (int)yPos, "%s", textBuf).
    kPrintf(static_cast<int32_t>(xPos), static_cast<int32_t>(yPos), "%s", textBuf);

    // 402001a4..b8 -- restore white.
    kColor(0x1.0p+0f, 0x1.0p+0f, 0x1.0p+0f, 0x1.0p+0f, 0);
}

// Exact port of disp_debug_utility (PREVIEW MANAGER 0x40201420)
// UPGRADED: mods -- disp_debug_utility is hookable
inline void disp_debug_utility() {
    AOM_MOD_HOOK(disp_debug_utility);
    if (0.0f < debugUtilityDispTimer()) {  // 40201428/30/34
        dispDebugUtilityText();            // 40201440 tail call
    }
}

void GetMotionNodeBasePos(float* outPos, const uint8_t* skelData, const float* quatArray,
                          int32_t nodeIdx);  // 0x402381e0
void GetMotionNodeParentBaseQuaternion(float* outQuat, const uint8_t* skelData, const float* quatArray,
                                       int32_t nodeIdx);  // 0x40238330
int32_t* ClipCollisionFinder(void* outResult, const void* rayA, const void* rayB,
                             int32_t* collisionDB);  // 0x402a0af8

// Exact port of fittingwithrot (PREVIEW MANAGER 0x40243BF0)
// UPGRADED: mods -- fittingwithrot is hookable
inline void fittingwithrot(uint8_t* quat_array, uint8_t* quat1, uint8_t* pos_in, uint8_t* skel_data, int32_t node_idx,
                           int32_t bone_idx, uint8_t* mat_ptr, uint8_t* dir_vec, uint8_t* offset_ptr,
                           uint8_t* result_quat_ptr, int32_t* collision_db) {
    AOM_MOD_HOOK(fittingwithrot, quat_array, quat1, pos_in, skel_data, node_idx, bone_idx, mat_ptr, dir_vec, offset_ptr,
                 result_quat_ptr, collision_db);
    using namespace vu0;

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    alignas(16)::manager::CollisionPoint sp50;
    alignas(16) float spA0[4];
    alignas(16) float spB0[4];
    alignas(16) float spC0[4];
    alignas(16) float spD0[4];
    alignas(16) float spE0[4];
    alignas(16) float spF0[4];
    alignas(16) float sp100[4];

    GetMotionNodeBasePos(sp0, skel_data, reinterpret_cast<const float*>(quat_array), node_idx);

    // 40093c58..40093c7c  sp40 = mat_ptr * sp0   (all four lanes: vmulabc.xyzw.x,
    // vmaddabc.xyzw.y, vmaddabc.xyzw.z, vmaddbc.xyzw.w)
    vec4f vf8 = load(sp0);
    vec4f vf14 = load(mat_ptr + 0);
    vec4f vf15 = load(mat_ptr + 16);
    vec4f vf16 = load(mat_ptr + 32);
    vec4f vf17 = load(mat_ptr + 48);

    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vec4f vf10 = vmaddbc_w(acc, vf17, vf8);
    store(sp40, vf10);

    // 40093c84..40093c90  vadd.xyz — sp10 = pos_in + sp40, w kept from pos_in
    vec4f vf5 = load(pos_in);
    vec4f vf6 = load(sp40);
    vf5 = vadd_xyz(vf5, vf6);
    store(sp10, vf5);

    // 40093c98..40093ca4  vadd.xyz — sp30 = sp10 + offset_ptr  (the PLUS ray end)
    vf5 = load(sp10);
    vf6 = load(offset_ptr);
    vf5 = vadd_xyz(vf5, vf6);
    store(sp30, vf5);

    // 40093cac..40093cb8  vsub.xyz — sp20 = sp10 - offset_ptr  (the MINUS ray end)
    vf5 = load(sp10);
    vf6 = load(offset_ptr);
    vf5 = vmove_xyz(vf5, vsub(vf5, vf6));
    store(sp20, vf5);

    int32_t* collision_result = ClipCollisionFinder(&sp50, sp30, sp20, collision_db);

    if (collision_result == nullptr) {
        return;
    }

    // 40093cd0..40093cf0  f0 = *(float*)(sp0[1]) + *(float*)(result_quat_ptr+4);
    //   spA0 = dir_vec * f0   (mfc1/qmtc2 then vmulbc.xyzw.x -> all four lanes)
    float base_y;
    std::memcpy(&base_y, &sp0[1], 4);  // 40093cd4 lwc1 f0,4(sp)
    float extra_y;
    std::memcpy(&extra_y, result_quat_ptr + 4, 4);  // 40093cd8 lwc1 f1,4(v0)
    const float scale = ps2_fadd(base_y, extra_y);  // 40093cdc add.s f0,f0,f1

    vf5 = load(dir_vec);
    vf5 = vmulbc_x(vf5, qmtc2(scale));
    store(spA0, vf5);

    // 40093cf8..40093d04  vadd.xyz — sp50.hitPoint += spA0, w kept from spA0
    vf5 = load(spA0);
    vf6 = load(sp50.hitPoint);  // ClipCollisionFinder's hit point (outResult + 0x40)
    vf5 = vadd_xyz(vf5, vf6);
    store(sp50.hitPoint, vf5);

    // 40093d08..40093d14  vsub.xyz — sp50.hitPoint -= pos_in
    vf5 = load(sp50.hitPoint);
    vf6 = load(pos_in);
    vf5 = vmove_xyz(vf5, vsub(vf5, vf6));
    store(sp50.hitPoint, vf5);

    // 40093d18..40093d38  normalise sp50.hitPoint.  vmul.xyz then a w-MASKED accumulator hsum
    // (vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z against vf0, whose w = 1) leaves the squared
    // length in vf7.w; vrsqrt Q,vf0w,vf7w; vmulq.xyz scales xyz only.
    vf5 = load(sp50.hitPoint);
    vec4f vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    float q = vrsqrt(VF00.w, vf7.w);
    vf5 = vmove_xyz(vf5, vmulq(vf5, q));
    store(sp50.hitPoint, vf5);

    // 40093d40..40093d60  same normalise, source sp40 -> destination spB0
    vf5 = load(sp40);
    vf7 = vmul(vf5, vf5);
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7 = vmaddbc_z(acc, VF00, vf7);
    q = vrsqrt(VF00.w, vf7.w);
    vf5 = vmove_xyz(vf5, vmulq(vf5, q));
    store(spB0, vf5);

    // 40093d70 jal KERNEL GetDifferencialQuaternionWithNoRegularize
    //   (a0=s1=sp+192, a1=sp+144 [40093cf4], a2=a2=sp+176 [40093d3c], a3=YUnitVector).
    // a3 is the antiparallel fallback axis; reloc sym 993 = 'YUnitVector' = (0,1,0,0).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(spC0, sp50.hitPoint, spB0, ::YUnitVector);

    GetMotionNodeParentBaseQuaternion(spF0, skel_data, reinterpret_cast<const float*>(quat_array), bone_idx);

    // 40093d94..40093da0  sp100 = conj(spF0).  40093d98 is 0x4b000147 =
    // `vsub.x vf5,vf0,vf0w` (dest lane x, broadcast lane w) => vf5.x = vf0.x - vf0.w = -1.0;
    // only vf5.x is consumed by the following xyz-masked multiply.  NOT a "zero out w".
    vec4f vf11 = load(spF0);
    vf5 = vsubbc_w(VF00, VF00);      // .x lane = 0 - 1 = -1 (the only lane read below)
    vf11 = vmulbc_xyz_x(vf11, vf5);  // 0x4bc55ad8 vmul.xyz vf11,vf11,vf5x: negate xyz, keep w
    store(sp100, vf11);

    // 40093da8..40093db4  spD0 = conj(quat1), same two-instruction idiom
    vf11 = load(quat1);
    vf5 = vsubbc_w(VF00, VF00);
    vf11 = vmulbc_xyz_x(vf11, vf5);  // vmulbc.xyz.x: negate xyz, PRESERVE scalar w (conjugate)
    store(spD0, vf11);

    vf11 = load(sp100);
    vec4f vf12 = load(spD0);
    vec4f vf13 = quat_mul(vf12, vf11);
    store(spE0, vf13);

    vf11 = load(spE0);
    vf12 = load(spC0);
    vf13 = quat_mul(vf12, vf11);
    store(spE0, vf13);

    vf11 = load(spE0);
    vf12 = load(quat1);
    vf13 = quat_mul(vf12, vf11);
    store(spE0, vf13);

    vf11 = load(spE0);
    vf12 = load(spF0);
    vf13 = quat_mul(vf12, vf11);
    store(spE0, vf13);

    // (40093e8c lw a0,272(sp) / 40093e90 sll v1,a0,4 / 40093e94 addu v1,v1,s6 / 40093ec8 sqc2 0(v1))
    uint8_t* bone_quat_ptr = quat_array + (bone_idx * 16);
    vf11 = load(spE0);
    vf12 = load(bone_quat_ptr);
    vf13 = quat_mul(vf12, vf11);
    store(bone_quat_ptr, vf13);
    // 40093ecc..40093ef8: epilogue restores s0-s8/ra only — no return value (see header note).
}

inline int32_t* getAddMotionEnableFlag() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::addMotionEnableFlag));
}  // 0x40243ad8 sect6+0x6610 seed 1

extern "C" int64_t collisionSurfTypeExclude30CB(int32_t* entry, int32_t param);  // 0x4025F688

// Exact port of testRadialCollision8Dir (PREVIEW MANAGER 0x40257180)
// Name invented: not in the binary
// UPGRADED: mods -- testRadialCollision8Dir is hookable
inline int32_t testRadialCollision8Dir(uint8_t* geom, float* outDist, uint8_t* collisionDB, float probeRadiusX,
                                       float probeRadiusY, float probeRadiusZ, uint8_t* matrix, int32_t flags) {
    AOM_MOD_HOOK(testRadialCollision8Dir, geom, outDist, collisionDB, probeRadiusX, probeRadiusY, probeRadiusZ, matrix,
                 flags);
    using namespace vu0;

    // Stack frame (0x40257180: addiu sp,-240).
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(240, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    float* rayEndLocal = reinterpret_cast<float*>(stack + 0);
    float* rayStartLocal = reinterpret_cast<float*>(stack + 16);
    float* rayParams = reinterpret_cast<float*>(stack + 32);
    vec4f* rayEnd = reinterpret_cast<vec4f*>(stack + 48);
    vec4f* rayVec = reinterpret_cast<vec4f*>(stack + 64);
    vec4f* rayAbs = reinterpret_cast<vec4f*>(stack + 80);
    vec4f* hitDir = reinterpret_cast<vec4f*>(stack + 96);

    int flipX = flags & 0x0001;
    flags = flags >> 1;
    float radiusY = probeRadiusY;

    float radiusX = 0.0f;  // 0x402571d4 `4480b000 mtc1 zero,f22`
    if (flipX != 0) {
        radiusX = probeRadiusX;  // 0x402571e4 (delay slot -- always executes)
        if (flags != 0) {
            radiusX = -radiusX;  // 0x402571e8 `4600b587 neg.s f22,f22,f0`
        }
    }

    float radiusZ = 0.0f;  // 0x402571ec `4480a800 mtc1 zero,f21`
    if (flipX == 0) {
        radiusZ = probeRadiusZ;  // 0x402571fc (delay slot -- always executes)
        if (flags != 0) {
            radiusZ = -radiusZ;  // 0x40257200 `4600ad47 neg.s f21,f21,f0`
        }
    }

    const uint32_t globalTableAddr = cell::manager::slideCollisionDirTable;
    float* rotTable = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(globalTableAddr));
    float* rotTableBase = rotTable - 2;  // -8 bytes

    float wOne = 1.0f;
    int dirIdx = 0;  // Loop counter (8 directions)

    // 8-direction test loop (0x40257230-0x40257478)
    while (dirIdx < 8) {
        // Compute rotation table indices (0x40257230-0x40257258)
        int idx6 = (dirIdx + 6) & 0x0007;
        int idx7 = (dirIdx + 7) & 0x0007;
        int offset6 = idx6 * 4;
        int offset7 = idx7 * 4;

        float base6 = rotTableBase[offset6 / 4];  // f3
        float base7 = rotTableBase[offset7 / 4];  // f1
        float tab7 = rotTable[offset7 / 4];       // f0
        float tab6 = rotTable[offset6 / 4];       // f2

        base6 = -base6;  // 0x40257268 `460018c7 neg.s f3,f3,f0`
        base7 = -base7;  // 0x40257270 `46000847 neg.s f1,f1,f0`

        rayEndLocal[0] = tab7 * radiusX;
        rayEndLocal[1] = base7 * radiusY;
        rayEndLocal[2] = tab7 * radiusZ;
        rayEndLocal[3] = wOne;
        rayStartLocal[0] = tab6 * radiusX;
        rayStartLocal[1] = base6 * radiusY;
        rayStartLocal[2] = tab6 * radiusZ;
        rayStartLocal[3] = wOne;

        // Build identity-based rotation (0x402572ac-0x402572b0)
        // iosSetCurrentMatrix builds rotation matrix from vectors
        ::kernel::iosSetCurrentMatrix(*reinterpret_cast<const ::kernel::Mat4*>(matrix));

        // Transpose and store matrices (0x402572b4-0x402572cc)
        ::kernel::iosApplyCurrentMatrix(rayParams, rayStartLocal);
        ::kernel::iosApplyCurrentMatrix(reinterpret_cast<float*>(rayEnd), rayEndLocal);

        const bool result =
            ClipCollisionFinderCallBack(geom, rayParams, reinterpret_cast<const int32_t*>(rayEnd),
                                        reinterpret_cast<int32_t*>(collisionDB),
                                        reinterpret_cast<void*>(&collisionSurfTypeExclude30CB), 0) != nullptr;

        if (result != 0) {
            // Collision found — compute distance (0x402572f8-0x40257468)

            // Vector subtraction: rayVec = rayEnd - rayParams (0x40257300-0x4025730c)
            vec4f vf5 = load(reinterpret_cast<uint8_t*>(rayEnd));
            vec4f vf6 = load(reinterpret_cast<uint8_t*>(rayParams));
            vf5.x = vf5.x - vf6.x;
            vf5.y = vf5.y - vf6.y;
            vf5.z = vf5.z - vf6.z;
            store(reinterpret_cast<uint8_t*>(rayVec), vf5);

            // Absolute value of components (0x40257310-0x40257318)
            ::kernel::iosAbsVector(reinterpret_cast<float*>(rayAbs), reinterpret_cast<const float*>(rayVec));

            // Find largest component index (0x4025731c-0x40257354)
            float comp0 = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rayAbs) + 0);
            float comp1 = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rayAbs) + 4);
            float comp2 = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rayAbs) + 8);

            int maxIdx = 0;
            if (comp1 >= comp0) {
                if (comp2 >= comp1) {
                    maxIdx = 2;
                } else {
                    maxIdx = 1;
                }
            } else {
                if (comp2 >= comp0) {
                    maxIdx = 2;
                } else {
                    maxIdx = 0;
                }
            }

            // Compute interpolation parameter (0x40257358-0x402573a4)
            int offset = maxIdx * 4;
            float startComp = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rayParams) + offset);
            float geom_comp = *reinterpret_cast<float*>(geom + 0x40 + offset);
            float rayComp = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rayVec) + offset);

            float delta = geom_comp - startComp;
            float t = ::vu0::ps2_div(delta, rayComp);
            float dirIdxF = static_cast<float>(dirIdx);
            t = dirIdxF + t;
            t = t * 8192.0f;  // Scale by 2^13
            // t reaches 65536: a direct float to int16_t cast is undefined, and arm64 Clang then drops the sign extension.
            int16_t tInt = static_cast<int16_t>(::vu0::ps2_cvt_w_s(t));

            float cosT = ::kernel::iosGetTableCos(tInt);
            float negCosT = -cosT;  // 0x402573c0 (delay slot)
            float sinT = ::kernel::iosGetTableSin(tInt);

            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(hitDir) + 0) = negCosT * radiusX;
            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(hitDir) + 4) = sinT * radiusY;
            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(hitDir) + 8) = negCosT * radiusZ;
            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(hitDir) + 12) = 0.0f;

            // Transform by matrix (mat4 × vec4) (0x402573e0-0x40257404)
            vec4f vf8 = load(reinterpret_cast<uint8_t*>(hitDir));
            vec4f vf14 = load(matrix + 0);
            vec4f vf15 = load(matrix + 16);
            vec4f vf16 = load(matrix + 32);
            vec4f vf17 = load(matrix + 48);

            vec4f vAcc;
            vAcc.x = vf14.x * vf8.x;
            vAcc.y = vf14.y * vf8.x;
            vAcc.z = vf14.z * vf8.x;
            vAcc.w = vf14.w * vf8.x;
            vAcc.x += vf15.x * vf8.y;
            vAcc.y += vf15.y * vf8.y;
            vAcc.z += vf15.z * vf8.y;
            vAcc.w += vf15.w * vf8.y;
            vAcc.x += vf16.x * vf8.z;
            vAcc.y += vf16.y * vf8.z;
            vAcc.z += vf16.z * vf8.z;
            vAcc.w += vf16.w * vf8.z;
            vec4f vf10;
            vf10.x = vAcc.x + (vf17.x * vf8.w);
            vf10.y = vAcc.y + (vf17.y * vf8.w);
            vf10.z = vAcc.z + (vf17.z * vf8.w);
            vf10.w = vAcc.w + (vf17.w * vf8.w);
            store(reinterpret_cast<uint8_t*>(hitDir), vf10);

            // Normalize transformed vector (0x40257408-0x40257428)
            // VU0 block: vmul.xyz vf7,vf5,vf5; vmulabc.w.x ACC,vf0,vf7 (uses vf0.w=1.0);
            //            vmaddabc.w.y; vmaddbc.w.z → vf7.w = vf7.x + vf7.y + vf7.z = len²
            vec4f vf5_norm = load(reinterpret_cast<uint8_t*>(hitDir));
            vec4f vf7 = vmul(vf5_norm, vf5_norm);
            vf7.w = vf7.x + vf7.y + vf7.z;  // dot product (vf0.w=1.0, not 0.0)
            float Q = vu0::vrsqrt(1.0f, vf7.w);
            vf5_norm.x = vf5_norm.x * Q;
            vf5_norm.y = vf5_norm.y * Q;
            vf5_norm.z = vf5_norm.z * Q;
            store(reinterpret_cast<uint8_t*>(hitDir), vf5_norm);

            // Get collision plane normal (0x4025742c-0x40257434)
            const float* planeData =
                ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(geom));

            // Compute dot product: distance = planeNormal · hitDir (0x40257438-0x40257460)
            // VU0: vaddbc.x.w vf7,vf0,vf0 → vf7.x = vf0.x + vf0.w = 0 + 1 = 1
            //      vmul.xyz; vaddabc.x.x (vf0); vmaddabc/vmaddbc with vf7.x=1
            vec4f vf5_plane = load(planeData);
            vec4f vf6_dir = load(reinterpret_cast<uint8_t*>(hitDir));
            vec4f vf6_product = vmul(vf5_plane, vf6_dir);
            float dotResult = vf6_product.x + vf6_product.y + vf6_product.z;
            *outDist = dotResult;

            return 1;
        }

        dirIdx++;
    }

    return 0;
}

// Same 3-insn pointer-accessor family as getAddMotionEnableFlag above (see the block comment
// there for the reloc/seed/storage evidence).  Both stood here as `return 0;` stubs.
// Exact port of getCollisionDisableAtDirectPlayFlag (PREVIEW MANAGER 0x40243B28)
// UPGRADED: mods -- getCollisionDisableAtDirectPlayFlag is hookable
inline int32_t* getCollisionDisableAtDirectPlayFlag() {
    AOM_MOD_HOOK(getCollisionDisableAtDirectPlayFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(cell::manager::collisionDisableAtDirectPlayFlag));
}  // 0x40243b28 sect6+0x662c seed 1
// Exact port of getCollisionVirtualWallDispFlag (PREVIEW MANAGER 0x402A34D8)
// UPGRADED: mods -- getCollisionVirtualWallDispFlag is hookable
inline int32_t* getCollisionVirtualWallDispFlag() {
    AOM_MOD_HOOK(getCollisionVirtualWallDispFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::collisionVirtualWallDispFlag));
}  // 0x402a34d8 sect6+0x6f14 seed 0

inline int32_t* getDebPcWinCategory() {
    return &debPcWinCategory();
}  // 0x402d9098 sect6+0x9f20 seed 0
inline int32_t* getDebPcWinType() {
    return &debPcWinType();
}  // 0x402d9078 sect6+0x9f1c seed 0
// Exact port of getDisableExtendWallFlag (PREVIEW MANAGER 0x4025F300)
// UPGRADED: mods -- getDisableExtendWallFlag is hookable
inline int32_t* getDisableExtendWallFlag() {
    AOM_MOD_HOOK(getDisableExtendWallFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::disableExtendWallFlag));
}  // 0x4025f300 sect6+0x6b48 seed 0
// Exact port of getEdgeHangDebugFlag (PREVIEW MANAGER 0x4025F2E0)
// UPGRADED: mods -- getEdgeHangDebugFlag is hookable
inline int32_t* getEdgeHangDebugFlag() {
    AOM_MOD_HOOK(getEdgeHangDebugFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::edgeHangDebugFlag));
}  // 0x4025f2e0 sect6+0x6b40 seed 0

// Same 3-insn accessor family; sym_idx=3 sym.sect=6 .data, symBase 0x40309a80 + 0x6614.
// Seed 1 in the .data image (IK control on by default), so the old `return 0` inverted it.
// Exact port of getIkControlEnableFlag (PREVIEW MANAGER 0x40243AE8)
// UPGRADED: mods -- getIkControlEnableFlag is hookable
inline int32_t* getIkControlEnableFlag() {
    AOM_MOD_HOOK(getIkControlEnableFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::ikControlEnableFlag));
}  // 0x40243ae8 sect6+0x6614 seed 1

inline int32_t* getLWSDebugMode() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lwsDebugMode));
}  // 0x40287e40 sect6+0x6dc0 seed 0

inline int32_t* getMotionBlurSw() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::motionBlurSw));
}  // 0x40273080 sect6+0x6c0c seed 1
inline int32_t* getMotionDebugPrintMode() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::motdebugprint));
}  // 0x40243ac8 sect6+0x6624 seed 0
inline int32_t* getMotionInterpMode() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::motionInterpMode));
}  // 0x402538d0 sect6+0x6b24 seed -1
inline int32_t* getMotionPrintTarget() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::motionPrintTarget));
}  // 0x4024d270 sect6+0x6af0 seed 1
// Exact port of getRootMoveDisableFlag (PREVIEW MANAGER 0x40243AF8)
// UPGRADED: mods -- getRootMoveDisableFlag is hookable
inline int32_t* getRootMoveDisableFlag() {
    AOM_MOD_HOOK(getRootMoveDisableFlag);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::rootMoveDisableFlag));
}  // 0x40243af8 sect6+0x6618 seed 0

// Same 3-insn pointer-accessor family as getAddMotionEnableFlag above; stood here as `return 0;`.
// Exact port of getVolumeCollisionDebugMode (PREVIEW MANAGER 0x402A34B8)
// UPGRADED: mods -- getVolumeCollisionDebugMode is hookable
inline int32_t* getVolumeCollisionDebugMode() {
    AOM_MOD_HOOK(getVolumeCollisionDebugMode);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::volumeCollisionDebugMode));
}  // 0x402a34b8 sect6+0x6f0c seed 0
int32_t get_max_object_animation_camera_region();

// Exact port of get_type_parameter_segment_motion_ik_base (PREVIEW MANAGER 0x4023A4C8)
// UPGRADED: mods -- get_type_parameter_segment_motion_ik_base is hookable
inline int32_t get_type_parameter_segment_motion_ik_base(::manager::MotionIkBase* ikBasePtr) {
    AOM_MOD_HOOK(get_type_parameter_segment_motion_ik_base, ikBasePtr);
    int32_t motionPtr = static_cast<int32_t>(ikBasePtr->rec);
    int32_t ikData = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::MotIkCtrlWork>(static_cast<std::uint32_t>(motionPtr))->typeParameterRef);
    int32_t flags = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(ikData));
    int32_t segmentMask = flags & ::kernel::ps2mem::kBackRefOffsetMask;

    int32_t segmentPtr = 0;
    if (segmentMask != 0) {
        segmentPtr = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(ikData - segmentMask));
    }

    if (segmentPtr == 0)
        return 0 + 0xc;

    // Compare against the DldSysUndefSymbol sentinel VALUE word at 0x40032f94.
    extern int32_t DldSysUndefSymbol;
    // 4008a504: same shared epilogue => 12.
    if (segmentPtr == DldSysUndefSymbol)
        return 0 + 0xc;

    int32_t segHeader = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->type.addr);
    int32_t segIndex = (flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
    int32_t segData = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->dataAdrs);
    int32_t stride = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(segHeader))->recordSize);
    // mult segIndex * stride (result in LO register / rd)
    int32_t offset = segIndex * stride;
    return segData + offset + 0xc;
}
constexpr uintptr_t kLightRigBase = cell::manager::lightCol0;  // MANAGER .bss+0xda0

// Exact port of getamb_b (PREVIEW MANAGER 0x40216640)
// UPGRADED: mods -- getamb_b is hookable
inline int32_t* getamb_b() {
    AOM_MOD_HOOK(getamb_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightAmbB));
}  // 0x40216640 .bss+0xdd8
// Exact port of getamb_g (PREVIEW MANAGER 0x40216630)
// UPGRADED: mods -- getamb_g is hookable
inline int32_t* getamb_g() {
    AOM_MOD_HOOK(getamb_g);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightAmbG));
}  // 0x40216630 .bss+0xdd4
// Exact port of getamb_r (PREVIEW MANAGER 0x40216620)
// UPGRADED: mods -- getamb_r is hookable
inline int32_t* getamb_r() {
    AOM_MOD_HOOK(getamb_r);
    return reinterpret_cast<int32_t*>(lightAmb());
}  // 0x40216620 .bss+0xdd0
// Exact port of getlc0_b (PREVIEW MANAGER 0x402164F0)
// UPGRADED: mods -- getlc0_b is hookable
inline int32_t* getlc0_b() {
    AOM_MOD_HOOK(getlc0_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol0B));
}  // 0x402164f0 .bss+0xda8
// Exact port of getlc0_g (PREVIEW MANAGER 0x402164E0)
// UPGRADED: mods -- getlc0_g is hookable
inline int32_t* getlc0_g() {
    AOM_MOD_HOOK(getlc0_g);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol0G));
}  // 0x402164e0 .bss+0xda4
// Exact port of getlc0_r (PREVIEW MANAGER 0x402164D0)
// UPGRADED: mods -- getlc0_r is hookable
inline int32_t* getlc0_r() {
    AOM_MOD_HOOK(getlc0_r);
    return reinterpret_cast<int32_t*>(lightCol0());
}  // 0x402164d0 .bss+0xda0
// Exact port of getlc1_b (PREVIEW MANAGER 0x40216560)
// UPGRADED: mods -- getlc1_b is hookable
inline int32_t* getlc1_b() {
    AOM_MOD_HOOK(getlc1_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol1B));
}  // 0x40216560 .bss+0xdb8
// Exact port of getlc1_g (PREVIEW MANAGER 0x40216550)
// UPGRADED: mods -- getlc1_g is hookable
inline int32_t* getlc1_g() {
    AOM_MOD_HOOK(getlc1_g);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol1G));
}  // 0x40216550 .bss+0xdb4
// Exact port of getlc1_r (PREVIEW MANAGER 0x40216540)
// UPGRADED: mods -- getlc1_r is hookable
inline int32_t* getlc1_r() {
    AOM_MOD_HOOK(getlc1_r);
    return reinterpret_cast<int32_t*>(lightCol1());
}  // 0x40216540 .bss+0xdb0
// Exact port of getlc2_b (PREVIEW MANAGER 0x402165D0)
// UPGRADED: mods -- getlc2_b is hookable
inline int32_t* getlc2_b() {
    AOM_MOD_HOOK(getlc2_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol2B));
}  // 0x402165d0 .bss+0xdc8
// Exact port of getlc2_g (PREVIEW MANAGER 0x402165C0)
// UPGRADED: mods -- getlc2_g is hookable
inline int32_t* getlc2_g() {
    AOM_MOD_HOOK(getlc2_g);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightCol2G));
}  // 0x402165c0 .bss+0xdc4
// Exact port of getlc2_r (PREVIEW MANAGER 0x402165B0)
// UPGRADED: mods -- getlc2_r is hookable
inline int32_t* getlc2_r() {
    AOM_MOD_HOOK(getlc2_r);
    return reinterpret_cast<int32_t*>(lightCol2());
}  // 0x402165b0 .bss+0xdc0
// Exact port of getlv0_b (PREVIEW MANAGER 0x40216520)
// UPGRADED: mods -- getlv0_b is hookable
inline int32_t* getlv0_b() {
    AOM_MOD_HOOK(getlv0_b);
    return reinterpret_cast<int32_t*>(&light0Bank());
}  // 0x40216520 sect6+0x5bd8 seed 0.0f
// Exact port of getlv0_h (PREVIEW MANAGER 0x40216500)
// UPGRADED: mods -- getlv0_h is hookable
inline int32_t* getlv0_h() {
    AOM_MOD_HOOK(getlv0_h);
    return reinterpret_cast<int32_t*>(&lightSrcHpb0());
}  // 0x40216500 sect6+0x5bd0 seed 60.0f
// Exact port of getlv0_p (PREVIEW MANAGER 0x40216510)
// UPGRADED: mods -- getlv0_p is hookable
inline int32_t* getlv0_p() {
    AOM_MOD_HOOK(getlv0_p);
    return reinterpret_cast<int32_t*>(&light0Pitch());
}  // 0x40216510 sect6+0x5bd4 seed 45.0f
// Exact port of getlv1_b (PREVIEW MANAGER 0x40216590)
// UPGRADED: mods -- getlv1_b is hookable
inline int32_t* getlv1_b() {
    AOM_MOD_HOOK(getlv1_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::light1Bank));
}  // 0x40216590 sect6+0x5be8 seed 0.0f
// Exact port of getlv1_h (PREVIEW MANAGER 0x40216570)
// UPGRADED: mods -- getlv1_h is hookable
inline int32_t* getlv1_h() {
    AOM_MOD_HOOK(getlv1_h);
    return reinterpret_cast<int32_t*>(&lightSrcHpb1());
}  // 0x40216570 sect6+0x5be0 seed -60.0f
// Exact port of getlv1_p (PREVIEW MANAGER 0x40216580)
// UPGRADED: mods -- getlv1_p is hookable
inline int32_t* getlv1_p() {
    AOM_MOD_HOOK(getlv1_p);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::light1Pitch));
}  // 0x40216580 sect6+0x5be4 seed 0.0f
// Exact port of getlv2_b (PREVIEW MANAGER 0x40216600)
// UPGRADED: mods -- getlv2_b is hookable
inline int32_t* getlv2_b() {
    AOM_MOD_HOOK(getlv2_b);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::light2Bank));
}  // 0x40216600 sect6+0x5bf8 seed 0.0f
// Exact port of getlv2_h (PREVIEW MANAGER 0x402165E0)
// UPGRADED: mods -- getlv2_h is hookable
inline int32_t* getlv2_h() {
    AOM_MOD_HOOK(getlv2_h);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::lightSrcHpb2));
}  // 0x402165e0 sect6+0x5bf0 seed 180.0f
// Exact port of getlv2_p (PREVIEW MANAGER 0x402165F0)
// UPGRADED: mods -- getlv2_p is hookable
inline int32_t* getlv2_p() {
    AOM_MOD_HOOK(getlv2_p);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::light2Pitch));
}  // 0x402165f0 sect6+0x5bf4 seed -22.5f

struct CameraContext;
CameraContext* get_cur_camera_context();
// Exact port of gluUpdateCameraContext (PREVIEW MANAGER 0x40213810): GL state +0x00 = the context.
// UPGRADED: mods -- gluUpdateCameraContext is hookable
inline void gluUpdateCameraContext() {
    AOM_MOD_HOOK(gluUpdateCameraContext);
    *reinterpret_cast<uint32_t*>(glState()) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(get_cur_camera_context()));
}

extern int32_t objectManagerResourceInfo;
extern int32_t DldSysUndefSymbol;

extern uint32_t CalcLightLayoutObj;

// Exact port of lightsw0 (PREVIEW MANAGER 0x402164C0)
// UPGRADED: mods -- lightsw0 is hookable
inline int32_t* lightsw0() {
    AOM_MOD_HOOK(lightsw0);
    return &lightEnable();
}  // 0x402164c0 .bss+0xde0
// Exact port of lightsw1 (PREVIEW MANAGER 0x40216530)
// UPGRADED: mods -- lightsw1 is hookable
inline int32_t* lightsw1() {
    AOM_MOD_HOOK(lightsw1);
    return &lightEnable1();
}  // 0x40216530 .bss+0xde4
// Exact port of lightsw2 (PREVIEW MANAGER 0x402165A0)
// UPGRADED: mods -- lightsw2 is hookable
inline int32_t* lightsw2() {
    AOM_MOD_HOOK(lightsw2);
    return &lightEnable2();
}  // 0x402165a0 .bss+0xde8
// Exact port of lightsw3 (PREVIEW MANAGER 0x40216610)
// UPGRADED: mods -- lightsw3 is hookable
inline int32_t* lightsw3() {
    AOM_MOD_HOOK(lightsw3);
    return &lightEnable3();
}  // 0x40216610 .bss+0xdec

std::int32_t updateCharacterPhysics(std::int32_t obj, std::int32_t a1_unused, std::int32_t rootDynMove,
                                    std::int32_t a3_unused, std::int32_t windFlag, std::int32_t withMotion,
                                    float deltaTime, float invDeltaTime);

int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);

bool ExchangeGeometryPointerCollisionEdgeOtherSideInfo(::manager::GeometryPointer* outInfo,
                                                       const ::manager::GeometryPointer* srcInfo);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);  // Update matrix
inline int setEdgePointRootQuaternion(uint8_t* charClass, uint8_t* plane);
void ForceUnparentLayoutObj(int32_t obj);  // Alternative path handler

inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass*, const float*, const float*);
inline int32_t ClipCollisionFinderWithKeep4D(uint8_t* outBlock, uint8_t* rayCtx, uint8_t* startPos, float endDist,
                                             uint8_t* finderRaw);
inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* cc);

inline void motrootdyn_startparentpointxzfit_internalRetail(int32_t obj_id, const float* target_pos,
                                                            ::manager::GeometryPointer* copySrcOverride);

// Exact port of motrootdyn_startparentpointxzfit (RETAIL MANAGER 0x4026A188)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40264AC0 -- tail-jumps to the retail worker 0x40269A70 with a2 = 0
// UPGRADED: mods -- motrootdyn_startparentpointxzfit is hookable
inline void motrootdyn_startparentpointxzfit(int32_t obj_id,
                                             uint8_t* charClass /* charClass: overwritten at 0x4026A18C */,
                                             const float* target_pos) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit, obj_id, charClass, target_pos);
    motrootdyn_startparentpointxzfit_internalRetail(obj_id, target_pos, nullptr);
}

inline void xzfitStartFromGeometryPoint(int32_t obj, uint8_t* cc, ::manager::GeometryPointer* geo);
inline void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

// Exact port of motrootdyn_startxzfit_from_pendulum (RETAIL MANAGER 0x40270D10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402698B8 -- the fit runs in xzfitStartFromGeometryPoint on a copy of the parent geometry pointer
// UPGRADED: mods -- motrootdyn_startxzfit_from_pendulum is hookable
inline void motrootdyn_startxzfit_from_pendulum(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_from_pendulum, obj, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    alignas(16)::manager::GeometryPointer geo;
    CopyGeometryPointer(&geo, &charClassObj->layout.geometryPointer);
    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->parentLocalOffset[0]);
    xzfitStartFromGeometryPoint(obj, charClass, &geo);
}

// norootdynamics (0x402599f8) — the handler this function tails into.  Declared at NAMESPACE
// scope (never block scope) so MSVC binds the call to charnodeparent_norootdynamics.h's later inline
// definition instead of synthesising a separate non-inline entity and dropping the COMDAT.
namespace collision_handlers {
void norootdynamics(std::int32_t charObj, std::int32_t rootOffset, std::int32_t rootDynMove, std::int32_t useCollFinder,
                    std::int32_t windFlag, std::int32_t withMotion, float interpRatio, float deltaTime,
                    float invDeltaTime);
}  // namespace collision_handlers

// Exact port of norootdynamics_vel (PREVIEW MANAGER 0x40260258)
// UPGRADED: mods -- norootdynamics_vel is hookable
inline void norootdynamics_vel(void* outRoot, void* p1, void* p2, void* p3, void* p4, float interpRatio,
                               float deltaTime, float invDeltaTime, float motionUnused70) {
    AOM_MOD_HOOK(norootdynamics_vel, outRoot, p1, p2, p3, p4, interpRatio, deltaTime, invDeltaTime, motionUnused70);
    using namespace vu0;

    ::manager::LayoutClass* statebytes = GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<std::intptr_t>(outRoot))));

    vec4f offset = load(statebytes->velocity);
    vec4f scaled;
    scaled.x = offset.x * deltaTime;
    scaled.y = offset.y * deltaTime;
    scaled.z = offset.z * deltaTime;
    scaled.w = offset.w;  // .w preserved (vmulbc.xyz.x)

    uint8_t* prevPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(statebytes->prevPosPtr.addr));
    uint8_t* outPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(statebytes->posPtr.addr));
    vec4f prev = load(prevPosPtr);
    vec4f newPos;
    newPos.x = prev.x + scaled.x;
    newPos.y = prev.y + scaled.y;
    newPos.z = prev.z + scaled.z;
    newPos.w = prev.w;  // .w preserved (vadd.xyz)
    store(outPosPtr, newPos);

    // motionUnused70 (f15) is forwarded to norootdynamics, which never reads f15 (RETAIL 0x4025ef80).
    collision_handlers::norootdynamics(
        reinterpret_cast<std::intptr_t>(outRoot), reinterpret_cast<std::intptr_t>(p1),
        reinterpret_cast<std::intptr_t>(p2), reinterpret_cast<std::intptr_t>(p3), reinterpret_cast<std::intptr_t>(p4),
        /*t1 unwritten in this frame, unread there*/ 0, interpRatio, deltaTime, invDeltaTime);
}

// Exact port of seDelayPlay3DTest (PREVIEW MANAGER 0x402D2058)
// UPGRADED: mods -- seDelayPlay3DTest is hookable
// UNRECOVERABLE: the ARITY is undecidable.  The body reads no argument register at all, so
//   every arity from 0 up compiles to these same two instructions and the disassembly cannot
//   choose.  CHOICE: keep the existing 0-argument shape, tie-breaker = it is what every
//   declaration and reference in the tree already assumes (there are no callers to contradict
//   it, and no other declaration of the name exists).
inline int32_t seDelayPlay3DTest() {
    AOM_MOD_HOOK(seDelayPlay3DTest);
    return 0;
}

// Exact port of shadowReInit (RETAIL MANAGER 0x40222F00)
// UPGRADED: mods -- shadowReInit is hookable
inline void shadowReInit() {
    AOM_MOD_HOOK(shadowReInit);
    const int32_t w = ::kernel::getDrawScreenWidth();   // s4
    const int32_t h = ::kernel::getDrawScreenHeight();  // s3

    int32_t off = 0;  // s2
    int32_t i = 1;    // s1
    do {
        --i;  // 40222f44, the getFrameBufferSize jal's delay slot
        const int32_t frameWord = (0x14000 + ::kernel::getFrameBufferSize()) >> 11;  // 40222f48..58
        const int32_t zbufWord = ::kernel::getZBufferAddressFBP();
        const int32_t dc = reinterpret_cast<int32_t&>(shadowDC());
        ::kernel::iosSetDCParam(
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::IosDCObj>(static_cast<std::uint32_t>(dc))->dcArray) +
                off,
            frameWord, zbufWord, w, h);
        off += 400;  // 40222f7c, delay slot
    } while (i >= 0);
}

// Exact port of inWaterEffectInit (RETAIL MANAGER 0x40221CD0)
// (183 instructions,
// UPGRADED: mods -- inWaterEffectInit is hookable
inline void inWaterEffectInit(int32_t reallocBuffer) {
    AOM_MOD_HOOK(inWaterEffectInit, reallocBuffer);
    void** const bufCell =
        ::kernel::ps2mem::ps2ptr<void*>(static_cast<std::uint32_t>(cell::manager::inWaterEffectBuffer));  // 40221d04/08
    const float* const phaseAmp = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(cell::manager::refractBlurSpeedRand));  // 40221d68 s5
    const float* const phaseBias = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(cell::manager::refractBlurSpeed));  // 40221d6c s4
    const float* const ampOffset = &::refractBlurLevel();              // 40221ef4
    const float* const ampScale = &refractBlurLevelRand();             // 40221eec

    if (reallocBuffer != 0) {  // 40221cfc
        // 40221d10 is BEQL: its `lui a0,0x4003` delay slot runs only when the branch is taken
        // (cell null), and 40221d20 repeats that lui on the not-taken path, so both paths
        // reach 40221d24 with a0 = 0x40030000 and the free is the only difference.
        if (*bufCell != nullptr)
            ::kernel::iosFree(*bufCell);                          // 40221d0c/18
        *bufCell = ::kernel::iosMallocAlign(                      // 40221d2c
            static_cast<::kernel::Partition>(::kernel::rootPtn),  // 40221d20/28
            4620, 16);                                            // 40221d24/d30
    }  // 40221d34 sw

    // 40221d38 jumps straight to the bottom test at 40221f50, so both loops are plain
    // `for` loops whose bound is RE-EVALUATED every iteration (the jal is in the test).
    for (int32_t row = 0;                                       // 40221d3c s1=0
         row < ::kernel::getDrawScreenHeight() / 32 + 1;        // 40221f50..f6c
         ++row) {                                               // 40221f4c
        for (int32_t col = 0;                                   // 40221d70 s2=0
             col < ::kernel::getDrawScreenWidth() / 64 + 1;) {  // 40221f24..f40
            // --- 40221d80..40221dcc : record[+20] = 2 * PI * random ---
            {
                const int32_t w = ::kernel::getDrawScreenWidth() / 64;  // 40221d80/da0
                const float r = ::kernel::iosGetRandom();               // 40221d88
                uint8_t* const base = static_cast<uint8_t*>(*bufCell);  // 40221d9c
                const float t = r * 3.14159274f;                        // 40221da4
                InWaterWaveCell* const rec =
                    reinterpret_cast<InWaterWaveCell*>(base + (w * row + row + col) * 28);  // 40221da8..dc4
                rec->phaseX = t + t;                                                        // 40221dac/dcc
            }
            // --- 40221dc8..40221e14 : record[+24] = 2 * PI * random ---
            {
                const int32_t w = ::kernel::getDrawScreenWidth() / 64;  // 40221dc8/de8
                const float r = ::kernel::iosGetRandom();               // 40221dd0
                uint8_t* const base = static_cast<uint8_t*>(*bufCell);  // 40221de4
                const float t = r * 3.14159274f;                        // 40221dec
                InWaterWaveCell* const rec =
                    reinterpret_cast<InWaterWaveCell*>(base + (w * row + row + col) * 28);  // 40221df0..e0c
                rec->phaseY = t + t;                                                        // 40221df4/e14
            }
            // --- 40221e10..40221e70 : record[+12] = (2r - 1) * amp * 0.5 + bias ---
            {
                const int32_t w = ::kernel::getDrawScreenWidth() / 64;  // 40221e10/e38
                const float r = ::kernel::iosGetRandom();               // 40221e18
                float v = r + r;                                        // 40221e20
                const float amp = *phaseAmp;                            // 40221e24
                uint8_t* const base = static_cast<uint8_t*>(*bufCell);  // 40221e34
                const float bias = *phaseBias;                          // 40221e3c
                v = v - 1.0f;                                           // 40221e40
                v = v * amp;                                            // 40221e48
                InWaterWaveCell* const rec =
                    reinterpret_cast<InWaterWaveCell*>(base + (w * row + row + col) * 28);  // 40221e44..e64
                v = v * 0.5f;                                                               // 40221e5c
                v = v + bias;                                                               // 40221e68
                rec->speedX = v;                                                            // 40221e70
            }
            // --- 40221e6c..40221ecc : record[+16], identical shape to +12 ---
            {
                const int32_t w = ::kernel::getDrawScreenWidth() / 64;  // 40221e6c/e94
                const float r = ::kernel::iosGetRandom();               // 40221e74
                float v = r + r;                                        // 40221e7c
                const float amp = *phaseAmp;                            // 40221e80
                uint8_t* const base = static_cast<uint8_t*>(*bufCell);  // 40221e90
                const float bias = *phaseBias;                          // 40221e98
                v = v - 1.0f;                                           // 40221e9c
                v = v * amp;                                            // 40221ea4
                InWaterWaveCell* const rec =
                    reinterpret_cast<InWaterWaveCell*>(base + (w * row + row + col) * 28);  // 40221ea0..ec0
                v = v * 0.5f;                                                               // 40221eb8
                v = v + bias;                                                               // 40221ec4
                rec->speedY = v;                                                            // 40221ecc
            }
            // --- 40221ec8..40221f20 : record[+8] = random * scale + offset ---
            // The `addiu s2,s2,1` at 40221f08 lands BETWEEN the index add at 40221f04 and the
            // store, so the record written is the one for the OLD column.
            {
                const int32_t w = ::kernel::getDrawScreenWidth() / 64;               // 40221ec8/ee8
                const float r = ::kernel::iosGetRandom();                            // 40221ed0
                const float scale = *ampScale;                                       // 40221eec
                const float offset = *ampOffset;                                     // 40221ef4
                float v = r * scale;                                                 // 40221ef8
                const int32_t idx = w * row + row + col;                             // 40221ef0..f04
                ++col;                                                               // 40221f08
                v = v + offset;                                                      // 40221f0c
                uint8_t* const base = static_cast<uint8_t*>(*bufCell);               // 40221f00
                reinterpret_cast<InWaterWaveCell*>(base + idx * 28)->amplitude = v;  // 40221f10..f20
            }
        }
    }
}  // 40221fa4 jr ra
