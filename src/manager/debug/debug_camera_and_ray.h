#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>  // std::memcpy, std::strlen, std::strrchr
#include "../../kernel/isys/xff_import_backend.h"
#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/motion_kind_struct.h"

inline void DEBUG_disp_cylinder_object(uint64_t pos, uint64_t orientQuat, uint64_t color, uint64_t mode, float axis,
                                       float radius, float length);

extern "C" void aomcc_debug_execUpdatePosition(uint32_t ps2CodeWord, float* outPos, const float* inPos);

namespace manager {

// Forward declaration for DEBUG_get_base_name — defined later in this file
// but used earlier by DEBUG_get_cur_using_anb_file_name.
const char* DEBUG_get_base_name(const char* path);

// Exact port of DEBUG_update_direction (PREVIEW MANAGER 0x402001E0)
// the FIRST symbol in MANAGER.
// UPGRADED: mods -- DEBUG_update_direction is hookable
// UNRECOVERABLE: nothing.  All three arguments are GPRs (a0/a1/a2) and the return is the
// explicit 0/1 the two exits set, so neither the argument order nor the return type is
// ambiguous here.
inline int32_t DEBUG_update_direction(float* outVec, const float* inVec, int32_t padSelect) {
    AOM_MOD_HOOK(DEBUG_update_direction, outVec, inVec, padSelect);
    using namespace vu0;

    // 4005020C/10: lq/sq — the input is copied out BEFORE any gate, so a rejected call still
    // leaves outVec holding inVec.
    std::memcpy(outVec, inVec, 16);

    // 40050214/18: sect6 symBase 0x40309A80 + 4 — the debug-direction enable word.
    if (reinterpret_cast<const int32_t&>(debugCameraLockMode()) == 0) {
        return 0;  // -> 0x400505E0
    }

    // 4005021C-4005023C: both controllers' status words must have bits 0-1 clear.
    const PadManagerChannel* pad = padManagerData();
    if ((pad->state.held & 3u) != 0)
        return 0;
    if ((pad[1].state.held & 3u) != 0)
        return 0;

    // 40050244-40050278: controller select, then 0..255 -> -1..+1 (127.5 = 0x42FF0000).
    const uint32_t ctrl = (padSelect != 0) ? 0u : 1u;
    const float rawY = static_cast<float>(pad[ctrl].state.rightStickY);
    const float rawX = static_cast<float>(pad[ctrl].state.rightStickX);
    float ax = rawX / 127.5f - 1.0f;     // f20
    float ay = -(rawY / 127.5f - 1.0f);  // f21 (400502A8 neg.s)

    // 400502B0-400502DC: radial dead zone.  0x3E23D708 = 0.16f = 0.4^2.
    const float len2 = ax * ax + ay * ay;
    if (len2 < 0.16f) {
        ay = 0.0f;  // 400502D4
        ax = ay;    // 400502DC mov.s f20,f21
    } else {
        const float len = vsqrt(len2);  // 400502E0 sqrt.s
        const float inv = 1.0f / len;   // 400502F4 div.s
        const float nx = ax * inv;      // 40050304 mul.s f1,f20,f2
        const float ny = ay * inv;      // 400502FC mul.s f3,f21,f2
        if (1.0f < len) {
            ax = nx;  // 40050308
            ay = ny;  // 40050310
        } else {
            // 40050318-40050348: |nx|, |ny| and their 0.4 (0x3ECCCCCC) dead bands.
            const float anx = (nx < 0.0f) ? -nx : nx;  // f2
            const float any = (ny < 0.0f) ? -ny : ny;  // f3
            const float deadX = anx * 0.4f;            // f12
            const float deadY = any * 0.4f;            // f5

            // 40050338-400503C8: X.  The comparison is on the RAW axis against the dead band.
            float newX;
            if (((ax < 0.0f) ? -ax : ax) < deadX) {
                newX = 0.0f;  // 400503C8
            } else {
                const float k = anx / (anx - deadX);
                const float sign = (ax < 0.0f) ? -1.0f : 1.0f;       // f4, 4005037C / 4005039C
                const float mag = ((ax < 0.0f) ? -ax : ax) - deadX;  // 400503B8 / 400503B0
                newX = sign * (mag * k);                             // 400503BC / 400503C4
            }
            ax = newX;  // 400503D8 (delay, always)

            // 400503CC-40050450: Y, instruction-for-instruction the same shape.
            float newY;
            if (((ay < 0.0f) ? -ay : ay) < deadY) {
                newY = 0.0f;  // 40050450
            } else {
                const float k = any / (any - deadY);                 // 40050418
                const float sign = (ay < 0.0f) ? -1.0f : 1.0f;       // 40050404 / 40050424
                const float mag = ((ay < 0.0f) ? -ay : ay) - deadY;  // 40050440 / 40050438
                newY = sign * (mag * k);                             // 40050444 / 4005044C
            }
            ay = newY;  // 40050454
        }
    }

    // 40050458-40050484: sign-preserving square of each axis (`x*(-x)` on the negative arm).
    const float sqX = (ax < 0.0f) ? ax * (-ax) : ax * ax;  // f2
    const float sqY = (ay < 0.0f) ? ay * (-ay) : ay * ay;  // f12
    ay = sqY;                                              // 40050494 (delay, always)
    if (sqX == 0.0f && ay == 0.0f)
        return 0;  // 4005048C / 40050498

    // 400504A4-400504C0: the gain.  0x40D00000 = 6.5f; the float is sect6 symBase 0x40309A80.
    const float gain =
        *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::debugUtilityDeltaTime)) * 6.5f;
    const float angX = sqX * gain;  // f20
    const float angY = ay * gain;   // f21

    // 400504BC-400504E4: axis1 = cross(cameraDir, YUnitVector), w cleared by `vsub.w`.
    //   YUnitVector = (0,1,0,0) — reloc NAME, TRUE cell 0x40033050 (see the banner).
    const CameraContext* cam0 = iosgluGetCameraContext();
    const vec4f camDir0 = load(cam0->direction);
    const vec4f yUnit = {0.0f, 1.0f, 0.0f, 0.0f};                    // YUnitVector
    vec4f axis1 = vopmsub(vopmula(camDir0, yUnit), yUnit, camDir0);  // 400504D8/DC
    axis1.w = 0.0f;                                                  // 400504E0 vsub.w

    // 400504E8-4005050C: axis2 = cross(cameraDir, axis1) — the context is re-fetched.
    const CameraContext* cam1 = iosgluGetCameraContext();
    const vec4f camDir1 = load(cam1->direction);
    vec4f axis2 = vopmsub(vopmula(camDir1, axis1), axis1, camDir1);  // 40050500/04
    axis2.w = 0.0f;                                                  // 40050508 vsub.w

    // 40050510-40050538: two axis-angle matrices.  a2 = 0 (the non-regularised selector) at both
    // sites; matA turns by angX about axis2 (sp+16), matB by angY about axis1 (sp+0).
    alignas(16) float matA[16];  // s1 = sp+96
    alignas(16) float matB[16];  // s0 = sp+160
    alignas(16) float axis1Buf[4];
    alignas(16) float axis2Buf[4];
    store(axis1Buf, axis1);
    store(axis2Buf, axis2);
    iosRotMatrixAxis(matA, axis2Buf, 0, angX);  // 4005051C
    iosRotMatrixAxis(matB, axis1Buf, 0, angY);  // 40050534

    // 4005053C-400505AC: product = matB * matA, row by row (vmulabc.x + vmaddabc.y/.z +
    // vmaddbc.w), stored to sp+32.
    const vec4f b0 = load(matB + 0), b1 = load(matB + 4);
    const vec4f b2 = load(matB + 8), b3 = load(matB + 12);
    alignas(16) float product[16];
    for (int r = 0; r < 4; ++r) {
        store(product + r * 4, mat4_mul_vec4(b0, b1, b2, b3, load(matA + r * 4)));
    }

    // 400505B0-400505D4: outVec = product * inVec.
    const vec4f p0 = load(product + 0), p1 = load(product + 4);
    const vec4f p2 = load(product + 8), p3 = load(product + 12);
    store(outVec, mat4_mul_vec4(p0, p1, p2, p3, load(inVec)));
    return 1;  // 400505DC
}

