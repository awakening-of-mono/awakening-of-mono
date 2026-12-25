#pragma once
#include "player_loop_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
namespace player_start_re {

// Exact port of checkPlayerObjectDistanceCollision (RETAIL GAMECORE 0x40174890)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016CC68 -- world gcGlobalVar +0x230, depths +0x34 / +0x38, and a second probe 1.0 below the hit must also miss before Dive
// UPGRADED: mods -- checkPlayerObjectDistanceCollision is hookable
inline void checkPlayerObjectDistanceCollision(std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(checkPlayerObjectDistanceCollision, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    namespace L = plh_link;
    using namespace vu0;
    const std::uint64_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    ::manager::CharacterClass* cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
    std::uint32_t mode = cc->controlMode;
    std::uint32_t mJump = resolveImport("ControlMode_PLAYER_JUMP");
    std::uint32_t mFall = resolveImport("ControlMode_PLAYER_RUN_FALL");
    if (mode != (mJump ? rd32(mJump) : 0) && mode != (mFall ? rd32(mFall) : 0))
        return;

    ::gamecore::PlayerEditWorkInitData* pd = aiwork->editWorkInitData.get();
    const std::uint8_t* gcWorld = reinterpret_cast<uint8_t*>(&gcGlobal()->worldColiGroup);

    // probe = YUnitVector * (-*(pd+0x34)) ; then += feet pos *(lc+0x134).
    float down = -pd->playerDiveHeightMax;  // neg.s
    alignas(16) std::uint8_t probe[16];  // sp+0x00
    {
        vec4f up = load(reinterpret_cast<const std::uint8_t*>(YUnitVector));  // vf5
        vec4f scaled = vmulbc_xyz_x(up, qmtc2(down));                         // vmulbc.xyz.x
        ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        vec4f feet = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(lc->posPtr.addr)));
        vec4f sum = vadd(scaled, feet);  // vadd.xyzw vf7,vf5,vf6
        store(probe, sum);               // sqc2 -> sp+0
    }
    *reinterpret_cast<float*>(probe + 0xc) = 1.0f;  // swc1 f0(1.0),0xc(sp)

    alignas(16) std::uint8_t outBlk[0x60];  // sp+0x10 out-buffer (CheckUnder writes hit pos into +0x40 => sp+0x50)
    std::memset(outBlk, 0, sizeof(outBlk));
    ::manager::LayoutClass* lc1 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    std::int64_t under = L::CheckUnderVariableXZSurface(
        outBlk, reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(lc1->posPtr.addr)), probe, gcWorld);
    if (under == 0)
        return;

    // surface hit position lives at sp+0x50 = outBlk + 0x40.
    const std::uint8_t* hitPos = outBlk + 0x40;
    ::manager::LayoutClass* lc2 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    vec4f a = load(hitPos);  // vf5 = sp+0x50
    vec4f b = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(lc2->posPtr.addr)));  // vf6
    vec4f diff = vsub(a, b);                                                                               // vf7
    float dist = vsqrt(dot3(diff, diff));  // vsqrt Q,vf7w

    float thr = pd->playerDiveHeightMin;
    thr = thr * thr;  // mul.s f0,f0,f0
    if (!(thr < dist))
        return;  // c.olt.s f0,f1; bc1f -> end

    ::manager::LayoutClass* lc3 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    // sp+0x70 collision out-block, in the low-4GB arena: CopyGeometryPointer takes it as a 4-byte word.
    static thread_local const std::uintptr_t s_collOut = ::kernel::ps2mem::createPartition(0x40, 0x10);
    ::manager::GeometryPointer* const collOut = reinterpret_cast<::manager::GeometryPointer*>(s_collOut);
    std::memset(collOut, 0, 0x40);
    std::int64_t hit = ::gamecore::SCRGetCollision(
        collOut,                                                                 // a0 = sp+0x70 (out)
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(lc3->posPtr.addr)),  // a1 = feet
        const_cast<std::uint8_t*>(hitPos),                                       // a2 = s1 = sp+0x50
        const_cast<std::uint8_t*>(gcWorld));                                     // a3 = gcGlobalVar+0x230
    if (hit != 0)
        return;
    // sp+0xB0: the hit point 1.0 lower (lq/sq copy, then y -= 1.0).
    alignas(16) std::uint8_t below[16];
    std::memcpy(below, hitPos, 16);
    *reinterpret_cast<float*>(below + 4) = *reinterpret_cast<const float*>(below + 4) - 1.0f;
    hit = ::gamecore::SCRGetCollision(collOut, const_cast<std::uint8_t*>(hitPos), below,
                                      const_cast<std::uint8_t*>(gcWorld));
    if (hit == 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerDive", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }
}

