#pragma once
#include "../../manager/sprite/sprite_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel.h"          // kernel::iosGetSinf, isysGetThisSubThread
#include "../../manager/sprite/sprite.h"  // manager::Sprite
#include "../../kernel/platform/coop_view_backend.h"
#include "sprite_bar_work_struct.h"
#include "weapon_sprite_status_struct.h"
#include "../ui/scr_sprite_param_struct.h"

namespace render {
inline void debugDrawVisualizationGS(float deltaTime);
}

namespace manager {
SpriteClass* GetSpriteClass(void* obj);
}
// The two HUD chain bodies' MANAGER callees (sprite/sprite_object.h, sprite/sprite_menu_ops.h).
namespace manager {
inline void spriteSetTextureCoordinateSTFromUV(void* spriteObj, float u, float v, float width, float height);
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
inline void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);
inline void spriteSetFade(void* spriteObj, float fade);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);
inline void SpriteMenuSetAnimParam(int objPtr, int animType, int loopFlag, int force, float animSpeed);
}

namespace gamecore {

// GAMECORE .bss+0x1B560, records A (setrollup) and B (startAttackEffect); storage in
// link/link_globals.cpp.
extern uint32_t (&gAttackEffectWork)[0x30 / 4];
extern std::uint8_t* const gcGlobalVar;

// Script yield
extern void scrRun();

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);  // 0x4028E148

// Sprite bar / sprite data (structs in global namespace above)
extern SpriteGlobalData* g_spriteData;

// GAMECORE 0x401A9BD8
void omakeUpdateSelectionDisplay(int* selectionObj);

// Kernel sinf
using ::kernel::iosGetSinf;

void gauge_effect_update(int sel);  // 0x401A7200

// Word +8 of a life gauge part chain row (playerLifeGaugePartChain, bossLifeGaugePartChain): how the part's rect
// follows the gauge. The player gauge grows to the left and the boss gauge to the right, so the moving end is
// kGaugeRectLeftEnd in one and kGaugeRectRightEnd in the other.
enum GaugeRectForm : std::uint32_t {
    kGaugeRectRightEnd = 0,    // the cap at the right end
    kGaugeRectBody = 1,        // the body between the caps, stretched by the growth
    kGaugeRectLeftEnd = 2,     // the cap at the left end
    kGaugeRectFillShown = 3,   // the fill cut at the shown (lagging) value
    kGaugeRectFillTarget = 4,  // the fill cut at the target value
};

// Exact port of SetPlayerStatusDispSw (PREVIEW GAMECORE 0x401AA488)
// UPGRADED: mods -- SetPlayerStatusDispSw is hookable
// -0.05f is 0xBD4CCCCC exactly (401aa4ac/b0), so it is stored by bits.
inline void SetPlayerStatusDispSw(std::int32_t show) {
    AOM_MOD_HOOK(SetPlayerStatusDispSw, show);
    if (show != 0) {             // 401aa48c
        gauge_effect_update(4);  // 401aa49c j 0x401A7200
        return;
    }
    GaugeHighlightRec* rec = ::gaugeHighlightWork();
    for (int i = 3; i >= 0; --i, ++rec) {                             // 401aa4cc..4f0
        if (rec->fadeState != kGaugeHighlightHidden) {                // 401aa4d4
            rec->fadeState = kGaugeHighlightHidden;                   // 401aa4dc
            rec->alphaStep = __builtin_bit_cast(float, 0xBD4CCCCCu);  // 401aa4e0 swc1 f1,-4(v1)
            rec->fadeTimer = 5.0f;                                    // 401aa4e4 swc1 f0,-12(v1)
        }
    }
}