// Exact port of DEBUG_get_cur_using_anb_file_name (PREVIEW MANAGER 0x40200608)
// UPGRADED: mods -- DEBUG_get_cur_using_anb_file_name is hookable
inline const char* DEBUG_get_cur_using_anb_file_name(int32_t objHandle, const char* defaultName) {
    AOM_MOD_HOOK(DEBUG_get_cur_using_anb_file_name, objHandle, defaultName);
    extern int32_t DldSysUndefSymbol;

    if (objHandle == 0)
        return nullptr;

    uint8_t* charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle))));
    ::manager::CharacterClass* const charClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<uintptr_t>(charClass));
    if (charClass == 0)
        return nullptr;

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t motion = charClassObj->animation.curAnimation.addr;
    if (motion == 0)
        return nullptr;

    const uint32_t ref = motion + 0x50u;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t tag = *ps2ptr<uint32_t>(ref);
    uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                        ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                        : 0u;
    // 0x40050680 lw v1,8(a1): a1 = 0 for a null or undefined base, no guard.
    const uint32_t kind = ps2ptr<const ::kernel::SheetHeader>(base != 0 && base != undef ? base : 0u)->type.addr;
    if (kind != ::kernel::xff_import::resolveImport("_AnimObjDef"))  // lui/addiu 0x4020067C/84
        return defaultName;

    tag = *ps2ptr<uint32_t>(ref);
    base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
               ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
               : 0u;
    uint32_t entry = 0;
    if (base != 0 && base != undef)
        entry = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    return DEBUG_get_base_name(ps2ptr<const char>(*ps2ptr<uint32_t>(entry)));  // lw a0,0(v0); j 0x40201640
}

}  // namespace manager
void glDrawLineStrip(const float* verts, int32_t count, const float* matrix, const float* color, int32_t zTest);
extern "C" void glDrawNull(const float* a0, const float* a1, uint64_t a2, float f12);
namespace manager {

// Exact port of DEBUG_disp_ray (PREVIEW MANAGER 0x40200A70)
// UPGRADED: mods -- DEBUG_disp_ray is hookable
// UNRECOVERABLE: alpha's position among the parameters (f12 against a0..t0; EABI pools are
// independent). CHOICE: last, the GPR-then-float order of the other DEBUG_disp_* ports here.
// 0x1.999998p-3f is 0x3E4CCCCC, one ulp under 0.2f.
inline void DEBUG_disp_ray(const float* start, const float* end, int32_t viaMid, const float* mid, int32_t zTest,
                           float alpha) {
    AOM_MOD_HOOK(DEBUG_disp_ray, start, end, viaMid, mid, zTest, alpha);
    alignas(16) float line[8];                                                              // sp+0
    alignas(16) const float startColor[4] = {1.0f, 0x1.999998p-3f, 0x1.999998p-3f, alpha};  // sp+32
    alignas(16) const float endColor[4] = {0x1.999998p-3f, 0x1.999998p-3f, 1.0f, alpha};    // sp+48
    if (viaMid != 0) {                                                                      // 40050aec beq a2,zero
        alignas(16) float black[4];                                                         // sp+80
        std::memset(black, 0, 16);                                                          // 40050b14 memset
        alignas(16) const float firstColor[4] = {1.0f, 1.0f, 0x1.999998p-3f, alpha};        // sp+64
        black[3] = alpha;                                                                   // sp+92
        alignas(16) const float midColor[4] = {0x1.999998p-3f, 1.0f, 1.0f, alpha};          // sp+96
        std::memcpy(line, start, 16);
        std::memcpy(line + 4, mid, 16);
        ::glDrawLineStrip(line, 2, ::UnitMatrix, firstColor, zTest);  // 40050b50
        std::memcpy(line, mid, 16);
        std::memcpy(line + 4, end, 16);
        ::glDrawLineStrip(line, 2, ::UnitMatrix, black, zTest);                                 // 40050b78
        ::glDrawNull(mid, midColor, static_cast<uint64_t>(static_cast<int64_t>(zTest)), 1.0f);  // 40050b8c
    } else {
        alignas(16) const float rayColor[4] = {0x1.999998p-3f, 1.0f, 0x1.999998p-3f, alpha};  // sp+112
        std::memcpy(line, start, 16);
        std::memcpy(line + 4, end, 16);
        ::glDrawLineStrip(line, 2, ::UnitMatrix, rayColor, zTest);  // 40050bc8
    }
    ::glDrawNull(start, startColor, static_cast<uint64_t>(static_cast<int64_t>(zTest)), 1.0f);  // 40050be4
    ::glDrawNull(end, endColor, static_cast<uint64_t>(static_cast<int64_t>(zTest)), 1.0f);      // 40050bf8
}

// Exact port of DEBUG_set_update_position_method_pointer (PREVIEW MANAGER 0x40201458):
// UPGRADED: mods -- DEBUG_set_update_position_method_pointer is hookable
inline void DEBUG_set_update_position_method_pointer(void* func) {
    AOM_MOD_HOOK(DEBUG_set_update_position_method_pointer, func);
    debugUpdatePositionMethod() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(func));
}

