#pragma once

#include <cstdint>
#include <cstdlib>

#include "../../manager/input/pad_manager_data.h"
#include "../../manager/character/character_class_struct.h"
#include "active_demo_info_struct.h"
#include "../stage/stage_data_struct.h"

namespace manager {
struct KPrintfContext;
inline void DEBUG_get_2d_font_disp_position(float normX, float normY, float* outX, float* outY);
inline float DEBUG_get_2d_font_default_height_offset();
inline float DEBUG_disp_object_info(int32_t obj, void* ctx, float x, float y, float lineH);
inline float DEBUG_disp_collision_attribute_info_extend(int32_t obj, void* ctx, float x, float y, float lineH);
inline float DEBUG_disp_collision_name(int32_t obj1, void* obj2, float x, float y, float yOffset);
inline void iosInitKPrintfContext(float x, float y, float colorR, float colorG, float colorB, float colorA, void* ctx,
                                  uint32_t alpha, uint32_t dynamics);
inline void iosSetKPrintfColorContext(float r, float g, float b, float a, KPrintfContext& ctx, uint32_t alpha);
inline void iosSetKPrintfLocateContext(float x, float y, KPrintfContext& ctx);
inline void kprintfContext(void* ctx, const char* fmt, ...);
::manager::CharacterClass* GetCharacterClass(uint8_t* objPtr);
}  // namespace manager

inline std::uintptr_t debugObjectListSelector();                         // 0x401048C0
inline void teleportCharacterToTarget(void* charaObj, void* targetObj);  // 0x40104A78
inline int32_t get_cur_camera_target(const char* cameraman);             // 0x401C5390

namespace gamecore {

inline void* get_main_cameraman();
inline uint32_t* gcGetStageData(int stageNumber);
inline void DebugDispObjectStatus(void* ctx, uintptr_t obj, int mode, float time);  // 0x40103228
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);

#ifndef GAMECORE_ACTIVEDEMOINFO_DEFINED
#define GAMECORE_ACTIVEDEMOINFO_DEFINED
inline uint32_t& g_activeDemoFlags =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->flags;
inline uint32_t& g_activeDemoId =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline uint32_t& g_activeDemoStage =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline int32_t& g_activeDemoHandle =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->handle;
#endif                         // GAMECORE_ACTIVEDEMOINFO_DEFINED
extern float g_demoTimeScale;  // at 0x40100210+0x180

// Exact port of dispCollisionAttributeOfRide (RETAIL GAMECORE 0x40107C38)
// Name invented: not in the binary
// The collision attributes of the horse obj rides, or of obj itself (`movn a0,v0,v0`), then a tail jump.
inline float dispCollisionAttributeOfRide(int32_t obj, void* ctx, float x, float y, float lineH) {
    const int32_t horse = GAMEUTIL_get_riding_horse_object(static_cast<uint32_t>(obj));  // 40107c64
    return ::manager::DEBUG_disp_collision_attribute_info_extend(horse != 0 ? horse : obj, ctx, x, y, lineH);
}