// Exact port of setgrip (PREVIEW GAMECORE 0x401AA578).
// UPGRADED: mods -- setgrip is hookable
inline void setgrip(float ratio) {
    AOM_MOD_HOOK(setgrip, ratio);
    float* gauge = &gripGaugeTarget();        // 401aa584
    int32_t* flag = &::gripDecreasingFlag();  // 401aa5a4
    float cur = gauge[0];                     // 401aa588

    if (ratio == cur) {       // 401aa58c c.eq.s / 401aa590 bc1t
        gauge[1] = gauge[2];  // 401aa5f8/604  prev = disp
        *flag = 0;            // 401aa608
        return;               // 401aa60c
    }

    if (ratio < cur) {     // 401aa598 c.olt.s / 401aa59c bc1f
        if (*flag == 0) {  // 401aa5a8/5ac
            // 401aa5bc/5c0 — its OWN cell at 0x4020A3D4, NOT a member of the gauge struct.
            ::gripDecreaseStartTime() = gcGlobal()->gameTime;
        }
        *flag = 1;  // 401aa5cc, reached on BOTH sub-paths
    } else {
        *flag = 0;  // 401aa5d0
    }

    float oldDisp = gauge[2];  // 401aa5d4 — read BEFORE the writes below
    gauge[0] = ratio;          // 401aa5e0  cur  = ratio
    gauge[2] = ratio;          // 401aa5e4  disp = ratio
    gauge[1] = oldDisp;        // 401aa5e8  prev = old disp
    gauge_effect_update(0);    // 401aa5ec  j 0x401A7200, a0 = 0
}

// Exact port of initWeaponSpriteStatus (PREVIEW GAMECORE 0x401A9868):
// UPGRADED: mods -- initWeaponSpriteStatus is hookable
inline void initWeaponSpriteStatus() {
    AOM_MOD_HOOK(initWeaponSpriteStatus);
    extern uint32_t (&gWeaponSpriteStatus)[0x120 / 4];  // GAMECORE .bss+0x1B590 (9 records, stride 0x20)
    WeaponSpriteStatus* record = reinterpret_cast<WeaponSpriteStatus*>(gWeaponSpriteStatus);
    int count = 8;
    do {
        count = count - 1;
        record->state = 0;
        record->posY = 0.0f;
        record->posX = 0.0f;
        record->scale = 0.5f;    // 0x3F000000
        record->colour = 64.0f;  // 0x42800000
        record->fade = 0.0f;
        record->unused_18 = 1;
        record->stateTime = 0.0f;
        ++record;
    } while (-1 < count);

    // 0x401A98C8 / 0x401A98D0: two cells, the selection index and its neighbour.
    weaponSpritePrevSel() = -1;
    weaponSpriteCurSel() = -1;
}

// The GAMECORE HUD chain tables' draw words -- link/bridges/aomcc_dispatch.h.
extern "C" void aomcc_sprite_execRectDraw(std::uint32_t ps2CodeWord, std::uintptr_t spriteObj, const float* rect,
                                          std::uint32_t a2, float colorScale, float fade);