// Exact port of DEBUG_is_locking_debug_camera (PREVIEW MANAGER 0x40201468):
// UPGRADED: mods -- DEBUG_is_locking_debug_camera is hookable
inline int32_t DEBUG_is_locking_debug_camera() {
    AOM_MOD_HOOK(DEBUG_is_locking_debug_camera);
    return reinterpret_cast<const int32_t&>(debugCameraLockMode());
}

// Exact port of DEBUG_update_position (PREVIEW MANAGER 0x40201478):
// UPGRADED: mods -- DEBUG_update_position is hookable
// UNRECOVERABLE: the result after the jalr is the callee's v0; the only word ever stored,
// DebugGlobalMoveWith2ndController, is void and the only caller discards it. Choice: 0.
inline int32_t DEBUG_update_position(float* outPos, const float* inPos) {
    AOM_MOD_HOOK(DEBUG_update_position, outPos, inPos);
    const uint32_t fn = debugUpdatePositionMethod();
    if (reinterpret_cast<const int32_t&>(debugCameraLockMode()) != 0 && fn != 0) {
        aomcc_debug_execUpdatePosition(fn, outPos, inPos);
        return 0;
    }
    std::memcpy(outPos, inPos, 16);
    return 0;
}

// Exact port of DEBUG_get_2d_font_default_height_offset (RETAIL MANAGER 0x402015C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40201590 -- the height comes from getDrawScreenHeight
// UPGRADED: mods -- DEBUG_get_2d_font_default_height_offset is hookable
inline float DEBUG_get_2d_font_default_height_offset() {
    AOM_MOD_HOOK(DEBUG_get_2d_font_default_height_offset);
    return static_cast<float>(::kernel::getDrawScreenHeight()) * 0x1.47ae14p-5f;  // 0x3D23D70A
}

