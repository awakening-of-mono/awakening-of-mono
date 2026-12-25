#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/canonical_decls.h"  // manager::GetLayoutClass, GetCharacterClass, GetMotionResourceFrames
#include "../../manager/render/gl.h"     // glEnable, glDisable, glColor4f (global scope)
#include "../../manager/geometry/layout_obj_child_links.h"  // manager::GetLayoutClassObjectName
#include "../horse/horse_common_decls.h"                    // gamecore::nico_GetPlayerCharacterRidingHorseObject
#include "../../kernel/kernel_decls.h"                      // isysGetLinkNum, isysGetLinkMax
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// ============================================================================
// FUNCTION BINDINGS
// ============================================================================

namespace manager {
struct KPrintfContext;
}  // (namespace manager)

namespace manager {
inline void kprintfContextCentering(void* ctx, const char* fmt, ...);
}
using ::manager::kprintfContextCentering;
//  lists unchanged -- including iosInitKPrintfContext3D's UNRECOVERABLE: GPR-before-FPR argument
//  order, which the six call sites below must keep agreeing with.]
// int32_t iosInitKPrintfContext3D(float* ctx, const float* pos,
//                                 int32_t alpha, int32_t dynamics,
//                                 float r, float g, float b, float a);
// void    iosSetKPrintfColorContext(float r, float g, float b, float a,
//                                   ::manager::KPrintfContext& ctx, uint32_t alpha);
// void    iosSetKPrintfLocateContextRelativePosition(float dx, float dy,
//                                                    ::manager::KPrintfContext& ctx);
namespace manager {
inline int32_t iosInitKPrintfContext3D(float* ctx, const float* pos, int32_t alpha, int32_t dynamics, float r, float g,
                                       float b, float a);
inline void iosSetKPrintfColorContext(float r, float g, float b, float a, KPrintfContext& ctx, uint32_t alpha);
inline void iosSetKPrintfLocateContextRelativePosition(float dx, float dy, KPrintfContext& ctx);
}  // namespace manager
using ::manager::iosInitKPrintfContext3D;
using ::manager::iosSetKPrintfColorContext;
using ::manager::iosSetKPrintfLocateContextRelativePosition;

// ============================================================================
// UNRECOVERABLE: Five debug visualization callees with sect=0, sym.addr=0x00000000
//
// These are runtime-linked imports from an external PS2 debug module that is not
// present in the GAMECORE.XFF image. The relocation table names them but provides
// no target address (addr=0), so there is no code to match and no logic to recover.
//
// EVIDENCE from dump_xff_reloc.py on GAMECORE.XFF (base 0x40100000), all four below
// from THIS function (DebugDispObjectStatus, 0x40103228):
//   DebugSetTurnFront:      vaddr=0x4010387c sym_idx=773  sym.addr=0x00000000 sym.sect=0
//   DebugDispArc:           vaddr=0x401038c4 sym_idx=1364 sym.addr=0x00000000 sym.sect=0
//   DebugDispRadiusIndicator: vaddr=0x40103960 sym_idx=2100 sym.addr=0x00000000 sym.sect=0
//   DebugDispArrow:         vaddr=0x40103ef0 sym_idx=3003 sym.addr=0x00000000 sym.sect=0
//   (each called multiple times within this function)
//
// 🛑 EVERY `vaddr=` ON THE FOUR LINES ABOVE IS A CALL SITE, NOT AN ENTRY POINT. None of
// these four functions HAS an entry address -- that is the whole point of sym.addr=0.  The
// number is where the CALLER's `jal` sits inside DebugDispObjectStatus.  Spelled out on
// DebugDispLineCircle below since 2026-09-04 (check_empty_bodies.py had read its call-site
// vaddr as an entry and reported the CALLER's 117 instructions as a defect); recorded here
// for the other four on 2026-09-04 because they carry the identical trap and only the
// absence of a `jr ra` within the disassembly window kept the tool from reporting them the
// same way.  RE-MEASURED at all five addresses, preview GAMECORE_relocated.bin:
//   4010387c / 401038c4 / 40103960 / 40103ef0 / 40100368  ->  `0c000000  jal 0x40000000`
// i.e. an R_MIPS_26 whose target field is still ZERO because the symbol is undefined.  A
// zeroed jal field is the tell for an unresolved import and is NOT the bare-module-base
// artifact of an unapplied-but-resolvable reloc.  The containing entry 0x40103228 is a true
// entry by the preceding-epilogue test (`jr ra` 0x40103220 + `addiu sp,sp,192` delay slot,
// then `addiu sp,sp,-384`).
//
// ABSENCE RE-PROVEN for all five on 2026-09-04, not inherited: each name appears in the
// GAMECORE.XFF string table (so the symbols are REAL -- these are not invented names) and in
// NO symbol table of either build of any module.  Oracle-checked in both directions first:
// DebugDumpMotion and spriteCreateObject resolve to addresses, a nonsense name reports clean.
//
// DebugDispLineCircle joins the group from a DIFFERENT function, added 2026-09-02:
//   DebugDispLineCircle:    vaddr=0x40100368 sym_idx=2808 sym.addr=0x00000000 sym.sect=0
//   -- called from gamecore::updatePlayerCharacterState (0x401001e8), the second of that
//   function's three absent-module call sites (see
//   gamecore/player/controller_input.h). Args: a0=matrix pointer
//   (a stack rotation matrix built two calls earlier via iosUnitMatrix + iosRotMatrixX),
//   f12=1.0f (radius/scale); no other argument register is freshly set or forwarded into
//   this call, so the 2-argument shape below is everything the call site provides. Same
//   external absent-module class as the other four: nothing observable to emulate.
//
// CHOICE: Empty bodies that compile but produce no visual output. Tie-breaker:
// the PS2 debug module is absent from this image, so there is nothing to emulate.
// These are kept callable so the port logic compiles 1:1 against the binary's
// control flow; the calls exist but do nothing until/unless the debug module
// is reverse-engineered separately.
// ============================================================================

