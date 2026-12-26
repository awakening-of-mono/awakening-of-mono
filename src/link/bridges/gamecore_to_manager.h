#include "../../gamecore/ui/scr_sprite_param_struct.h"

namespace manager {
inline uint8_t* getEditWorkInitData(uint8_t* base);  // 0x402E2388
inline void SetScriptCharacterObjReleaseCallBackFunc(int32_t obj, int32_t callbackFunc,
                                                     int32_t callbackArg);  // 0x4028A078
inline void SetClothSingleFixedChainLeafFixNodeOffset(uint8_t* clothChain, int32_t offsetValue);
}  // namespace manager

namespace gamecore {

// gamecore's (uint32 id) -> uint64 spelling of MANAGER getEditWorkInitData (0x402E2388).
std::uintptr_t getEditWorkInitData(std::uint32_t obj) {
    std::uint8_t* base = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(obj));
    std::uint8_t* res = ::manager::getEditWorkInitData(base);
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(res));
}

// gamecore's (void*, void*, void*) spelling of MANAGER SetScriptCharacterObjReleaseCallBackFunc (0x4028A078).
void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* func, void* work) {
    ::manager::SetScriptCharacterObjReleaseCallBackFunc(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(ctx))),
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(func))),
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work))));
}

}  // namespace gamecore

extern "C" {

// GAMEUTIL_get_divide_vector_value(a0=outX,a1=outY,a2=0(outZ-null),a3=dir,t0=axX,t1=axY,t2=basis) 0x40204C80.
void GAMEUTIL_get_divide_vector_value(std::uint8_t* outX, std::uint8_t* outY, int zero, std::uint8_t* dir,
                                      std::uint8_t* axX, std::uint8_t* axY, std::uint8_t* basis) {
    ::manager::getDivideVectorValue(reinterpret_cast<float*>(outX), reinterpret_cast<float*>(outY),
                                    reinterpret_cast<float*>(static_cast<std::intptr_t>(zero)),  // a2=0 -> outZ null
                                    reinterpret_cast<const float*>(dir), reinterpret_cast<const float*>(axX),
                                    reinterpret_cast<const float*>(axY), reinterpret_cast<const float*>(basis));
}

}  // extern "C"

extern "C" void aom_force_emit_wave6_anchors() {
    static volatile int never = 0;
    if (never) {
        (void)::gamecore::chkMotionList(0, 0);
        ::gamecore::ScrSpriteParam f6 = {};
        ::gamecore::ScrSpriteParamSetup(&f6, nullptr);  // (0x401A7148)
        ::gamecore::ScrSpriteParamEnd(&f6, nullptr);    // 0x401A7180
    }
}
namespace {
typedef void (*aom_anchor_fn)();
static aom_anchor_fn volatile s_force_emit_wave6 = &aom_force_emit_wave6_anchors;
}

namespace gamecore {

void GetEulerYXZFromQuaternion(float* euler, float const* quat) {
    ::kernel::GetEulerYXZFromQuaternion(euler, quat);
}  // 0x4000E3E0

// Horse bridle / cloth geo-pointer leaves: their canonical host bodies are in headers no TU compiles.

// gamecore spelling of ::manager::SetClothSingleFixedChainLeafFixGeometryPointer (0x402B3548).
void SetClothSingleFixedChainLeafFixGeometryPointer(int chain, void* geoPtr) {
    ::manager::SetClothSingleFixedChainLeafFixGeometryPointer(
        ::kernel::ps2mem::ps2ptr<::manager::ClothChain>(static_cast<uint32_t>(chain)), static_cast<uint8_t*>(geoPtr));
}

// gamecore spelling of ::manager::SetClothSingleFixedChainLeafFixNodeOffset.
void SetClothSingleFixedChainLeafFixNodeOffset(int chain, int offset) {
    ::manager::SetClothSingleFixedChainLeafFixNodeOffset(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(chain))), offset);
}

}  // namespace gamecore

#include "../../manager/geometry/set_cloth_work_disp_flag.h"

namespace gamecore {

void isysAddGroupWithLinkParam(int obj, unsigned int groupId, int p3, int p4) {  // 0x40018AD0
    ::kernel::isysAddGroupWithLinkParam(obj, static_cast<int32_t>(groupId), p3, p4);
}

// Leaves odr-used by the st_opflow foundation bodies. Already inside `namespace gamecore`.
// IosCdvdManagerSimulation is a Ghidra mis-label of constructor_double_spring_interp_cntrl3D (0x402092a0):
// a0 = block, f12 = threshold -> +0x10, f13 = param2 (0 at all sites) -> +0x2c/+0x3c.
void IosCdvdManagerSimulation(unsigned long long ptr, float v) {  // 0x402092a0
    ::manager::constructor_double_spring_interp_cntrl3D(
        v, 0.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(static_cast<uintptr_t>(ptr)));
}

}  // namespace gamecore