// Exact port of DEBUG_get_cntrl_mode_name (RETAIL MANAGER 0x402015F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402015C8 -- character class offsets
// UPGRADED: mods -- DEBUG_get_cntrl_mode_name is hookable
inline int32_t DEBUG_get_cntrl_mode_name(int32_t objHandle, int32_t defaultName) {
    AOM_MOD_HOOK(DEBUG_get_cntrl_mode_name, objHandle, defaultName);
    if (!objHandle)
        return defaultName;
    // GetCharacterClass: check type byte, return obj+0x90 for types 0x09/0x16
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(objHandle))->type;
    ::manager::CharacterClass* const ccObj =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(objHandle))
                   ->scriptCharacter20.character70
            : nullptr;
    if (ccObj == nullptr)
        return defaultName;
    int32_t modePtr = static_cast<int32_t>(ccObj->controlMode);
    if (!modePtr)
        return defaultName;
    return static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::ControlModeDef>(static_cast<std::uint32_t>(modePtr))->name);
}

// Exact port of DEBUG_get_base_name (PREVIEW MANAGER 0x40201640):
// UPGRADED: mods -- DEBUG_get_base_name is hookable
inline const char* DEBUG_get_base_name(const char* path) {
    AOM_MOD_HOOK(DEBUG_get_base_name, path);
    if (!path)
        return path;
    int len = static_cast<int>(std::strlen(path));
    for (int i = len - 2; i >= 0; --i) {
        if (path[i] == '/')
            return path + i + 1;
    }
    return path;
}

// Exact port of DEBUG_get_base_name_extention_cut (PREVIEW MANAGER 0x402016A8):
// UPGRADED: mods -- DEBUG_get_base_name_extention_cut is hookable
inline const char* DEBUG_get_base_name_extention_cut(char* path) {
    AOM_MOD_HOOK(DEBUG_get_base_name_extention_cut, path);
    if (!path)
        return path;
    char* dot = std::strrchr(path, '.');
    if (dot)
        *dot = '\0';
    return DEBUG_get_base_name(path);
}

