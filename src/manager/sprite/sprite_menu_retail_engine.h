#pragma once

// The RETAIL sprite-menu engine (type-33 objects).  Layout (RETAIL MANAGER 0x40296C88 writes it):
//   class  = obj+0x90: +0 layers, +4 count, +8 selected layer, +C pad mask, +10 decided layer,
//            +14 decided id, +1C work, +20 event callback, +24 POST, +28 DRAW (obj+0xBC: delete cb)
//   layer  = 0x44 bytes: +0 layer record, +4 entries, +8 state:4 parts:10 prio:4 flags,
//            +C alpha, +10 fade target, +14 fade speed, +18 fade delay, +1C/+20 x/y, +24 colour,
//            +28/+2C scale, +30 angle, +34 anim chain, +38 items:9 mode:2 id:10 sub:10,
//            +3C pad callback, +40 sub-menu callback
//   entry  = 0x1C bytes: +0 part record, +4 anim node, +8 texture, +C value, +10 fade, +14 alpha,
//            +18 subcount:10 ... sound:2
//   node   = 0x18 bytes: +0/+4 key tracks, +8 countA:9 countB:9 id:9 state:4 loop:1, +C time,
//            +10 value, +14 next

#include <cstdint>
#include <cstring>
#include <SDL.h>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../input/pad_manager_data.h"
#include "sprite_menu_class_struct.h"
#include "sprite_menu_layer_struct.h"
#include "sprite_struct.h"

namespace gamecore {
inline void spriteMenuPartDecideCb_linkimpl(std::uint32_t fn, std::uint32_t obj);
inline void spriteMenuPadEventCb_linkimpl(std::uint32_t fn, std::uint32_t obj, std::uint32_t work, std::uint32_t mask,
                                          std::uint32_t menuId);
inline void spriteSubMenuPadEventCb_linkimpl(std::uint32_t fn, std::uint32_t obj, std::uint32_t work,
                                             std::uint32_t mask, std::uint32_t menuId, std::uint32_t value);
}  // namespace gamecore

extern "C" void aomcc_spriteMenu_execPartAnimCb(std::uint32_t ps2CodeWord, std::uint32_t entry,
                                                std::uint32_t layerAnim);

namespace manager {

extern int32_t DldSysUndefSymbol;
inline int32_t sePlaySystemSound(int32_t seId);
inline float rintf(float x);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);
inline void spriteSetPosition(void* spriteObj, float x, float y);
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
inline void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);
inline void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                             float angle, uint32_t layerIndex, uint32_t cornerSelector);
inline void spriteMenuDrawLinkedItems(uint8_t* sprite, uint8_t* layer, uint8_t* partRec, float fade);
inline void spriteMenuDrawNumber(uint8_t* sprite, uint8_t* layer, uint8_t* partRec, int32_t value, float fade);
inline void spriteMenuDrawTime(uint8_t* sprite, uint8_t* layer, uint8_t* partRec, float fade, uint32_t mode);
namespace menuui {
inline std::uint32_t spriteMenuMouseMask(std::uint32_t obj, std::uint32_t cls);  // sprite_menu_mouse_backend.h
}

// Exact port of spriteMenuCreatePartAnim (RETAIL MANAGER 0x40293900)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuCreatePartAnim is hookable
inline int32_t spriteMenuCreatePartAnim(std::uint32_t obj, std::uint32_t layer, std::uint32_t entry, std::uint32_t rec,
                                        int32_t maxId) {
    AOM_MOD_HOOK(spriteMenuCreatePartAnim, obj, layer, entry, rec, maxId);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    auto ref = [&](std::uint32_t at, std::uint32_t off) -> std::uint32_t {
        const std::uint32_t b = W(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t o = b ? W(at - b) : 0u;
        return (o != 0 && o != undef) ? W(o + off) : 0u;
    };
    auto newNode = [&]() -> std::uint32_t {
        const std::uint32_t n = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(W(obj)), 24, 4)));
        ::manager::SpriteMenuPartAnim* const nd = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(n);
        nd->time = 0.0f;
        nd->state = ((nd->state & ~kPartAnimStepMask) | kPartAnimRestart) & ~kPartAnimLoop;
        nd->next = lay->animList;
        lay->animList = n;
        return n;
    };
    auto pack = [&](std::uint32_t n, std::uint32_t keysA, std::uint32_t keysB, std::uint32_t cntA, std::uint32_t cntB) {
        std::uint32_t v = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(n)->state;
        v = (v & ~(kPartAnimSelectIdMask << kPartAnimSelectIdShift)) |
            ((recDef->selectId & kPartAnimSelectIdMask) << kPartAnimSelectIdShift);
        v = (v & ~kPartAnimKeyCountMask) | (cntA & kPartAnimKeyCountMask);
        v = (v & ~(kPartAnimKeyCountMask << kPartAnimKeyCountBShift)) |
            ((cntB & kPartAnimKeyCountMask) << kPartAnimKeyCountBShift);
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(n)->keyTrackA = cntA ? keysA : 0u;
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(n)->keyTrackB = cntB ? keysB : 0u;
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(n)->state = v;
        return v;
    };

    pp->anim = 0;
    if ((recDef->flags & kMenuPartSelectable) != 0) {
        const std::uint32_t n = newNode();
        const std::uint32_t keysA =
            ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackA)), 16);
        const std::uint32_t keysB =
            ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackB)), 16);
        const std::uint32_t cntA =
            ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackA)), 12);
        const std::uint32_t cntB =
            ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackB)), 12);
        pp->anim = n;
        const std::uint32_t v = pack(n, keysA, keysB, cntA, cntB);
        const int32_t id = static_cast<int32_t>((v >> kPartAnimSelectIdShift) & kPartAnimSelectIdMask);
        if (maxId < id)
            maxId = id;
        return maxId;
    }
    const std::uint32_t keysA =
        ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackA)), 16);
    const std::uint32_t keysB =
        ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackB)), 16);
    if (keysA == 0 && keysB == 0)
        return maxId;
    const std::uint32_t n = newNode();
    const std::uint32_t cntA =
        ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackA)), 12);
    const std::uint32_t cntB =
        ref(rec + static_cast<std::uint32_t>(offsetof(::manager::SpriteMenuPartsDef, keyTrackB)), 12);
    pp->anim = n;
    pack(n, keysA, keysB, cntA, cntB);
    return maxId;
}

