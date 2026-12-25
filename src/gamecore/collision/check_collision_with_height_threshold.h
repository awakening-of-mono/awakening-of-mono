#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "geo_collision_status.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../player/hang_point_work_struct.h"

// The DldSysUndefSymbol sentinel VALUE read at 0x401846B0/B4, host storage link_globals.cpp.
namespace gamecore {
extern int DldSysUndefSymbol;
}

namespace gamecore {}

// REQUIRED at file scope, and not redundant: the `extern` spellings inside the two bodies below
// precede the inline definition, which is variant A
// of CLAUDE.md's declaration-scope table -- MSVC drops the COMDAT and the name links as UNDEF.
bool isValidCollisionSurface(int32_t collResult);

inline bool isValidCollisionSurface(int32_t collResult);
// Exact port of testCollisionRaysWithBasis (RETAIL GAMECORE 0x4018FAD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401844B0 -- outputs a wall and a grip geometry pointer (a0 / a1) and returns their bits (1 / 2)
// UPGRADED: mods -- testCollisionRaysWithBasis is hookable
inline int testCollisionRaysWithBasis(::manager::GeometryPointer* outWall, ::manager::GeometryPointer* outGrip,
                                      uint8_t* charaObj, uint8_t* rays, int rayCount) {
    AOM_MOD_HOOK(testCollisionRaysWithBasis, outWall, outGrip, charaObj, rays, rayCount);
    using namespace vu0;

    uint8_t* cc = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj)));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    // Both fields hold a 32-bit PS2 ADDRESS (0x40184504 `lw v1,316(s6)`, 0x40184510 `lqc2 vf11,0(v1)`)
    // and the quad is at that address, not at cc+0x13C / cc+0x134.
    const std::uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(ccObj->layout.quatPtr.addr);
    const std::uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(ccObj->layout.posPtr.addr);

    // 0x4018450C `vaddbc.xyz.w vf12,vf0,vf0` -- vf12.xyz = vf0.xyz + vf0.w = 1.0, and vf12.w
    // is never read.  Every later basis term derives from this, so it is NOT {0,0,0,1}.
    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};

    vec4f vf11 = load(quatPtr);

    // 0x40184514/18/1C `vmr32.w vf14/vf15/vf16,vf0` -- lane .w only (= vf0.x = 0); the xyz
    // lanes are written in full below before any read.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x + VF00.x * VF00.x, ACC.y + VF00.y * VF00.y, ACC.z + VF00.z * VF00.z, vf11.w};

    // 0x40184528 `vmadd.xyz vf10,vf11,vf12` -- ACC still holds 0x40184520's product.
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};

    // 0x4018452C `vmul.xyz vf13,vf11,vf10`
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    // 0x40184530 `vopmula.xyz ACC,vf11,vf10` / 0x40184534 `vmaddbc.xyz.w vf15,vf10,vf11`
    // / 0x40184538 `vmsubbc.xyz.w vf16,vf10,vf11`
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};

    // 0x4018453C `vopmula.xyz ACC,vf13,vf12` / 0x40184540 `vmadd.xyz vf17,vf13,vf12`
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};

    // 0x40184544 `vopmula.xyz ACC,vf15,vf12` / 0x40184548 `vmadd.xyz vf15,vf0,vf0`
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x + VF00.x * VF00.x, ACC.y + VF00.y * VF00.y, ACC.z + VF00.z * VF00.z, vf15.w};

    // 0x4018454C `vsub.xyz vf14,vf12,vf17`
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    // 0x40184550..0x40184568: the lane shuffle that transposes the basis into rows.
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // 0x4018456C/70/74 store rows 0..2 at sp+0/16/32; 0x40184578/7C/80 put the position quad
    // with w forced to 1.0 (`vmove.w vf4,vf0`) in row 3 at sp+48.
    alignas(16) std::uint8_t mat[64];
    store(mat + 0x00, vf14);
    store(mat + 0x10, vf15);
    store(mat + 0x20, vf16);
    store(mat + 0x30, vmove_w(load(posPtr), VF00));

    // sp+144 (the hit), sp+208 / sp+272 (checkGeoCollisionStatus's outputs): geometry pointers.
    static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0xC0, 0x10);
    std::uint8_t* const geoPtr = reinterpret_cast<std::uint8_t*>(s_geo);
    ::manager::GeometryPointer* const wallGeo = reinterpret_cast<::manager::GeometryPointer*>(geoPtr + 0x40);
    ::manager::GeometryPointer* const gripGeo = reinterpret_cast<::manager::GeometryPointer*>(geoPtr + 0x80);

    int result = 0;          // s5
    const float one = 1.0f;  // f20

    for (int remaining = rayCount; remaining != 0; --remaining, rays += 0x20) {
        const float* ray = reinterpret_cast<const float*>(rays);

        // 0x401845A8..0x40184600: the two endpoints, each widened to {x,y,z,1.0}.  The
        // ld/sd churn through sp+112..143 is the integer-register transfer the EE compiler
        // uses to build an aligned quad; sp+96 and sp+112 end up holding exactly these.
        alignas(16) std::uint8_t srcA[16];
        alignas(16) std::uint8_t srcB[16];
        store(srcA, vec4f{ray[0], ray[1], ray[2], one});
        store(srcB, vec4f{ray[3], ray[4], ray[5], one});

        // 0x40184604..0x40184628 and 0x4018462C..0x40184654: row-vector x 4x4, both endpoints,
        // into sp+64 (s8) and sp+80 (s7).
        alignas(16) std::uint8_t dstA[16];
        alignas(16) std::uint8_t dstB[16];
        {
            vec4f row0 = load(mat + 0x00);
            vec4f row1 = load(mat + 0x10);
            vec4f row2 = load(mat + 0x20);
            vec4f row3 = load(mat + 0x30);
            vec4f v = load(srcA);
            vec4f acc = vmulabc_x(row0, v);
            acc = vmaddabc_y(acc, row1, v);
            acc = vmaddabc_z(acc, row2, v);
            store(dstA, vmaddbc_w(acc, row3, v));
        }
        {
            vec4f row0 = load(mat + 0x00);
            vec4f row1 = load(mat + 0x10);
            vec4f row2 = load(mat + 0x20);
            vec4f row3 = load(mat + 0x30);
            vec4f v = load(srcB);
            vec4f acc = vmulabc_x(row0, v);
            acc = vmaddabc_y(acc, row1, v);
            acc = vmaddabc_z(acc, row2, v);
            store(dstB, vmaddbc_w(acc, row3, v));
        }

        // 0x40184658..0x40184678, six arguments: a3 is the reloc's gcGlobalVar+0x2AC
        // (sym#449, sect=5, symBase=0x40209000), t0 the sect=1 code address 0x40184EA0, and
        // t1 = 0 at 0x40184660.
        if (::gamecore::SCRGetCollisionCallBack(reinterpret_cast<::manager::GeometryPointer*>(geoPtr),
                                                reinterpret_cast<uint64_t*>(dstA), reinterpret_cast<uint64_t*>(dstB),
                                                reinterpret_cast<uint8_t*>(&gcGlobal()->worldColiGroup),
                                                reinterpret_cast<void*>(&isValidCollisionSurface), nullptr) == 0) {
            continue;  // 0x4018467C -> 0x40184774
        }

        const std::uint8_t* nodeRef = rays + 0x18;
        const std::uint32_t packed = *reinterpret_cast<const std::uint32_t*>(nodeRef);
        std::uint32_t container = 0;
        const std::uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        if (offset != 0) {
            container = *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<std::uintptr_t>(nodeRef) - offset);
        }
        std::uint32_t entryAddr = 0;  // s0, 0x401846E0
        if (container != 0 && container != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)) {
            const ::kernel::SheetHeader* obj = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(container);
            const std::uint32_t index =
                (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            // 0x401846D0 `mult v1,v1,v0` is the R5900 three-operand form: v1 = index * stride.
            entryAddr = obj->dataAdrs + index * obj->type->recordSize;  // 0x401846D8 `addu s0,a0,v1`
        }

        if (entryAddr == 0) {
            const std::uint32_t status =
                checkGeoCollisionStatus(wallGeo, gripGeo, reinterpret_cast<::manager::GeometryPointer*>(geoPtr),
                                        reinterpret_cast<uintptr_t>(cc), 1);
            if ((status & 4) != 0) {
                ::manager::CopyGeometryPointer(outWall, wallGeo);
                result |= 1;
            }
            if ((status & 2) != 0) {
                ::manager::CopyGeometryPointer(outGrip, gripGeo);
                result |= 2;
            }
            continue;
        }

        // 0x8000 << 31 = 1<<46 in both lanes (`dsll`, not `dsll32`).
        if (::gamecore::IsGeoColStatus(reinterpret_cast<uint64_t>(geoPtr), 0x8000ULL << 31, 0x8000ULL << 31) == 0)
            continue;
        ::manager::CharaCtrlSetScriptCtrlStatus(charaObj, ::kernel::ps2mem::ps2ptr<const std::uint32_t>(entryAddr)[1]);
    }

    return result;
}