// Exact port of DEBUG_get_parent_layout_name (PREVIEW MANAGER 0x40201728):
// UPGRADED: mods -- DEBUG_get_parent_layout_name is hookable
inline int32_t DEBUG_get_parent_layout_name(int32_t objHandle, int32_t defaultName) {
    AOM_MOD_HOOK(DEBUG_get_parent_layout_name, objHandle, defaultName);
    if (!objHandle)
        return defaultName;
    // Get layout class for this object
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(objHandle))->type;
    int32_t lc = 0;
    ::manager::LayoutClass* lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) {
        lc = objHandle + 0x90;
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    } else if (type >= 0x09 && type <= 0x16) {
        lc = objHandle + 0x20;
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    }
    if (!lc)
        return defaultName;
    // Get parent object handle from layout class parent link
    int32_t parentHandle = lcObj->hasGeometryPointer;
    if (!parentHandle)
        return defaultName;
    // Get parent's layout class and read name at +0x130
    uint8_t ptype = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(parentHandle))->type;
    int32_t plc = 0;
    ::manager::LayoutClass* plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(plc));
    if (ptype == ::kernel::kScriptCharObj || ptype == ::kernel::kScriptLwsOrientObj) {
        plc = parentHandle + 0x90;
        plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(plc));
    } else if (ptype >= 0x09 && ptype <= 0x16) {
        plc = parentHandle + 0x20;
        plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(plc));
    }
    if (!plc)
        return defaultName;
    return static_cast<int32_t>(plcObj->name.addr);
}

// Exact port of DEBUG_disp_object_info (RETAIL MANAGER 0x40200720)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40200720 -- character class offsets
// UPGRADED: mods -- DEBUG_disp_object_info is hookable
// UNRECOVERABLE: the ARGUMENT ORDER between (obj, ctx) and (x, y, lineHeight).  PS2 EABI draws
// GPR and FP argument registers from independent pools, so every interleaving compiles to
// identical PS2 code.  CHOICE: the two GPR arguments first, then the three floats in f12/f13/f14
// order — the spelling the neighbouring DEBUG_disp_* ports in this file already use.
inline float DEBUG_disp_object_info(int32_t obj, void* ctx, float x, float y, float lineH) {
    AOM_MOD_HOOK(DEBUG_disp_object_info, obj, ctx, x, y, lineH);
    if (obj == 0)
        return y;  // 40200764 beq s5,zero

    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4020076C, a0 = obj
    if (lc == 0)
        return y;  // 40200778 beq s0,zero

    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40200780, s6

    // 40200788-402007B4: the object's name at layoutClass+0x130.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "%s",
                   ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(static_cast<int32_t>(lc->name.addr))));

    // 402007B8-40200804: the position vector at layoutClass+0x134, three fptodp promotions.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    const float* pos =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr)));
    kprintfContext(ctx, "\xb0\xcc\xc3\xd6 %.1f %.1f %.1f", static_cast<double>(pos[0]), static_cast<double>(pos[1]),
                   static_cast<double>(pos[2]));

    if (cc == 0)
        return y;  // 40200808 beq s6,zero

    // 40200810-40200848: control-mode name — *(*(cc+0x750) + 8), else "未登録".
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    {
        const char* mode = "\xcc\xa4\xc5\xd0\xcf\xbf";  // 4020082C default
        ::manager::CharacterClass* const cc2 = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40200820, re-fetched
        if (cc2 != 0) {
            const int32_t modeObj = static_cast<int32_t>(cc2->controlMode);
            ::manager::ControlModeDef* const modeObjObj =
                ::kernel::ps2mem::ps2ptr<::manager::ControlModeDef>(static_cast<std::uint32_t>(modeObj));
            if (modeObj != 0)
                mode = ::kernel::ps2mem::ps2ptr<const char>(modeObjObj->name);
        }
        y += lineH;  // 40200838
        kprintfContext(ctx, "\xc0\xa9\xb8\xe6\xa5\xe2\xa5\xc9 %s", mode);
    }

    // 4020084C-4020088C: motion name — *(*(cc+0x578) + 0), else "未登録".
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    {
        const char* motion = "\xcc\xa4\xc5\xd0\xcf\xbf";  // 4020086C default
        ::manager::CharacterClass* const cc3 = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40200860, re-fetched
        if (cc3 != 0) {
            const int32_t motObj = cc3->latestMotion;
            if (motObj != 0)
                motion = ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(
                    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(motObj))));  // 4020087C
        }
        y += lineH;  // 40200878 / 40200880, once
        kprintfContext(ctx, "\xc6\xb0\xa4\xad %s", motion);
    }

    int32_t printed = 0;  // 4020089C s3 = 0

    // 40200894-402008C8: the .anb file basename, with "たくさん" as the default.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "anb %s", DEBUG_get_cur_using_anb_file_name(obj, "\xa4\xbf\xa4\xaf\xa4\xb5\xa4\xf3"));

    // 402008D0-402008F8: interpolation frame count — (int)*(float*)(cc+0x720) via cvt.w.s.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "\xca\xe4\xa5\xd5\xa5\xec\xbf\xf4 %3d", static_cast<int>(cc->motInterpFrames));

    // 40200900-40200928: total frames.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "\xc1\xed\xa5\xd5\xa5\xec\xbf\xf4 %3d", GetCharacterClassCurAnimationTotalFrame(cc));

    // 40200930-40200960: current frame (float, promoted through fptodp).
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "\xb8\xbd\xa5\xd5\xa5\xec\xbf\xf4 %.2f", static_cast<double>(getCurAnimationCurFrame(cc)));

    // 40200968-40200988: the additive-motion slot table at cc+0x30C, count at cc+0x3FC.
    const int32_t slotCount = cc->additionMotionCount;
    int32_t slot = cc->additionMotions;
    x -= 100.0f;  // 4020097C — a PLAIN branch's delay slot, so it runs even when count <= 0

    if (slotCount > 0) {
        int32_t remaining = slotCount;
        do {
            // 40200990/94: state == -2 skips the entry (branch-likely; the decrement is in the
            // nullified delay slot, and 402009F8 performs it on the other path).
            if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->state !=
                ::manager::kAdditionMotionFree) {
                if (printed == 0) {  // 4020099C bne s3,zero
                    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
                    y += lineH;
                    kprintfContext(ctx, "              \xb2\xc3\xbb\xbb\xa5\xe2\xa1\xbc"
                                        "\xa5\xb7\xa5\xe7\xa5\xf3");
                }
                iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
                y += lineH;
                // 402009D8-402009E4: DebugGetAnimObjName(*(slot+4) + 0x50)
                const int32_t anim =
                    ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->curAnimation;
                ++printed;  // 402009DC
                const int32_t name = DebugGetAnimObjName(reinterpret_cast<const uint32_t*>(
                    static_cast<uintptr_t>(static_cast<uint32_t>(anim + offsetof(::manager::MotionKind, ref50)))));
                kprintfContext(ctx, "%42s", ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(name)));
            }
            --remaining;   // 40200998 or 402009F8
            slot += 0x80;  // 40200A00 (delay, always)
        } while (remaining != 0);  // 402009FC bne s2,zero
    }

    if (printed != 0)
        return y;  // 40200A04 bne s3,zero

    // 40200A0C-40200A2C: nothing additive was listed.
    iosSetKPrintfLocateContext(x, y, *static_cast<KPrintfContext*>(ctx));
    y += lineH;
    kprintfContext(ctx, "              \xb2\xc3\xbb\xbb\xa5\xe2\xa1\xbc\xa5\xb7\xa5\xe7\xa5\xf3"
                        " \xa4\xca\xa4\xb7");
    return y;  // 40200A30 mov.s f0,f20
}

