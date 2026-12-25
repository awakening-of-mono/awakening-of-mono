#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdio>   // [fc68m] crossfade-match diag (AOM_DIAG_SCHAR)
#include <cstdlib>  // getenv
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"  // MotOriKind_ELSE / _ElseOriKind import resolve
#include "../character/character_class_struct.h"

namespace manager {

int32_t GetMotionResourceFrames(int32_t motionPtr);

extern int32_t DldSysUndefSymbol;

// Exact port of setupSingleAnimSlot (RETAIL MANAGER 0x40255688)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40250C00 -- character class offsets; motion def shift list +0xD4/+0xD8
// UPGRADED: mods -- setupSingleAnimSlot is hookable
int32_t setupSingleAnimSlot(::manager::MotionChangeState* buf, ::manager::CharacterClass* animCC_,
                            const ::manager::AnimationClass* snap, int32_t animPtr_) {
    AOM_MOD_HOOK(setupSingleAnimSlot, buf, animCC_, snap, animPtr_);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const cc = animCC_;
    const uint32_t anim = static_cast<uint32_t>(animPtr_);
    constexpr float kFrameInf = 100000.0f;  // 0x47C35000

    if (anim == 0)
        return 0;

    int32_t count;
    uint32_t entry;
    const uint32_t direct = ps2ptr<MotionKind>(anim)->shiftList;
    if (direct == 0) {
        const uint32_t list = static_cast<uint32_t>(cc->motionShiftListRef);
        const ::kernel::ps2mem::BackRef<void> w = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list);
        const uint32_t n = w.back() != 0 ? *ps2ptr<uint32_t>(list - w.back()) : 0u;
        count = (n != 0 && n != static_cast<uint32_t>(DldSysUndefSymbol))
                    ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(n)->count)
                    : 0;
        const ::kernel::ps2mem::BackRef<void> w2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list);
        const uint32_t n2 = w2.back() != 0 ? *ps2ptr<uint32_t>(list - w2.back()) : 0u;
        entry = (n2 != 0 && n2 != static_cast<uint32_t>(DldSysUndefSymbol))
                    ? ps2ptr<::kernel::SheetHeader>(n2)->dataAdrs
                    : 0u;
    } else {
        count = 1;
        entry = direct + ps2ptr<MotionKind>(anim)->shiftCount * 28u - 28u;
    }

    // `lui ; lw 0(reg)`: one deref of &MotOriKind_ELSE (0x40250d0c).
    const uint32_t elseKind = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotOriKind_ELSE"));
    if (count <= 0)
        return 0;
    for (int32_t i = 0; i < count; ++i, entry += 28u) {
        const ::kernel::ps2mem::BackRef<void> w0 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(entry);
        const uint32_t n0 = w0.back() != 0 ? *ps2ptr<uint32_t>(entry - w0.back()) : 0u;
        const uint32_t key = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                                 ? ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                       w0.index() * ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                                 : 0u;
        if (key != anim)
            continue;

        const uint32_t kindRef = entry + offsetof(MotionOrient, oriKind);
        bool hit = false;
        const ::kernel::ps2mem::BackRef<void> wk = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
        const uint32_t nk = wk.back() != 0 ? *ps2ptr<uint32_t>(kindRef - wk.back()) : 0u;
        const uint32_t kindNode = (nk != 0 && nk != static_cast<uint32_t>(DldSysUndefSymbol)) ? nk : 0u;
        const ::kernel::ps2mem::BackRef<void> wk2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
        const uint32_t nk2 = wk2.back() != 0 ? *ps2ptr<uint32_t>(kindRef - wk2.back()) : 0u;
        const uint32_t kind = (nk2 != 0 && nk2 != static_cast<uint32_t>(DldSysUndefSymbol))
                                  ? ps2ptr<::kernel::SheetHeader>(nk2)->dataAdrs +
                                        wk2.index() * ps2ptr<::kernel::SheetHeader>(nk2)->type->recordSize
                                  : 0u;
        // `lui ; addiu` (0x40250db8/c0): the import's own address, no load.
        if (ps2ptr<::kernel::SheetHeader>(kindNode)->type.addr == ::kernel::xff_import::resolveImport("_ElseOriKind")) {
            const uint32_t sub = kind + 4u;
            const ::kernel::ps2mem::BackRef<void> ws = *ps2ptr<::kernel::ps2mem::BackRef<void>>(sub);
            const uint32_t ns = ws.back() != 0 ? *ps2ptr<uint32_t>(sub - ws.back()) : 0u;
            buf->controlMode = (ns != 0 && ns != static_cast<uint32_t>(DldSysUndefSymbol))
                                   ? ps2ptr<::kernel::SheetHeader>(ns)->dataAdrs +
                                         ws.index() * ps2ptr<::kernel::SheetHeader>(ns)->type->recordSize
                                   : 0u;
            hit = true;
        } else if (kind == elseKind) {
            hit = true;
            buf->controlMode = cc->controlMode;
        }
        if (!hit)
            continue;

        const uint32_t res = snap->curAnimation.addr;
        if (res + static_cast<uint32_t>(offsetof(MotionKind, resource50)) == 0) {
            buf->shiftFound = 1;
            buf->shiftTime = 0.0f;
            buf->shiftFrame = 0.0f;
        } else {
            const int32_t frames = ::manager::GetMotionResourceFrames(
                static_cast<int32_t>(res + static_cast<uint32_t>(offsetof(MotionKind, resource50))));
            float shiftFrame = ps2ptr<MotionOrient>(entry)->shiftFrame;
            if (shiftFrame < kFrameInf) {
                bool neg = shiftFrame < 0.0f;
                if (!neg) {
                    shiftFrame = shiftFrame * snap->motionStretchRatio;
                    neg = shiftFrame < 0.0f;
                }
                if (neg) {
                    if (snap->motionEnd == 0)
                        return 1;
                    float inv = 0.0f;
                    const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) * cc->motionSpeedScale *
                                       snap->motionSpeed * cc->motionPlaySpeedRatio;
                    buf->shiftFound = 1;
                    if (rate != 0.0f)
                        inv = ::vu0::ps2_div(1.0f, rate);
                    buf->shiftFrame = static_cast<float>(frames);
                    buf->shiftTime = snap->animationFrame * inv;
                    const uint32_t r8 = entry + offsetof(MotionOrient, toMotion);
                    const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
                    const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
                    buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                                          ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                                w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                                          : 0u;
                    const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
                    const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
                    buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                                         ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                               w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                         : 0u;
                    buf->interpFrames = ps2ptr<MotionOrient>(entry)->interpFramesBits;
                    buf->shiftCallbackArg = entry + offsetof(MotionOrient, shiftCallbackParam);
                    buf->shiftCallback = ps2ptr<MotionOrient>(entry)->shiftCallback;
                    buf->shiftByFrame = 0;
                    return 2;
                }
                if (!(shiftFrame <= snap->play))
                    return 1;
                if (shiftFrame == 0.0f) {
                    float inv = 0.0f;
                    const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) * cc->motionSpeedScale *
                                       snap->motionSpeed * cc->motionPlaySpeedRatio;
                    if (rate != 0.0f)
                        inv = ::vu0::ps2_div(1.0f, rate);
                    float t = snap->animationFrame - snap->pastAnimationFrame;
                    if (t < 0.0f)
                        t = t + static_cast<float>(frames);
                    else
                        t = t + 0.0f;
                    float clamped = 0.0f;
                    if (!(t < 0.0f))
                        clamped = t;
                    buf->shiftFound = 1;
                    buf->shiftTime = clamped * inv;
                    buf->shiftFrame = snap->pastAnimationFrame;
                } else {
                    const float lim = snap->play;
                    float v = snap->pastAnimationFrame;
                    if (!(shiftFrame < lim - (lim - v)))
                        v = shiftFrame;
                    buf->shiftFrame = v;
                    buf->shiftFound = 1;
                    buf->shiftTime = 0.0f;
                }
            } else {
                shiftFrame = (shiftFrame - kFrameInf) * snap->motionStretchRatio;
                const float span = snap->play - cc->lastRequestedMotionPlay;
                const float left = span - shiftFrame;
                float pos = snap->animationFrame - left;
                if (pos < 0.0f)
                    pos = pos + static_cast<float>(frames);
                else
                    pos = pos + 0.0f;
                if (!(shiftFrame <= span))
                    return 2;
                const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) * cc->motionSpeedScale *
                                   snap->motionSpeed * cc->motionPlaySpeedRatio;
                const float speed = (rate == 0.0f) ? left * 0.0f : left * ::vu0::ps2_div(1.0f, rate);
                buf->shiftFrame = pos;
                buf->shiftFound = 1;
                buf->shiftTime = speed;
            }
        }

        const uint32_t r8 = entry + offsetof(MotionOrient, toMotion);
        const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
        const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
        buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                              ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                    w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                              : 0u;
        const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
        const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
        buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                             ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                   w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                             : 0u;
        buf->interpFrames = ps2ptr<MotionOrient>(entry)->interpFramesBits;
        buf->shiftCallbackArg = entry + offsetof(MotionOrient, shiftCallbackParam);
        buf->shiftCallback = ps2ptr<MotionOrient>(entry)->shiftCallback;
        buf->shiftByFrame = 1;
        return 2;
    }
    return 0;
}