// Exact port of spriteMenuEvalKeyTrack (RETAIL MANAGER 0x40293D50)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuEvalKeyTrack is hookable
// keys are (time, value) float pairs; node+C is the time, +8 bit 31 the loop flag, +10 the output.
inline float spriteMenuEvalKeyTrack(std::uint32_t node, std::uint32_t keys, int32_t count) {
    AOM_MOD_HOOK(spriteMenuEvalKeyTrack, node, keys, count);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuPartAnim* const nd = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(node);
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    if (node == 0 || keys == 0)
        return 1.0f;
    float t = nd->time;
    const std::uint32_t last = keys + static_cast<std::uint32_t>(count) * 8u - 8u;
    const ::manager::SpriteMenuKey* const lastKey = pm::ps2ptr<const ::manager::SpriteMenuKey>(last);
    if (lastKey->time < t) {
        do {
            const std::uint32_t st = nd->state;
            if (static_cast<int32_t>(st) >= 0) {
                nd->time = 0.0f;
                nd->state = (st & ~kPartAnimStepMask) | kPartAnimRestart;
            } else if (lastKey->time == 0.0f) {
                nd->time = 0.0f;
            } else {
                nd->time = ::vu0::ps2_fsub(t, lastKey->time);
            }
            t = nd->time;
        } while (lastKey->time < t);
    }
    const int32_t lastIdx = count - 1;
    if (count <= 0)
        return 1.0f;
    std::uint32_t k = keys;
    int32_t i = 0;
    int32_t prev = lastIdx;
    for (;;) {
        const ::manager::SpriteMenuKey* const key = pm::ps2ptr<const ::manager::SpriteMenuKey>(k);
        const float kt = key->time;
        if (t == kt) {
            nd->value = key->value;
            return key->value;
        }
        if (t < kt) {
            const std::uint32_t p = keys + static_cast<std::uint32_t>(prev) * 8u;
            const ::manager::SpriteMenuKey* const prevKey = pm::ps2ptr<const ::manager::SpriteMenuKey>(p);
            const float pt = prevKey->time;
            const float pv = prevKey->value;
            const float r = ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fsub(key->value, pv), ::vu0::ps2_fsub(t, pt)),
                                           ::vu0::ps2_fsub(kt, pt));
            const float v = ::vu0::ps2_fadd(pv, r);
            nd->value = v;
            return v;
        }
        ++i;
        k += 8;
        prev = i - 1;
        if (!(i < count))
            return 1.0f;
        if (prev < 0)
            prev = lastIdx;
    }
}

// Exact port of spriteMenuUpdatePartAnims (RETAIL MANAGER 0x40293E90)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuUpdatePartAnims is hookable
inline void spriteMenuUpdatePartAnims(std::uint32_t clsRaw, float dt) {
    AOM_MOD_HOOK(spriteMenuUpdatePartAnims, clsRaw, dt);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const cls = pm::ps2ptr<::manager::SpriteMenuClass>(clsRaw);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    const float kStep = 0.05f;  // 0x3D4CCCCC; its negation 0xBD4CCCCC
    // Move entry+0x10 toward the node value by at most kStep; true when it arrived.
    auto approach = [&](std::uint32_t entry, std::uint32_t node) -> bool {
        const float cur = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade;
        const float tgt = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(node)->value;
        const float d = ::vu0::ps2_fsub(cur, tgt);
        if (d < 0.0f ? (-kStep < d) : (d < kStep)) {
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade = tgt;
            return true;
        }
        const float m = ::vu0::ps2_fsub(tgt, cur);
        if (m < 0.0f)
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade = ::vu0::ps2_fadd(cur, -kStep);
        else if (0.0f < m)
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade = ::vu0::ps2_fadd(cur, kStep);
        else
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade = ::vu0::ps2_fadd(cur, 0.0f);
        return false;
    };

    for (int32_t i = 0; i < cls->layerCount; ++i) {
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
        const std::uint32_t anim = layer + 52;
        for (int32_t j = 0; j < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const std::uint32_t entry = lay->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            ::manager::SpriteMenuPartsParam* const pp =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
            const std::uint32_t node = pp->anim;
            ::manager::SpriteMenuPartAnim* const nd = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(node);
            const std::uint32_t rec = pp->partsDef;
            ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
            if (node == 0)
                continue;
            if (recDef->animCallback != 0)
                aomcc_spriteMenu_execPartAnimCb(recDef->animCallback, entry, anim);
            const std::uint32_t st = nd->state;
            switch ((st >> kPartAnimStepShift) & kPartAnimStepValueMask) {
            case kPartAnimRestart >> kPartAnimStepShift: {
                if ((recDef->flags & kMenuPartSelectable) != 0) {
                    int32_t want;
                    int32_t sel;
                    if (recDef->subSelectId == 0xffffffffu) {
                        want = static_cast<int32_t>(recDef->selectId);
                        sel = static_cast<int32_t>(lay->selectFlags << 11) >> 22;
                    } else {
                        want = static_cast<int32_t>(recDef->subSelectId);
                        sel = static_cast<int32_t>(lay->selectFlags << 1) >> 22;
                    }
                    if (sel == want) {
                        nd->value = 1.0f;
                    } else {
                        const std::uint32_t keys = nd->keyTrackA;
                        nd->value = keys != 0 ? pm::ps2ptr<const ::manager::SpriteMenuKey>(keys)->value : 0.0f;
                    }
                }
                nd->time = 0.0f;
                nd->state = (st & ~kPartAnimStepMask) | kPartAnimApproach;
            }
                [[fallthrough]];
            case kPartAnimApproach >> kPartAnimStepShift:
                if ((recDef->flags & kMenuPartSelectable) == 0) {
                    pp->fade = nd->value;
                    nd->state = nd->state & ~kPartAnimStepMask;
                } else if (approach(entry, node)) {
                    nd->state = nd->state & ~kPartAnimStepMask;
                }
                break;
            case kPartAnimPlayA >> kPartAnimStepShift:
            case kPartAnimPlayB >> kPartAnimStepShift: {
                const bool b =
                    ((st >> kPartAnimStepShift) & kPartAnimStepValueMask) == (kPartAnimPlayB >> kPartAnimStepShift);
                spriteMenuEvalKeyTrack(
                    node, (b ? nd->keyTrackB : nd->keyTrackA),
                    static_cast<int32_t>((b ? (st >> kPartAnimKeyCountBShift) : st) & kPartAnimKeyCountMask));
                if ((recDef->flags & kMenuPartSelectable) == 0)
                    pp->fade = nd->value;
                else
                    approach(entry, node);
                nd->time = ::vu0::ps2_fadd(nd->time, dt);
                break;
            }
            default:
                break;
            }
        }
    }
}