// Forward declarations -- both are defined LATER IN THIS FILE.  An `inline` definition is
// allowed to follow its use inside the same TU; what is NOT allowed is a declaration that
// disagrees about inline-ness or scope, so these match their definitions token for token.
inline void DEBUG_disp_sphere_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float scaleX,
                                     float scaleY, float scaleZ);
inline void DEBUG_disp_box_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float sizeX,
                                  float sizeY, float sizeZ);

// Exact port of DEBUG_disp_region_object (PREVIEW MANAGER 0x40201770)
// UPGRADED: mods -- DEBUG_disp_region_object is hookable
inline void DEBUG_disp_region_object(int32_t kind, const float* pos, const float* quat, uint64_t color, uint64_t mode,
                                     float sizeX, float sizeY, float sizeZ) {
    AOM_MOD_HOOK(DEBUG_disp_region_object, kind, pos, quat, color, mode, sizeX, sizeY, sizeZ);
    // All four arms forward the SAME four GPRs: (a0,a1,a2,a3) = (pos,quat,color,mode), the incoming a1..t0,
    // established at 0x4005177c/8c/90/94 and re-established identically inside each arm.
    if (kind == 0) {
        DEBUG_disp_sphere_object(pos, quat, color, mode, sizeX, sizeX, sizeX);
        return;
    }
    if (kind == 1) {
        DEBUG_disp_sphere_object(pos, quat, color, mode, sizeX, sizeY, sizeZ);
        return;
    }
    if (kind == 2) {
        // The faithful port of 0x40200C30 spells its two pointer slots uint64_t.
        ::DEBUG_disp_cylinder_object(reinterpret_cast<uint64_t>(pos), reinterpret_cast<uint64_t>(quat), color, mode,
                                     sizeX, sizeY, sizeZ);
        return;
    }
    if (kind == 3) {
        DEBUG_disp_box_object(pos, quat, color, mode, sizeX, sizeY, sizeZ);
        return;
    }
}

