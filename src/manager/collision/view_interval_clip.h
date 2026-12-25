#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
struct CameraContext;
CameraContext* iosgluGetCameraContext();
// GetScreenRadius (0x402d9958, src/manager/asset/sheet_fs.h)
float GetScreenRadius(const CameraContext* ctx, const float* point, float boundingRadius);

// Exact port of ViewIntervalClip (RETAIL MANAGER 0x4029A230)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028FF60 -- the interval entry is resolved first and its absence returns -1
inline float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v) {
    using namespace vu0;
    using detail_vu0::vuAdd;
    using detail_vu0::vuMul;

    ::manager::CharacterClass* cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
    // No null test on cc: a zero class reads the low-RAM shadow.
    const uint32_t linkBase = cc->classDef;
    int32_t* handleWordPtr =
        ::kernel::ps2mem::ps2ptr<int32_t>(linkBase + offsetof(::manager::CharacterClassDef, viewIntervalRef));
    const uint32_t rawPtr = *reinterpret_cast<uint32_t*>(handleWordPtr);
    const uint32_t offset = rawPtr & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t a0_obj = 0;
    if (offset != 0)
        a0_obj = *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(handleWordPtr) - offset);
    int32_t entry = 0;
    if (a0_obj != 0) {
        extern int32_t DldSysUndefSymbol;
        if (a0_obj != DldSysUndefSymbol) {
            const int32_t index =
                (rawPtr >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* const sheet =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(a0_obj));
            entry = static_cast<int32_t>(sheet->dataAdrs) + index * static_cast<int32_t>(sheet->type->recordSize);
        }
    }
    if (entry == 0)
        return -1.0f;

    float* pA = &cc->viewClipAccum;
    float* pB = &cc->viewClipLastValue;
    float* pC = &cc->viewClipResult;
    if (*pC == -1.0f) {
        const float acc = *pA + (v - *pB);
        *pB = v;
        *pA = 0.0f;
        *pC = acc;
        return acc;
    }
    if (!(*pB < v))
        return *pC;

    const float* e = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(entry));
    ::manager::LayoutClass* cl = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
    ::manager::LayoutClass* tl = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)))));
    const float* charPos = ::kernel::ps2mem::ps2ptr<const float>(cl->posPtr.addr);
    const float* targPos = ::kernel::ps2mem::ps2ptr<const float>(tl->posPtr.addr);
    const float* targQuat = ::kernel::ps2mem::ps2ptr<const float>(tl->quatPtr.addr);

    const vec4f delta = vsub(load(charPos), load(targPos));
    const vec4f q = load(targQuat);
    const float qx = q.x, qy = q.y, qz = q.z, qw = q.w;
    vec4f dir;
    dir.x = 2.0f * (qz * qx - qw * qy);
    dir.y = 2.0f * (qz * qy + qx * qw);
    dir.z = 1.0f + 2.0f * (-(qx * qx) - (qy * qy));
    dir.w = 0.0f;
    const float proj = vuAdd(vuAdd(vuMul(dir.x, delta.x), vuMul(dir.y, delta.y)), vuMul(dir.z, delta.z));
    const float mag = vuAdd(vuAdd(vuMul(delta.x, delta.x), vuMul(delta.y, delta.y)), vuMul(delta.z, delta.z));
    const float ratio = ::vu0::ps2_sqrt(::vu0::ps2_div(proj, mag));
    const float signedRatio = (proj < 0.0f) ? -ratio : ratio;

    const CameraContext* camCtx = iosgluGetCameraContext();
    const float sr = GetScreenRadius(camCtx, charPos, 1.0f);
    const float eNear = e[1], eMid = e[2], eScale = e[3];
    float interval;
    if (sr <= eNear || signedRatio < 0.0f)
        interval = eScale;
    else if (eMid <= sr)
        interval = 0.0f;
    else
        interval = ::vu0::ps2_div(eScale * (eMid - sr), eMid - eNear);

    const float A2 = *pA + (v - *pB);
    *pB = v;
    *pA = A2;
    if (interval <= A2) {
        *pA = 0.0f;
        *pC = A2;
        return A2;
    }
    *pC = 0.0f;
    return 0.0f;
}