// Exact port of findNearestObject3D (RETAIL GAMECORE 0x40174450)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016C858 -- character class / work offsets; the item and fruit groups are gcGlobalVar +0x2A4 / +0x2A0
// UPGRADED: mods -- findNearestObject3D is hookable
inline void findNearestObject3D(std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(findNearestObject3D, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    namespace L = plh_link;
    using namespace vu0;
    const std::uint64_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    // .rodata 0x40230894 holds 0x7FFFFFFF, the R5900 max float; NaN as a host float.
    float minDist = 3.4028235e38f;
    std::uint32_t winner = 0;

    // --- sweep 1: item group (gcGlobalVar+0x2a4) ---
    {
        std::int32_t node = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->itemObjGroup)));
        std::uint32_t lastT = 0;
        while (node != 0) {
            std::uint32_t t = static_cast<std::uint32_t>(node);  // node->obj folded into the host iterator
            lastT = t;
            float d;  // vf5=test, vf6=obj (order: test-obj)
            {
                ::manager::LayoutClass* la =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
                ::manager::LayoutClass* lb =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t)))));
                vec4f pa = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(la->posPtr.addr));
                vec4f pb = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(lb->posPtr.addr));
                const vec4f dv = vsub(pa, pb);
                d = dv.x * dv.x + dv.y * dv.y + dv.z * dv.z;
            }
            if (d < 1.0f && d < minDist) {
                minDist = d;
                winner = t;
            }
            node = ::kernel::isysGroupForNext(node);
        }
        if (lastT != 0)
            ::kernel::isysGroupForExit(static_cast<std::int32_t>(lastT));
    }
    if (winner != 0) {
        aiwork->itemCurrent = static_cast<std::int32_t>(winner);
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerItemPickUp",
                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // tail
        return;
    }

    // --- sweep 2: fruit group (gcGlobalVar+0x2a0), landed fruit only ---
    std::uint32_t fruitLand = resolveImport("ControlMode_FRUIT_LAND");
    std::uint32_t gexTail = resolveImport("ControlMode_GEX_TAIL_DEATH");
    std::uint32_t fruitLandV = fruitLand ? rd32(fruitLand) : 0;
    std::uint32_t gexTailV = gexTail ? rd32(gexTail) : 0;
    {
        std::int32_t node = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->fruitObjGroup)));
        std::uint32_t lastT = 0;
        while (node != 0) {
            std::uint32_t t = static_cast<std::uint32_t>(node);
            lastT = t;
            ::manager::LayoutClass* lc =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t)));
            if (lc->collisionEnable != 0) {  // lb +0x1b8
                std::uint32_t m =
                    ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t))))))
                        ->controlMode;
                if (m == fruitLandV || m == gexTailV) {
                    float d;
                    {
                        ::manager::LayoutClass* la = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
                        ::manager::LayoutClass* lb = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(t)))));
                        vec4f pa = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(la->posPtr.addr));
                        vec4f pb = load(::kernel::ps2mem::ps2ptr<const std::uint8_t>(lb->posPtr.addr));
                        const vec4f dv = vsub(pa, pb);
                        d = dv.x * dv.x + dv.y * dv.y + dv.z * dv.z;
                    }
                    if (d < 1.0f && d < minDist) {
                        minDist = d;
                        winner = t;
                    }
                }
            }
            node = ::kernel::isysGroupForNext(node);
        }
        if (lastT != 0)
            ::kernel::isysGroupForExit(static_cast<std::int32_t>(lastT));
    }
    if (winner != 0) {
        aiwork->itemCurrent = static_cast<std::int32_t>(winner);
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerFruitPickUp", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }
}
}  // namespace player_start_re
}  // namespace gamecore
