#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cstdint>
#include "../../gamecore/path/isys_path_obj_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../../manager/motion/anim_obj_def_struct.h"
#include "../../manager/sprite/script_sprite_rec_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "../../manager/sprite/sprite_class_struct.h"
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
namespace gamecore {

struct ISysPathObj;

// Host thread-entry resolver; definition in gamecore.h.
void* resolveHostThreadEntry(void* entry);

// script_sprite (type 100) + script_spritemenu (type 102) create chain, reached from loadObj's type-100
// (0x401185a8) and type-102 (0x40118618) branches. initScriptObj registers the disp node in the
// SCRIPT-OBJECT priority group (execScriptGroup + prio*4), not the layout disp-object group.

extern int DldSysUndefSymbol;

// dispSpriteObj (RETAIL MANAGER 0x40299D80) wrapper: body is ::manager::dispSpriteObj; adds a boot-log diagnostic.
inline void dispSpriteObj_linkimpl(uint32_t obj, int32_t layerFilter) {
    static int dispDbg = 0;
    if (dispDbg < 4 && (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->typeAndState & 0xff) == 0x0e) {
        const uint32_t rb = obj + 0x90;
        auto rbf = [&](uint32_t off) -> float {
            float f;
            uint32_t u = *::kernel::ps2mem::ps2ptr<uint32_t>(rb + off);
            std::memcpy(&f, &u, 4);
            return f;
        };
        SDL_Log("[sprite-disp] obj=0x%08x rb=0x%08x count=%d rbPos=(%.1f,%.1f) rbScl=(%.3f,%.3f)", obj, rb,
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::manager::SpriteClass>(rb)->partCount), rbf(0x0c),
                rbf(0x10), rbf(0x20), rbf(0x24));
    }
    ++dispDbg;
    ::manager::dispSpriteObj(static_cast<int32_t>(obj));
}

inline int64_t createEventScriptObj(uint64_t partition, int extraSize, uint32_t* eventDef);  // 0x402086C0