// UNRECOVERABLE: the SOURCE ORDER of the three floats among the four GPRs.  PS2 EABI draws GPR
//   and FP argument registers from independent pools, so (pos, quat, a2, a3, f12, f13, f14) and
//   the old wrapper's floats-first spelling compile to byte-identical PS2 code -- nothing in the
//   binary can separate them.  CHOICE: GPRs first.  Tie-breaker: both siblings in this family
//   already spell it that way (DEBUG_disp_box_object below, and
//   manager/debug/debug_disp_cylinder_object.h's DEBUG_disp_cylinder_object),
//   and the pools are NOT independent on the x64 host, so every call site must agree with one
//   choice; keeping the family uniform is the cheapest consistent answer.
//
// The 29-word block at 400518cc..40051940 is instruction-for-instruction the same block as
// GetLayoutRootMatrix (geometry/get_layout_root_matrix.h) -- reused verbatim rather than
// re-deriving a quat/matrix oracle by hand (CLAUDE.md rule 7).
// Declared with C linkage and called unqualified, the same shape
// manager/debug/debug_disp_cylinder_object.h:139 already uses for glDrawGLUObj.
extern "C" uint32_t iosgluCreateObject(uint32_t partition);
extern "C" void iosgluAddSphereObject(uint32_t obj, int32_t a1, int32_t a2, int32_t a3, float f12);
extern "C" void glDrawGLUObj(uint32_t obj, const float* matrix, uint64_t a2, uint64_t a3);

// Exact port of DEBUG_disp_sphere_object (PREVIEW MANAGER 0x40201830):
// UPGRADED: mods -- DEBUG_disp_sphere_object is hookable
inline void DEBUG_disp_sphere_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float scaleX,
                                     float scaleY, float scaleZ) {
    AOM_MOD_HOOK(DEBUG_disp_sphere_object, pos, quat, color, mode, scaleX, scaleY, scaleZ);
    // 40051838/40/44: the sect6 guard cell at ghidra 0x40309A90 caches the glu sphere object.
    // Same one-cell-one-storage shape its cylinder sibling uses for ITS own cell (0x40309A64);
    // the two are different addresses and must not share host storage.
    static uint32_t g_gluSphereObj = 0;

    if (g_gluSphereObj == 0) {  // 40051880 bne v0,zero
        // 40051888/8c/90: a0 = &rootPtn, built by the HI16/LO16 pair -- the host's
        // rootPtn cell 0x40032D38, the same spelling DEBUG_disp_cylinder_object uses.
        const uint32_t obj = iosgluCreateObject(static_cast<uint32_t>(::kernel::rootPtn));
        // 400518b0 `sw v0,0(s2)` sits in the NEXT jal's DELAY SLOT, so it stores
        // iosgluCreateObject's result and runs BEFORE iosgluAddSphereObject.
        g_gluSphereObj = obj;
        // 40051894/98 f12 = 1.0f; 400518a0/a4/a8 a1 = 10, a2 = 10, a3 = 0.
        iosgluAddSphereObject(obj, 10, 10, 0, 1.0f);
    }

    // 400518b4/b8/bc/c0/c4: iosScaleMatrix(sp+64, f12, f13, f14).  f22/f20/f21 are only the
    // callee-saved copies made at entry, so the mapping back to the entry floats is the
    // identity -- worth stating because the `mov.s` chain looks like a permutation.
    alignas(16) float scaleMtx[16];
    ::kernel::iosScaleMatrix(scaleMtx, scaleX, scaleY, scaleZ);

    // 400518cc..40051940: quaternion (s0 = a1) -> 4x4 at sp+0, row 3 = position (s1 = a0), w = 1.
    const float i = quat[0], j = quat[1], k = quat[2], s = quat[3];
    const float ii = i * i, jj = j * j, kk = k * k;
    const float ij = i * j, ik = i * k, jk = j * k, si = s * i, sj = s * j, sk = s * k;
    alignas(16) float mtx[16];
    mtx[0] = 1 - 2 * (jj + kk);
    mtx[1] = 2 * (ij - sk);
    mtx[2] = 2 * (ik + sj);
    mtx[3] = 0;
    mtx[4] = 2 * (ij + sk);
    mtx[5] = 1 - 2 * (ii + kk);
    mtx[6] = 2 * (jk - si);
    mtx[7] = 0;
    mtx[8] = 2 * (ik - sj);
    mtx[9] = 2 * (jk + si);
    mtx[10] = 1 - 2 * (ii + jj);
    mtx[11] = 0;
    mtx[12] = pos[0];
    mtx[13] = pos[1];
    mtx[14] = pos[2];
    mtx[15] = 1.0f;

    alignas(16) float composed[16];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            composed[r * 4 + c] = mtx[0 * 4 + c] * scaleMtx[r * 4 + 0] + mtx[1 * 4 + c] * scaleMtx[r * 4 + 1] +
                                  mtx[2 * 4 + c] * scaleMtx[r * 4 + 2] + mtx[3 * 4 + c] * scaleMtx[r * 4 + 3];
        }
    }

    // 400519b8/bc/c0/c4/c8: glDrawGLUObj(*guardCell, composed, a2, a3) -- a1 is set in the
    // delay slot, which still runs.
    glDrawGLUObj(g_gluSphereObj, composed, color, mode);
}