// --- Ported functions ---

struct LimitMode {
    int32_t mode;  // 0 = none, 1 = angle limit, 2 = force PI/2
    float angle;   // limit angle in radians
    float param;   // generic parameter from +0xb80
};

inline LimitMode getLimitMode(const uint8_t* charClass) {
    LimitMode lm;
    if (*(const char*)(charClass + CharRootDyn::LIMIT_MODE_FLAG) == 0) {
        lm.mode = 0;
        lm.angle = 0.0f;
    } else {
        lm.mode = 1;
        float angle;
        std::memcpy(&angle, charClass + CharRootDyn::LIMIT_ANGLE, sizeof(float));
        lm.angle = angle;
    }
    float param;
    std::memcpy(&param, charClass + CharRootDyn::PARAM_FLOAT, sizeof(float));
    lm.param = param;
    return lm;
}

constexpr float FORCE_LIMIT_ANGLE = 0x1.921fb20000000p+0;  // PI/2 = 0x3fc90fd9

inline LimitMode getForceLimitMode(const uint8_t* charClass) {
    LimitMode lm;
    lm.mode = 2;
    lm.angle = FORCE_LIMIT_ANGLE;
    float param;
    std::memcpy(&param, charClass + CharRootDyn::PARAM_FLOAT, sizeof(float));
    lm.param = param;
    return lm;
}

int32_t AddObjectManagerCollisionWorkSizeBoss(
    int32_t
        v);  // re-emit collapsed -> canonical in src/manager/collision/object_manager_work_size.h (disasm-RE PICK_FAITHFUL)
int32_t AddObjectManagerCollisionWorkSizeStage(
    int32_t v);
int32_t AddObjectManagerSheetWorkSize(int32_t v);
int32_t AddObjectManagerGameObjectSize(
    int32_t v);
// Exact port of SetFogColAvailableFlag (PREVIEW MANAGER 0x4026B618):
// UPGRADED: mods -- SetFogColAvailableFlag is hookable
inline void SetFogColAvailableFlag(uint8_t* fogCol, uint32_t flag) {
    AOM_MOD_HOOK(SetFogColAvailableFlag, fogCol, flag);
    std::memcpy(fogCol + 0x80, &flag, sizeof(uint32_t));
}

// Exact port of ExecScriptLayoutObj (PREVIEW MANAGER 0x4028a4f8):

// Exact port of CheckLayoutObjChainExist (PREVIEW MANAGER 0x40270550):

// Exact port of GetLayoutObjGroup (PREVIEW MANAGER 0x4027E100)
// UPGRADED: mods -- GetLayoutObjGroup is hookable
inline void* GetLayoutObjGroup() {
    AOM_MOD_HOOK(GetLayoutObjGroup);
    extern int32_t objectManagerResourceInfo;  // manager::objectManagerResourceInfo (link_globals.cpp:870)
    return reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(objectManagerResourceInfo +
                              static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, layoutObjGroup)))));
}

// Exact port of GetLayoutDispObjGroup (PREVIEW MANAGER 0x4027E110)
// UPGRADED: mods -- GetLayoutDispObjGroup is hookable
inline void* GetLayoutDispObjGroup() {
    AOM_MOD_HOOK(GetLayoutDispObjGroup);
    extern int32_t objectManagerResourceInfo;  // manager::objectManagerResourceInfo (link_globals.cpp:870)
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(
        objectManagerResourceInfo +
        static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, layoutDispObjGroup)))));
}

// Invalid boundary: updateType25ObjectList is not a function entry.
//   0x402717c0 is inside the loop body of a larger VU0/debug-render routine
//   that branches back to 0x40271660 and returns at 0x40271d84.