// Exact port of spriteMenuSelectPartAnims (RETAIL MANAGER 0x402942C0)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuSelectPartAnims is hookable
// The selected item's track-A anim loops (state 3); every other selectable item returns to state 1.
inline void spriteMenuSelectPartAnims(std::uint32_t clsRaw) {
    AOM_MOD_HOOK(spriteMenuSelectPartAnims, clsRaw);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const cls = pm::ps2ptr<::manager::SpriteMenuClass>(clsRaw);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    for (int32_t i = 0; i < cls->layerCount; ++i) {
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
        for (int32_t j = 0; j < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const std::uint32_t entry = lay->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            ::manager::SpriteMenuPartsParam* const pp =
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
            const std::uint32_t node = pp->anim;
            ::manager::SpriteMenuPartAnim* const nd = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(node);
            const std::uint32_t rec = pp->partsDef;
            ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
            if (node == 0 || (recDef->flags & kMenuPartSelectable) == 0)
                continue;
            const std::uint32_t sel = lay->selectFlags;
            const std::uint32_t mode = sel & kSpriteSelectModeMask;
            bool match;
            if (mode == 0)
                match = (static_cast<int32_t>(sel << 11) >> 22) == static_cast<int32_t>(recDef->selectId) &&
                        recDef->subSelectId == 0xffffffffu;
            else if (mode == kSpriteSelectModeSub)
                match = (static_cast<int32_t>(sel << 11) >> 22) == static_cast<int32_t>(recDef->selectId) &&
                        (static_cast<int32_t>(sel << 1) >> 22) == static_cast<int32_t>(recDef->subSelectId);
            else
                continue;
            if (!match || i != cls->selectLayer) {
                nd->state = ((nd->state & ~kPartAnimStepMask) | kPartAnimRestart) & ~kPartAnimLoop;
                continue;
            }
            if (nd->keyTrackA == 0)
                continue;
            const std::uint32_t st = nd->state;
            if (((st >> kPartAnimStepShift) & kPartAnimStepValueMask) != 0)
                continue;
            nd->time = 0.0f;
            nd->state = (((st & ~kPartAnimStepMask) | kPartAnimPlayA) & ~kPartAnimLoop) | kPartAnimLoop;
        }
    }
}