// Exact port of setupCrossfadeAnimSlot (RETAIL MANAGER 0x402546F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024FC68 -- character class offsets; motion def shift list +0xD4/+0xD8
// UPGRADED: mods -- setupCrossfadeAnimSlot is hookable
int32_t setupCrossfadeAnimSlot(::manager::MotionChangeState* buf, ::manager::CharacterClass* animCC_,
                               const ::manager::AnimationClass* snap, int32_t animPtr_, uint32_t matchKey) {
    AOM_MOD_HOOK(setupCrossfadeAnimSlot, buf, animCC_, snap, animPtr_, matchKey);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const cc = animCC_;
    const uint32_t anim = static_cast<uint32_t>(animPtr_);
    constexpr float kFrameInf = 100000.0f;  // 0x47C35000

    bool found = false;    // sp+0x8
    bool primary = false;  // sp+0xC

    const uint32_t list1 = static_cast<uint32_t>(cc->crossfadeMotionListRef);
    const ::kernel::ps2mem::BackRef<void> lw1 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list1);
    const uint32_t ln1 = lw1.back() != 0 ? *ps2ptr<uint32_t>(list1 - lw1.back()) : 0u;
    const int32_t count1 = (ln1 != 0 && ln1 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(ln1)->count)
                               : 0;
    const ::kernel::ps2mem::BackRef<void> lw1b = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list1);
    const uint32_t ln1b = lw1b.back() != 0 ? *ps2ptr<uint32_t>(list1 - lw1b.back()) : 0u;
    uint32_t entry = (ln1b != 0 && ln1b != static_cast<uint32_t>(DldSysUndefSymbol))
                         ? ps2ptr<::kernel::SheetHeader>(ln1b)->dataAdrs
                         : 0u;

    for (int32_t i = 0; i < count1; ++i, entry += 28u) {
        const uint32_t kindRef = entry + offsetof(MotionOrient, oriKind);
        const uint32_t wk = *ps2ptr<uint32_t>(kindRef);
        const uint32_t nk = (wk & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                ? *ps2ptr<uint32_t>(kindRef - (wk & ::kernel::ps2mem::kBackRefOffsetMask))
                                : 0u;
        const uint32_t kind =
            (nk != 0 && nk != static_cast<uint32_t>(DldSysUndefSymbol))
                ? ps2ptr<::kernel::SheetHeader>(nk)->dataAdrs +
                      ((wk >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          ps2ptr<::kernel::SheetHeader>(nk)->type->recordSize
                : 0u;
        {
            static int s_m = 0;
            if (s_m < 40 && AOM_DBG_ON(DiagSchar)) {
                ++s_m;
                AOM_DBG_ERR("[fc68m] entry[%d] iVar12=0x%08x ref(+4)=0x%08x idx=%u rv=0x%08x key(p5)=0x%08x %s "
                            "+0x10=0x%08x +0x14=0x%08x\n",
                            i, static_cast<unsigned>(entry), static_cast<unsigned>(wk),
                            static_cast<unsigned>((wk >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask),
                            static_cast<unsigned>(kind), static_cast<unsigned>(matchKey),
                            (kind == matchKey) ? "<<MATCH" : "",
                            static_cast<unsigned>(ps2ptr<MotionOrient>(entry)->interpFramesBits),
                            static_cast<unsigned>(ps2ptr<MotionOrient>(entry)->shiftCallback));
            }
        }
        if (kind != matchKey)
            continue;

        const uint32_t res = snap->curAnimation.addr;
        found = true;
        if (AOM_DBG_ON(DiagWalk)) {
            static int s_fm = 0;
            if (s_fm < 6) {
                ++s_fm;
                const uint32_t w8 = ps2ptr<MotionOrient>(entry)->toMotion;
                const uint32_t n8 = (w8 & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                        ? *ps2ptr<uint32_t>(entry + offsetof(MotionOrient, toMotion) -
                                                            (w8 & ::kernel::ps2mem::kBackRefOffsetMask))
                                        : 0u;
                AOM_DBG_ERR(
                    "[fc68match] key=0x%08x matched; entry+8 raw=0x%08x node=0x%08x idx=%u cur(cc+0x1c0)=0x%08x\n",
                    static_cast<unsigned>(matchKey), static_cast<unsigned>(w8), static_cast<unsigned>(n8),
                    static_cast<unsigned>((w8 >> ::kernel::ps2mem::kBackRefIndexShift) &
                                          ::kernel::ps2mem::kBackRefIndexMask),
                    static_cast<unsigned>(res));
            }
        }
        int32_t mode = 0;
        bool tail = false;
        if (res + static_cast<uint32_t>(offsetof(MotionKind, resource50)) == 0) {
            buf->shiftTime = 0.0f;
            buf->shiftFound = found;
            buf->shiftFrame = 0.0f;
            tail = true;
        } else {
            const int32_t frames = ::manager::GetMotionResourceFrames(
                static_cast<int32_t>(res + static_cast<uint32_t>(offsetof(MotionKind, resource50))));
            float shiftFrame = ps2ptr<MotionOrient>(entry)->shiftFrame;
            if (shiftFrame < kFrameInf) {
                bool neg = shiftFrame < 0.0f;
                if (!neg) {
                    shiftFrame = shiftFrame * snap->motionStretchRatio;
                    neg = shiftFrame < 0.0f;
                }
                if (neg) {
                    if (snap->motionEnd != 0) {
                        float inv = 0.0f;
                        const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) *
                                           cc->motionSpeedScale * snap->motionSpeed * cc->motionPlaySpeedRatio;
                        buf->shiftFound = 1;
                        if (rate != 0.0f)
                            inv = ::vu0::ps2_div(1.0f, rate);
                        buf->shiftFrame = static_cast<float>(frames);
                        buf->shiftTime = snap->animationFrame * inv;
                        const uint32_t r8 = entry + offsetof(MotionOrient, toMotion);
                        const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
                        const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
                        buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                                              ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                                    w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                                              : 0u;
                        const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
                        const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
                        buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                                             ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                                   w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                             : 0u;
                        buf->interpFrames = ps2ptr<MotionOrient>(entry)->interpFramesBits;
                        buf->shiftCallbackArg = entry + offsetof(MotionOrient, shiftCallbackParam);
                        buf->shiftCallback = ps2ptr<MotionOrient>(entry)->shiftCallback;
                        buf->shiftByFrame = 0;
                        mode = 1;
                    }
                } else if (shiftFrame <= snap->play) {
                    if (shiftFrame == 0.0f) {
                        float inv = 0.0f;
                        const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) *
                                           cc->motionSpeedScale * snap->motionSpeed * cc->motionPlaySpeedRatio;
                        if (rate != 0.0f)
                            inv = ::vu0::ps2_div(1.0f, rate);
                        float t = snap->animationFrame - snap->pastAnimationFrame;
                        if (t < 0.0f)
                            t = t + static_cast<float>(frames);
                        else
                            t = t + 0.0f;
                        float clamped = 0.0f;
                        if (!(t < 0.0f))
                            clamped = t;
                        buf->shiftFound = 1;
                        buf->shiftTime = clamped * inv;
                        buf->shiftFrame = snap->pastAnimationFrame;
                    } else {
                        const float lim = snap->play;
                        float v = snap->pastAnimationFrame;
                        if (!(shiftFrame < lim - (lim - v)))
                            v = shiftFrame;
                        buf->shiftFrame = v;
                        buf->shiftFound = 1;
                        buf->shiftTime = 0.0f;
                    }
                    tail = true;
                }
            } else {
                shiftFrame = (shiftFrame - kFrameInf) * snap->motionStretchRatio;
                const float span = snap->play - cc->lastRequestedMotionPlay;
                const float left = span - shiftFrame;
                float pos = snap->animationFrame - left;
                if (pos < 0.0f)
                    pos = pos + static_cast<float>(frames);
                else
                    pos = pos + 0.0f;
                mode = 2;
                if (shiftFrame <= span) {
                    const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) * cc->motionSpeedScale *
                                       snap->motionSpeed * cc->motionPlaySpeedRatio;
                    const float speed = (rate == 0.0f) ? left * 0.0f : left * ::vu0::ps2_div(1.0f, rate);
                    buf->shiftFrame = pos;
                    buf->shiftFound = 1;
                    buf->shiftTime = speed;
                    tail = true;
                }
            }
        }
        if (tail) {
            const uint32_t r8 = entry + offsetof(MotionOrient, toMotion);
            const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
            const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
            buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                                  ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                        w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                                  : 0u;
            const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
            const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
            buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                                 ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                       w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                 : 0u;
            buf->interpFrames = ps2ptr<MotionOrient>(entry)->interpFramesBits;
            buf->shiftCallbackArg = entry + offsetof(MotionOrient, shiftCallbackParam);
            buf->shiftCallback = ps2ptr<MotionOrient>(entry)->shiftCallback;
            buf->shiftByFrame = 1;
            mode = 1;
        }
        primary = true;
        if (mode == 0)
            return -1;
        break;
    }

    int32_t count2;
    uint32_t slot;
    const uint32_t direct = ps2ptr<MotionKind>(anim)->shiftList;
    if (direct != 0) {
        count2 = static_cast<int32_t>(ps2ptr<MotionKind>(anim)->shiftCount);
        slot = direct;
    } else {
        const uint32_t list2 = static_cast<uint32_t>(cc->motionShiftListRef);
        const ::kernel::ps2mem::BackRef<void> lw2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list2);
        const uint32_t ln2 = lw2.back() != 0 ? *ps2ptr<uint32_t>(list2 - lw2.back()) : 0u;
        count2 = (ln2 != 0 && ln2 != static_cast<uint32_t>(DldSysUndefSymbol))
                     ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(ln2)->count)
                     : 0;
        const ::kernel::ps2mem::BackRef<void> lw2b = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list2);
        const uint32_t ln2b = lw2b.back() != 0 ? *ps2ptr<uint32_t>(list2 - lw2b.back()) : 0u;
        slot = (ln2b != 0 && ln2b != static_cast<uint32_t>(DldSysUndefSymbol))
                   ? ps2ptr<::kernel::SheetHeader>(ln2b)->dataAdrs
                   : 0u;
    }

    for (int32_t i = 0; i < count2; ++i, slot += 28u) {
        const ::kernel::ps2mem::BackRef<void> w0 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(slot);
        const uint32_t n0 = w0.back() != 0 ? *ps2ptr<uint32_t>(slot - w0.back()) : 0u;
        const uint32_t key = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                                 ? ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                       w0.index() * ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                                 : 0u;
        if (key != anim)
            continue;
        const uint32_t kindRef = slot + offsetof(MotionOrient, oriKind);
        const ::kernel::ps2mem::BackRef<void> wk = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
        const uint32_t nk = wk.back() != 0 ? *ps2ptr<uint32_t>(kindRef - wk.back()) : 0u;
        const uint32_t kind = (nk != 0 && nk != static_cast<uint32_t>(DldSysUndefSymbol))
                                  ? ps2ptr<::kernel::SheetHeader>(nk)->dataAdrs +
                                        wk.index() * ps2ptr<::kernel::SheetHeader>(nk)->type->recordSize
                                  : 0u;
        if (!(kind < ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotOriKind_ELSE"))) ||
            kind != matchKey)  // 0x40250368
            continue;

        const uint32_t res = snap->curAnimation.addr;
        int32_t mode = 0;
        bool tail = false;
        if (res + static_cast<uint32_t>(offsetof(MotionKind, resource50)) == 0) {
            buf->shiftFound = 1;
            buf->shiftTime = 0.0f;
            buf->shiftFrame = 0.0f;
            tail = true;
        } else {
            const int32_t frames = ::manager::GetMotionResourceFrames(
                static_cast<int32_t>(res + static_cast<uint32_t>(offsetof(MotionKind, resource50))));
            float shiftFrame = ps2ptr<MotionOrient>(slot)->shiftFrame;
            if (shiftFrame < kFrameInf) {
                bool neg = shiftFrame < 0.0f;
                if (!neg) {
                    shiftFrame = shiftFrame * snap->motionStretchRatio;
                    neg = shiftFrame < 0.0f;
                }
                if (neg) {
                    if (snap->motionEnd != 0) {
                        float inv = 0.0f;
                        const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) *
                                           cc->motionSpeedScale * snap->motionSpeed * cc->motionPlaySpeedRatio;
                        buf->shiftFound = 1;
                        if (rate != 0.0f)
                            inv = ::vu0::ps2_div(1.0f, rate);
                        buf->shiftFrame = static_cast<float>(frames);
                        buf->shiftTime = snap->animationFrame * inv;
                        const uint32_t r8 = slot + offsetof(MotionOrient, toMotion);
                        const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
                        const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
                        buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                                              ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                                    w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                                              : 0u;
                        const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
                        const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
                        buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                                             ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                                   w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                             : 0u;
                        buf->interpFrames = ps2ptr<MotionOrient>(slot)->interpFramesBits;
                        buf->shiftCallbackArg = slot + offsetof(MotionOrient, shiftCallbackParam);
                        buf->shiftCallback = ps2ptr<MotionOrient>(slot)->shiftCallback;
                        buf->shiftByFrame = 0;
                        mode = 1;
                    }
                } else if (shiftFrame <= snap->play) {
                    if (shiftFrame == 0.0f) {
                        float inv = 0.0f;
                        const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) *
                                           cc->motionSpeedScale * snap->motionSpeed * cc->motionPlaySpeedRatio;
                        if (rate != 0.0f)
                            inv = ::vu0::ps2_div(1.0f, rate);
                        float t = snap->animationFrame - snap->pastAnimationFrame;
                        if (t < 0.0f)
                            t = t + static_cast<float>(frames);
                        else
                            t = t + 0.0f;
                        float clamped = 0.0f;
                        if (!(t < 0.0f))
                            clamped = t;
                        buf->shiftFound = 1;
                        buf->shiftTime = clamped * inv;
                        buf->shiftFrame = snap->pastAnimationFrame;
                    } else {
                        const float lim = snap->play;
                        float v = snap->pastAnimationFrame;
                        if (!(shiftFrame < lim - (lim - v)))
                            v = shiftFrame;
                        buf->shiftFrame = v;
                        buf->shiftFound = 1;
                        buf->shiftTime = 0.0f;
                    }
                    tail = true;
                }
            } else {
                shiftFrame = (shiftFrame - kFrameInf) * snap->motionStretchRatio;
                const float span = snap->play - cc->lastRequestedMotionPlay;
                const float left = span - shiftFrame;
                float pos = snap->animationFrame - left;
                if (pos < 0.0f)
                    pos = pos + static_cast<float>(frames);
                else
                    pos = pos + 0.0f;
                mode = 2;
                if (shiftFrame <= span) {
                    const float rate = static_cast<float>(ps2ptr<MotionKind>(res)->frameRate) * cc->motionSpeedScale *
                                       snap->motionSpeed * cc->motionPlaySpeedRatio;
                    const float speed = (rate == 0.0f) ? left * 0.0f : left * ::vu0::ps2_div(1.0f, rate);
                    buf->shiftFrame = pos;
                    buf->shiftFound = 1;
                    buf->shiftTime = speed;
                    tail = true;
                }
            }
        }
        if (tail) {
            const uint32_t r8 = slot + offsetof(MotionOrient, toMotion);
            const ::kernel::ps2mem::BackRef<void> w8 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(r8);
            const uint32_t n8 = w8.back() != 0 ? *ps2ptr<uint32_t>(r8 - w8.back()) : 0u;
            buf->nextMotion = (n8 != 0 && n8 != static_cast<uint32_t>(DldSysUndefSymbol))
                                  ? ps2ptr<::kernel::SheetHeader>(n8)->dataAdrs +
                                        w8.index() * ps2ptr<::kernel::SheetHeader>(n8)->type->recordSize
                                  : 0u;
            const ::kernel::ps2mem::BackRef<void> w4 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(kindRef);
            const uint32_t n4 = w4.back() != 0 ? *ps2ptr<uint32_t>(kindRef - w4.back()) : 0u;
            buf->shiftKind = (n4 != 0 && n4 != static_cast<uint32_t>(DldSysUndefSymbol))
                                 ? ps2ptr<::kernel::SheetHeader>(n4)->dataAdrs +
                                       w4.index() * ps2ptr<::kernel::SheetHeader>(n4)->type->recordSize
                                 : 0u;
            buf->interpFrames = ps2ptr<MotionOrient>(slot)->interpFramesBits;
            buf->shiftCallbackArg = slot + offsetof(MotionOrient, shiftCallbackParam);
            buf->shiftCallback = ps2ptr<MotionOrient>(slot)->shiftCallback;
            buf->shiftByFrame = 1;
            mode = 1;
        }
        // 0x40250388 picks one of two byte-identical copies of the block above on sp+0xC; they differ only here.
        if (primary) {
            if (mode == 1)
                return -1;
            buf->shiftFound = 0;
        } else {
            if (mode == 1 || mode == 2)
                return -1;
            found = true;
        }
    }

    return primary ? -1 : found;
}

}  // namespace manager