extern "C" void glDrawBox(const float* matrix, uint64_t a1, uint64_t a2, float f12, float f13, float f14);

// Exact port of DEBUG_disp_box_object (PREVIEW MANAGER 0x40201A00):
// UPGRADED: mods -- DEBUG_disp_box_object is hookable
inline void DEBUG_disp_box_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float sizeX,
                                  float sizeY, float sizeZ) {
    AOM_MOD_HOOK(DEBUG_disp_box_object, pos, quat, color, mode, sizeX, sizeY, sizeZ);
    // 40051a0c..40051a80: quaternion (a1) -> 4x4, position (a0) as row 3 with w = 1.0.
    const float i = quat[0], j = quat[1], k = quat[2], s = quat[3];
    const float ii = i * i, jj = j * j, kk = k * k;
    const float ij = i * j, ik = i * k, jk = j * k, si = s * i, sj = s * j, sk = s * k;
    alignas(16) float mtx[16];
    mtx[0] = 1 - 2 * (jj + kk);
    mtx[1] = 2 * (ij - sk);
    mtx[2] = 2 * (ik + sj);
    mtx[3] = 0;
    mtx[4] = 2 * (ij + sk);
    mtx[5] = 1 - 2 * (ii + kk);
    mtx[6] = 2 * (jk - si);
    mtx[7] = 0;
    mtx[8] = 2 * (ik - sj);
    mtx[9] = 2 * (jk + si);
    mtx[10] = 1 - 2 * (ii + jj);
    mtx[11] = 0;
    mtx[12] = pos[0];
    mtx[13] = pos[1];
    mtx[14] = pos[2];
    mtx[15] = 1.0f;  // vmove.w vf4,vf0

    // 40051a84/88/8c/90: glDrawBox(matrix, a2, a3) -- a tail call, nothing follows it.
    // f12/f13/f14 are not touched by this function; they reach glDrawBox exactly as the caller
    // set them, so the host has to forward them explicitly.
    glDrawBox(mtx, color, mode, sizeX, sizeY, sizeZ);
}

// Exact port of doit_debug_utility (PREVIEW MANAGER 0x402013c8):
// UPGRADED: mods -- doit_debug_utility is hookable
inline void doit_debug_utility(float deltaTime) {
    AOM_MOD_HOOK(doit_debug_utility, deltaTime);
    float* deltaCell =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::manager::debugUtilityDeltaTime));
    int32_t* mode = reinterpret_cast<int32_t*>(&debugCameraLockMode());
    float* timer = &debugUtilityDispTimer();
    const uint32_t padFlags = ::manager::padManagerData()[1].state.pressed;

    *deltaCell = deltaTime;  // 402013dc swc1 f12,-25984(a0)
    if ((padFlags & 0x800) != 0) {
        int32_t m = *mode;         // 402013f4 lw v0,0(v1)
        *timer = 2.0f;             // 402013f8 swc1 f0,-25976(a0)
        *mode = (m == 0) ? 1 : 0;  // 402013fc sltiu / 40201404 sw
    } else {
        *timer = *timer - deltaTime;  // 40201414 sub.s / 4020141c swc1
    }
}

}  // namespace manager

#include "../collision/collision_db.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