// Exact port of spriteMenuLayerFadeStep (RETAIL MANAGER 0x40294750)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuLayerFadeStep is hookable
inline void spriteMenuLayerFadeStep(std::uint32_t layer, float dt) {
    AOM_MOD_HOOK(spriteMenuLayerFadeStep, layer, dt);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    const float delay = ::vu0::ps2_fsub(lay->fadeDelay, dt);
    lay->fadeDelay = delay;
    if (!(delay < 0.0f))
        return;
    lay->fadeDelay = 0.0f;
    const ::manager::SpriteMenuLayerDef* const rec = pm::ps2ptr<const ::manager::SpriteMenuLayerDef>(lay->layerDef);
    const int32_t type = static_cast<int32_t>(rec->animType);
    float* field;
    if (type == 2 || type == 3)
        field = &lay->posX;
    else if (type == 1 || type == 4)
        field = &lay->posY;
    else
        field = &lay->fade;
    const float startDiff = ::vu0::ps2_fsub(lay->fadeTarget, *field);
    float step = ::vu0::ps2_fmul(lay->fadeSpeed, dt);
    if (rec->animType != 0) {
        lay->fade = 1.0f;
        step = ::manager::rintf(step);
        if (step < 0.0f ? (-1.0f < step) : (step < 1.0f)) {
            if (0.0f < step)
                step = 1.0f;
            if (step < 0.0f)
                step = -1.0f;
        }
    }
    const float now = ::vu0::ps2_fadd(*field, step);
    *field = now;
    const float tgt = lay->fadeTarget;
    if (!(::vu0::ps2_fmul(startDiff, ::vu0::ps2_fsub(tgt, now)) <= 0.0f))
        return;
    *field = tgt;
    lay->state = tgt == 0.0f ? (lay->state & ~::manager::kSpriteLayerStateMask)
                             : ((lay->state & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerShown);
}

// Exact port of spriteMenuUpdateLayerFades (RETAIL MANAGER 0x402948E8)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuUpdateLayerFades is hookable
inline void spriteMenuUpdateLayerFades(std::uint32_t clsRaw, float dt) {
    AOM_MOD_HOOK(spriteMenuUpdateLayerFades, clsRaw, dt);
    namespace pm = ::kernel::ps2mem;
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    ::manager::SpriteMenuClass* const cls = pm::ps2ptr<::manager::SpriteMenuClass>(clsRaw);
    for (int32_t i = 0; i < cls->layerCount; ++i) {
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
        switch (lay->state & ::manager::kSpriteLayerStateMask) {
        case ::manager::kSpriteLayerFadeInRequest:
            ::retailSpriteMenuInit(pm::ps2ptr<std::uint8_t>(layer),
                                   pm::ps2ptr<const ::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);
            lay->state = (lay->state & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadingIn;
            break;
        case ::manager::kSpriteLayerFadeOutRequest:
            ::retailSpriteMenuInit(pm::ps2ptr<std::uint8_t>(layer),
                                   pm::ps2ptr<const ::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);
            lay->state = (lay->state & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadingOut;
            break;
        case ::manager::kSpriteLayerFadingIn:
        case ::manager::kSpriteLayerFadingOut:
            spriteMenuLayerFadeStep(layer, dt);
            break;
        default:
            break;
        }
    }
}

// Exact port of spriteMenuFindSelectedEntry (RETAIL MANAGER 0x40294A58)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuFindSelectedEntry is hookable
inline std::uint32_t spriteMenuFindSelectedEntry(std::uint32_t layer) {
    AOM_MOD_HOOK(spriteMenuFindSelectedEntry, layer);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    const std::uint32_t flags = lay->state;
    const int32_t count =
        static_cast<int32_t>((flags >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask);
    if (count == 0)
        return 0;
    const std::uint32_t entries = lay->parts.addr;
    for (int32_t i = 0; i < count; ++i) {
        const std::uint32_t e = entries + static_cast<std::uint32_t>(i) * 28u;
        ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e);
        const std::uint32_t rec = pp->partsDef;
        ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
        const std::uint32_t rf = recDef->flags;
        if ((rf & kMenuPartValue) != 0) {
            for (int32_t j = 0; j < count; ++j) {
                const std::uint32_t e2 = entries + static_cast<std::uint32_t>(j) * 28u;
                ::manager::SpriteMenuPartsParam* const pp2 =
                    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e2);
                const std::uint32_t r2 = pp2->partsDef;
                ::manager::SpriteMenuPartsDef* const r2Def = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r2);
                if ((r2Def->flags & kMenuPartSelectable) != 0 &&
                    static_cast<int32_t>(r2Def->selectId) == (static_cast<int32_t>(lay->selectFlags << 11) >> 22))
                    return e2;
            }
            return 0;
        }
        if ((rf & kMenuPartSelectable) == 0)
            continue;
        const std::uint32_t sel = lay->selectFlags;
        if (static_cast<int32_t>(recDef->selectId) == (static_cast<int32_t>(sel << 11) >> 22) &&
            static_cast<int32_t>(recDef->subSelectId) == (static_cast<int32_t>(sel << 1) >> 22))
            return e;
    }
    return 0;
}

// Exact port of spriteMenuMainPadEventRetail (RETAIL MANAGER 0x40294B58)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuMainPadEventRetail is hookable
inline void spriteMenuMainPadEventRetail(std::uint32_t obj) {
    AOM_MOD_HOOK(spriteMenuMainPadEventRetail, obj);
    namespace pm = ::kernel::ps2mem;
    namespace xi = ::kernel::xff_import;
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto sel10 = [](std::uint32_t w) -> int32_t { return static_cast<int32_t>(w << 11) >> 22; };
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    if (static_cast<std::uint32_t>(cls->selectLayer) == 0xffffffffu)
        return;
    const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(cls->selectLayer) * 68u;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);

    // An entry whose part is selectable and carries the selected id; the sub id is not checked.
    auto idSelectable = [&](int32_t id) -> bool {
        const int32_t n = static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const std::uint32_t r = W(lay->parts.addr + static_cast<std::uint32_t>(j) * 28u);
            ::manager::SpriteMenuPartsDef* const rDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r);
            if ((rDef->flags & (kMenuPartHidden | kMenuPartDisabled | kMenuPartSelectable)) == kMenuPartSelectable &&
                rDef->subSelectId == 0xffffffffu && static_cast<int32_t>(rDef->selectId) == id)
                return true;
        }
        return false;
    };
    auto callLayer = [&]() {
        if (lay->padEventCallback != 0)
            ::gamecore::spriteMenuPadEventCb_linkimpl(lay->padEventCallback, obj, cls->param, cls->padEvent,
                                                      static_cast<std::uint32_t>(sel10(lay->selectFlags)));
    };
    auto callEvent = [&]() {
        if (cls->padEventCb != 0)
            ::gamecore::spriteMenuPadEventCb_linkimpl(cls->padEventCb, obj, cls->param, cls->padEvent,
                                                      static_cast<std::uint32_t>(sel10(lay->selectFlags)));
    };

    std::uint32_t found = 0;
    {
        const int32_t n = static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const std::uint32_t e = lay->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e);
            const std::uint32_t r = pp->partsDef;
            ::manager::SpriteMenuPartsDef* const rDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r);
            if ((rDef->flags & kMenuPartSelectable) != 0 &&
                static_cast<int32_t>(rDef->selectId) == sel10(lay->selectFlags)) {
                found = e;
                break;
            }
        }
    }
    if (found != 0) {
        const std::uint32_t mask = cls->padEvent;
        if ((mask & kMenuPadAnyDecide) != 0) {
            const std::uint32_t rec = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(found)->partsDef;
            ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
            if ((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(found)->menuFlags & kMenuPartSoundSwitch) !=
                0)
                sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_decide"))));
            if (recDef->decideCallback != 0)
                ::gamecore::spriteMenuPartDecideCb_linkimpl(recDef->decideCallback, obj);  // a0 = obj (0x40294C58)
            cls->decidedLayer = static_cast<std::uint32_t>(cls->selectLayer);
            cls->decidedItem = static_cast<std::uint32_t>(sel10(lay->selectFlags));
            callLayer();
            if ((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(found)->menuFlags & kMenuPartSubMenu) != 0)
                lay->selectFlags = (lay->selectFlags & ~kSpriteSelectModeMask) | kSpriteSelectModeSub;
        } else if ((mask & kMenuPadCancel) != 0) {
            if ((::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(found)->menuFlags & kMenuPartSoundSwitch) !=
                0)
                sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_cancel"))));
            callLayer();
        } else if ((mask & kMenuPadVertical) != 0) {
            const bool up = (mask & kMenuPadUp) != 0;
            const int32_t start = sel10(lay->selectFlags);
            for (;;) {
                const std::uint32_t selFlags = lay->selectFlags;
                const int32_t next = sel10(selFlags) + (up ? -1 : 1);
                std::uint32_t v = (selFlags & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                                  ((static_cast<std::uint32_t>(next) & ::manager::kSpriteSelectIdMask)
                                   << ::manager::kSpriteSelectIdShift);
                lay->selectFlags = v;
                const int32_t items = static_cast<int32_t>(v << 23) >> 23;
                if (up) {
                    if ((static_cast<int32_t>(static_cast<std::uint32_t>(next) << 22) >> 22) < 0)
                        lay->selectFlags = (v & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                                           ((static_cast<std::uint32_t>(items - 1) & ::manager::kSpriteSelectIdMask)
                                            << ::manager::kSpriteSelectIdShift);
                } else if (items - 1 < (static_cast<int32_t>(static_cast<std::uint32_t>(next) << 22) >> 22)) {
                    lay->selectFlags = v & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift);
                }
                if (sel10(lay->selectFlags) == start || idSelectable(sel10(lay->selectFlags)))
                    break;
            }
            if (sel10(lay->selectFlags) != start)
                sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_cursor"))));
            callEvent();
            callLayer();
        } else if ((mask & kMenuPadExtraButtons) != 0) {
            callLayer();
        }
    }
    if (cls->padEvent != 0)
        callEvent();
}