inline bool isValidCollisionSurface(int32_t collResult);
// Exact port of checkCollisionWithHeightThreshold (RETAIL GAMECORE 0x4018F930)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40184348 -- the hit lands in a local; a wall copies to work +0x70 (bit 1), a grip to +0xB0 (bit 2)
// UPGRADED: mods -- checkCollisionWithHeightThreshold is hookable
inline void checkCollisionWithHeightThreshold(uint8_t* param1, uint8_t* param2, uint8_t* param3, uint8_t* param4) {
    AOM_MOD_HOOK(checkCollisionWithHeightThreshold, param1, param2, param3, param4);
    using namespace vu0;
    ::gamecore::HangPointWork* const hang = reinterpret_cast<::gamecore::HangPointWork*>(param2);

    // Get entity context
    uint8_t* context = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(param1)));
    ::manager::CharacterClass* const contextObj = reinterpret_cast<::manager::CharacterClass*>(context);

    // Initialize stack vector from global data
    uint8_t stackInit[16];
    std::uint32_t* focusRec = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_PLAYER_HAND_SUB_START")));
    uint32_t param = focusRec[2];  // 0x40184390 `lw a2,8(v1)`
    ::manager::GetCharacterClassMotionInterpNodePosition(reinterpret_cast<float*>(stackInit), contextObj,
                                                         static_cast<std::int32_t>(param));

    // Check state flag
    int32_t stateFlag = static_cast<int32_t>(hang->groundLinked);

    if (stateFlag != 0) {
        // Extract collision position
        uint8_t stackPos[16];
        ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(stackPos), &hang->groundGeometry);

        // Compare Y components with threshold
        float posY = *reinterpret_cast<float*>(stackPos + 4);
        float refY = *reinterpret_cast<float*>(stackInit + 4);

        const float yThreshold = 0x1.9999980000000p-4;  // 0x3dcccccc
        float adjustedY = posY - yThreshold;

        if (adjustedY < refY) {
            // Y below threshold - return early
            return;
        }
    }

    // VU0: scale direction vector by 1.3
    const float scaleFactor = 1.3f;  // 0x3fa66666
    vec4f direction = load(param4);
    // 0x401843ec `vmulbc.xyz.x vf5,vf5,vf6` -- xyz only, so .w survives from the direction
    // quad; the scalar reaches the VU in vf6.x (0x401843e8 `qmtc2 v1,vf6`).
    vec4f scaled = vmulbc_xyz_x(direction, vec4f{scaleFactor, 0.0f, 0.0f, 0.0f});

    uint8_t stackScaled[16];
    store(stackScaled, scaled);

    // VU0: add scaled vector to stackInit
    vec4f init = load(stackInit);
    // 0x40184400 `vadd.xyz vf5,vf5,vf6` -- xyz only.
    vec4f sum = vadd_xyz(init, scaled);

    uint8_t stackSum[16];
    store(stackSum, sum);

    static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0xC0, 0x10);
    std::uint8_t* const hitGeo = reinterpret_cast<std::uint8_t*>(s_geo);                                       // sp+64
    ::manager::GeometryPointer* const wallGeo = reinterpret_cast<::manager::GeometryPointer*>(hitGeo + 0x40);  // sp+128
    ::manager::GeometryPointer* const gripGeo = reinterpret_cast<::manager::GeometryPointer*>(hitGeo + 0x80);  // sp+192
    if (::gamecore::SCRGetCollisionCallBack(
            reinterpret_cast<::manager::GeometryPointer*>(hitGeo), reinterpret_cast<uint64_t*>(stackInit),
            reinterpret_cast<uint64_t*>(stackSum), reinterpret_cast<uint8_t*>(&gcGlobal()->worldColiGroup),
            reinterpret_cast<void*>(&isValidCollisionSurface), nullptr) == 0)
        return;

    const std::uint32_t kind =
        checkGeoCollisionStatus(wallGeo, gripGeo, reinterpret_cast<::manager::GeometryPointer*>(hitGeo),
                                reinterpret_cast<uintptr_t>(context), 1);
    if (kind == 2) {
        std::uint32_t* rec = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerHandGripSub")));
        ::manager::CharaCtrlSetScriptCtrlStatus(param1, rec[1]);
        hang->gripFlags |= 2;  // the jal's delay slot
        ::manager::CopyGeometryPointer(&hang->gripGeometry, gripGeo);
    } else if (kind == 4) {
        std::uint32_t* rec = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerEdgeGripSub")));
        ::manager::CharaCtrlSetScriptCtrlStatus(param1, rec[1]);
        hang->gripFlags |= 1;
        ::manager::CopyGeometryPointer(&hang->wallGeometry, wallGeo);
    }
}

// Exact port of checkdist (PREVIEW GAMECORE 0x40184E58):
// UPGRADED: mods -- checkdist is hookable
inline bool checkdist(float* ioBestDist, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(checkdist, ioBestDist, geo);
    uint8_t stackBuf[16];
    ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(stackBuf), geo);

    float negHeight = -(*reinterpret_cast<float*>(stackBuf + 4));
    float bestDist = *ioBestDist;

    if (negHeight < bestDist) {
        *ioBestDist = negHeight;
        return true;
    }
    return false;
}
