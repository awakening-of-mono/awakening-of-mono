#include "../../manager/sprite/sprite_class_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
namespace gamecore {
inline uint32_t g_weaponSightActive_host = 0;      // mirrors g_weaponSightActive
inline uint32_t g_weaponSelectionActive_host = 0;  // mirrors g_weaponSelectionActive

// Host equivalent of the scheduler-skipped weapon-HUD tasks' visibility gate: drive each part's fade (+0x08) before the disp pass.
int updateHudSpriteVisibilityHost();

inline bool aom_scriptObjHasFiber(uint32_t obj) {
    const auto& th = ::kernel::platform::getKernelPlatform().threading;
    for (const auto& t : th.threads)
        if (t.inUse && t.psObj == static_cast<int32_t>(obj))
            return true;
    return false;
}

int updateHudSpriteVisibilityHost() {
    // Gate the whole script_sprite group on (sight || selection); type-33 sprite menus are gated by their own disp callback.
    const float fadeValue = (g_weaponSightActive_host != 0 || g_weaponSelectionActive_host != 0) ? 1.0f : 0.0f;
    int visibleParts = 0;
    // The 16 script priority groups initScriptSystem (0x4027FEA0) initialises.
    for (int prio = 0; prio < 16; ++prio) {
        int32_t groupKey = ::manager::GetScriptPriorityGroup(prio);
        if (::kernel::isysGroupGetObjNumForce(groupKey) <= 0)
            continue;
        int32_t node = ::kernel::isysGroupForFirst(groupKey);
        int32_t lastObj = 0;
        while (node != 0) {
            lastObj = node;
            uint32_t obj = static_cast<uint32_t>(node);
            if ((::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->typeAndState & 0xff) == 0x0e &&
                !aom_scriptObjHasFiber(obj)) {  // script_sprite (type 14)
                ::manager::SpriteClass* const rbObj =
                    &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteObj>(obj)->sprite90;  // render block
                int32_t count = rbObj->partCount;
                uint32_t partsArr = rbObj->parts.addr;
                // Mirror dispSpriteObj's guards: only a populated+ENABLEd render block has parts.
                if (rbObj->visible != 0 && count > 0 && partsArr != 0)
                    for (int32_t i = 0; i < count; ++i) {
                        uint32_t partAddr =
                            *::kernel::ps2mem::ps2ptr<uint32_t>(partsArr + static_cast<uint32_t>(i) * 4u);
                        ::manager::Sprite* const partAddrObj = ::kernel::ps2mem::ps2ptr<::manager::Sprite>(partAddr);
                        if (partAddr == 0)
                            continue;
                        manager::Sprite* part = partAddrObj;
                        part->fade = fadeValue;
                        if (fadeValue > 0.0f)
                            ++visibleParts;
                    }
            }
            node = ::kernel::isysGroupForNext(node);
        }
        if (lastObj != 0)
            ::kernel::isysGroupForExit(lastObj);
    }
    return visibleParts;
}

inline bool& aom_sawSceLogoThisFrame() {
    static bool b = false;
    return b;
}
inline bool& aom_sawBootAlertThisFrame() {
    static bool b = false;
    return b;
}

extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// A type-33 menu with no fiber runs no script to call its class DRAW word (RETAIL class+0x28), so the host
// pass calls it; the layers it draws are those not in state 0.
inline int dispSpriteMenuObj_linkimpl(uint32_t obj) {
    if ((::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->typeAndState & 0xff) != 0x21)
        return 0;
    const ::manager::SpriteMenuClass* const cls =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90;
    const uint32_t layerArr = cls->layers.addr;
    const int32_t layerCount = cls->layerCount;
    const int32_t selected = cls->selectLayer;
    if (layerArr == 0 || layerCount <= 0)
        return 1;
    int shown = 0;
    for (int32_t li = 0; li < layerCount; ++li)
        if ((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layerArr + static_cast<uint32_t>(li) * 0x44u)->state &
             0xfu) != 0)
            ++shown;
    aomcc_spriteMenu_execDraw(cls->drawFunc, obj);
    static int mdbg = 0;
    if (++mdbg <= 12)
        SDL_Log("[sprite-menu-disp] obj=0x%08x layers=%d selected=%d -> %d layers drawn", obj, layerCount, selected,
                shown);
    return 1;
}

// ============================================================================
// Per-frame SCRIPT-SPRITE DISP pass (the game's own script-object disp, host-driven).
// Host equivalent: the NICO tasks that drive the PS2 disp are scheduler-skipped, so this runs the faithful dispSpriteObj over the script priority groups (&execScriptGroup[prio]).
int dispScriptSpriteGroupHost() {
    int disped = 0;
    aom_sawSceLogoThisFrame() = false;  // reset the per-frame overlap flags
    aom_sawBootAlertThisFrame() = false;
    // The 16 script priority groups initScriptSystem (0x4027FEA0) initialises.
    for (int prio = 0; prio < 16; ++prio) {
        int32_t groupKey = ::manager::GetScriptPriorityGroup(prio);
        if (::kernel::isysGroupGetObjNumForce(groupKey) <= 0)
            continue;
        // Host isys group iteration: isysGroupForFirst/Next return the objDataPtr directly.
        int32_t node = ::kernel::isysGroupForFirst(groupKey);
        int32_t lastObj = 0;
        while (node != 0) {
            lastObj = node;
            uint32_t obj = static_cast<uint32_t>(node);
            uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type;
            if (aom_scriptObjHasFiber(obj)) {
                // drawn by its own script
            } else if (type == 0x0e) {            // script_sprite (type 14)
                dispSpriteObj_linkimpl(obj, -1);  // draw all layers
                ++disped;
            } else if (type == 0x21) {  // script_spritemenu (type 33)
                disped += dispSpriteMenuObj_linkimpl(obj);
            }
            node = ::kernel::isysGroupForNext(node);
        }
        if (lastObj != 0)
            ::kernel::isysGroupForExit(lastObj);
    }
    // [overlap-detector] the SCE logo and the MEMOCA prompt are mutually exclusive, so this stays 0.
    {  // unconditional (was env AOM_FRONTEND)
        static int overlapFrames = 0, totalFrames = 0;
        ++totalFrames;
        if (aom_sawSceLogoThisFrame() && aom_sawBootAlertThisFrame()) {
            ++overlapFrames;
            static int logged = 0;
            if (logged++ < 8)
                SDL_Log("[overlap] FRAME %d: BOTH scea_logo AND boot_alert drew (overlap! "
                        "total overlap frames=%d)",
                        totalFrames, overlapFrames);
        }
    }
    return disped;
}

// ============================================================================
// Sprite-menu pad-event callback dispatch (rule 4(b)): map each PS2 code address in the menu cells to its ported body; loud-log the rest.

// The time-attack menu-select callbacks are defined later in this TU at GLOBAL scope (gamecore_active.h
// includes player/sword_line_change_threshold.h outside any namespace), so it is declared
// there too; a declaration inside gamecore names a second, undefined function.
}  // namespace gamecore
inline void setEventTargetState(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags, intptr_t selectedId);
inline void timeAttackPauseMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags,
                                      intptr_t selectedId);
inline void timeAttackRetryMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags,
                                      intptr_t selectedId);
inline void timeAttackEndMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags, intptr_t selectedId);
inline void timeAttackOverMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags, intptr_t selectedId);
inline void titleLoadFileDone(intptr_t loaded);  // RETAIL GAMECORE 0x401CA3D8, save/title_load_status_callback.h