// Exact port of updateNodeChainSprings (RETAIL GAMECORE 0x401BE8D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A9E60 -- eleven local sprite objects; rect rows lowered; drawn only at gauge alpha >= 0
// UPGRADED: mods -- updateNodeChainSprings is hookable
// layer is the menu's first layer: +4 its parts table (stride 0x1C, +0 part def), +0xC its alpha.
// 0x4022DA38: +0 target, +4 current, +8 accum, +0xC blend, +0x14 the width scale of the first loop.
inline void updateNodeChainSprings(::manager::SpriteMenuLayer* layer, float deltaTime) {
    AOM_MOD_HOOK(updateNodeChainSprings, layer, deltaTime);
    using ::kernel::ps2mem::ps2ptr;
    float* const spring = &bossLifebarRatio();
    // 0x40232A48, 11 entries of 0x1C: +0 part, +8 rect form, +0xC draw word, +0x14 a2 and the CLAMP wms.
    std::uint32_t chain[11 * 7];
    std::memcpy(chain, ps2ptr<std::uint32_t>(cell::gamecore::bossLifeGaugePartChain), sizeof(chain));
    auto parts = [&](std::uint32_t idx) { return layer->parts.get() + idx; };

    const float fillRatio = spring[5];                                                   // 401bea0c
    const float f20 = ps2ptr<::manager::SpriteMenuPartsDef>(parts(7)->partsDef)->uv[2];  // 401bea18
    const std::uintptr_t objs = reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 880, 16));  // 401bea14
    auto obj = [&](std::uint32_t idx) { return objs + static_cast<std::uintptr_t>(idx) * 0x50; };
    for (int i = 0; i < 11; ++i) {
        const std::uint32_t p = chain[i * 7];
        ::manager::SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(obj(p)),
                                                  static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(parts(p))));
        ::manager::spriteSetFade(reinterpret_cast<void*>(obj(p)), parts(p)->fade);
    }
    layer->angle = 0.0f;  // 401bea84

    std::uint32_t loop1[3];
    std::memcpy(loop1, ps2ptr<std::uint32_t>(cell::gamecore::bossLifeGaugeLoopParts), sizeof(loop1));  // {7, 2, 10}
    for (const std::uint32_t idx : loop1) {
        const ::manager::SpriteMenuPartsDef* const prm = ps2ptr<::manager::SpriteMenuPartsDef>(parts(idx)->partsDef);
        ps2ptr<::manager::Sprite>(obj(idx))->renderWord &= ~(3ULL << 49);
        ::manager::spriteSetTextureCoordinateSTFromUV(reinterpret_cast<void*>(obj(idx)), prm->uv[0], prm->uv[1],
                                                      prm->uv[2] * fillRatio, prm->uv[3]);
    }

    std::uint32_t loop2[2];
    std::memcpy(loop2, ps2ptr<std::uint32_t>(cell::gamecore::bossLifeGaugeWeightedParts), sizeof(loop2));  // {4, 3}
    const float weight[2] = {spring[0], spring[2]};  // 401beb68 / 401beb64
    for (int i = 0; i < 2; ++i) {
        const uintptr_t node = obj(loop2[i]);
        const ::manager::SpriteMenuPartsDef* const prm =
            ps2ptr<::manager::SpriteMenuPartsDef>(parts(loop2[i])->partsDef);
        ::manager::spriteSetColor(reinterpret_cast<void*>(node), 0x80, 0x80, 0x80, 0x80);
        ::manager::spriteSetTextureCoordinateUV(reinterpret_cast<void*>(node), prm->uv[0], prm->uv[1],
                                                prm->uv[2] * weight[i], prm->uv[3]);
    }

    const GaugeHighlightRec* const G = ::gaugeHighlightWork();
    if (0.0f <= G[3].alpha) {                      // 401bec0c
        float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+0x140
        for (int i = 0; i < 11; ++i) {
            const std::uint32_t* const e = &chain[i * 7];
            const ::manager::SpriteMenuPartsDef* const prm =
                ps2ptr<::manager::SpriteMenuPartsDef>(parts(e[0])->partsDef);
            const uintptr_t node = obj(e[0]);
            ::manager::Sprite* const nodeObj = ::kernel::ps2mem::ps2ptr<::manager::Sprite>(node);
            const float nx = nodeObj->posX, ny = nodeObj->posY;
            const float w = prm->uv[2], h = prm->uv[3];
            const float sx = prm->scaleX, sy = prm->scaleY;
            switch (e[2]) {
            case kGaugeRectRightEnd:  // 401bec88
                rect[0] = (nx - (w * sx) * 0.5f) + f20;
                rect[1] = ny - (h * sy) * 0.5f;
                rect[2] = (nx + (w * sx) * 0.5f) + f20;
                rect[3] = ny + (h * sy) * 0.5f;
                break;
            case kGaugeRectBody:  // 401becf0
                rect[0] = nx - (w * sx) * 0.5f;
                rect[1] = ny - (h * sy) * 0.5f;
                rect[2] = (nx + (w * sx) * 0.5f) + f20;
                rect[3] = ny + (h * sy) * 0.5f;
                break;
            case kGaugeRectLeftEnd:  // 401bed50
                rect[0] = nx - (w * sx) * 0.5f;
                rect[1] = ny - (h * sy) * 0.5f;
                rect[2] = nx + (w * sx) * 0.5f;
                rect[3] = ny + (h * sy) * 0.5f;
                break;
            case kGaugeRectFillShown:     // 401bedd0, g = accum
            case kGaugeRectFillTarget: {  // 401bee10, g = target
                const float g = (e[2] == kGaugeRectFillShown) ? spring[2] : spring[0];
                const float t = f20 + w * sx;
                const float hh = (h * 0.5f) * sy;
                rect[0] = nx;
                rect[1] = ny - hh;
                rect[2] = ((nx + f20) + w * sx) - (t - t * g);
                rect[3] = ny + hh;
                break;
            }
            default:
                break;
            }
            rect[1] = rect[1] + static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);  // 401beeb0
            rect[3] = rect[3] + static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);  // 401bef18
            uint64_t& flags = nodeObj->renderWord;
            flags =
                ((((flags & ~(3ULL << 49)) | (static_cast<uint64_t>(e[5] & 3u) << 49)) & ~(3ULL << 51)) | (1ULL << 51));
            const float fade = layer->fade * G[3].alpha;                    // 401bef70
            aomcc_sprite_execRectDraw(e[3], node, rect, e[5], 1.0f, fade);  // 401bef74 jalr
        }
    }
    ::kernel::iosFree(reinterpret_cast<void*>(objs));  // 401bef88

    const float target = spring[0];  // 401bef94
    const float accum = spring[2] + (target - spring[1]) * spring[3] * deltaTime * 30.0f;
    const float over = target - accum;
    spring[2] = accum;  // 401befd8
    const float dir = (over < 0.0f) ? -1.0f : ((0.0f < over) ? 1.0f : 0.0f);
    const float d = spring[0] - spring[1];
    const float sign = (d < 0.0f) ? -1.0f : ((0.0f < d) ? 1.0f : 0.0f);
    if (dir != sign) {  // 401bf034
        const float t = spring[0];
        *reinterpret_cast<uint32_t*>(&spring[3]) = 0;
        spring[1] = t;
        spring[2] = t;
    }
}