// Exact port of spriteMenuSubPadEventRetail (RETAIL MANAGER 0x40295010)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuSubPadEventRetail is hookable
inline void spriteMenuSubPadEventRetail(std::uint32_t obj) {
    AOM_MOD_HOOK(spriteMenuSubPadEventRetail, obj);
    namespace pm = ::kernel::ps2mem;
    namespace xi = ::kernel::xff_import;
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto sel10 = [](std::uint32_t w) -> int32_t { return static_cast<int32_t>(w << 11) >> 22; };
    auto sub10 = [](std::uint32_t w) -> int32_t { return static_cast<int32_t>(w << 1) >> 22; };
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    if (static_cast<std::uint32_t>(cls->selectLayer) == 0xffffffffu)
        return;
    const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(cls->selectLayer) * 68u;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    const std::uint32_t entry = spriteMenuFindSelectedEntry(layer);
    ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
    if (entry == 0)
        return;
    const std::uint32_t mask = cls->padEvent;
    const std::uint32_t rec = pp->partsDef;
    ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
    auto callSub = [&](std::uint32_t value) {
        if (lay->subMenuPadEventCallback != 0)
            ::gamecore::spriteSubMenuPadEventCb_linkimpl(lay->subMenuPadEventCallback, obj, cls->param, cls->padEvent,
                                                         static_cast<std::uint32_t>(sel10(lay->selectFlags)), value);
    };
    auto byKind = [&]() {
        if ((recDef->flags & kMenuPartValue) != 0)
            callSub(pp->sliderValue);
        else
            callSub(static_cast<std::uint32_t>(sub10(lay->selectFlags)));
    };

    if ((mask & kMenuPadAnyDecide) != 0 || (mask & kMenuPadCancel) != 0) {
        lay->selectFlags = lay->selectFlags & ~kSpriteSelectModeMask;
        if ((pp->menuFlags & kMenuPartSoundSwitch) != 0)
            sePlaySystemSound(static_cast<int32_t>(
                xi::rd32(xi::resolveImport((mask & kMenuPadAnyDecide) != 0 ? "SeList_decide" : "SeList_cancel"))));
        byKind();
        return;
    }
    if ((mask & kMenuPadHorizontal) != 0) {
        if ((recDef->flags & kMenuPartValue) != 0) {
            const int32_t old = static_cast<int32_t>(pp->sliderValue);
            if ((mask & kMenuPadLeft) != 0) {
                int32_t v = old - 1;
                if (v < 0)
                    v = 0;
                pp->sliderValue = static_cast<std::uint32_t>(v);
                if (old == v)
                    return;
            } else {
                pp->sliderValue = static_cast<std::uint32_t>(old + 1);
                if (!(old + 1 < 17))
                    pp->sliderValue = 16;
                if (old == static_cast<int32_t>(pp->sliderValue))
                    return;
            }
            sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_cursor"))));
            callSub(pp->sliderValue);
            return;
        }
        const std::uint32_t w = lay->selectFlags;
        const int32_t old = sub10(w);
        const int32_t subs = static_cast<int32_t>(pp->menuFlags << 22) >> 22;
        if ((mask & kMenuPadLeft) != 0) {
            const int32_t v = old - 1;
            const std::uint32_t nw = (w & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift)) |
                                     ((static_cast<std::uint32_t>(v) & ::manager::kSpriteSelectSubIdMask)
                                      << ::manager::kSpriteSelectSubIdShift);
            lay->selectFlags = nw;
            if ((static_cast<int32_t>(static_cast<std::uint32_t>(v) << 22) >> 22) < 0)
                lay->selectFlags = (nw & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift)) |
                                   ((static_cast<std::uint32_t>(subs - 1) & ::manager::kSpriteSelectSubIdMask)
                                    << ::manager::kSpriteSelectSubIdShift);
        } else {
            const int32_t v = old + 1;
            const std::uint32_t nw = (w & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift)) |
                                     ((static_cast<std::uint32_t>(v) & ::manager::kSpriteSelectSubIdMask)
                                      << ::manager::kSpriteSelectSubIdShift);
            lay->selectFlags = nw;
            if (subs - 1 < (static_cast<int32_t>(static_cast<std::uint32_t>(v) << 22) >> 22))
                lay->selectFlags = nw & ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift);
        }
        if (old == sub10(lay->selectFlags))
            return;
        sePlaySystemSound(static_cast<int32_t>(xi::rd32(xi::resolveImport("SeList_cursor"))));
        callSub(static_cast<std::uint32_t>(sub10(lay->selectFlags)));
        return;
    }
    if ((mask & kMenuPadExtraButtons) != 0)
        callSub(static_cast<std::uint32_t>(sub10(lay->selectFlags)));
}

// Exact port of spriteMenuPost (RETAIL MANAGER 0x40295358)
// Name invented: not in the binary
// UPGRADED: options_ui -- the mouse over the layer's items moves, decides and cancels as the pad does
// UPGRADED: mods -- spriteMenuPost is hookable
// The class +0x24 word.  flags bit 0 reads the pad, bit 2 swaps the repeat axes, bit 3 allows ext-ok.
inline void spriteMenuPost(std::uint32_t obj, std::uint32_t flags, std::uint32_t eventCb, std::uint32_t work,
                           float dt) {
    AOM_MOD_HOOK(spriteMenuPost, obj, flags, eventCb, work, dt);
    namespace pm = ::kernel::ps2mem;
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    const bool menu = pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj;
    ::manager::SpriteMenuClass* const clsObj = menu ? &pm::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
                                                    : pm::ps2ptr<::manager::SpriteMenuClass>(0u);
    const std::uint32_t cls = menu ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(clsObj)) : 0u;
    const std::uint32_t readPad = flags & 1u;
    clsObj->padEvent = 0;
    clsObj->param = work;
    clsObj->padEventCb = eventCb;
    if (clsObj->selectLayer != -1 &&
        (pm::ps2ptr<::manager::SpriteMenuLayer>(clsObj->layers.addr +
                                                static_cast<std::uint32_t>(clsObj->selectLayer) * 68u)
             ->state &
         ::manager::kSpriteLayerStateMask) == ::manager::kSpriteLayerShown &&
        readPad != 0) {
        // MenuControlButtonContext: a pointer to bit numbers, one byte per menu action.
        const std::uint32_t mapCell = cell::manager::menuControlButtonMap;
        const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
        auto on = [&](std::uint32_t word, int idx) -> bool {
            const int8_t bit = *pm::ps2ptr<int8_t>(W(mapCell) + static_cast<std::uint32_t>(idx));
            return (word & (1u << (bit & 31))) != 0;
        };
        if (on(pad->pressed, 0))
            clsObj->padEvent |= kMenuPadDecide;
        if (on(pad->pressed, 10) && (flags & 8u) != 0)
            clsObj->padEvent |= kMenuPadAnyDecide;
        if (on(pad->pressed, 1))
            clsObj->padEvent |= kMenuPadCancel;
        if ((flags & 4u) != 0) {
            if (on(pad->repeat, 2))
                clsObj->padEvent |= kMenuPadLeft;
            if (on(pad->repeat, 3))
                clsObj->padEvent |= kMenuPadRight;
            if (on(pad->repeat, 4))
                clsObj->padEvent |= kMenuPadUp;
            if (on(pad->repeat, 5))
                clsObj->padEvent |= kMenuPadDown;
        } else {
            if (on(pad->repeat, 2))
                clsObj->padEvent |= kMenuPadUp;
            if (on(pad->repeat, 3))
                clsObj->padEvent |= kMenuPadDown;
            if (on(pad->repeat, 4))
                clsObj->padEvent |= kMenuPadLeft;
            if (on(pad->repeat, 5))
                clsObj->padEvent |= kMenuPadRight;
        }
        if (on(pad->pressed, 6))
            clsObj->padEvent |= kMenuPadR1;
        if (on(pad->pressed, 7))
            clsObj->padEvent |= kMenuPadL1;
        if (on(pad->pressed, 8))
            clsObj->padEvent |= kMenuPadStart;
        if (on(pad->pressed, 9))
            clsObj->padEvent |= kMenuPadSelect;
        clsObj->padEvent |= menuui::spriteMenuMouseMask(obj, cls);
    }
    spriteMenuUpdateLayerFades(cls, dt);
    if (clsObj->selectLayer != -1) {
        const std::uint32_t mode = pm::ps2ptr<::manager::SpriteMenuLayer>(
                                       clsObj->layers.addr + static_cast<std::uint32_t>(clsObj->selectLayer) * 68u)
                                       ->selectFlags &
                                   0x600u;
        if (mode == 0)
            spriteMenuMainPadEventRetail(obj);
        else if (mode == kSpriteSelectModeSub)
            spriteMenuSubPadEventRetail(obj);
    }
    spriteMenuSelectPartAnims(cls);
    spriteMenuUpdatePartAnims(cls, dt);
}

