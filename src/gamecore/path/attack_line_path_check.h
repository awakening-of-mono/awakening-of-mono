#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZDirVector
#include "../../manager/geometry/layout_class_struct.h"
#include "user_path_work_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../boss/boss_chara_work_struct.h"

namespace manager {
inline int32_t CheckCollisionInsideOfSurfaceXZ(uint64_t* out, int32_t obj, const float* point);
}  // namespace manager

namespace gamecore {

void* GetSCRCharaAIWorkPtr(void* obj);
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
extern int32_t DldSysUndefSymbol;
inline void execPointListSort(void* pathWork, void* list, void* pos);
inline std::int32_t getNearPoint(void* pathWork, std::int32_t mode, std::int32_t* outPointIdx, std::int32_t* outAreaIdx,
                                 void* list, void* refPos, std::int32_t searchMode, std::int32_t pass);
inline intptr_t widePathCollisionDirect(float pathHalfWidth, std::uint8_t* work, void* startPosVoid, void* endPosVoid,
                                        std::int32_t rayCount, std::int32_t rayByRealCol, std::int32_t dbConfig);

// Exact port of checkAttackLinePath (RETAIL GAMECORE 0x401CC730)
// Name invented: not in the binary
// Builds the five attack-line points (rotation step * PI/16 around the target, at the AI work's four
// line lengths), optionally checks them against the character's facing, rejects a line whose first
// point lies inside the excluded surface, sweeps the four segments with the path work's wide ray and
// finally needs a reachable path point.  The points are published to attackPos up front when
// publishFirst is set, otherwise only on success.
inline bool checkAttackLinePath(void* ctx, bool publishFirst, const std::uint32_t* surfaceDef) {
    using namespace vu0;

    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(ctx));
    std::uint8_t* const ctrl = reinterpret_cast<std::uint8_t*>(getSCRDataCtrlWork(ctx));
    ::gamecore::UserPathWork* const ctrlPath = reinterpret_cast<::gamecore::UserPathWork*>(ctrl);
    ::gamecore::SCRDataCtrlWork* const ctrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrl);
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<std::uint8_t*>(ctx));

    const std::uint32_t steps = aiWork->tblIdx;
    float stepF;
    if (static_cast<std::int32_t>(steps) >= 0) {
        stepF = static_cast<float>(static_cast<std::int32_t>(steps));
    } else {
        stepF = static_cast<float>(static_cast<std::int32_t>((steps >> 1) | (steps & 1u)));
        stepF = stepF + stepF;
    }
    alignas(16) float rot[16];                                                              // sp+96
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rot), stepF * 0.19634954f);  // 0x3E490FDA

    const vec4f z = load(::ZDirVector);
    vec4f acc = vmulabc_x(load(&rot[0]), z);
    acc = vmaddabc_y(acc, load(&rot[4]), z);
    acc = vmaddabc_z(acc, load(&rot[8]), z);
    const vec4f fwd = vmaddbc_w(acc, load(&rot[12]), z);  // sp+0
    store(aiWork->attackDir, fwd);

    // sp+16..sp+95: five points; the middle one (sp+48) is the target position at height 22.5.
    alignas(16) std::uint8_t pts[80];
    const std::uint8_t* const target =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(ctrlObj->playerLayout->posPtr.addr));
    vec4f centre = load(target);
    centre.y = 22.5f;
    store(pts + 32, centre);
    auto point = [&](int slot, float scale, float y) {
        vec4f p = vmul(fwd, vec4f{scale, scale, scale, scale});
        p.x += centre.x;
        p.y += centre.y;
        p.z += centre.z;
        p.y = y;
        p.w = 1.0f;
        store(pts + slot * 16, p);
    };
    point(0, -aiWork->attackParam0[0], aiWork->attackParam0[2]);
    point(1, -aiWork->attackParam0[1], aiWork->attackParam0[3]);
    point(3, aiWork->attackParam1[1], aiWork->attackParam1[0]);
    point(4, aiWork->attackParam1[2], aiWork->attackParam0[3]);

    const std::uint8_t* const pos =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(layout->posPtr.addr));
    std::uint32_t minDotBits = 0xbf708fb2u;  // -0.94
    float minDot;
    std::memcpy(&minDot, &minDotBits, 4);

    if (publishFirst) {
        std::memcpy(aiWork->attackPos, pts, 80);

        vec4f toFirst = vsub(load(pts), load(pos));
        toFirst.y = 0.0f;
        toFirst = normalize3(toFirst);
        if (dot3(fwd, toFirst) < minDot) {
            return false;
        }

        // The character's forward axis from its quaternion, flattened.
        const vec4f q =
            load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(layout->quatPtr.addr)));
        const vec4f sq = vmul(q, q);
        vec4f r = vmr32(q);
        const vec4f m1 = vmul(r, q);
        r = vmr32(r);
        const vec4f m2 = vmul(r, q);
        vec4f facing;
        facing.z = (VF00.z - sq.x) - sq.y;
        facing.y = m1.y + m1.w;
        facing.x = m2.x - m2.y;
        facing.w = VF00.w - VF00.w;
        const float two = VF00.w + VF00.w;
        facing.x *= two;
        facing.y *= two;
        facing.z *= two;
        facing.z += VF00.w;
        facing.y = 0.0f;
        facing = normalize3(facing);

        vec4f d = vsub(load(pts), load(pos));
        const float distXZ = vsqrt(d.x * d.x + d.z * d.z);
        if (distXZ < 20.0f) {
            if (dot3(fwd, facing) < minDot) {
                return false;
            }
            if (dot3(toFirst, facing) < minDot) {
                return false;
            }
        }
    }

    const std::uint32_t packed = *surfaceDef;
    const std::uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    std::int32_t def = 0;
    if (back != 0) {
        def = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::uint8_t*>(surfaceDef) - back);
    }
    std::uint32_t surface = 0;
    if (def != 0 && def != DldSysUndefSymbol) {
        surface = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(def))->dataAdrs;
    }
    if (surface != 0) {
        const std::int32_t obj = *::kernel::ps2mem::ps2ptr<std::int32_t>(
            static_cast<std::uint32_t>(static_cast<std::uintptr_t>(surface) + 8));
        if (obj != 0) {
            std::uint64_t out[2];
            if (::manager::CheckCollisionInsideOfSurfaceXZ(out, obj, reinterpret_cast<const float*>(pts)) != 0) {
                return false;
            }
        }
    }

    std::uint8_t* const pathWork = reinterpret_cast<std::uint8_t*>(&aiWork->scrDataCtrlWork10);
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
    for (int i = 0; i < 4; ++i) {
        if (widePathCollisionDirect(pathWorkObj->pathRayWideDist, pathWork, pts + i * 16, pts + (i + 1) * 16,
                                    pathWorkObj->pathRayWide, 1, 1) != 0) {
            return false;
        }
    }

    execPointListSort(ctrl, reinterpret_cast<std::uint8_t*>(&ctrlPath->sortedListCount), pts);
    std::int32_t nearPointIdx = 0;
    std::int32_t nearAreaIdx = 0;
    if (getNearPoint(ctrl, 0, &nearPointIdx, &nearAreaIdx, reinterpret_cast<std::uint8_t*>(&ctrlPath->sortedListCount),
                     pts, 1, 1) == 0) {
        return false;
    }
    if (!publishFirst) {
        std::memcpy(aiWork->attackPos, pts, 80);
    }
    return true;
}

}  // namespace gamecore