float getPlayerMaxHp();                       // GAMECORE 0x4011B4A8
inline std::uintptr_t aom_coopDrawScratch();  // link/bridges/coop_view.h

// Exact port of smallManagerLayoutUpdate (RETAIL GAMECORE 0x401BD868)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A90A8 -- eleven local sprite objects; a pulse below half life; rect rows raised
// UPGRADED: coop_split_render -- the other half's draw-only pass takes its sprite records from a host block
// UPGRADED: mods -- smallManagerLayoutUpdate is hookable
// layer is the menu's first layer: +4 its parts table (stride 0x1C, +0 part def), +0xC its alpha.
// The life block is 0x4022DA18 {target, prev, disp, step}.
inline void smallManagerLayoutUpdate(::manager::SpriteMenuLayer* layer, float deltaTime) {
    AOM_MOD_HOOK(smallManagerLayoutUpdate, layer, deltaTime);
    using ::kernel::ps2mem::ps2ptr;
    float* const life = &playerLifebarTarget();
    // 0x402328E0, 11 entries of 0x1C: +0 part, +8 rect form, +0xC draw word, +0x14 a2 and the CLAMP wms,
    // +0x18 nonzero = colour-scaled by the pulse.
    std::uint32_t chain[11 * 7];
    std::memcpy(chain, ps2ptr<std::uint32_t>(cell::gamecore::playerLifeGaugePartChain), sizeof(chain));
    auto parts = [&](std::uint32_t idx) { return layer->parts.get() + idx; };

    const float w7 = ps2ptr<::manager::SpriteMenuPartsDef>(parts(7)->partsDef)->uv[2];  // 401bd9b0
    const std::uintptr_t scratch = ::kernel::platform::coop::view().otherView ? aom_coopDrawScratch() : 0;
    const std::uintptr_t objs = scratch != 0
                                    ? scratch
                                    : reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
                                          static_cast<::kernel::Partition>(::kernel::rootPtn), 880, 16));  // 401bd9ac
    auto obj = [&](std::uint32_t idx) { return objs + static_cast<std::uintptr_t>(idx) * 0x50; };
    for (int i = 0; i < 11; ++i) {
        const std::uint32_t p = chain[i * 7];
        ::manager::SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(obj(p)),
                                                  static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(parts(p))));
        ::manager::spriteSetFade(reinterpret_cast<void*>(obj(p)), parts(p)->fade);
    }

    const float ratio = getPlayerMaxHp() / 100.0f;  // 401bda3c
    const float low = (0.5f - life[2]) + (0.5f - life[2]);
    const float shift = static_cast<float>(static_cast<int32_t>(w7 * (ratio - 1.0f)));  // 401bda68
    const float wscale = ::vu0::ps2_div((shift + w7), w7);                              // 401bda84
    float pulse = 1.0f;
    if (!(low <= 0.0f)) {                      // 401bda88
        float& phase = lifeGaugePulsePhase();  // sect 11 + 0x19224
        phase = phase + ::vu0::ps2_div((deltaTime * 0x1.921fb4p+1f) * 30.0f, (1.0f - low) * 10.0f + low * 3.0f);
        pulse = (((::kernel::iosGetSinf(phase) + 1.0f) * 0.5f) * 5.0f) + 1.0f;
    }
    layer->angle = 0.0f;  // 401bdb0c

    std::uint32_t loop1[3];
    std::memcpy(loop1, ps2ptr<std::uint32_t>(cell::gamecore::playerLifeGaugeLoopParts),
                sizeof(loop1));  // {7, 0, 10}
    for (const std::uint32_t idx : loop1) {
        const ::manager::SpriteMenuPartsDef* const prm = ps2ptr<::manager::SpriteMenuPartsDef>(parts(idx)->partsDef);
        uint64_t& flags = ps2ptr<::manager::Sprite>(obj(idx))->renderWord;
        flags = ((flags & ~(3ULL << 49)) & ~(3ULL << 51)) | (2ULL << 51);
        ::manager::spriteSetTextureCoordinateSTFromUV(reinterpret_cast<void*>(obj(idx)), prm->uv[0], prm->uv[1],
                                                      prm->uv[2] * wscale, prm->uv[3]);
    }

    std::uint32_t loop2[2];
    std::memcpy(loop2, ps2ptr<std::uint32_t>(cell::gamecore::playerLifeGaugeWeightedParts),
                sizeof(loop2));                  // {3, 4}
    const float weight[2] = {life[2], life[0]};  // 401bdc10 / 401bdc14
    for (int i = 0; i < 2; ++i) {
        const ::manager::SpriteMenuPartsDef* const prm =
            ps2ptr<::manager::SpriteMenuPartsDef>(parts(loop2[i])->partsDef);
        const float w = prm->uv[2];
        const float cut = w * (1.0f - weight[i]);
        ::manager::spriteSetTextureCoordinateUV(reinterpret_cast<void*>(obj(loop2[i])), prm->uv[0] + cut, prm->uv[1],
                                                w - cut, prm->uv[3]);
    }

    float rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+0x140
    for (int i = 0; i < 11; ++i) {
        const std::uint32_t* const e = &chain[i * 7];
        const ::manager::SpriteMenuPartsDef* const prm = ps2ptr<::manager::SpriteMenuPartsDef>(parts(e[0])->partsDef);
        const uintptr_t node = obj(e[0]);
        ::manager::Sprite* const nodeObj = ::kernel::ps2mem::ps2ptr<::manager::Sprite>(node);
        const float nx = nodeObj->posX, ny = nodeObj->posY;
        const float w = prm->uv[2], h = prm->uv[3];
        switch (e[2]) {
        case kGaugeRectRightEnd:  // 401bdd18
            rect[0] = nx - w * 0.5f;
            rect[1] = ny - h * 0.5f;
            rect[2] = nx + w * 0.5f;
            rect[3] = ny + h * 0.5f;
            break;
        case kGaugeRectBody:  // 401bdd68
            rect[0] = (nx - w * 0.5f) - shift;
            rect[1] = ny - h * 0.5f;
            rect[2] = nx + w * 0.5f;
            rect[3] = ny + h * 0.5f;
            break;
        case kGaugeRectLeftEnd:  // 401bddb8
            rect[0] = (nx - w * 0.5f) - shift;
            rect[1] = ny - h * 0.5f;
            rect[2] = (nx + w * 0.5f) - shift;
            rect[3] = ny + h * 0.5f;
            break;
        case kGaugeRectFillShown:     // 401bde10, g = disp
        case kGaugeRectFillTarget: {  // 401bde28, g = target
            const float g = (e[2] == kGaugeRectFillShown) ? life[2] : life[0];
            const float t = shift + w * prm->scaleX;
            const float hh = (h * 0.5f) * prm->scaleY;
            rect[0] = (nx - shift) + (t - t * g);
            rect[1] = ny - hh;
            rect[2] = nx + w * prm->scaleX;
            rect[3] = ny + hh;
            break;
        }
        default:
            break;
        }
        rect[1] = rect[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);  // 401bdec8
        rect[3] = rect[3] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);  // 401bdf1c
        uint64_t& flags = nodeObj->renderWord;
        flags = ((((flags & ~(3ULL << 49)) | (static_cast<uint64_t>(e[5] & 3u) << 49)) & ~(3ULL << 51)) | (1ULL << 51));
        const float colorScale = (e[6] != 0) ? pulse : 1.0f;                  // 401bdf6c
        const float fade = layer->fade * ::gaugeHighlightWork()[1].alpha;     // 401bdf9c
        aomcc_sprite_execRectDraw(e[3], node, rect, e[5], colorScale, fade);  // 401bdfac jalr
    }
    if (scratch == 0)
        ::kernel::iosFree(reinterpret_cast<void*>(objs));  // 401bdfc0

    const float target = life[0];  // 401bdfcc
    const float accum = life[2] + (target - life[1]) * life[3] * deltaTime * 30.0f;
    const float over = target - accum;
    life[2] = accum;  // 401be010
    const float dir = (over < 0.0f) ? -1.0f : ((0.0f < over) ? 1.0f : 0.0f);
    const float d = life[0] - life[1];
    const float sign = (d < 0.0f) ? -1.0f : ((0.0f < d) ? 1.0f : 0.0f);
    if (dir != sign) {  // 401be06c
        const float t = life[0];
        *reinterpret_cast<uint32_t*>(&life[3]) = 0;
        life[1] = t;
        life[2] = t;
    }
}

