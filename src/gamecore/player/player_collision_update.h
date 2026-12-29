#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp (low-RAM shadow)
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
uint64_t GetGeometryPointerCharColAttr(const void* geo);                            // 0x40242F60
}
namespace gamecore {
std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);  // 0x40111608
struct ColCont2;
inline bool aom_netPuppetGround(ColCont2* work, std::uint32_t obj);  // link/bridges/net_colossus.h
}

namespace gamecore {
namespace player_collupd_re {

// gcGlobalVar (XFF sym 449 sect5 +0x210) native base.
static constexpr uint32_t GC_GLOBALVAR = cell::gamecore::gcGlobalVar;

inline void MVHIST_Update(uint32_t work, uint32_t obj) {
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

    ::gamecore::MvHist* const hist = ps2ptr<::gamecore::MvHist>(work);

    // sq zero,0(work+0xB40)
    *reinterpret_cast<uint64_t*>(&hist->averageVelocity[0]) = 0;
    *reinterpret_cast<uint64_t*>(&hist->averageVelocity[2]) = 0;

    const int32_t idx = hist->writeIdx;
    const float w = gcGlobal()->gameDelta;  // weight constant

    hist->weightRing[idx] = w;

    // orient row (lc+0x30) * weight -> vecRing[idx] (xyz scaled, w forced to 1.0)
    uint8_t* const orientRow = reinterpret_cast<uint8_t*>(&lc->velocity[0]);
    float* const vecSlot = hist->velocityRing[idx];
    for (int j = 0; j < 3; ++j)
        vecSlot[j] =
            *::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<uintptr_t>(orientRow) + static_cast<uint32_t>(j) * 4u) *
            w;
    vecSlot[3] = 1.0f;  // vmove.w vf6,vf0 (vf0.w=1.0)

    // posRing[idx] = *(*(lc+0x134))  (16-byte position vec4 copy)
    std::memcpy(hist->positionRing[idx], ps2ptr<uint8_t>(lc->posPtr.addr), 16);

    // accum = SUM(vecRing[i]); total = SUM(weights[i]) over all 90 entries.
    float acc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float total = 0.0f;
    for (int i = 0; i < 90; ++i) {
        for (int j = 0; j < 4; ++j)
            acc[j] += hist->velocityRing[i][j];
        total += hist->weightRing[i];
    }

    // accum = accum / total  (vmulbc.xyzw.x by 1/total), accum.w forced to 1.0.
    const float inv = ::vu0::ps2_div(1.0f, total);  // div.s f0,f0,f1 (unguarded, faithful)
    hist->averageVelocity[0] = acc[0] * inv;
    hist->averageVelocity[1] = acc[1] * inv;
    hist->averageVelocity[2] = acc[2] * inv;
    hist->averageVelocity[3] = 1.0f;  // vmove.w vf6,vf0