// Exact port of demoUpdateFrame (RETAIL GAMECORE 0x40105220)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40104BF0 -- layer 29, a seventh display mode (collision name), the
// ridden horse's attributes, a fourth checkUser name, the retail .rodata strings; character class offsets
// UPGRADED: mods -- demoUpdateFrame is hookable
inline void demoUpdateFrame() {
    AOM_MOD_HOOK(demoUpdateFrame);
    alignas(16) uint8_t fr[0x80];  // sp+0x00..0x7F
    void* const ctxA = fr;
    void* const ctxB = fr + 0x40;
    auto& kctxA = *static_cast<::manager::KPrintfContext*>(ctxA);
    auto& kctxB = *static_cast<::manager::KPrintfContext*>(ctxB);

    // sect 5 + 0: getStatusMode's cell (0x40107000), re-read at 0x40104DD8.
    const volatile uint32_t* const statusMode = reinterpret_cast<const volatile uint32_t*>(&::statusMode());
    const int32_t* const stageCell = &gcGlobal()->curStage;

    const int32_t target = ::get_cur_camera_target(static_cast<const char*>(get_main_cameraman()));

    ::kernel::iosDlPushLayer(29);  // 40105258
    ::manager::iosInitKPrintfContext(-250.0f, -200.0f, 1.0f, 1.0f, 1.0f, 1.0f, ctxA, 0, 0);

    if (*statusMode - 1u < 2u && *stageCell != -1 && gcGetStageData(*stageCell) != nullptr) {
        const uint32_t stageName =
            reinterpret_cast<const ::gamecore::StageData*>(gcGetStageData(*stageCell))->name;  // 40104CC8, a delay slot
        ::manager::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctxA, 0);
        ::manager::kprintfContext(ctxA,
                                  ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strFmtS),  // "%s", "STAGE: "
                                  ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strStagePrefix));
        ::manager::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctxA, 0);
        ::manager::kprintfContext(ctxA,
                                  ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strFmtSNewline),  // "%s\n"
                                  ::kernel::ps2mem::ps2ptr<const char>(stageName));
    } else {
        ::manager::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctxA, 0);
        ::manager::kprintfContext(ctxA, ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strFmtS),
                                  ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strEmpty));  // ""
        ::manager::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctxA, 0);
        ::manager::kprintfContext(ctxA, ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strFmtSNewline),
                                  ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strEmpty));
    }

    if (target != 0) {
        float x = 0.0f;  // sp+0x80
        float y = 0.0f;  // sp+0x84
        ::manager::iosInitKPrintfContext(0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, ctxB, 0, 1);
        const uintptr_t obj = static_cast<uint32_t>(target);
        switch (*statusMode) {  // 40105408, jump table 0x4022EC00
        case 0:
            reinterpret_cast<uint8_t*>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target))));
            break;
        case 1:
            ::manager::DEBUG_get_2d_font_disp_position(0x1.999998p-6f, 0x1.8f5c28p-2f, &x, &y);
            ::manager::iosSetKPrintfLocateContext(x, y, kctxB);
            DebugDispObjectStatus(ctxB, obj, 1, gcGlobal()->systemTime);
            break;
        case 2:
            ::manager::DEBUG_get_2d_font_disp_position(0x1.999998p-6f, 0x1.8f5c28p-2f, &x, &y);
            ::manager::iosSetKPrintfLocateContext(x, y, kctxB);
            DebugDispObjectStatus(ctxB, obj, 0, gcGlobal()->systemTime);
            break;
        case 3:
            ::manager::iosSetKPrintfColorContext(0x1.333332p-1f, 1.0f, 0x1.333332p-1f, 1.0f, kctxB, 0);
            ::manager::DEBUG_get_2d_font_disp_position(0x1.451eb8p-1f, 0x1.999998p-5f, &x, &y);
            dispCollisionAttributeOfRide(target, ctxB, x, y, ::manager::DEBUG_get_2d_font_default_height_offset());
            x = 0x1.147aep+6f;
            y = 0x1.ae147ap+3f;
            ::manager::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctxB, 0);
            ::manager::iosSetKPrintfLocateContext(x, y, kctxB);
            DebugDispObjectStatus(ctxB, obj, 10, gcGlobal()->systemTime);
            break;
        case 4:
            ::manager::iosSetKPrintfColorContext(0x1.333332p-1f, 1.0f, 0x1.333332p-1f, 1.0f, kctxB, 0);
            ::manager::DEBUG_get_2d_font_disp_position(0x1.333332p-1f, 0x1.999998p-5f, &x, &y);
            ::manager::DEBUG_disp_object_info(target, ctxB, x, y, ::manager::DEBUG_get_2d_font_default_height_offset());
            break;
        case 5:
            ::manager::iosSetKPrintfColorContext(0x1.333332p-1f, 1.0f, 0x1.333332p-1f, 1.0f, kctxB, 0);
            ::manager::DEBUG_get_2d_font_disp_position(0x1.d2f1a8p-5f, 0x1.999998p-5f, &x, &y);
            ::manager::DEBUG_disp_object_info(target, ctxB, x, y, ::manager::DEBUG_get_2d_font_default_height_offset());
            ::manager::DEBUG_get_2d_font_disp_position(0x1.451eb8p-1f, 0x1.999998p-5f, &x, &y);
            dispCollisionAttributeOfRide(target, ctxB, x, y, ::manager::DEBUG_get_2d_font_default_height_offset());
            break;
        case 6:  // 40105710
            ::manager::iosSetKPrintfColorContext(0x1.333332p-1f, 1.0f, 0x1.333332p-1f, 1.0f, kctxB, 0);
            ::manager::DEBUG_get_2d_font_disp_position(0x1.451eb8p-1f, 0x1.999998p-5f, &x, &y);
            y = ::manager::DEBUG_disp_collision_name(target, ctxB, x, y,
                                                     ::manager::DEBUG_get_2d_font_default_height_offset());
            break;
        default:
            std::abort();  // 40105788 `break` trap
        }
    }

    ::manager::iosSetKPrintfColorContext(0.0f, 1.0f, 0x1.333332p-2f, 1.0f, kctxA, 0);
    ::manager::kprintfContext(ctxA, ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strNewline));  // "\n"

    // UNRECOVERABLE: what checkUser returns at 0x401057cc / e0 / f4 / 0x40105808 (a0 = "ssuzuki",
    // "hniwa", "aterada", "nicotest005"), an import no module exports, so the loader binds all four to
    // the DldSysUndefSymbol trap, which is unported rule 4(b).
    // CHOICE: the import resolver's null route, v0 = 0, as updateCameraDebugTarget does.
    bool enabled = false;
    int32_t v0 = 0;
    ::kernel::xff_import::resolveImport("checkUser");
    if (v0 == 0)
        ::kernel::xff_import::resolveImport("checkUser");
    if (v0 == 0)
        ::kernel::xff_import::resolveImport("checkUser");
    if (v0 == 0)
        ::kernel::xff_import::resolveImport("checkUser");
    if (v0 != 0)
        enabled = true;

    const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
    if (enabled && (*static_cast<const volatile uint32_t*>(&pad->held) & ::kernel::kIosPadL2) != 0 &&
        (*static_cast<const volatile uint32_t*>(&pad->pressed) & ::kernel::kIosPadR2) != 0) {
        uint32_t* const cycle = reinterpret_cast<uint32_t*>(&::freezeBossFlag());
        *cycle = static_cast<uint32_t>((static_cast<int32_t>(*cycle) + 1) % 3);
        int32_t last = 0;
        for (int32_t n = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
             n != 0; n = ::kernel::isysGroupForNext(n)) {
            last = n;  // 401051cc lw s1,0(s0), folded
            ::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(last)));
            cc->freezeBossFlag =
                *::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::gamecore::freezeBossFlag));
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
    }

    if ((*static_cast<const volatile uint32_t*>(&pad->held) & 2) != 0) {  // 401058d4 lw v0,0(s0)
        const std::uintptr_t picked = ::debugObjectListSelector();
        if ((*static_cast<const volatile uint32_t*>(&pad->pressed) & 1) != 0 && picked != 0)  // 401058f0 lw v0,8(s0)
            ::teleportCharacterToTarget(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(target))),
                reinterpret_cast<void*>(picked));
    }

    ::kernel::iosDlPopLayer();
}

}  // namespace gamecore
