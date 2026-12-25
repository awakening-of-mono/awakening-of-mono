#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../ui/map_work_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

// Forward declaration for manager namespace function used below
namespace manager {
// Body: manager/tex/tex_animation_one.h
float texAnimationOne(int32_t handle, float param2, float param3);
}

// Exact port of animateSplinePath (RETAIL GAMECORE 0x401CE0B8), unnamed FUN_40169420
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40169420 -- map work fields at the retail offsets
// UPGRADED: mods -- animateSplinePath is hookable
// The pause map's travel trail: draws the sprite-log ring (.bss 0x4024D3B0, 1440 records of
// {s16 x, s16 y, s16 z, u16 flags}; tail/head words at 0x4022E010/0x4022E014) as a textured
// strip. Every gl* callee is MANAGER's own GL-style GS layer, reached by name through its import.
inline void animateSplinePath(::gamecore::MapWork* obj, int32_t flag, float r, float g, float b, float a) {
    AOM_MOD_HOOK(animateSplinePath, obj, flag, r, g, b, a);
    using namespace vu0;
    const int32_t* const logIdx =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::gamecore::sprLogTail));
    const int32_t* const logWide = &mapLogDispMode();
    constexpr std::uintptr_t kLog = cell::gamecore::sprLogWork;  // .bss + 0x7280

    int32_t idx = logIdx[1];
    const int32_t mop =
        static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::texSearchMopByName(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strDotLine16))))));
    float v = gcGlobal()->systemTime * 0.19999999f;
    if (logIdx[1] == logIdx[0])
        return;

    v -= static_cast<float>(::vu0::ps2_cvt_w_s(v));
    ::kernel::iosDlPushLayer(obj->drawLayer + 1);
    ::manager::texTransRequest(mop, 0, 0);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 0);
    ::kernel::gsRegEnd();
    ::glDisable(9);
    ::glDisable(1);
    if (flag != 0 && a == 1.0f)
        ::glEnable(7);
    else
        ::glDisable(7);
    ::glEnable(0);
    ::glEnable(3);
    ::manager::glBegin(2);

    float color[4] = {r, g, b, a};  // sp+0x00
    ::manager::glBlendFunc(5, 6);
    float prevZ = 0.0f;  // f25
    ::glColor4fv(color);

    if (*logWide == 0) {
        float x = obj->posX * obj->scaleX;
        float y = -obj->posZ * obj->scaleZ;
        const float dy = obj->posY * -0.0669999942f;
        x = x * 0.099999994f;
        y = y * 0.099999994f;
        x = obj->zoom * x;
        y = y + dy;
        y = obj->zoom * y;
        ::manager::glTexCoord2f(prevZ, v);
        x += obj->originScreenX;
        y += obj->originScreenY;
        ::manager::glVertex2f(x + obj->panX, y + obj->panY);
    }
    idx--;
    if (idx < 0)
        idx = 1439;
    prevZ = -obj->posZ;
    float prevX = obj->posX;

    if (idx != logIdx[0]) {
        int32_t count = 0;  // s7
        for (;;) {
            std::int32_t raw[4];  // sp+0x20
            std::memset(raw, 0, 16);
            const ::gamecore::SprLogWorkEntry* const rec =
                reinterpret_cast<const ::gamecore::SprLogWorkEntry*>(kLog + static_cast<std::uint32_t>(idx) * 8u);
            raw[0] = rec->posX;
            raw[1] = rec->posY;
            raw[2] = rec->posZ;
            std::int32_t fixed[4] = {raw[0], raw[1], raw[2], raw[3]};  // sp+0x10
            color[3] = color[3] - ((*logWide != 0) ? 0.000694444403f : 0.01f);
            if (color[3] < 0.0f)
                color[3] = 0.0f;
            ::glColor4fv(color);
            for (int i = 0; i < 3; ++i)
                if (fixed[i] & 0x8000)
                    fixed[i] |= static_cast<std::int32_t>(0xFFFF0000u);
            const vec4i vi = {fixed[0], fixed[1], fixed[2], fixed[3]};
            const vec4f f12 = vitof12(vi);
            const vec4f f4 = vitof4(vi);
            const float px = f12.x, py = f4.y, pz = f12.z;  // vitof12.xz / vitof4.y

            float sy = pz * obj->scaleZ;
            float dx = prevX - px;
            float sx = px * obj->scaleX;
            const float dy = py * -0.0669999942f;
            sy = sy * 0.099999994f;
            sx = sx * 0.099999994f;
            sy = sy + dy;
            const float vx = obj->zoom * sx;
            const float vy = obj->zoom * sy;
            if (dx < 0.0f)
                dx = -dx;
            float dz = prevZ - pz;
            dz = (dz < 0.0f) ? dx - dz : dx + dz;
            v += dz;
            prevX = px;
            prevZ = pz;
            ::manager::glTexCoord2f(0.0f, v);
            ::manager::glVertex2f(vx + obj->originScreenX + obj->panX, vy + obj->originScreenY + obj->panY);

            if (rec->flags & ::gamecore::kSprLogTrailBreak) {
                ::glEnd();
                ::manager::glBegin(2);
            }
            idx--;
            ++count;
            if (idx < 0)
                idx = 1439;
            if (!(count < ((*logWide != 0) ? 1441 : 101)))
                break;
            if (color[3] <= 0.0f)
                break;
            if (idx == logIdx[0])
                break;
        }
    }

    ::glEnd();
    ::glDisable(7);
    ::glEnable(1);

    if (*logWide != 0) {
        idx = logIdx[1] - 1;
        if (idx < 0)
            idx = 1439;
        ::glEnable(3);
        ::manager::glBegin(7);
        std::int32_t raw[4];
        std::memset(raw, 0, 16);
        const ::gamecore::SprLogWorkEntry* const rec =
            reinterpret_cast<const ::gamecore::SprLogWorkEntry*>(kLog + static_cast<std::uint32_t>(idx) * 8u);
        raw[0] = rec->posX;
        raw[1] = rec->posY;
        raw[2] = rec->posZ;
        float marker[4];  // sp+0x30
        std::memcpy(marker, reinterpret_cast<const void*>(&splinePathMarkerColor()), 16);
        std::int32_t fixed[4] = {raw[0], raw[1], raw[2], raw[3]};
        for (int i = 0; i < 3; ++i)
            if (fixed[i] & 0x8000)
                fixed[i] |= static_cast<std::int32_t>(0xFFFF0000u);
        const vec4i vi = {fixed[0], fixed[1], fixed[2], fixed[3]};
        const vec4f f12 = vitof12(vi);
        const vec4f f4 = vitof4(vi);
        const float px = f12.x, py = f4.y, pz = f12.z;

        float sy = pz * obj->scaleZ;
        float sx = px * obj->scaleX;
        const float dy = py * -0.0669999942f;
        sy = sy * 0.099999994f;
        sx = sx * 0.099999994f;
        sy = sy + dy;
        float vx = obj->zoom * sx;
        float vy = obj->zoom * sy;
        ::glColor4fv(marker);
        ::manager::glVertex2f(vx + obj->originScreenX + obj->panX - 2.0f, vy + obj->originScreenY + obj->panY - 2.0f);
        vx = vx + obj->originScreenX;
        vy = vy + obj->originScreenY;
        vx = vx + obj->panX;
        vy = vy + obj->panY;
        ::manager::glVertex2f(vx + 2.0f, vy + 2.0f);
        ::glEnd();
    }

    ::kernel::iosDlPopLayer();
    ::manager::texAnimationOne(mop, obj->texAnimTime, gcGlobal()->systemDelta);
}