    // advance ring index
    const int32_t next = (idx + 1 < 90) ? (idx + 1) : 0;  // slti v1,v0,90
    hist->writeIdx = next;
}

// Exact port of ColCont_Update (RETAIL GAMECORE 0x4015EA78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40157FC8 -- character class offsets
// UPGRADED: mods -- ColCont_Update is hookable
inline void ColCont_Update(uint32_t work, uint32_t obj, bool colFlag) {
    AOM_MOD_HOOK(ColCont_Update, work, obj, colFlag);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    const uint32_t ctrl = static_cast<uint32_t>(lc->hasGeometryPointer);  // *(lc+0x124)
    const float w = gcGlobal()->gameDelta;                                // weight constant

    if (ctrl != 0) {
        ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
        ps2ptr<::gamecore::ColCont>(work)->colStatus = cc->parentColAttr;  // ld v1,1664(cc); sd v1,0(work)
        return;
    }

    // ctrl == 0: decay branch.
    ::gamecore::ColCont* const colCont = ps2ptr<::gamecore::ColCont>(work);
    const float statusTime = ::vu0::ps2_fadd(colCont->colStatusTime, w);  // add.s f2,f0,f1
    colCont->colStatusTime = statusTime;                                  // swc1 f2,8(work)  (bne delay slot — always)
    if (colFlag)
        return;  // bne s2,zero,done

    const float statusTime2 = ::vu0::ps2_fadd(statusTime, w);  // add.s f0,f2,f0  (f0=weightConst again)
    colCont->colStatusTime = statusTime2;                      // swc1 f0,8(work)  (bc1f delay slot — always)
    if (!(0.5f < statusTime2))
        return;  // c.olt.s f1(0.5),f0 ; bc1f done

    colCont->colStatus = 0;         // sd zero,0(work)
    colCont->colStatusTime = 0.0f;  // sw zero,8(work)
}

// Exact port of ColCont2_Update (RETAIL GAMECORE 0x4015E5C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40157B90 -- ColCont2 offsets; keeps the previous attribute at +8, skips the update while standing on the gcGlobalVar+0x2B4 object unmounted, and times the attribute's bit 0 at +0x24
// UPGRADED: online -- the ground of another player is what its own machine says
// UPGRADED: mods -- ColCont2_Update is hookable
inline void ColCont2_Update(uint32_t workAddr, uint32_t obj) {
    AOM_MOD_HOOK(ColCont2_Update, workAddr, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::ColCont2* const work = ps2ptr<::gamecore::ColCont2>(workAddr);
    if (::gamecore::aom_netPuppetGround(work, obj))
        return;
    const std::int32_t horse = ::gamecore::nico_GetPlayerCharacterRidingHorseObject(static_cast<uint64_t>(obj));
    const uint32_t horseObj = static_cast<uint32_t>(static_cast<uint64_t>(static_cast<int64_t>(horse)));
    const uint32_t target = (horse != 0) ? horseObj : obj;  // movn s3,s2,s2
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)))));
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target))))));

    bool update = true;
    if (static_cast<uint32_t>(lc->hasGeometryPointer) != 0) {
        ::manager::GeometryPointer* const geo = &lc->geometryPointer;
        const uint64_t attr = ::manager::GetGeometryPointerCharColAttr(geo);
        const uint32_t standOn = static_cast<uint32_t>(::manager::GetGeometryPointerObject(geo));
        if (target != horseObj && standOn == static_cast<uint32_t>(::gamecore::SCRGetFirstObj(static_cast<uint32_t>(
                                                 reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))))) {
            update = false;
        }
        if (update) {
            const uint32_t linked = work->linkActive;
            work->eventAttr = attr;
            work->colStatus = attr;
            if (linked != 0) {
                work->parentObj = 0;
                work->linkActive = 0;
                ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(work->twoWayLink)));
            }
            ::manager::LayoutClass* const lc2 =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)))));
            const uint32_t gp = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&lc2->geometryPointer));
            work->parentObj = gp;
            if (gp != 0) {
                uint8_t* const lc3 = reinterpret_cast<uint8_t*>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(gp))));
                ::manager::AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                 lc3 + offsetof(::manager::LayoutClass, vColLinks))),
                                             static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(work->twoWayLink)));
                work->linkActive = 1;
            }
        }
    } else if (cc->waterIn != 0) {
        // --- no collision-control context: downward ray probe ---
        const uint32_t posPtr = lc->posPtr.addr;
        // rayBase = *(vec4)0x4022FB70 = (0,-500,0,1); only xyz is added, w stays rayBase.w.
        float rb[4], pos[4];
        for (int j = 0; j < 4; ++j) {
            rb[j] = colCont2RayBase()[j];
            pos[j] = *ps2ptr<float>(posPtr + static_cast<uint32_t>(j) * 4u);
        }
        float ray[4] = {rb[0] + pos[0], rb[1] + pos[1], rb[2] + pos[2], rb[3]};
        int32_t out[20] = {0};  // sp+16..sp+95

        const int64_t r = ::manager::ClipCollisionDirect(
            out, reinterpret_cast<float*>(static_cast<uintptr_t>(posPtr)), ray,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)));
        if (r == 0) {
            work->colStatus = 0;
        } else {
            work->colStatus = ::manager::GetGeometryPointerCharColAttr(out);
        }
        const uint32_t linked = work->linkActive;
        work->eventAttr = work->colStatus;
        work->parentObj = 0;
        if (linked != 0) {
            work->linkActive = 0;
            ::manager::DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(work->twoWayLink)));
        }
    }

    if ((work->colStatus & 1u) != 0) {
        work->colStatusTime = work->colStatusTime + gcGlobal()->gameDelta;
    } else {
        work->colStatusTime = 0.0f;
    }
}

}  // namespace player_collupd_re
}  // namespace gamecore