#include "../../gamecore/script/scr_chara_ai_work_ptr.h"

namespace gamecore {

// aom_op1BindLwsPlayerParent: host equivalent of loadObj's *(rec+8) create-cache fill, which the player
// create-bypass skips, on the resident PLAYER_A GameObject, so InitLwsDemoOrient's per-cut geo-parent stops
// resolving to 0.
extern "C" void aom_op1BindLwsPlayerParent(int32_t playerObj) {
    auto rd = [](uint32_t a) -> uint32_t { return ::kernel::ps2mem::readRegion32(a); };
    // Direct 1:1-arena deref (low-32 handle -> host pointer): required for HEAP objects
    // (0x38xxxxxx — the char obj / cc / motD tables), which the bounds-checked
    // ps2mem::readRegion32 REJECTS (returns 0 — observed as type=0x00/motD=0).
    auto rdh = [](uint32_t a) -> uint32_t { return *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(a)); };
    auto wrh = [](uint32_t a, uint32_t v) { *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a)) = v; };
    // The group's first object is not always the player char: prefer the published participant body
    // g_op1Participants[0], and fall back to the arg only when it is a type-9 char.
    {
        const uint8_t ty =
            (playerObj != 0) ? static_cast<uint8_t>(rdh(static_cast<uint32_t>(playerObj) + 8u) & 0xffu) : 0u;
        namespace gc = ::gamecore;
        int32_t fb = (gc::g_op1ParticipantCount > 0) ? gc::g_op1Participants[0] : 0;
        const uint8_t fbTy = (fb != 0) ? static_cast<uint8_t>(rdh(static_cast<uint32_t>(fb) + 8u) & 0xffu) : 0u;
        if (fb != 0 && fbTy == 0x09 && playerObj != fb) {
            SDL_Log("[op1-lws-parent] arg obj=0x%08x type=0x%02x != participant body -> "
                    "using g_op1Participants[0]=0x%08x (the live-skeleton player)",
                    static_cast<uint32_t>(playerObj), ty, static_cast<uint32_t>(fb));
            playerObj = fb;
        } else if (ty != 0x09) {
            SDL_Log("[op1-lws-parent] arg obj=0x%08x type=0x%02x is NOT the player char -> "
                    "fallback g_op1Participants[0]=0x%08x",
                    static_cast<uint32_t>(playerObj), ty, static_cast<uint32_t>(fb));
            playerObj = fb;
        }
    }
    if (playerObj == 0) {
        SDL_Log("[op1-lws-parent] playerObj=0 -> skip (no live player to parent to)");
        return;
    }
    const uint32_t regBase = reinterpret_cast<uint32_t&>(sheetRegistryTable());
    if (regBase == 0) {
        SDL_Log("[op1-lws-parent] registry not up -> skip");
        return;
    }

    // PLAYER_A's GameObject (name hash 0x644d5fdb) is found the way the binary binds a reference:
    // by hash among the resident objects, over every registered class rather than a type id.
    uint32_t t17sh = 0;
    {
        const int32_t slots = sheetMgrSlotCount();
        uint32_t rnode = 0;
        for (int32_t type = 0; type < slots && rnode == 0; ++type)
            rnode = ::manager::sheetSearchLoadedObjectByHash(regBase, static_cast<uint32_t>(type), 0x644d5fdbu, rd);
        if (rnode != 0)
            t17sh = rd(rnode + 0x38);
        SDL_Log("[op1-lws-parent] PLAYER_A GameObject (0x644d5fdb) %s -> sh=0x%08x",
                (t17sh != 0) ? "resident" : "NOT RESIDENT", t17sh);
    }
    // ---- 2. the loadObj create-cache fill: *(rec+8) = the LIVE player object ----
    // (rec = *(t17mod+0x10), the exact slot loadObj's _GameObject(17) recursion
    //  caches the created object into; 0 until a create drive runs.)
    if (t17sh != 0) {
        uint32_t rec = rdh(t17sh + 0x10);
        if (rec != 0) {
            uint32_t cached = rdh(rec + 8);
            if (cached == 0) {
                wrh(rec + 8, static_cast<uint32_t>(playerObj));
                SDL_Log("[op1-lws-parent] t17 rec=0x%08x +8 create-cache filled = player 0x%08x "
                        "(host-equiv of the bypassed elem[0] loadObj drive)",
                        rec, static_cast<uint32_t>(playerObj));
            } else {
                SDL_Log("[op1-lws-parent] t17 rec=0x%08x +8 already 0x%08x (create drive ran?)", rec, cached);
            }
        }
    }
}