// Exact port of setPlayerStatusSwitch (PREVIEW GAMECORE 0x401AA478)
// 0x401AA480 `sw a0,-23608(v0)`: the HUD display flag 0x4020A3C8 (image value 1).
// UPGRADED: mods -- setPlayerStatusSwitch is hookable
inline void setPlayerStatusSwitch(uint32_t statusSwitch) {
    AOM_MOD_HOOK(setPlayerStatusSwitch, statusSwitch);
    reinterpret_cast<std::uint32_t&>(playerStatusSwitch()) = statusSwitch;
}

// Exact port of spritemenudisplaytriggerpad_group (PREVIEW GAMECORE 0x401A71C0):
// UPGRADED: mods -- spritemenudisplaytriggerpad_group is hookable
inline void spritemenudisplaytriggerpad_group() {
    AOM_MOD_HOOK(spritemenudisplaytriggerpad_group);
    void* ctx = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    GetSpriteMenuClass(reinterpret_cast<std::uintptr_t>(ctx));
    // 401a71d8..e8: the counter word is sect5 .data 0x4020A3B8.
    std::uint32_t* const counter = &statusTriggerPadCounter();
    *counter = *counter + 1;

    while (true) {
        ::gamecore::scrRun();
    }
}

// Exact port of spritestrbar (RETAIL GAMECORE 0x401BD668)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AA6B8 -- an active pulse selects gauge slot 4; f12 reaches the gauge draw
// UPGRADED: mods -- spritestrbar is hookable
inline void spritestrbar(float deltaTime) {
    AOM_MOD_HOOK(spritestrbar, deltaTime);
    auto* const bar1 =
        ::kernel::ps2mem::ps2ptr<SpriteBarWork>(static_cast<std::uint32_t>(cell::gamecore::attackEffectWork));
    auto* const bar2 =
        ::kernel::ps2mem::ps2ptr<SpriteBarWork>(static_cast<std::uint32_t>(cell::gamecore::attackEffectRecordB));
    float value1 = 0.0f;
    if (bar1->active != 0) {
        const float elapsed = (gcGlobal()->gameTime) - bar1->startTime;
        if (bar1->duration <= elapsed) {
            bar1->active = 0;
        } else {
            gauge_effect_update(4);  // 401bd6c8
            const float phase = ::vu0::ps2_div((elapsed * 3.1415925f), bar1->duration);
            value1 = bar1->amplitude * (static_cast<float (*)(float)>(iosGetSinf))(phase);
        }
    }
    bar1->currentValue = value1;  // 401bd718, delay slot

    float value2 = 0.0f;
    if (bar2->active != 0) {
        const float elapsed = (gcGlobal()->gameTime) - bar2->startTime;
        if (bar2->duration <= elapsed) {
            bar2->active = 0;
        } else {
            gauge_effect_update(4);  // 401bd748
            const float phase = ::vu0::ps2_div((elapsed * 3.1415925f), bar2->duration);
            value2 = bar2->amplitude * (static_cast<float (*)(float)>(iosGetSinf))(phase);
        }
    }
    bar2->currentValue = value2;                    // 401bd7a0
    ::render::debugDrawVisualizationGS(deltaTime);  // 401bd7a4 tail call
}