int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup, uint32_t geo,
                         uint32_t mode) {
    extern int DldSysUndefSymbol;
    const int32_t sentinel = DldSysUndefSymbol;

    auto decodeObj = [&](uint32_t at, uint32_t& opOut) -> int32_t {
        uint32_t op = *::kernel::ps2mem::ps2ptr<uint32_t>(at);
        opOut = op;
        uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t obj = back ? static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(at - back)) : 0;
        if (obj == 0 || obj == sentinel)
            return 0;
        return obj;
    };
    auto indexedEntry = [&](int32_t obj, uint32_t op) -> int32_t {
        int32_t cls = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(obj + 8)));
        int32_t nodeTbl = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(obj + 0x10)));
        int32_t stride = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(cls + 0xc)));
        return nodeTbl + static_cast<int32_t>((op >> ::kernel::ps2mem::kBackRefIndexShift) &
                                              ::kernel::ps2mem::kBackRefIndexMask) *
                             stride;
    };

    uint32_t t2_op = 0;
    int32_t objBase = decodeObj(objRefPtr, t2_op);  // a0 decode -> objBase
    int32_t defEntry = objBase ? indexedEntry(objBase, t2_op) : 0;
    if (objBase == 0)
        return 0;  // no def resolved (all branches read *(objBase+8))

    int32_t dispClass = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(objBase + 8)));

    // ---- Branch 7: _ScriptCharObjDef (type 98) — the PROVEN create path ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptCharObjDef")) {
        if (AOM_DBG_ON(DiagSchar)) {
            int32_t cls = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(objBase + 8)));
            int32_t nodeTbl =
                static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(objBase + 0x10)));
            int32_t stride =
                static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(cls + 0xc)));
            SDL_Log("[diag-schar/loadObj] a0Ref=0x%08x op=0x%08x objBase=0x%08x cls=0x%08x "
                    "nodeTbl=0x%08x stride=0x%x idx=%u s3(scriptDef)=0x%08x",
                    objRefPtr, t2_op, static_cast<uint32_t>(objBase), static_cast<uint32_t>(cls),
                    static_cast<uint32_t>(nodeTbl), stride,
                    (t2_op >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask,
                    static_cast<uint32_t>(defEntry));
        }
        // 0x4011B660..84: a0..t3 = pool, def, charDef, mode, group, st_collisionalias, st_motionsyncanimation, 1.
        void* obj = ::manager::initScriptCharObj(
            pool,  // param3 -> CreateScriptCharObj groupId
            reinterpret_cast<uint32_t*>(
                static_cast<uintptr_t>(static_cast<uint32_t>(defEntry))),  // scriptDef = indexed def entry
            charDefPtr,                                                    // charDef = the host arg block
            static_cast<int>(mode),                                        // param6
            reinterpret_cast<void*>(static_cast<uintptr_t>(linkGroup)),    // param7
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::st_collisionalias),  // param8  = t3, 'st_collisionalias'
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::
                                                  st_motionsyncanimation),  // param9  = 0(sp), 'st_motionsyncanimation'
            1u);                                                            // param10 = 8(sp)
        int32_t newObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
        if (newObj == 0) {
            SDL_Log("[loadObj] script_char(98): initScriptCharObj returned 0 (def not a full char asset) — no node");
            return 0;
        }
        // objectManagerResourceInfo+0x18 (cloth-chain group) is added by initScriptCharObj only when a chain exists.
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptObjGroup)), 0,
            0);  // 0x40118370
        const uint32_t sdClass =
            ::kernel::ps2mem::ps2ptr<const ::manager::ScriptCharObjDef>(static_cast<uint32_t>(defEntry))->objKind;
        if (sdClass != 5)  // 0x40118380
            ::manager::isysAddGroupWithLinkParam(
                newObj,
                static_cast<int32_t>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->sdClassGroup0)) +
                    sdClass * 4),
                0, 0);
        const int32_t charClass = static_cast<int16_t>(
            ::kernel::ps2mem::ps2ptr<const ::manager::ScriptCharObjDef>(static_cast<uint32_t>(defEntry))
                ->characterType &
            0xffffu);  // 0x401183a4 lh
        ::manager::isysAddGroupWithLinkParam(
            newObj,
            static_cast<int32_t>(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->charClassGroup0)) +
                charClass * 4),
            0,
            0);          // 0x401183bc
        if (geo != 0) {  // 0x401187f8
            uint32_t ctrlDefCell = 0;
            ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("ScriptCtrlDef_SCRGflagOnStart"),
                                               ctrlDefCell);
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(newObj))),
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(
                                     *::kernel::ps2mem::ps2ptr<uint32_t>(ctrlDefCell))
                                     ->statusBit));
        }
        SDL_Log("[loadObj] script_char(98) CREATED obj=0x%08x class=%u charClass=%d", static_cast<uint32_t>(newObj),
                sdClass, charClass);
        // Common tail 0x4011896c..0x401189d4 (s8 = 1 from the 0x40118384 delay slot).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        const uint32_t cd10 = charDefPtr ? charDefPtr[4] : 0u;
        if (cd10 != 0)
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        return newObj;
    }

    // ---- Branch: _ScriptSpriteObjDef (type 100) — the 4 script_sprite UI elements ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptSpriteObjDef")) {
        {
            static int dbg = 0;
            if (++dbg <= 6) {
                const uint32_t scriptDef = static_cast<uint32_t>(defEntry);
                const uint32_t opAddr = scriptDef + 4;
                const uint32_t op = *::kernel::ps2mem::ps2ptr<uint32_t>(opAddr);
                const uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
                const int32_t a0obj =
                    back ? static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(opAddr - back)) : 0;
                const int32_t partCount =
                    (a0obj != 0 && a0obj != DldSysUndefSymbol)
                        ? static_cast<int32_t>(
                              ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(a0obj))
                                  ->count)
                        : 0;
                const uint32_t slot = opAddr - back;
                SDL_Log("[sprite-ref] scriptDef=0x%08x defSize=0x%08x op@+4=0x%08x back=0x%x -> slot@0x%08x "
                        "rec=[w0=0x%08x w1(hash)=0x%08x w2(type)=0x%08x] a0obj=0x%08x partCount=%d",
                        scriptDef,
                        ::kernel::ps2mem::ps2ptr<const ::manager::ScriptSpriteObjDef>(scriptDef)->extraWorkSize, op,
                        back, slot, *::kernel::ps2mem::ps2ptr<uint32_t>(slot),
                        *::kernel::ps2mem::ps2ptr<uint32_t>(slot + 4), *::kernel::ps2mem::ps2ptr<uint32_t>(slot + 8),
                        a0obj, partCount);
            }
        }
        int32_t newObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::initScriptSpriteObj(
            reinterpret_cast<void*>(static_cast<uintptr_t>(pool)),
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(defEntry)), 0, 0, mode, 1)));
        SDL_Log("[loadObj] script_sprite(100) CreateScriptSpriteObj -> obj=0x%08x (node in DAT_40310800 script group)",
                static_cast<uint32_t>(newObj));
        if (newObj == 0)
            return 0;
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _ScriptSpriteMenuObjDef (type 102) — the 4 script_spritemenu UI elements ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptSpriteMenuObjDef")) {
        int32_t newObj = ::manager::initScriptSpriteMenuObj(pool, static_cast<uint32_t>(defEntry), 0, 0, mode, 1);
        SDL_Log(
            "[loadObj] script_spritemenu(102) CreateScriptSpriteMenuObj -> obj=0x%08x (node in DAT_40310800 script group)",
            static_cast<uint32_t>(newObj));
        if (newObj == 0)
            return 0;
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _LayoutObjDef (type 95) — static stage layout geometry (terrain/walls/colonnade) ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_LayoutObjDef")) {
        if (geo != 0) {
            SDL_Log("[loadObj] layout(95): t0_geo set -> skip (LAB_4011896c)");
            return 0;
        }
        const uint32_t a0_p1 = cell::gamecore::strEmptyLayoutName;  // 0x4011B4B8/BC: sect-8 base 0x4022E5A0 + 0xBA8
        int32_t newObj = ::manager::initLayoutObj(static_cast<int32_t>(a0_p1), static_cast<int32_t>(pool),
                                                  static_cast<int32_t>(static_cast<uint32_t>(defEntry)), charDefPtr);
        SDL_Log("[loadObj] layout(95) initLayoutObj -> obj=0x%08x", static_cast<uint32_t>(newObj));
        if (newObj == 0)
            return 0;
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _GameObject (type 17) — RECURSION into the inner sub-object ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_GameObject")) {
        int32_t s0_inner =
            static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(objBase + 0x10)));
        if (s0_inner == 0) {
            SDL_Log("[loadObj] gameobject(17): inner object *(objBase+0x10)==0 -> no node");
            return 0;
        }
        int32_t cached = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(s0_inner + 8)));
        if (cached != 0) {
            SDL_Log("[loadObj] gameobject(17): inner already created -> obj=0x%08x", static_cast<uint32_t>(cached));
            return cached;
        }
        ::kernel::iosResetCpuRapCounter(2);  // 40117eec
        int32_t newObj = loadObj_linkimpl(static_cast<uint32_t>(s0_inner), charDefPtr, pool, linkGroup, geo, mode);
        *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(s0_inner + 8)) = static_cast<uint32_t>(newObj);
        SDL_Log("[loadObj] gameobject(17) RECURSE inner=0x%08x -> obj=0x%08x", static_cast<uint32_t>(s0_inner),
                static_cast<uint32_t>(newObj));
        return newObj;
    }

    // ---- Branch: _ScriptLayoutObjDef (type 94) — script-driven layout geometry ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptLayoutObjDef")) {
        if (geo != 0) {
            SDL_Log("[loadObj] script_layout(94): t0_geo set -> skip (LAB_4011896c)");
            return 0;
        }
        int8_t b24 =
            static_cast<int8_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(defEntry + 0x24)) & 0xffu);
        uint32_t p5 = (b24 < 0) ? mode : 5u;  // retail 0x4011B5C8 movn t0,s6,v0 (v0 = byte<0)
        std::int32_t obj = ::manager::initScriptLayoutObj(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(pool)),
            reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defEntry))), charDefPtr, 0, p5, 0,
            1);
        int32_t newObj = static_cast<int32_t>(static_cast<uint32_t>(obj));
        if (newObj == 0) {
            SDL_Log("[loadObj] script_layout(94): initScriptLayoutObj returned 0 — no node (LAB_401189d4)");
            return 0;
        }
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptObjGroup)), 0, 0);
        uint32_t sdClass = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(defEntry + 4));
        if (sdClass != 5) {  // beq v0,s6(5) -> done; else second add via shared tail 0x401184cc
            ::manager::isysAddGroupWithLinkParam(
                newObj,
                static_cast<int32_t>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->sdClassGroup0)) +
                    sdClass * 4),
                0, 0);
        }
        SDL_Log("[loadObj] script_layout(94) CREATED obj=0x%08x (p5=0x%08x f4=%u post=0x%08x) -> groups 0x4020923c%s",
                static_cast<uint32_t>(newObj), p5, sdClass,
                ::kernel::ps2mem::ps2ptr<const ::kernel::IsysLetterObj>(static_cast<uint32_t>(newObj))->letterPost,
                sdClass != 5 ? " + 0x40209240[f4]" : "");
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _ScriptAnimationObjDef (type 99) — the stage-0 3D animation geometry ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptAnimationObjDef")) {
        // RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40118454 -- the gate is bit 15 of +0x14 (preview bit 7)
        // 0x4011B784..0x4011B7A8: +0x14 and +0x70 are read from the table base *(objBase+0x10), not the indexed entry.
        const int32_t defData = defEntry;  // indexed def entry (passed on as scriptDef)
        const uint32_t defBase = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(objBase + 0x10));
        uint32_t defFlags = ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(defBase)->segFlags;
        const int32_t gated = static_cast<int32_t>((defFlags >> 15) & 1);
        if (gated != 0 && geo != 0) {
            SDL_Log("[loadObj] script_animation(99): bit15 set && t0_geo=0x%08x -> skip (0x4011BCDC)",
                    static_cast<uint32_t>(geo));
            return 0;
        }
        uint32_t entry = ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(defBase)->threadEntry;
        if (entry == 0)
            entry = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_playObjAnim);
        int64_t obj = ::manager::initScriptAnimationObj(                                                // 0x4011B7E8
            linkGroup,                                                                                  // linkGroup
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptObjGroup)),  // group
            entry,                                                                                      // entryFunc
            static_cast<int64_t>(pool),  // partition (pool -> CreateScriptAnimationObj group)
            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defData))),  // scriptDef
            gated ? 0u : geo,                                                                           // geo
            charDefPtr,                                                                                 // charDef
            mode,                                                                                       // loadMode
            1);  // keepAfterThreadEnd
        int32_t newObj = static_cast<int32_t>(static_cast<uint32_t>(obj));
        if (newObj == 0) {
            SDL_Log("[loadObj] script_animation(99): initScriptAnimationObj returned 0 — no node");
            return 0;
        }
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptAnimationObjGroup)), 0, 0);
        SDL_Log("[loadObj] script_animation(99) CREATED obj=0x%08x -> isysAddGroupWithLinkParam(group=0x40209230)",
                static_cast<uint32_t>(newObj));
        // Common tail 0x4011896C with s8 = 0 (0x40117E60).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _AliasLayoutObjDef (type 96) — the alias (accessory) layout object ----
    // loadObj 0x401181a4-0x40118200: aliasTarget = GetGeometryPointerObject(*(charDef+0x20)), the alias target's layout handle.
    if (dispClass != 0 && dispClass == loadObjClassValue("_AliasLayoutObjDef")) {
        // charDef is the host arg block, not a ps2 address: byte 0x20 = block[8] (the geometry ptr).
        int32_t geoField = charDefPtr ? static_cast<int32_t>(charDefPtr[0x20 / 4]) : 0;
        int32_t p7 = static_cast<int32_t>(::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoField))));
        int32_t collisionProcFn = static_cast<int32_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(
            static_cast<uint32_t>(defEntry + offsetof(::manager::AliasLayoutObjDef, collisionProc))));
        uint32_t p6 = collisionProcFn
                          ? static_cast<uint32_t>(collisionProcFn)
                          : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_collisionalias);
        void* obj = ::manager::initAliasLayoutObj(  // 0x4011B54C
            pool, reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defEntry))), charDefPtr, p6,
            static_cast<uint32_t>(p7), mode, 1u);
        int32_t newObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
        SDL_Log("[loadObj] alias_layout(96) initAliasLayoutObj(p7=0x%08x p6=0x%08x) -> obj=0x%08x",
                static_cast<uint32_t>(p7), p6, static_cast<uint32_t>(newObj));
        if (newObj == 0)
            return 0;
        // Common tail 0x4011896C with s8 = 0 (0x40117E60).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _ScriptLwsorientObjDef (type 109), loadObj 0x401186BC..0x40118814 ----
    // The save points' check characters (SAVE_F4 -> CHECK_NML) come through here.
    if (dispClass != 0 && dispClass == loadObjClassValue("_ScriptLwsorientObjDef")) {
        uint32_t charOp = 0;
        const int32_t charRec = decodeObj(static_cast<uint32_t>(defEntry + 4), charOp);
        const int32_t charEntry = charRec ? indexedEntry(charRec, charOp) : 0;  // 0x40118720
        uint32_t ai = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(charEntry + 0xfc));
        if (ai == 0)
            ai = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::scriptFiberMainLoopEmpty);  // 0x4011873c
        // arg6 (a3 = charDef) is read by the callee as a 32-bit address: stage the host arg
        // block in the low-4GB arena.
        static thread_local std::uintptr_t s_lwsCharDef = ::kernel::ps2mem::createPartition(0x40, 0x10);
        std::memcpy(reinterpret_cast<void*>(s_lwsCharDef), charDefPtr, 0x3C);  // the 15-word init info
        // 0x4011BA64..78: s3 = gcGlobalVar cell 0x4022C76C; the groups are s3+8 and s3+12+kind*4.
        const uint32_t gv =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->lwsorientObjGroup));
        const int32_t newObj = ::manager::initScriptLwsorientObj(gv, pool, static_cast<uint32_t>(defEntry),
                                                                 static_cast<uint32_t>(s_lwsCharDef & 0xffffffffu),
                                                                 mode, linkGroup, ai, 0u, 1u);  // 0x4011BA98
        if (newObj == 0) {
            SDL_Log("[loadObj] script_lwsorient(109): initScriptLwsorientObj returned 0 -- no node");
            return 0;
        }
        ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(gv + 8), 0, 0);  // 0x4011BAB4
        const uint32_t charKind = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(charEntry + 4));
        if (charKind != 5)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(gv + 12 + charKind * 4), 0, 0);
        if (::kernel::name_registry::functionOf(*::kernel::ps2mem::ps2ptr<uint32_t>(
                static_cast<uint32_t>(charEntry + 0xfc))) == ::kernel::name_registry::fn::gamecore::nico_defaultAI) {
            ::kernel::_isysDeleteGroup(newObj, ::manager::GetScriptPriorityGroup(static_cast<int>(mode)), 0);
            ::gamecore::AddDefaultAIGroup(newObj);  // 0x401187F0
        }
        if (geo != 0) {  // 0x401187F8
            uint32_t ctrlDefCell = 0;
            ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("ScriptCtrlDef_SCRGflagOnStart"),
                                               ctrlDefCell);
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(newObj))),
                static_cast<int>(::kernel::ps2mem::ps2ptr<const ::gamecore::ScriptCtrlDef>(
                                     *::kernel::ps2mem::ps2ptr<uint32_t>(ctrlDefCell))
                                     ->statusBit));
        }
        SDL_Log("[loadObj] script_lwsorient(109) CREATED obj=0x%08x charDef=0x%08x ai=0x%08x kind=%u",
                static_cast<uint32_t>(newObj), static_cast<uint32_t>(charEntry), ai, charKind);
        // Common tail 0x4011896C with s8 = 1 (0x401187A4).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        const uint32_t cd10 = charDefPtr ? charDefPtr[4] : 0u;
        if (cd10 != 0)
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        return newObj;
    }

    // ---- Branch: _SCREventData, loadObj 0x40117FC4..0x40118038 ----
    // The event object joins gcGlobalVar+0x2FC, the group execCallbackLoop runs each frame.
    if (dispClass != 0 && dispClass == loadObjClassValue("_SCREventData")) {
        const uint32_t pos = charDefPtr ? charDefPtr[0] : 0u;  // 0x40117FD8
        const int32_t area =
            (pos != 0) ? ::gamecore::GetStageAreaNumberByPos(reinterpret_cast<void*>(static_cast<uintptr_t>(pos)))
                       : -1;  // 0x40117FEC
        static thread_local std::uintptr_t s_evCfg = ::kernel::ps2mem::createPartition(0x10, 0x10);
        uint32_t* const cfg = reinterpret_cast<uint32_t*>(s_evCfg);  // sp+32
        cfg[0] = 0u;
        cfg[1] = static_cast<uint32_t>(defEntry);
        cfg[2] = static_cast<uint32_t>(area);
        const int32_t newObj = static_cast<int32_t>(::gamecore::createEventScriptObj(pool, 0, cfg));  // 0x4011801C
        if (newObj == 0)
            return 0;  // 0x40118028
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->eventScriptGroup)), 0,
            0);  // 0x401184D4
        SDL_Log("[loadObj] scr_event CREATED obj=0x%08x def=0x%08x area=%d", static_cast<uint32_t>(newObj),
                static_cast<uint32_t>(defEntry), area);
        // Common tail 0x4011896C with s8 = 0 (0x40117E60).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        const uint32_t cd10 = charDefPtr ? charDefPtr[4] : 0u;
        if (cd10 != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _AmbientTextureDef, loadObj 0x4011857C..0x401185A4 ----
    // a2 = 0 at 0x4011859C is dead: initAmbientLightObj overwrites it at 0x400CEDFC.
    if (dispClass != 0 && dispClass == loadObjClassValue("_AmbientTextureDef")) {
        const int32_t newObj = ::manager::initAmbientLightObj(static_cast<int32_t>(pool), defEntry);
        SDL_Log("[loadObj] ambient_texture CREATED obj=0x%08x def=0x%08x", static_cast<uint32_t>(newObj),
                static_cast<uint32_t>(defEntry));
        if (newObj == 0)
            return 0;  // 0x4011896C
        // Common tail 0x4011896C with s8 = 0 (0x40117E60).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        const uint32_t cd10 = charDefPtr ? charDefPtr[4] : 0u;
        if (cd10 != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _AdpcmPackage, loadObj 0x4011894C..0x40118968 ----
    // Creates nothing (s2 stays 0), so the tail returns 0. No null test on the position here.
    if (dispClass != 0 && dispClass == loadObjClassValue("_AdpcmPackage")) {
        const int32_t area = ::gamecore::GetStageAreaNumberByPos(
            reinterpret_cast<void*>(static_cast<uintptr_t>(charDefPtr ? charDefPtr[0] : 0u)));  // 0x40118960
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(defEntry + 0xc)) =
            static_cast<uint32_t>(area);  // 0x40118968
        SDL_Log("[loadObj] adpcm_package def=0x%08x area=%d", static_cast<uint32_t>(defEntry), area);
        return 0;
    }

    // ---- Branch: _SCameraLwsAnimationParam, RETAIL loadObj 0x4011BB88..0x4011BBAC ----
    // Creates nothing (s2 stays 0): it copies the element's position into the param's +0xBC (preview
    // +0xD0, which lands 0x14 past the retail record).
    if (dispClass != 0 && dispClass == loadObjClassValue("_SCameraLwsAnimationParam")) {
        const uint32_t pos = charDefPtr ? charDefPtr[0] : 0u;  // lw v0,0(s4)
        ::manager::SCameraLwsAnimationParam* const param =
            ::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(defEntry));
        float* const refPos[3] = {&param->refPosX, &param->refPosY, &param->refPosZ};
        for (uint32_t k = 0; k < 3; ++k)
            std::memcpy(refPos[k], ::kernel::ps2mem::ps2ptr<uint32_t>(pos + k * 4u), 4);
        return 0;  // 0x4011896C
    }

    // ---- Branch: _PathObject, loadObj 0x40118074..0x401180EC ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_PathObject")) {
        const int32_t newObj = ::kernel::_isysCreateObj(static_cast<int32_t>(pool), 28, 96, 0,
                                                        static_cast<int32_t>(::kernel::name_registry::handleOf(
                                                            ::kernel::name_registry::fn::gamecore::delISysPathObj)),
                                                        16);
        if (newObj == 0)
            return 0;  // 0x401180ac
        ::kernel::ps2mem::ps2ptr<::gamecore::ISysPathObj>(static_cast<std::uint32_t>(newObj))->hostArea =
            static_cast<std::int32_t>(initStageParam3());
        const uint32_t group = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::gamecore::PathObject>(static_cast<uint32_t>(defEntry))->group);
        if (::gamecore::initISysPathObj(
                reinterpret_cast<::gamecore::ISysPathObj*>(static_cast<uintptr_t>(static_cast<uint32_t>(newObj))),
                reinterpret_cast<int*>(charDefPtr), defEntry, group) != 0)
            ::manager::isysAddGroupWithLinkParam(
                newObj,
                static_cast<int32_t>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup0)) +
                    group * 4u),
                0, 0);
        // Common tail 0x4011896c with s8 = 0 (0x40117e60).
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- _SlowGroupNameDef (RETAIL 0x4011BBF0), _SlowGroupDef (0x401188C8) and _AnimObjSegmentDef
    // (0x40118910): beq to the tail 0x4011896C with s2 = 0, so nothing is created. SLOWMODEL tiles come
    // from initSlowObject.
    if (dispClass != 0 &&
        (dispClass == loadObjClassValue("_SlowGroupNameDef") || dispClass == loadObjClassValue("_SlowGroupDef") ||
         dispClass == loadObjClassValue("_AnimObjSegmentDef"))) {
        SDL_Log("[loadObj] class=0x%08x (%s) creates nothing", static_cast<uint32_t>(dispClass),
                dispClass == loadObjClassValue("_SlowGroupNameDef") ? "slow_group_name"
                : dispClass == loadObjClassValue("_SlowGroupDef")   ? "slow_group"
                                                                    : "anim_obj_segment");
        return 0;
    }

    // ---- Branch: _SpecialEffect, RETAIL loadObj 0x4011B2D8..0x4011B2FC ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_SpecialEffect")) {
        const int32_t newObj = static_cast<int32_t>(::gamecore::createSpecialEffectObj(
            static_cast<std::uintptr_t>(pool), static_cast<std::uintptr_t>(static_cast<uint32_t>(defEntry)),
            charDefPtr));
        SDL_Log("[loadObj] special_effect CREATED obj=0x%08x def=0x%08x", static_cast<uint32_t>(newObj),
                static_cast<uint32_t>(defEntry));
        if (newObj == 0)
            return 0;  // 0x4011BD44
        ::manager::isysAddGroupWithLinkParam(
            newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->specialEffectGroup)), 0,
            0);  // 0x4011B800
        // Common tail 0x4011BCDC with s8 = 0.
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    // ---- Branch: _LightObjDef, RETAIL loadObj 0x4011B860..0x4011B874 ----
    if (dispClass != 0 && dispClass == loadObjClassValue("_LightObjDef")) {
        // initLightObj reads the init block through 32-bit addresses: stage it in the low-4GB arena.
        static thread_local std::uintptr_t s_lightCharDef = ::kernel::ps2mem::createPartition(0x40, 0x10);
        std::memcpy(reinterpret_cast<void*>(s_lightCharDef), charDefPtr, 0x3C);
        const int32_t newObj = ::manager::initLightObj(
            static_cast<int32_t>(pool),
            ::kernel::ps2mem::ps2ptr<const ::manager::LightObjDef>(static_cast<uint32_t>(defEntry)),
            ::kernel::ps2mem::ps2ptr<const ::manager::LightObjInitRec>(s_lightCharDef));
        SDL_Log("[loadObj] light CREATED obj=0x%08x def=0x%08x", static_cast<uint32_t>(newObj),
                static_cast<uint32_t>(defEntry));
        if (newObj == 0)
            return 0;
        // Common tail 0x4011BCDC with s8 = 0.
        if (linkGroup != 0)
            ::manager::isysAddGroupWithLinkParam(newObj, static_cast<int32_t>(linkGroup), 0, 0);
        if ((charDefPtr ? charDefPtr[4] : 0u) != 0) {
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)), 0, 0);
            ::manager::isysAddGroupWithLinkParam(
                newObj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->loadObjGroup)), 0, 0);
        }
        return newObj;
    }

    SDL_Log("[loadObj] class=0x%08x not a known _XxxDef -> skipped", static_cast<uint32_t>(dispClass));
    return 0;
}
}  // namespace gamecore