// Declared here, inside namespace gamecore, for the isysInitSubThreadObj fiber seam below; `inline`
// matches the definition (resolve_host_thread_entry.h) so MSVC keeps it COMDAT.
inline void* resolveHostThreadEntry(void* entry);
std::int64_t createScriptObj(unsigned int base, unsigned int p1, unsigned int pool, unsigned int paramData,
                             int extraSize, int p6, std::uint64_t p7, int p8) {
    auto& t = ::kernel::platform::getKernelPlatform().threading;
    const std::int32_t obj = ::manager::createScriptObj(
        static_cast<std::int32_t>(base), static_cast<std::int32_t>(p1), static_cast<std::int32_t>(pool),
        static_cast<std::int32_t>(paramData), static_cast<std::int32_t>(extraSize), static_cast<std::int32_t>(p6),
        static_cast<std::int32_t>(static_cast<std::uint32_t>(p7)), static_cast<std::int32_t>(p8));
    const int id = t.findSubThread(obj);
    if (id > 0)
        t.threads[id].work = reinterpret_cast<void*>(static_cast<std::uintptr_t>(p1));
    return static_cast<std::int64_t>(static_cast<std::uint32_t>(obj));
}

}  // namespace gamecore

#include "../../gamecore/game_util/gameutil_get_first_obj.h"

namespace gamecore {

// --- gamecore targets FORWARD-DECLARED (bodies emitted by the existing graph) ---
void MotSpdCtrl_Init(char* motWork, int32_t configPtr);
bool backStageGobjCheckEntry(int32_t objPtr, int32_t checkBoss);
inline uint32_t backStageGobjLoad(void* dest, int32_t objPtr, const void* source);
void effectClearDamageWork();
struct FadeParam;                                       // fade/fade.h
void initFadeParam(FadeParam& fp, float initialValue);  // fade/fade.h:675
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
void _gameFWorkSet(int32_t index, float value);  // (0x40112FF0)
}  // namespace gamecore

#include "../../gamecore/animation/constructor_expression_change.h"

namespace gamecore {
// _gcCreateChildScriptObj (0x4010B790) — two caller-declared overloads -> nico body.
int _gcCreateChildScriptObj(void* f, void* p, int s, int w, int u, int pr, void* c, int pt) {
    return ::nico::gcCreateChildScriptObj(reinterpret_cast<void (*)(void*)>(f), p, s, w, u, pr, c,
                                          reinterpret_cast<void*>(static_cast<intptr_t>(pt)));
}
// `f` is a RAW PS2 entry address at every call site. It stays raw into createScriptObj's
// setupParams[0]; the isysInitSubThreadObj fiber seam is what resolves it.
int _gcCreateChildScriptObj(unsigned int f, void* p, unsigned int s, unsigned int w, int u, int pr, unsigned int c,
                            void* pt) {
    return ::nico::gcCreateChildScriptObj(reinterpret_cast<void (*)(void*)>(static_cast<std::uintptr_t>(f)), p,
                                          static_cast<int>(s), static_cast<int>(w), u, pr,
                                          reinterpret_cast<void*>(static_cast<intptr_t>(c)), pt);
}

}  // namespace gamecore

#include "../../gamecore/animation/add_node_expression.h"

#include "../../gamecore/effects/weakpoint_effect.h"

#include "../../gamecore/gamestat/gstat_checkpoint_save_core.h"

#include "../../gamecore/character/init_layout_char_obj.h"

namespace gamecore {

void gStatSetGObjAdrs(void* checkpointData, void* gobjAddress);  // PREVIEW 0x40116D18, save/save_data.h

struct ISysPathObj;
inline uint32_t initISysPathObj(ISysPathObj* obj, int* offsetRefs, int pathObjDef, uint32_t group);
namespace {
inline int32_t loadObjClassValue(const char* defSym) {
    int32_t v = 0;
    ::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(defSym));
    return v;  // 0 if not resolved
}
}  // anonymous

}  // namespace gamecore

// gamecore-scope declarations of scrRunM (GAMECORE 0x40187220) bind here; the body is ::nico::scrRunM.
namespace gamecore {
inline void scrRunM(int n) {
    ::nico::scrRunM(n);
}
}  // namespace gamecore

// rule 4(b): a _SeamlessCommonLayout row's +0x8 word is a PS2 code address; initSeamlessCommonLayout `jalr`s it with
// a0 = the row and keeps v0 as the row's stage number. No retail sheet row carries one, so every word is a miss; the
// failure value -1 is the "no stage" deleteSeamlessCommonLayout skips.
extern "C" std::int32_t aomcc_seamlessCommonLayout_execInitFunc(std::uint32_t ps2CodeWord, std::uint32_t row) {
    ::kernel::name_registry::missingFunction("seamless common layout init", ps2CodeWord, "(a0=0x%08x)", row);
    return -1;
}