extern "C" void aomcc_spriteClass_execDisp(std::uint32_t ps2CodeWord, std::uint32_t self, std::int32_t layerFilter);

inline void ScrSpriteParamSetup(void* frame, void* work);  // ui/scr_sprite_param.h
inline float getDemoBarFade();                             // demo/demo_bar.h
inline float getFadeValue();                               // player/set_default_player_control_button.h

// Exact port of spriteselweapon (RETAIL GAMECORE 0x401BF530)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AA890 -- runs while the work block's +4 cell is set; demo/fade draw gate; y offset
// UPGRADED: mods -- spriteselweapon is hookable
// a0 is the _SCRStartSpriteMenuAnim work block.
// UPGRADED: coop -- every other player's icons step in that player's context, then the view player's icons, fade and draw
// UPGRADED: coop_split_render -- full split runs the body for each player, into that player's half
inline void spriteselweapon(void* work) {
    AOM_MOD_HOOK(spriteselweapon, work);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetSpriteClass(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)))));
    ::manager::SpriteClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(static_cast<std::uint32_t>(cls));
    ::gamecore::ScrSpriteParam frame = {};  // sp+0
    ::gamecore::ScrSpriteParamSetup(&frame, work);
    const std::int32_t* const running = ps2ptr<const std::int32_t>(frame.runCell);
    if (*running == 0)
        return;
    const GaugeHighlightRec* const gauge = ::gaugeHighlightWork();
    do {
        ::kernel::platform::coop::forEachView([&] {
            const int view = ::kernel::platform::coop::viewPlayer();
            if (!::kernel::platform::coop::view().full)
                ::kernel::platform::coop::forEachOtherPlayer(view, [cls] {
                    ::gamecore::omakeUpdateSelectionDisplay(reinterpret_cast<int*>(static_cast<std::uintptr_t>(cls)));
                });
            const ::kernel::platform::coop::Scope coopScope(view);
            ::gamecore::omakeUpdateSelectionDisplay(reinterpret_cast<int*>(static_cast<std::uintptr_t>(cls)));
            clsObj->fade = gauge[2].alpha;  // the jal's delay slot
            bool show = getDemoBarFade() == 1.0f && getFadeValue() == 0.0f;
            if (!show)
                show = playerStatusDisableFadeCompare() != 0;
            if (show && playerStatusSwitch() != 0) {
                // The y offset centres a 448-line layout on the draw screen; stored in the jalr delay slot.
                clsObj->offsetY = static_cast<float>(-((448 - ::kernel::getDrawScreenHeight()) >> 1));
                aomcc_spriteClass_execDisp(clsObj->dispFunc, obj, -1);  // a1 is unset; unread
            }
        });
        ::gamecore::scrRun();
    } while (*running != 0);
}