namespace gamecore {

// UNRECOVERABLE: DebugSetTurnFront — sect=0 import, sym.addr=0x00000000, debug module absent.
// Evidence: CALL-SITE vaddr=0x4010387c R_MIPS_26 sym_idx=773 name='DebugSetTurnFront' sym.sect=0
// (that vaddr is the caller's `jal 0x40000000` inside DebugDispObjectStatus -- this function
//  has NO entry address; see the group block above.)
inline void DebugSetTurnFront(float /*f12*/, const float* /*pos*/) {}

// UNRECOVERABLE: DebugDispArc — sect=0 import, sym.addr=0x00000000, debug module absent.
// Evidence: CALL-SITE vaddr=0x401038c4 R_MIPS_26 sym_idx=1364 name='DebugDispArc' sym.sect=0
// (caller's `jal 0x40000000`; no entry address exists -- see the group block above.)
inline void DebugDispArc(float /*f12*/, float /*f13*/, float /*f14*/, float /*f15*/, float /*f16*/) {}

// UNRECOVERABLE: DebugDispRadiusIndicator — sect=0 import, sym.addr=0x00000000, debug module absent.
// Evidence: CALL-SITE vaddr=0x40103960 R_MIPS_26 sym_idx=2100 name='DebugDispRadiusIndicator' sym.sect=0
// (caller's `jal 0x40000000`; no entry address exists -- see the group block above.)
inline void DebugDispRadiusIndicator(const void* /*pos*/, float /*f12*/, float /*f13*/, float /*f14*/, float /*f15*/) {}

// UNRECOVERABLE: DebugDispBox — sect=0 import, sym.addr=0x00000000, debug module absent.
// Evidence: CALL-SITE vaddr=0x401564d4 (RETAIL) R_MIPS_26 sym_idx=2239 name='DebugDispBox' sym.sect=0
// (SCRFuncHorseBossCircumferenceMain's `jal 0x40000000`; a0 = a box matrix, a1 = 4.)
inline void DebugDispBox(const void* /*matrix*/, std::int32_t /*kind*/) {}

// UNRECOVERABLE: DebugDispArrow — sect=0 import, sym.addr=0x00000000, debug module absent.
// Evidence: CALL-SITE vaddr=0x40103ef0 R_MIPS_26 sym_idx=3003 name='DebugDispArrow' sym.sect=0
// (caller's `jal 0x40000000`; no entry address exists -- see the group block above.)
inline void DebugDispArrow(const void* /*from*/, const void* /*to*/, float /*f12*/, int /*a2*/) {}

// UNRECOVERABLE: DebugDispLineCircle — sect=0 import, sym.addr=0x00000000, debug module absent.
// ⚠ THIS FUNCTION HAS NO ENTRY ADDRESS. The number below is the CALLER's instruction address,
// not this function's. Recorded here because check_empty_bodies.py listed this body as a
// 117-instruction DEFECT on 2026-09-04 by reading that call-site vaddr as an entry point: at
// that address the image holds `0c000000  jal 0x40000000` — an UNAPPLIED R_MIPS_26 whose field
// is zero — inside gamecore::updatePlayerCharacterState (real entry 0x401001e8,
// `addiu sp,sp,-240`), so the 117 instructions it counted were the CALLER's.
// Evidence, R_MIPS_26 call-site relocation in updatePlayerCharacterState:
//   caller vaddr = 0x40100368, sym_idx=2808, sym.sect=0, sym.addr=0x00000000
//   the name that relocation carries is the one this body is declared under.
// ABSENCE PROVEN, not assumed (2026-09-04): the symbol is in NO symbol table — preview and
// retail GAMECORE/KERNEL/MANAGER all searched — and a byte search of every file in
// isos/preview and isos/retail finds the string exactly ONCE in preview/GAMECORE.XFF and once
// in retail/GAMECORE.XFF, which are GAMECORE's own import-name strings. No module defines it;
// MODULES/MODULES2/MODULES3 hold only IOP .IRX modules. So there is no code to port, in either
// build. Contrast the recoverable look-alike: 'testGetCamPos' is likewise a sect=0 import but
// IS defined, at preview GAMECORE 0x4010A500 — absence had to be
// measured, not inferred from sect=0.
// Call-site shape: a0=matrix (a stack rotation matrix), f12=radius/scale; see the group
// comment above. Empty body is the only faithful option — see the CHOICE recorded there.
inline void DebugDispLineCircle(const void* /*matrix*/, float /*f12*/) {}

}  // namespace gamecore

namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void GetCharacterClassControlFrontDirection(float* outDir, const ::manager::CharacterClass* cc);
void GetCharacterClassMotionFrontDirection(float* out, int32_t cc);
const char* DEBUG_get_cur_using_anb_file_name(int32_t objHandle, const char* defaultName);
void DebugDispCollisionEdge(const int32_t* edgeData, int count);
void DEBUG_disp_center_collision_attribute_info(void* charColAttr, void* ctx);
}  // namespace manager

namespace kernel {
inline void iosSPrintf(char* dst, const char* fmt, ...);  // kernel_decls.h
}

namespace gamecore {
inline uint32_t stagemanager_getSegmentVariation();  // stage/seamless_stage_accessors.h
void GetStageCenter(uint32_t* out, uint32_t pos);
void GetStageName(void* outName);
uint64_t GetStageNumberByPos();
}  // namespace gamecore

extern "C" void setupObjectRenderTransform(uint8_t* objPtr, uint8_t* param);

namespace gamecore {

// Exact port of DebugDispObjectStatus (RETAIL GAMECORE 0x40103260)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40103228 -- the segment variation in place of the stage number, no
// collision attribute under the parent, the water line adds the entry depth; character class offsets
// UPGRADED: mods -- DebugDispObjectStatus is hookable
inline void DebugDispObjectStatus(void* ctx, uintptr_t obj, int mode, float time) {
    AOM_MOD_HOOK(DebugDispObjectStatus, ctx, obj, mode, time);
    alignas(16) uint8_t fr[0xF0];  // sp+0x00..0xEF
    float* const stageCenter = reinterpret_cast<float*>(fr + 0x00);
    float* const v20 = reinterpret_cast<float*>(fr + 0x20);
    float* const v30 = reinterpret_cast<float*>(fr + 0x30);
    float* const v40 = reinterpret_cast<float*>(fr + 0x40);
    float* const v50 = reinterpret_cast<float*>(fr + 0x50);
    float* const v60 = reinterpret_cast<float*>(fr + 0x60);
    float* const v70 = reinterpret_cast<float*>(fr + 0x70);
    float* const v80 = reinterpret_cast<float*>(fr + 0x80);
    float* const v90 = reinterpret_cast<float*>(fr + 0x90);
    float* const vA0 = reinterpret_cast<float*>(fr + 0xA0);
    float* const vB0 = reinterpret_cast<float*>(fr + 0xB0);
    float* const vE0 = reinterpret_cast<float*>(fr + 0xE0);

    void* const s5 = ctx;
    auto& kctx = *static_cast<::manager::KPrintfContext*>(s5);
    const uint32_t objHandle = static_cast<uint32_t>(obj);

    ::manager::LayoutClass* layoutObj = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(objHandle));
    uint8_t* layoutBytes = reinterpret_cast<uint8_t*>(layoutObj);
    ::manager::LayoutClass* layoutCls = reinterpret_cast<::manager::LayoutClass*>(layoutBytes);
    ::manager::CharacterClass* charaObj = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(objHandle));
    uint8_t* charaBytes = reinterpret_cast<uint8_t*>(charaObj);
    ::manager::CharacterClass* charaCls = reinterpret_cast<::manager::CharacterClass*>(charaBytes);
    const std::int32_t horse = ::gamecore::nico_GetPlayerCharacterRidingHorseObject(static_cast<uint64_t>(obj));
    if (horse != 0) {
        layoutBytes = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse))));
        layoutCls = reinterpret_cast<::manager::LayoutClass*>(layoutBytes);
        layoutObj = layoutCls;
        charaBytes = reinterpret_cast<uint8_t*>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horse))));
        charaCls = reinterpret_cast<::manager::CharacterClass*>(charaBytes);
        charaObj = charaCls;
    }

    const int32_t linkNum = ::kernel::isysGetLinkNum();
    const int32_t linkMax = ::kernel::platform::isysGetLinkMax();
    ::manager::kprintfContext(s5, "LINK: %d/%d\n", linkNum, linkMax);

    // lc+0x130 / lc+0x134 / lc+0x19C are 32-bit PS2 pointer cells (`lw`).
    auto lcPos = [&]() { return ::kernel::ps2mem::ps2ptr<float>(layoutObj->posPtr.addr); };

    ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
    const char* const target = ::kernel::ps2mem::ps2ptr<const char>(layoutObj->name.addr);
    ::manager::kprintfContext(s5, "%s", "TARGET: ");
    ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s\n", target);

    const char* const objName = ::manager::GetLayoutClassObjectName(layoutBytes);
    ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s", "OBJECT: ");
    ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s\n", objName);

    glEnable(kGlCapLineSmooth);
    ::gamecore::GetStageCenter(reinterpret_cast<uint32_t*>(stageCenter), layoutObj->posPtr.addr);
    ::gamecore::GetStageName(fr + 0x10);
    ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s", " AREA: ");
    ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s\n", reinterpret_cast<const char*>(fr + 0x10));
    ::kernel::iosSPrintf(reinterpret_cast<char*>(fr + 0x10), "%d", ::gamecore::stagemanager_getSegmentVariation());
    ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s", " VARIATION: ");
    ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
    ::manager::kprintfContext(s5, "%s\n", reinterpret_cast<const char*>(fr + 0x10));

    for (int32_t i = 0; i < 3; ++i) {
        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        if (i == 1) {
            ::manager::kprintfContext(s5, "  Y: ");
        } else if (i == 0) {
            ::manager::kprintfContext(s5, "  X: ");
        } else if (i == 2) {
            ::manager::kprintfContext(s5, "  Z: ");
        }
        ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
        float v = ::vu0::ps2_fsub(lcPos()[i], stageCenter[i]);
        if (i != 1) {
            v = -v;
        }
        ::manager::kprintfContext(s5, "%+.3f\n", static_cast<double>(v));
    }

    ::manager::kprintfContext(s5, " GLOBAL:\n");
    for (int32_t i = 0; i < 3; ++i) {
        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        if (i == 1) {
            ::manager::kprintfContext(s5, "  Y: ");
        } else if (i == 0) {
            ::manager::kprintfContext(s5, "  X: ");
        } else if (i == 2) {
            ::manager::kprintfContext(s5, "  Z: ");
        }
        ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
        float v = lcPos()[i];
        if (i != 1) {
            v = -v;
        }
        ::manager::kprintfContext(s5, "%+.3f\n", static_cast<double>(v));
    }

    if (charaBytes != nullptr) {
        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        ::manager::kprintfContext(s5, "FINDER: ");
        ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
        ::manager::kprintfContext(s5, "%d/%d\n", charaObj->collisionFinderCount, charaObj->collisionFinderCapacity);
        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        ::manager::kprintfContext(s5, "   RAD: ");
        ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, kctx, 0);
        ::manager::kprintfContext(s5, "%.2f\n", static_cast<double>(charaObj->collisionRadius));
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(objHandle));
    }

    if (mode == 10) {
        return;
    }
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    if (iosInitKPrintfContext3D(static_cast<float*>(s5), lcPos(), 0, 1, 1.0f, 1.0f, 1.0f, 1.0f) == 0) {
        return;
    }
    ::iosSetKPrintfLocateContextRelativePosition(0.0f, (mode != 0) ? 64.0f : 0.0f, kctx);

    if (mode != 0 && static_cast<const int8_t>(layoutObj->debugMoveMode) != 0) {
        if ((::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(time, 4.0f)) & 3) != 0) {
            kprintfContextCentering(s5, "\xB6\xAF\xC0\xA9\xB0\xDC\xC6\xB0\xC3\xE6\n");  // 強制移動中
        } else {
            kprintfContextCentering(s5, "\n");
        }
    }

    if (charaBytes != nullptr) {
        glColor4f(0x1.333332p-2f, 0x1.999998p-4f, 0.0f, 1.0f);
        glDisable(kGlCapPolygonSmooth);
        ::gamecore::DebugSetTurnFront(charaObj->collisionRadius, lcPos());
        const float num = static_cast<float>(charaObj->collisionFinderCount);
        const float den = static_cast<float>(charaObj->collisionFinderCapacity);
        ::gamecore::DebugDispArc(::vu0::ps2_div(num, den), 0.0f, 0x1.47ae14p-6f, 0x1.999998p-1f, 0x1.e66666p-1f);
    }

    if (charaBytes == nullptr) {
        return;
    }
    const ::manager::AnimationClass* const motCtl = &charaObj->animation;  // s3
    const ::manager::DamageClass* const dmgLock = &charaObj->damage;       // sp+248

    const uint32_t motion = motCtl->curAnimation.addr;
    const uint32_t motionRes = (motion != 0) ? motion + 0x50 : 0u;
    int32_t maxFrame = -1;
    if (motionRes != 0) {
        const int32_t frames = ::manager::GetMotionResourceFrames(static_cast<int32_t>(motionRes));
        maxFrame = ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(static_cast<float>(frames), motCtl->invMotionStretchRatio));
    }
    const char* const anbName =
        (motionRes != 0)
            ? ::manager::DEBUG_get_cur_using_anb_file_name(
                  static_cast<int32_t>(objHandle),
                  "\xA5\xD6\xA5\xEC\xA5\xF3\xA5\xC9\xA4\xCA\xA4\xCE\xA4\xC7\xCA\xA3\xBF\xF4")  // ブレンドなので複数
            : "NULL";

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    ::gamecore::DebugDispRadiusIndicator(lcPos(), charaObj->collisionRadius, 0.0f, 0.0f, 0.0f);

    if (mode != 0) {
        const char* const none = "\xA4\xCA\xA4\xB7";  // なし
        const uint32_t ctlMode = charaObj->controlMode;
        ::manager::ControlModeDef* const ctlModeObj = ::kernel::ps2mem::ps2ptr<::manager::ControlModeDef>(ctlMode);
        kprintfContextCentering(s5, "%s\n",
                                (ctlMode != 0) ? ::kernel::ps2mem::ps2ptr<const char>(ctlModeObj->name) : none);

        const char* request = none;
        if (charaObj->motionChangeRequest != 0) {
            const uint32_t req = static_cast<const uint32_t>(charaObj->requestedMotion);
            request =
                ::kernel::ps2mem::ps2ptr<const char>(::kernel::ps2mem::ps2ptr<const ::manager::MotOriKind>(req)->name);
        }
        kprintfContextCentering(s5, "\xC1\xAB\xB0\xDC\xA5\xEA\xA5\xAF\xA5\xA8\xA5\xB9\xA5\xC8: %s\n",  // 遷移リクエスト
                                request);

        ::iosSetKPrintfColorContext(0.5f, 0x1.999998p-1f, 1.0f, 1.0f, kctx, 0);
        const uint32_t mot = motCtl->curAnimation.addr;
        kprintfContextCentering(
            s5, "%s\n",
            (mot != 0) ? ::kernel::ps2mem::ps2ptr<const char>(*::kernel::ps2mem::ps2ptr<const uint32_t>(mot)) : "NULL");
        kprintfContextCentering(s5, "%s\n", anbName);

        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        kprintfContextCentering(s5, "%.4ffr/%d(\xC1\xB4%dfr) PLAY:%.4ff\n",  // 全
                                static_cast<double>(motCtl->animationFrame), maxFrame, maxFrame + 1,
                                static_cast<double>(motCtl->play));

        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        if (charaObj->variablePlayback != 0) {
            ::iosSetKPrintfColorContext(0.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
            kprintfContextCentering(
                s5,
                "\xB2\xC4\xCA\xD1\xBA\xC6\xC0\xB8: %.2f (\xB8\xFB\xC7\xDB:%.2f)\n",  // 可変再生 勾配
                static_cast<double>(motCtl->motionSpeed), static_cast<double>(charaObj->variablePlaybackGradient));
        } else {
            kprintfContextCentering(s5, "\xB2\xC4\xCA\xD1\xBA\xC6\xC0\xB8\xA4\xCA\xA4\xB7\n");  // 可変再生なし
        }

        if (charaObj->rootTurnScaleRatio == 1.0f) {
            ::iosSetKPrintfColorContext(0.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
            kprintfContextCentering(s5, "\xB2\xC4\xCA\xD1\xB2\xF3\xC5\xBE\xBA\xC6\xC0\xB8: %.2f\n",  // 可変回転再生
                                    static_cast<double>(charaObj->rootTurnScaleRatio));
        } else {
            ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
            kprintfContextCentering(
                s5,
                "\xB2\xC4\xCA\xD1\xB2\xF3\xC5\xBE\xBA\xC6\xC0\xB8\xA4\xCA\xA4\xB7\n");  // 可変回転再生なし
        }

        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        const float interp = charaObj->motInterpRatio;
        if (interp < 0.0f || 1.0f <= interp) {
            kprintfContextCentering(s5, "\xCA\xE4\xB4\xD6\xBD\xE8\xCD\xFD\xA4\xCA\xA4\xB7\n");  // 補間処理なし
        } else {
            ::iosSetKPrintfColorContext(1.0f, 1.0f, 0.0f, 1.0f, kctx, 0);
            const float span = charaObj->motInterpFrames;
            float cur = ::vu0::ps2_fmul(span, charaObj->motInterpRatio);
            if (motCtl->curAnimation.addr != 0) {
                cur = ::vu0::ps2_fmul(cur, motCtl->invMotionStretchRatio);
            }
            kprintfContextCentering(s5, "\xCA\xE4\xB4\xD6\xBD\xE8\xCD\xFD\xC3\xE6: %.2f/%.2f\n",  // 補間処理中
                                    static_cast<double>(cur), static_cast<double>(span));
        }

        ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, kctx, 0);
        const uint32_t root = static_cast<const uint32_t>(charaObj->motRootDyn);
        kprintfContextCentering(s5, "\xA5\xEB\xA1\xBC\xA5\xC8\xB0\xDC\xC6\xB0:%s\n",  // ルート移動
                                (root != 0) ? ::kernel::ps2mem::ps2ptr<const char>(
                                                  ::kernel::ps2mem::ps2ptr<const ::manager::MotRootDyn>(root)->name)
                                            : "NULL");
        kprintfContextCentering(s5, "%.2f %.2f %.2f\n", static_cast<double>(charaObj->motionInterpRootOfs[0]),
                                static_cast<double>(charaObj->motionInterpRootOfs[1]),
                                static_cast<double>(charaObj->motionInterpRootOfs[2]));
    }

    // Parented (lc+0x124 != 0): the parent geometry pointer at lc+0xC0.
    if (static_cast<const uint32_t>(layoutObj->hasGeometryPointer) != 0) {
        ::manager::GeometryPointer* const geo = &layoutObj->geometryPointer;  // s8
        glColor4f(0.0f, 0.0f, 1.0f, 1.0f);
        kprintfContextCentering(s5, "\xA5\xDA\xA5\xA2\xA5\xEC\xA5\xF3\xA5\xC8\xC3\xE6\n");  // ペアレント中
        if (mode != 0) {
            kprintfContextCentering(
                s5,
                "\xA5\xDA\xA5\xA2\xA5\xEC\xA5\xF3\xA5\xC8\xCC\xCC\xB7\xB9\xBC\xD0(\xCA\xBF\xB6\xD1): "
                "%.2f(%.2f)deg\n",  // ペアレント面傾斜(平均)
                static_cast<double>(charaObj->parentPlaneSlopeDegree),
                static_cast<double>(charaObj->parentPlaneSlopeAverage));
            kprintfContextCentering(
                s5,
                "\xBC\xD0\xCC\xCC\xBE\xE5\xCA\xFD\xA4\xAB\xA4\xE9\xA4\xCE\xB3\xD1\xC5\xD9(\xCA\xBF\xB6"
                "\xD1): %.2f(%.2f)deg\n",  // 斜面上方からの角度(平均)
                static_cast<double>(charaObj->parentPlaneTurnYAngle),
                static_cast<double>(charaObj->slopeUpwardAngleAverage));
            if (static_cast<const uint32_t>(charaObj->parentEdgeSearch.found) != 0) {
                kprintfContextCentering(
                    s5,
                    "\xA5\xDA\xA5\xA2\xA5\xEC\xA5\xF3\xA5\xC8\xCC\xCC\xA4\xCE\xBE\xE5\xCA\xFD\xA4\xCB\xA5\xA8\xA5\xC3\xA5"
                    "\xB8\xA4\xAC\xA4\xA2\xA4\xEB(\xA5\xA8\xA5\xC3\xA5\xB8\xB7\xB9\xBC\xD0:%.2fdeg)\n",  // 上方にエッジがある
                    static_cast<double>(charaObj->parentEdgeSearch.edgeSlope));
            }
            if (static_cast<const uint32_t>(charaObj->parentEdgeSearch.hasUpperPlane) != 0) {
                kprintfContextCentering(
                    s5,
                    "\xA5\xDA\xA5\xA2\xA5\xEC\xA5\xF3\xA5\xC8\xCC\xCC\xA4\xCE\xBE\xE5\xA4\xCB\xCC\xCC\xA4\xAC\xA4\xA2\xA4"
                    "\xEB(\xCC\xCC\xB7\xB9\xBC\xD0:%.2fdeg)\n",  // 上に面がある
                    static_cast<double>(charaObj->parentEdgeSearch.upperPlaneSlope));
            }
        }

        ::manager::GetGeometryPointerPosition(v20, geo);
        if (iosInitKPrintfContext3D(v30, v20, 0, 1, 1.0f, 1.0f, 1.0f, 1.0f) != 0) {
            kprintfContextCentering(v30, "PGP\n");
        }
        ::manager::GetGeometryPointerPosition(v30, geo);
        ::gamecore::DebugDispRadiusIndicator(v30, 0x1.999998p-4f, 0.0f, 0.0f, 0.0f);
        ::gamecore::DebugDispRadiusIndicator(v30, 0x1.eb851ep-6f, 0.0f, 0.0f, 0.0f);

        // v60.xyz = mat[3].xyz * 0.1 (w kept from mat[3]); v50.xyz = v40.xyz + v60.xyz (w from v40).
        ::manager::GetGeometryPointerPosition(v40, geo);
        const ::manager::GeoDynamics* const mat = layoutObj->geoDynamics.get();
        ::vu0::store(v60, ::vu0::vmulbc_xyz_x(::vu0::load(mat->groundVelocityDelta),
                                              ::vu0::vec4f{0x1.999998p-4f, 0.0f, 0.0f, 0.0f}));
        ::vu0::store(v50, ::vu0::vadd_xyz(::vu0::load(v40), ::vu0::load(v60)));
        glColor4f(0x1.999998p-1f, 0x1.999998p-1f, 0x1.999998p-1f, 1.0f);
        ::gamecore::DebugDispArrow(v40, v50, 0x1.333332p-2f, 0);
        glColor4f(0.0f, 0x1.333332p-2f, 1.0f, 1.0f);
        ::gamecore::DebugDispArrow(v40, v50, 0x1.333332p-2f, 1);

        ::manager::GetGeometryPointerPosition(v70, geo);
        const ::manager::GeoDynamics* const mat0 = layoutObj->geoDynamics.get();
        ::vu0::store(v80, ::vu0::vadd_xyz(::vu0::load(v70), ::vu0::load(mat0->groundVelocity)));
        glColor4f(0x1.999998p-1f, 0x1.999998p-1f, 0x1.999998p-1f, 1.0f);
        ::gamecore::DebugDispArrow(v70, v80, 0x1.333332p-2f, 0);
        glColor4f(0.0f, 1.0f, 0x1.333332p-2f, 1.0f);
        ::gamecore::DebugDispArrow(v70, v80, 0x1.333332p-2f, 1);
    }

    // Each axis tip: v.xyz *= scale; v.xyz = pos.xyz + v.xyz, w taken from pos.
    auto toTip = [&](float* v) {
        const float scale = charaObj->collisionRadius;
        ::vu0::store(v, ::vu0::vmulbc_xyz_x(::vu0::load(v), ::vu0::vec4f{scale, 0.0f, 0.0f, 0.0f}));
        ::vu0::store(v, ::vu0::vadd_xyz(::vu0::load(lcPos()), ::vu0::load(v)));
    };
    auto arrowLen = [&]() { return ::vu0::ps2_fmul(charaObj->collisionRadius, 0x1.999998p-3f); };

    ::manager::GetCharacterClassControlFrontDirection(v30, charaObj);
    toTip(v30);
    glColor4f(0x1.999998p-2f, 0x1.999998p-2f, 0x1.999998p-2f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v30, arrowLen(), 0);
    glColor4f(0x1.1eb85p-4f, 0x1.1eb85p-4f, 0.0f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v30, arrowLen(), 1);

    const float* const q = &charaObj->rootQuaternion[0];
    ::vu0::store(v40, ::vu0::quat_axis_z(::vu0::load(q)));
    toTip(v40);
    glColor4f(0x1.999998p-2f, 0x1.999998p-2f, 0x1.999998p-2f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v40, arrowLen(), 0);
    glColor4f(0.0f, 0x1.1eb85p-4f, 0x1.1eb85p-4f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v40, arrowLen(), 1);

    ::vu0::store(v40, ::vu0::quat_axis_y(::vu0::load(q)));
    toTip(v40);
    glColor4f(0x1.999998p-2f, 0x1.999998p-2f, 0x1.999998p-2f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v40, arrowLen(), 0);
    glColor4f(0.0f, 0x1.1eb85p-4f, 0x1.1eb85p-4f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v40, arrowLen(), 1);

    ::manager::GetCharacterClassMotionFrontDirection(
        v50, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(charaBytes)));
    toTip(v50);
    glColor4f(0x1.999998p-2f, 0x1.999998p-2f, 0x1.999998p-2f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v50, arrowLen(), 0);
    glColor4f(0x1.333332p-3f, 0x1.eb851ep-6f, 0.0f, 1.0f);
    ::gamecore::DebugDispArrow(lcPos(), v50, arrowLen(), 1);

    if (static_cast<const uint32_t>(charaObj->vColFindInfo.linked) != 0) {
        ::manager::GeometryPointer* const vgp = &charaCls->vColFindInfo.geometryPointer;
        ::manager::GetGeometryPointerPosition(v90, vgp);
        if (iosInitKPrintfContext3D(vA0, v90, 0, 1, 0.0f, 1.0f, 1.0f, 1.0f) != 0) {
            kprintfContextCentering(vA0, "%s\n", "VGP");
        }
        glColor4f(0.0f, 1.0f, 1.0f, 1.0f);
        ::manager::GetGeometryPointerPosition(vE0, vgp);
        ::gamecore::DebugDispRadiusIndicator(vE0, 0x1.999998p-4f, 0.0f, 0.0f, 0.0f);
        ::gamecore::DebugDispRadiusIndicator(vE0, 0x1.eb851ep-6f, 0.0f, 0.0f, 0.0f);
    }

    if (static_cast<const uint32_t>(charaObj->vColEdgeSearch.found) != 0) {
        ::manager::GeometryPointer* const egp = &charaCls->vColEdgeSearch.geometryPointer;
        ::manager::GetGeometryPointerPosition(v60, egp);
        if (iosInitKPrintfContext3D(v70, v60, 0, 1, 1.0f, 0x1.666666p-1f, 1.0f, 1.0f) != 0) {
            kprintfContextCentering(v70, "%s\n", "EGP");
        }
        glColor4f(1.0f, 0x1.666666p-1f, 1.0f, 1.0f);
        ::manager::GetGeometryPointerPosition(vB0, egp);
        ::gamecore::DebugDispRadiusIndicator(vB0, 0x1.999998p-4f, 0.0f, 0.0f, 0.0f);
        ::gamecore::DebugDispRadiusIndicator(vB0, 0x1.eb851ep-6f, 0.0f, 0.0f, 0.0f);
        if (mode != 0) {
            const char* const heightLine =
                "\xA5\xA8\xA5\xC3\xA5\xB8\xB9\xE2:%.2f \xA5\xA8\xA5\xC3\xA5\xB8\xCD\xAD\xB8\xFA\xB9\xE2\xC5\xD9:%.2f "
                "\xB5\xF7\xCE\xA5:%.2f\n";  // エッジ高 エッジ有効高度 距離
            // The binary passes the distance under the effective-height label and the reverse.
            if (static_cast<const uint32_t>(charaObj->vColEdgeSearch.hasUpperPlane) != 0) {
                kprintfContextCentering(
                    s5, "\xA4\xC4\xA4\xAB\xA4\xDE\xA4\xEC\xA4\xEB\xCA\xC9\xA4\xF2\xB8\xA1\xC3\xCE(\xBE"
                        "\xE5\xA4\xCB\xCC\xCC\xA4\xAC\xA4\xA2\xA4\xEB)\n");  // つかまれる壁を検知(上に面がある)
                kprintfContextCentering(s5, heightLine, static_cast<double>(charaObj->vColEdgeSearch.edgeHeight),
                                        static_cast<double>(charaObj->vColDistance),
                                        static_cast<double>(charaObj->vColEdgeSearch.edgeEffectiveHeight));
                kprintfContextCentering(s5,
                                        "\xCA\xC9\xB7\xB9\xBC\xD0:%.2f \xA5\xA8\xA5\xC3\xA5\xB8\xB7\xB9\xBC\xD0:%.2f "
                                        "\xBE\xE5\xCC\xCC\xB7\xB9\xBC\xD0:%.2f \n",  // 壁傾斜 エッジ傾斜 上面傾斜
                                        static_cast<double>(charaObj->vColPlaneSlopeDegree),
                                        static_cast<double>(charaObj->vColEdgeSearch.edgeSlope),
                                        static_cast<double>(charaObj->vColEdgeSearch.upperPlaneSlope));
            } else {
                kprintfContextCentering(
                    s5, "\xA4\xC4\xA4\xAB\xA4\xDE\xA4\xEC\xA4\xEB\xCA\xC9\xA4\xF2\xB8\xA1\xC3\xCE(\xBE"
                        "\xE5\xA4\xCB\xCC\xCC\xA4\xCF\xA4\xCA\xA4\xA4)\n");  // つかまれる壁を検知(上に面はない)
                kprintfContextCentering(s5, heightLine, static_cast<double>(charaObj->vColEdgeSearch.edgeHeight),
                                        static_cast<double>(charaObj->vColDistance),
                                        static_cast<double>(charaObj->vColEdgeSearch.edgeEffectiveHeight));
                kprintfContextCentering(
                    s5,
                    "\xCA\xC9\xB7\xB9\xBC\xD0:%.2f \xA5\xA8\xA5\xC3\xA5\xB8\xB7\xB9\xBC\xD0:%.2f\n",  // 壁傾斜 エッジ傾斜
                    static_cast<double>(charaObj->vColPlaneSlopeDegree),
                    static_cast<double>(charaObj->vColEdgeSearch.edgeSlope));
            }
            ::manager::DebugDispCollisionEdge(reinterpret_cast<const int32_t*>(&charaObj->vColEdgeSearch.edgeObject),
                                              1);
        }
    } else if (static_cast<const uint32_t>(charaObj->vColFindInfo.linked) != 0 && mode != 0) {
        kprintfContextCentering(s5, "\xCA\xC9\xA4\xF2\xC8\xAF\xB8\xAB(\xB5\xF7\xCE\xA5:%.2f)\n",  // 壁を発見(距離)
                                static_cast<double>(charaObj->vColDistance));
    }

    if (static_cast<const uint32_t>(charaObj->hColFindInfo.linked) != 0) {
        ::manager::GeometryPointer* const hgp = &charaCls->hColFindInfo.geometryPointer;
        ::manager::GetGeometryPointerPosition(v60, hgp);
        if (iosInitKPrintfContext3D(v70, v60, 0, 1, 1.0f, 1.0f, 0.0f, 1.0f) != 0) {
            kprintfContextCentering(v70, "HGP\n");
        }
        ::manager::GetGeometryPointerPosition(vB0, hgp);
        ::gamecore::DebugDispRadiusIndicator(vB0, 0x1.999998p-4f, 0.0f, 0.0f, 0.0f);
        ::gamecore::DebugDispRadiusIndicator(vB0, 0x1.eb851ep-6f, 0.0f, 0.0f, 0.0f);
        if (mode != 0) {
            kprintfContextCentering(s5, "\xBE\xB2\xA4\xF2\xC8\xAF\xB8\xAB\n");  // 床を発見
        }
    }

    if (static_cast<const uint32_t>(charaObj->nipPlaneFindFlag) != 0) {
        const float* const ngp = &charaObj->nipPlanePos[0];
        const float* const nip = reinterpret_cast<const float*>(&charaObj->nipPlaneFindFlag);
        if (iosInitKPrintfContext3D(vB0, ngp, 0, 1, 0.0f, 1.0f, 0.0f, 1.0f) != 0) {
            kprintfContextCentering(vB0, "NGP\n");
        }
        ::gamecore::DebugDispRadiusIndicator(ngp, 0x1.999998p-4f, 0.0f, 0.0f, 0.0f);
        ::gamecore::DebugDispRadiusIndicator(ngp, 0x1.eb851ep-6f, 0.0f, 0.0f, 0.0f);
        if (mode != 0) {
            kprintfContextCentering(
                s5,
                "\xB6\xB4\xA4\xDF\xB9\xFE\xA4\xDF\xCC\xCC\xA4\xF2\xC8\xAF\xB8\xAB(\xB5\xF7\xCE\xA5:%.2f "
                "\xB7\xB9\xBC\xD0%.2f\xC5\xD9)\n",  // 挟み込み面を発見(距離 傾斜 度)
                static_cast<double>(::vu0::ps2_sqrtf(nip[1])), static_cast<double>(nip[2]));
        }
    }

    if (dmgLock->damageLock >= 0) {
        kprintfContextCentering(s5, "DMGLOCK\xBB\xC4\xA4\xEA:%.2f\xC9\xC3\n",  // 残り 秒
                                static_cast<double>(dmgLock->damageLockTime));
    }
    if (charaObj->waterIn != 0) {
        kprintfContextCentering(
            s5, "\xBF\xE5\xB0\xE8\xB8\xA1\xC3\xCE: \xBF\xE5\xBF\xBC%.2f \xBF\xAF\xC6\xFE:%.2f\n",  // 水域検知 水深 侵入
            static_cast<double>(charaObj->waterDepth), static_cast<double>(charaObj->waterIntrusion));
    }

    ::setupObjectRenderTransform(charaBytes, static_cast<uint8_t*>(s5));
}

// Exact port of DebugDispItem (PREVIEW GAMECORE 0x40106AB8)
// UPGRADED: mods -- DebugDispItem is hookable
inline void DebugDispItem(void* ctx, const char* itemName, const char* itemLine) {
    AOM_MOD_HOOK(DebugDispItem, ctx, itemName, itemLine);
    ::iosSetKPrintfColorContext(1.0f, 1.0f, 1.0f, 1.0f, *reinterpret_cast<::manager::KPrintfContext*>(ctx), 0);
    ::manager::kprintfContext(ctx, "%s", itemName);

    ::iosSetKPrintfColorContext(0.25f, 0.75f, 1.0f, 1.0f, *reinterpret_cast<::manager::KPrintfContext*>(ctx), 0);
    ::manager::kprintfContext(ctx, "%s\n", itemLine);
}

}  // namespace gamecore