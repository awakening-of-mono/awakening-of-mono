#pragma once
#include "../../../manager/sprite/sprite_class_struct.h"
#include "../player_common_decls.h"
#include "../../../manager/input/pad_manager_data.h"
#include "../../../kernel/platform/coop_view_backend.h"
#include "../weapon_list_struct.h"
#include "../../ui/scr_sprite_param_struct.h"
namespace manager {
SpriteClass* GetSpriteClass(void* obj);
}  // MANAGER 0x4028F870
namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace gamecore {

void gauge_effect_update(int sel);
// Exact port of updateWeaponSpriteFadeTimers (RETAIL GAMECORE 0x401BB5C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A72A8 -- the pad test reads two configurable button bits and skips __gameMode bit 0
// UPGRADED: mods -- updateWeaponSpriteFadeTimers is hookable
inline void updateWeaponSpriteFadeTimers(float deltaTime) {
    AOM_MOD_HOOK(updateWeaponSpriteFadeTimers, deltaTime);
    // gcGlobalVar (0x4022C4F0) +0x320 / +0x324: the two button bit numbers; sllv takes the low 5 bits.
    const std::uint32_t pad = ::manager::padManagerData()->state.pressed;
    const std::uint32_t bitA = *reinterpret_cast<const std::uint32_t*>(&gcGlobal()->playerControlButtonContext[3]);
    const std::uint32_t bitB = *reinterpret_cast<const std::uint32_t*>(&gcGlobal()->playerControlButtonContext[4]);
    if ((pad & (1u << (bitA & 31u))) != 0 || (pad & (1u << (bitB & 31u))) != 0) {
        if ((reinterpret_cast<const std::uint32_t&>(::__gameMode()) & 1u) == 0)
            gauge_effect_update(4);  // 401bb624
    }

    GaugeHighlightRec* rec = ::gaugeHighlightWork();
    int finished = 0;

    for (int i = 3; i >= 0; --i, ++rec) {           // a1 = 3 downto 0, a0 += 0x10
        const std::int32_t state = rec->fadeState;  // lw v1,12(a0)
        if (state < 3) {                            // slti v0,v1,3
            if (state > 0) {                        // bgtzl -> 0x401bb6a0
                const float v = rec->alpha + rec->alphaStep * deltaTime * 30.0f;
                rec->alpha = v;
                if (1.0f <= v) {
                    rec->alpha = 1.0f;
                    rec->fadeState = 0;
                    rec->alphaStep = 0.0f;
                    rec->fadeTimer = 0.0f;
                }
            } else if (state == 0) {  // beql v1,zero -> 0x401bb688
                const float t = rec->fadeTimer + deltaTime;
                rec->fadeTimer = t;  // swc1 f0,0(a0)
                if (5.0f <= t) {     // c.ole.s f5(5.0),f0
                    ++finished;      // addiu s0,s0,1
                }
            }
            // state < 0: likely-branch delay slots nullified -> nothing happens.
        } else if (state == 3) {  // beql v1,a2 -> 0x401bb6d0
            const float v = rec->alpha + rec->alphaStep * deltaTime * 30.0f;
            rec->alpha = v;
            if (v <= 0.0f) {
                rec->alpha = 0.0f;
                rec->fadeState = 0;
                rec->alphaStep = 0.0f;
                rec->fadeTimer = 0.0f;
            }
        }
        // state > 3: BEQL not taken -> delay slot nullified -> skipped.
    }

    if (finished == 4) {  // bne s0,a1(4) -> epilogue
        GaugeHighlightRec* r = ::gaugeHighlightWork();
        for (int i = 3; i >= 0; --i, ++r) {
            // 0xbd4ccccc exactly (lui 0xbd4c / ori 0xcccc) -- NOT -0.05f, whose
            // bit pattern is 0xbd4ccccd.  Same one-ULP distinction player_gauge.h
            // records for this leaf's positive twin 0x3d4ccccc.
            r->alphaStep = -0.04999999701976776f;  // swc1 f0,0(v0)
            r->fadeState = 3;                      // sw v1,4(v0)
        }
    }
}

// Script-sprite class +0x4C (DISP) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteClass_execDisp(std::uint32_t ps2CodeWord, std::uint32_t self, std::int32_t layerFilter);

inline void ScrSpriteParamSetup(void* frame, void* work);  // ui/scr_sprite_param.h
inline float getDemoBarFade();                             // demo/demo_bar.h

// Exact port of spriteweaponsight (RETAIL GAMECORE 0x401CD600)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B40B0 -- work-block loop; part fade at +0x08; draws only unpaused, demo bar >= 0.99
// UPGRADED: mods -- spriteweaponsight is hookable
// Cells: 0x4022E000 sight flag, 0x4022DFD0 sight state, 0x4022DFE0 / 0x4022DFF0 the two points.
// a0 is the _SCRStartSpriteMenuAnim work block.
// UPGRADED: coop -- each frame runs in the view player's context, projected through that player's camera context
// UPGRADED: coop_split_render -- full split runs the body for the other player first, into that half
inline void spriteweaponsight(void* work) {
    AOM_MOD_HOOK(spriteweaponsight, work);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetSpriteClass(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj))))));
    ::gamecore::ScrSpriteParam frame = {};  // sp+0
    ::gamecore::ScrSpriteParamSetup(&frame, work);
    const std::int32_t* const running = ps2ptr<const std::int32_t>(frame.runCell);
    alignas(16) float proj[4];           // sp+0x10
    alignas(16) float look[4];           // sp+0x20
    alignas(16) std::int32_t screen[4];  // sp+0x30
    // Each camera transform is vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w over a camera-context matrix.
    const auto xform = [](float* out, float (::manager::CameraContext::*matrix)[16], const vec4f& v) {
        const std::uint8_t* const m =
            reinterpret_cast<const std::uint8_t*>(::manager::iosgluGetCameraContext()->*matrix);
        store(out, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(load(m), v), load(m + 0x10), v), load(m + 0x20), v),
                             load(m + 0x30), v));
    };
    // The three part fades (Sprite +0x08) for one sight state; jump table 0x40233320.
    const auto parts = [&](float a, float b, float c) {
        const std::uint32_t arr = clsObj->parts.addr;
        ps2ptr<::manager::Sprite>(*ps2ptr<std::uint32_t>(arr + 0u))->fade = a;
        ps2ptr<::manager::Sprite>(*ps2ptr<std::uint32_t>(arr + 4u))->fade = b;
        ps2ptr<::manager::Sprite>(*ps2ptr<std::uint32_t>(arr + 8u))->fade = c;
    };
    while (*running != 0) {
        ::kernel::platform::coop::forEachView([&] {
            const ::kernel::platform::coop::Scope coopScope(::kernel::platform::coop::viewPlayer());
            const ::kernel::platform::coop::ViewCameraScope coopCamera;
            if (*ps2ptr<const std::int32_t>(cell::gamecore::weaponMarkerEnable) == 0) {
                clsObj->fade = 0.0f;  // beql delay
            } else {
                xform(proj, &::manager::CameraContext::matrix660,
                      load(reinterpret_cast<const std::uint8_t*>(::weaponMarkerPos())));
                if (0.0f < proj[3]) {
                    store(proj, vmulbc_xyz_x(load(proj), qmtc2(::vu0::ps2_div(1.0f, proj[3]))));
                    proj[0] = proj[0] - 2048.0f;
                    proj[1] = proj[1] - 2048.0f;
                    switch (selectWeapon() - 1u) {
                    case ::gamecore::kWeaponSword - 1:
                    case ::gamecore::kWeaponSunSword - 1:
                    case ::gamecore::kWeaponIcoSword - 1:
                        parts(1.0f, 0.0f, 0.0f);
                        break;
                    case ::gamecore::kWeaponBow - 1:
                    case ::gamecore::kWeaponWhistleBow - 1:
                    case ::gamecore::kWeaponExplosiveBow - 1:
                        parts(0.0f, 1.0f, 0.0f);
                        break;
                    case ::gamecore::kWeaponHarpoon - 1:
                        parts(0.0f, 0.0f, 1.0f);
                        break;
                    default:
                        parts(0.0f, 0.0f, 0.0f);
                        break;
                    }
                    clsObj->fade = 1.0f;
                    clsObj->posX = proj[0];
                    clsObj->posY = proj[1];  // jal delay slot
                    ::kernel::iosFTOI0Vector(screen, proj);
                    xform(look, &::manager::CameraContext::viewMatrix,
                          load(reinterpret_cast<const std::uint8_t*>(weaponMarkerDir())));
                    look[2] = look[2] + 0x1.333332p-2f;  // 0x3E999999
                    xform(look, &::manager::CameraContext::matrix4A0, load(look));
                    store(look, vmulbc_xyz_x(load(look), qmtc2(::vu0::ps2_div(1.0f, look[3]))));  // no w test here
                    ::kernel::iosFTOI0Vector(screen, look);
                    clsObj->depth = static_cast<std::uint32_t>(screen[2]);
                    // Drawn only while unpaused (0x4022C69C) and the demo bar is at least 0.99 (0x3F7D70A3).
                    if (gcGlobal()->pauseGame == 0 && 0x1.fae146p-1f <= getDemoBarFade())
                        aomcc_spriteClass_execDisp(clsObj->dispFunc, obj, -1);
                }
            }
        });
        ::gamecore::scrRun();
    }
}
}  // namespace gamecore