// Exact port of recordSplinePathPoint (PREVIEW GAMECORE 0x40169AC0), unnamed FUN_40169ac0
// Name invented: not in the binary
// UPGRADED: mods -- recordSplinePathPoint is hookable
inline void recordSplinePathPoint(const float* coords, uint16_t flag) {
    AOM_MOD_HOOK(recordSplinePathPoint, coords, flag);
    using namespace vu0;
    std::int32_t* const logIdx =
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(cell::gamecore::sprLogTail));
    float* const lastTime = &sprLogLastTime();
    constexpr std::uintptr_t kLog = cell::gamecore::sprLogWork;  // .bss + 0x7280

    const float now = gcGlobal()->gameTime;
    const float scale = ::vu0::ps2_div(1.0f, gamecore::getAreaSize());
    if (*lastTime == 0.0f)
        *lastTime = now;
    if (flag == 0 && now - *lastTime < 5.0f)
        return;

    const vec4f p = {-coords[0] * scale, coords[1], coords[2] * scale, 0.0f};
    const std::int32_t x = static_cast<std::uint16_t>(vftoi12(p).x);  // lhu 0(sp)
    const std::int32_t y = static_cast<std::uint16_t>(vftoi4(p).y);   // lhu 4(sp)
    const std::int32_t z = static_cast<std::uint16_t>(vftoi12(p).z);  // lhu 8(sp)

    // 40169b9c: the stored halves are read with `lh` but the new ones with `lhu`, so a record
    // with a negative coordinate never matches as a duplicate.
    const ::gamecore::SprLogWorkEntry* const last =
        reinterpret_cast<const ::gamecore::SprLogWorkEntry*>(kLog + static_cast<std::uint32_t>(logIdx[2]) * 8u);
    if (last->posX == x && last->posY == y && last->posZ == z && flag == 0)
        return;

    const std::int32_t head = logIdx[1];
    ::gamecore::SprLogWorkEntry* const rec =
        reinterpret_cast<::gamecore::SprLogWorkEntry*>(kLog + static_cast<std::uint32_t>(head) * 8u);
    rec->posX = static_cast<std::int16_t>(static_cast<std::uint16_t>(x));
    rec->posY = static_cast<std::int16_t>(static_cast<std::uint16_t>(y));
    rec->posZ = static_cast<std::int16_t>(static_cast<std::uint16_t>(z));
    rec->flags = static_cast<std::uint16_t>((rec->flags & static_cast<std::uint16_t>(~::gamecore::kSprLogTrailBreak)) |
                                            (flag & 1u));
    logIdx[2] = head;
    logIdx[1] = head + 1;
    if (head + 1 >= 1440)
        logIdx[1] = 0;
    if (logIdx[1] == logIdx[0])
        logIdx[0] = logIdx[1] + 1;  // 40169c44: no wrap
    *lastTime = now;
}