// Exact port of bosslifebar_sethp (PREVIEW GAMECORE 0x401AAA08)
// UPGRADED: mods -- bosslifebar_sethp is hookable
inline void bosslifebar_sethp(float hp) {
    AOM_MOD_HOOK(bosslifebar_sethp, hp);
    float* const bar = &bossLifebarRatio();

    if (hp == bar[0])
        return;  // c.eq.s f12,f0 ; bc1t 0x401AAA70 -> jr ra

    // c.olt.s f12,f0 ; bc1fl 0x401AAA44 -- a LIKELY branch, so its delay slot (`lwc1 f1,8(a1)`)
    // runs only when the branch is TAKEN, i.e. when NOT(hp < bar[0]).  The fall-through path
    // re-issues the identical load at 0x401AAA40, so `from` is read on both paths.
    if (hp < bar[0]) {
        bossLifeAnimPending() = 1;
    }
    const float from = bar[2];  // lwc1 f1,8(a1)

    bar[0] = hp;                    // swc1 f12,0(a1)
    bar[3] = 0.09999999403953552f;  // swc1 f0,12(a1) -- lui 0x3DCC / ori 0xCCCC
    bar[1] = from;                  // swc1 f1,4(a1)

    gauge_effect_update(3);  // j 0x401A7200 (tail call), a0 = 3
}