// Exact port of spriteMenuCursorPos (RETAIL MANAGER 0x40295958)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuCursorPos is hookable
// out = the cursor position beside the selected item of `layer`; cursor is the cursor's part record.
inline int32_t spriteMenuCursorPos(float* out, std::uint32_t layer, std::uint32_t cursor) {
    AOM_MOD_HOOK(spriteMenuCursorPos, out, layer, cursor);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    auto sel10 = [](std::uint32_t w) -> int32_t { return static_cast<int32_t>(w << 11) >> 22; };
    ::manager::SpriteMenuPartsDef* const cursorDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(cursor);
    const std::uint32_t group = cursorDef->selectId;
    float dx = 0.0f;
    float dy = 0.0f;
    if ((lay->selectFlags & ::manager::kSpriteSelectCountMask) == 0)
        return -1;
    auto idSelectable = [&]() -> bool {
        const int32_t n = static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const std::uint32_t r = W(lay->parts.addr + static_cast<std::uint32_t>(j) * 28u);
            ::manager::SpriteMenuPartsDef* const rDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r);
            if ((rDef->flags & (kMenuPartHidden | kMenuPartDisabled | kMenuPartSelectable)) == kMenuPartSelectable &&
                rDef->subSelectId == 0xffffffffu && static_cast<int32_t>(rDef->selectId) == sel10(lay->selectFlags))
                return true;
        }
        return false;
    };
    if (!idSelectable() && (lay->selectFlags & kSpriteSelectModeMask) == 0) {
        const int32_t start = sel10(lay->selectFlags);
        while (!idSelectable()) {
            const std::uint32_t w = lay->selectFlags;
            const int32_t next = sel10(w) + 1;
            const std::uint32_t nw = (w & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                                     ((static_cast<std::uint32_t>(next) & ::manager::kSpriteSelectIdMask)
                                      << ::manager::kSpriteSelectIdShift);
            lay->selectFlags = nw;
            const int32_t id = sel10(nw);
            const std::uint32_t r = W(lay->parts.addr + static_cast<std::uint32_t>(id) * 28u);
            ::manager::SpriteMenuPartsDef* const rDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r);
            if (id == start) {
                lay->selectFlags = nw | (::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift);
                return -1;
            }
            if (static_cast<int32_t>(rDef->selectId) == id && rDef->cursorGroup == group)
                break;
            if (id == (static_cast<int32_t>(nw << 23) >> 23)) {
                lay->selectFlags = nw & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift);
                break;
            }
        }
    }

    std::uint32_t found = 0;
    std::uint32_t entry = 0;
    {
        const int32_t n = static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const std::uint32_t e = lay->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e);
            const std::uint32_t r = pp->partsDef;
            ::manager::SpriteMenuPartsDef* const rDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(r);
            const std::uint32_t rf = rDef->flags;
            if ((rf & kMenuPartSelectable) == 0)
                continue;
            const std::uint32_t sub = rDef->subSelectId;
            bool hit;
            if (sub == 0xffffffffu) {
                hit = (lay->selectFlags & kSpriteSelectModeMask) == 0 &&
                      static_cast<int32_t>(rDef->selectId) == sel10(lay->selectFlags) && rDef->cursorGroup == group;
            } else if (rDef->cursorGroup != group) {
                hit = false;
            } else if ((lay->selectFlags & kSpriteSelectModeMask) == kSpriteSelectModeSub &&
                       static_cast<int32_t>(rDef->selectId) == sel10(lay->selectFlags) &&
                       static_cast<int32_t>(sub) == (static_cast<int32_t>(lay->selectFlags << 1) >> 22)) {
                hit = true;
            } else {
                hit = (rf & kMenuPartValue) != 0;
            }
            if (hit) {
                entry = e;
                found = r;
                break;
            }
        }
    }
    if (found == 0)
        return 0;

    ::manager::SpriteMenuPartsDef* const foundDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(found);
    const int32_t align = static_cast<int32_t>(foundDef->cursorSide);
    if (align == 2) {
        out[0] =
            ::vu0::ps2_fadd(foundDef->posX, ::vu0::ps2_fmul(::vu0::ps2_fmul(foundDef->scaleX, foundDef->uv[2]), 0.5f));
        out[1] = foundDef->posY;
    } else if (align == 0) {
        out[0] = foundDef->posX;
        out[1] =
            ::vu0::ps2_fsub(foundDef->posY, ::vu0::ps2_fmul(::vu0::ps2_fmul(foundDef->scaleY, foundDef->uv[3]), 0.5f));
    } else if (align == 3) {
        out[0] = foundDef->posX;
        out[1] =
            ::vu0::ps2_fadd(foundDef->posY, ::vu0::ps2_fmul(::vu0::ps2_fmul(foundDef->scaleY, foundDef->uv[3]), 0.5f));
    } else {
        out[0] =
            ::vu0::ps2_fsub(foundDef->posX, ::vu0::ps2_fmul(::vu0::ps2_fmul(foundDef->scaleX, foundDef->uv[2]), 0.5f));
        out[1] = foundDef->posY;
        foundDef->cursorSide = 1;  // the binary rewrites any other mode to 1 in the part record
    }
    const int32_t calign = static_cast<int32_t>(foundDef->cursorSide);
    if (calign == 2)
        dx = ::vu0::ps2_fmul(::vu0::ps2_fmul(cursorDef->uv[2], 0.5f), cursorDef->scaleX);
    else if (calign == 0)
        dy = ::vu0::ps2_fmul(::vu0::ps2_fmul(-cursorDef->uv[3], 0.5f), cursorDef->scaleY);
    else if (calign == 3)
        dy = ::vu0::ps2_fmul(::vu0::ps2_fmul(cursorDef->uv[3], 0.5f), cursorDef->scaleY);
    else
        dx = ::vu0::ps2_fmul(::vu0::ps2_fmul(-cursorDef->uv[2], 0.5f), cursorDef->scaleX);
    out[0] = ::vu0::ps2_fadd(out[0], dx);
    out[1] = ::vu0::ps2_fadd(out[1], dy);
    if ((foundDef->flags & kMenuPartValue) == 0)
        return 1;
    const float w = foundDef->uv[2];
    out[0] = ::vu0::ps2_fadd(
        out[0],
        ::vu0::ps2_fsub(
            ::vu0::ps2_fmul(
                ::vu0::ps2_fmul(w, static_cast<float>(static_cast<int32_t>(
                                       ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->sliderValue))),
                0.0625f),
            ::vu0::ps2_fmul(w, 0.5f)));
    return 1;
}

// Exact port of spriteMenuDrawLayer (RETAIL MANAGER 0x40296820)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuDrawLayer is hookable
// a0 (the menu object) is not read.
inline void spriteMenuDrawLayer(std::uint32_t layer, float fade) {
    AOM_MOD_HOOK(spriteMenuDrawLayer, layer, fade);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    const float alpha = ::vu0::ps2_fmul(lay->fade, fade);
    const std::uint32_t spr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16)));
    void* const sp = reinterpret_cast<void*>(static_cast<std::uintptr_t>(spr));
    ::manager::Sprite* const sprObj = static_cast<::manager::Sprite*>(sp);
    auto draw = [&](std::uint32_t rec) {
        ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
        const int32_t yoff =
            ::kernel::getDrawScreenHeight() < 448
                ? static_cast<int32_t>(pm::ps2ptr<const ::manager::SpriteMenuLayerDef>(lay->layerDef)->yOffset)
                : 0;
        const std::uint32_t lf = lay->state;
        float f = alpha;
        if (((lf >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
            (lay->selectFlags & ::manager::kSpriteSelectCountMask) != 0)
            f = ::vu0::ps2_fmul(alpha, 0.85f);  // 0x3F59999A
        spriteDrawSprite(sp, lay->posX, ::vu0::ps2_fadd(lay->posY, static_cast<float>(yoff)), f, lay->depth,
                         lay->scaleX, lay->scaleY, lay->angle,
                         (lf >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
                         recDef->cornerSelector);
    };
    for (int32_t i = 0; i < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                 ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = lay->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
        const std::uint32_t rec = pp->partsDef;
        ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
        const std::uint32_t rf = recDef->flags;
        if ((rf & kMenuPartHidden) != 0)
            continue;
        if ((rf & kMenuPartCursor) != 0) {
            SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(spr), static_cast<int32_t>(entry));
            float pos[2];
            if (spriteMenuCursorPos(pos, layer, rec) == 0)
                continue;
            sprObj->posX = pos[0];
            sprObj->posY = pos[1];
            draw(rec);
        } else if ((rf & kMenuPartLinked) != 0) {
            SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(spr), static_cast<int32_t>(entry));
            spriteMenuDrawLinkedItems(pm::ps2ptr<uint8_t>(spr), pm::ps2ptr<uint8_t>(layer), pm::ps2ptr<uint8_t>(rec),
                                      alpha);
        } else if ((rf & kMenuPartNumeric) != 0) {
            SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(spr), static_cast<int32_t>(entry));
            const std::uint32_t r2 = recDef->flags;
            if ((r2 & kMenuPartNumber) != 0)
                spriteMenuDrawNumber(pm::ps2ptr<uint8_t>(spr), pm::ps2ptr<uint8_t>(layer), pm::ps2ptr<uint8_t>(rec),
                                     static_cast<int32_t>(pp->menuFlags << 4) >> 24, alpha);
            else if ((r2 & kMenuPartTime) != 0)
                spriteMenuDrawTime(pm::ps2ptr<uint8_t>(spr), pm::ps2ptr<uint8_t>(layer), pm::ps2ptr<uint8_t>(rec),
                                   alpha, (static_cast<int32_t>(r2) >> 15) & 1);
        } else if ((rf & kMenuPartGauge) != 0) {
            SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(spr), static_cast<int32_t>(entry));
            const float pct = ::vu0::ps2_fmul(static_cast<float>(static_cast<int32_t>(recDef->value)), 0.01f);
            spriteSetTextureCoordinateUV(sp, recDef->uv[0], recDef->uv[1], ::vu0::ps2_fmul(recDef->uv[2], pct),
                                         recDef->uv[3]);
            spriteSetScale(sp, ::vu0::ps2_fmul(recDef->scaleX, pct), recDef->scaleY);
            draw(rec);
        } else {
            SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(spr), static_cast<int32_t>(entry));
            draw(rec);
        }
    }
    ::kernel::iosFree(sp);
}

// Exact port of spriteMenuInitPartAnims (RETAIL MANAGER 0x40296B50)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuInitPartAnims is hookable
inline void spriteMenuInitPartAnims(std::uint32_t layer, int32_t maxId) {
    AOM_MOD_HOOK(spriteMenuInitPartAnims, layer, maxId);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    if (maxId < 0)
        lay->selectFlags = lay->selectFlags & ~::manager::kSpriteSelectCountMask;
    else
        lay->selectFlags = (lay->selectFlags & ~::manager::kSpriteSelectCountMask) |
                           (static_cast<std::uint32_t>(maxId + 1) & ::manager::kSpriteSelectCountMask);
    lay->animList = 0;
    lay->selectFlags = lay->selectFlags & ~kSpriteSelectModeMask &
                       ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift) &
                       ~(::manager::kSpriteSelectSubIdMask << ::manager::kSpriteSelectSubIdShift);
    for (int32_t i = 0; i < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                 ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = lay->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry);
        const std::uint32_t node = pp->anim;
        ::manager::SpriteMenuPartAnim* const nd = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(node);
        if (node == 0) {
            pp->fade = 1.0f;
            continue;
        }
        const std::uint32_t keys = nd->keyTrackA;
        nd->value = keys != 0 ? pm::ps2ptr<const ::manager::SpriteMenuKey>(keys)->value : 0.0f;
        nd->time = 0.0f;
        nd->state = (nd->state & ~kPartAnimStepMask) | kPartAnimRestart;
    }
}