inline void gauge_effect_update(int sel);

// Exact port of player_life_anim (RETAIL GAMECORE 0x401BF498)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AA848 -- the .data+0x1798 flag word picks sprite anim 3 (bit 0) or
// 4 (bit 1) for the +4 sprite, and a nonzero 4-bit field at bit 27 of that sprite's +8 word runs gauge effect 4
// UPGRADED: mods -- player_life_anim is hookable
inline void player_life_anim(uint8_t* playerObj) {
    AOM_MOD_HOOK(player_life_anim, playerObj);
    const uint32_t flags = playerLifebarFlags();
    if (flags == 0) {
        return;
    }
    if ((flags & 1u) != 0) {
        ::manager::SpriteMenuSetAnimParam(
            static_cast<int>(reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(playerObj)->anim), 3, 0, 1, 0.0f);
    } else if ((flags & 2u) != 0) {
        ::manager::SpriteMenuSetAnimParam(
            static_cast<int>(reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(playerObj)->anim), 4, 0, 1, 0.0f);
    }
    const uint32_t sprite = reinterpret_cast<const ::manager::SpriteMenuPartsParam*>(playerObj)->anim;
    if (((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(sprite)->state >> ::manager::kPartAnimStepShift) &
         ::manager::kPartAnimStepValueMask) != 0) {
        gauge_effect_update(4);
    }
}

}  // namespace gamecore

#include "../boss/boss_common.h"
// === end transitional wrapper ===