// Exact port of spriteMenuSetupLayers (RETAIL MANAGER 0x40296C88)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuSetupLayers is hookable
// block is CreateScriptSpriteMenuObj's create block (initScriptSpriteMenuObj RETAIL 0x40286C78).
inline void spriteMenuSetupLayers(std::uint32_t obj, const std::uint32_t* block) {
    AOM_MOD_HOOK(spriteMenuSetupLayers, obj, block);
    namespace pm = ::kernel::ps2mem;
    auto W = [](std::uint32_t a) -> std::uint32_t& { return *pm::ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    auto ref = [&](std::uint32_t at, std::uint32_t off) -> std::uint32_t {
        const std::uint32_t b = W(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t o = b ? W(at - b) : 0u;
        return (o != 0 && o != undef) ? W(o + off) : 0u;
    };
    auto bf = [&](int i) -> float {
        const std::uint32_t u = block[i];
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    };
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    const std::uint32_t layerRecs = ref(block[1], 16);
    const int32_t layerCount = static_cast<int32_t>(ref(block[1], 12));
    const std::uint32_t layers = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(W(obj)), static_cast<std::uint32_t>(layerCount) * 68u, 16)));
    cls->padEventCb = 0;
    cls->layers.addr = layers;
    cls->postFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::spriteMenuPost);
    cls->drawFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::spriteMenuDraw);
    cls->decidedLayer = 0xffffffffu;
    cls->layerCount = layerCount;
    cls->selectLayer = -1;
    cls->padEvent = 0;
    cls->decidedItem = 0xffffffffu;
    cls->param = 0;
    if (layerCount <= 0)
        return;
    int32_t totalParts = 0;
    std::uint32_t layerRec = layerRecs;
    for (int32_t i = 0; i < cls->layerCount; ++i, layerRec += 24) {
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
        const std::uint32_t parts = ref(layerRec, 16);
        const int32_t partCount = static_cast<int32_t>(ref(layerRec, 12));
        lay->layerDef = layerRec;
        lay->fadeTarget = 0.0f;
        lay->state = lay->state & ~::manager::kSpriteLayerStateMask;
        lay->fade = bf(7);
        const std::uint32_t entries =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
                static_cast<::kernel::Partition>(W(obj)), static_cast<std::uint32_t>(partCount) * 28u, 16)));
        lay->parts.addr = entries;
        std::uint32_t lf =
            (lay->state & ~(::manager::kSpriteLayerPartCountMask << ::manager::kSpriteLayerPartCountShift)) |
            ((static_cast<std::uint32_t>(partCount) & ::manager::kSpriteLayerPartCountMask)
             << ::manager::kSpriteLayerPartCountShift);
        lay->state = lf;
        lay->posX = bf(2);
        lay->posY = bf(3);
        lay->depth = 0x00ffffffu;
        lay->scaleX = bf(4);
        lay->scaleY = bf(5);
        lay->angle = bf(6);
        lay->padEventCallback = 0;
        lay->subMenuPadEventCallback = 0;
        lf = (lf & ~(::manager::kSpriteLayerPriorityMask << ::manager::kSpriteLayerPriorityShift)) |
             ((block[8] & ::manager::kSpriteLayerPriorityMask) << ::manager::kSpriteLayerPriorityShift);
        lf = lf & 0xfffbffffu & 0xfff7ffffu & ~::manager::kSpriteLayerSelectLayer;
        lay->state = lf;
        for (int32_t j = 0; j < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const std::uint32_t rec = parts + static_cast<std::uint32_t>(j) * 128u;
            ::manager::SpriteMenuPartsDef* const recDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec);
            const std::uint32_t e = lay->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            ::manager::SpriteMenuPartsParam* const pp = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(e);
            std::uint32_t v = pp->menuFlags;
            pp->partsDef = rec;
            v &= ~kMenuPartSubMenu;
            pp->texture = 0;
            v &= ~(kMenuPartNumFormatMask << kMenuPartNumFormatShift);
            pp->fade = 1.0f;
            v |= 1u << kMenuPartNumFormatShift;
            v &= 0xcfffffffu;
            v &= ~kMenuPartSoundSwitch;
            v |= kMenuPartSoundOn;
            pp->alpha = recDef->colorA;
            pp->menuFlags = v;
            for (int32_t k = 0; k < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask);
                 ++k) {
                const std::uint32_t other = parts + static_cast<std::uint32_t>(k) * 128u;
                ::manager::SpriteMenuPartsDef* const otherDef = pm::ps2ptr<::manager::SpriteMenuPartsDef>(other);
                if (otherDef->selectId != recDef->selectId || otherDef->subSelectId == 0xffffffffu)
                    continue;
                const int32_t n = static_cast<int32_t>(otherDef->subSelectId) + 1;
                const std::uint32_t cur = pp->menuFlags;
                if ((static_cast<int32_t>(cur << 22) >> 22) < n)
                    pp->menuFlags = (cur & ~kMenuPartSubMenu) | (static_cast<std::uint32_t>(n) & kMenuPartSubMenu);
            }
        }
        int32_t maxId = -1;
        for (int32_t j = 0; j < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                     ::manager::kSpriteLayerPartCountMask);
             ++j)
            maxId = spriteMenuCreatePartAnim(obj, layer, lay->parts.addr + static_cast<std::uint32_t>(j) * 28u,
                                             parts + static_cast<std::uint32_t>(j) * 128u, maxId);
        spriteMenuInitPartAnims(layer, maxId);
        SDL_Log("[menu-sel] layer=%d items(layer+0x38 bits 0..8)=%d", i,
                static_cast<int32_t>(lay->selectFlags & ::manager::kSpriteSelectCountMask));
        totalParts += partCount;
    }
    SDL_Log("[menuUISetup] obj=0x%08x layoutRoot=0x%08x layers=%d totalParts=%d", obj, block[1], layerCount,
            totalParts);
}

// Exact port of spriteMenuDraw (RETAIL MANAGER 0x40299638)
// Name invented: not in the binary
// UPGRADED: mods -- spriteMenuDraw is hookable
// The class +0x28 word: every layer not in state 0.
inline void spriteMenuDraw(std::uint32_t obj) {
    AOM_MOD_HOOK(spriteMenuDraw, obj);
    namespace pm = ::kernel::ps2mem;
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    for (int32_t i = 0; i < cls->layerCount; ++i) {
        const std::uint32_t layer = cls->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        ::manager::SpriteMenuLayer* const lay = pm::ps2ptr<::manager::SpriteMenuLayer>(layer);
        if ((lay->state & ::manager::kSpriteLayerStateMask) != ::manager::kSpriteLayerHidden)
            spriteMenuDrawLayer(layer, 1.0f);
    }
}

inline void flushScriptObjImmediate(uint8_t* obj);

// Exact port of scriptSpriteMenuObjImmediateDeleteRetail (RETAIL MANAGER 0x402996D8)
// Name invented: not in the binary
// UPGRADED: mods -- scriptSpriteMenuObjImmediateDeleteRetail is hookable
inline void scriptSpriteMenuObjImmediateDeleteRetail(int32_t obj) {
    AOM_MOD_HOOK(scriptSpriteMenuObjImmediateDeleteRetail, obj);
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj)));
}

}  // namespace manager
