#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/platform/coop_hint_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "sprite_caption_table_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

extern "C" inline void aomcc_scriptObj_execDeleteCallback(uint32_t ps2CodeWord, int32_t obj, int32_t data);

namespace gamecore {

inline void aom_captionLineDrawn(std::uint32_t node, std::uint32_t layer, float alpha);  // ui/pause_save_ui_backend.h

// Global referenced in the code
extern int32_t DldSysUndefSymbol;
extern "C" int32_t sheetFsLanguageCode;

int gcCreateScriptObj(void* entry, void* parent, int stackSize, int workSize, int unused, int priority, void* ctx);

// DisplayCaptionTable: defined in gamecore/demo/camera_orient_task.h.

// Exact port of DisplayCaptionTableBlockWithDlLayer (RETAIL GAMECORE 0x40112128) -- 71
// UPGRADED: mods -- DisplayCaptionTableBlockWithDlLayer is hookable
inline int32_t DisplayCaptionTableBlockWithDlLayer(uint32_t captionTable, uint32_t parentScriptObj, uint32_t priority,
                                                   uint32_t dlLayer, uint32_t statusCell) {
    AOM_MOD_HOOK(DisplayCaptionTableBlockWithDlLayer, captionTable, parentScriptObj, priority, dlLayer, statusCell);
    uint32_t* node = static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 28, 0x10));

    node[0] = captionTable;
    node[1] = parentScriptObj;
    node[2] = statusCell;  // 0x401121c8 is the beq's delay slot, so this store is unconditional
    if (statusCell != 0) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(statusCell)) = 0;
    }
    node[3] = priority;
    node[4] = dlLayer;
    node[5] = 0;

    const uint32_t nodeAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));

    uint32_t* listHead = &captionListHead();
    node[6] = *listHead;
    *listHead = nodeAddr;

    // 0x401121f4 is the jal's delay slot: the counter store lands before gcCreateScriptObj runs.
    uint32_t* captionCount = &::captionCount();
    *captionCount = *captionCount + 1;

    const int32_t scriptObj = gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaptiontable)),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(nodeAddr)), static_cast<int>(::kernel::rootPtn), 0x1000, 0,
        10, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStDispcaptiontableDirect)));

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(scriptObj))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCaptionNode), nodeAddr);

    return scriptObj;
}

// Exact port of DisplayCaptionTableBlock (RETAIL GAMECORE 0x40111FD8) -- all 74 instructions.
// UPGRADED: mods -- DisplayCaptionTableBlock is hookable
inline int32_t DisplayCaptionTableBlock(uint32_t captionTable, uint32_t parentScriptObj, uint32_t priority,
                                        uint32_t statusCell) {
    AOM_MOD_HOOK(DisplayCaptionTableBlock, captionTable, parentScriptObj, priority, statusCell);
    uint32_t* node = static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 28, 16));

    node[0] = captionTable;
    node[1] = parentScriptObj;
    node[2] = statusCell;  // 0x4011207c is the beq's delay slot, so this store is unconditional
    if (statusCell != 0) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(statusCell)) = 0;
    }
    node[3] = priority;
    node[4] = 25;
    node[5] = 0;

    const uint32_t nodeAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));

    uint32_t* listHead = &captionListHead();
    node[6] = *listHead;
    *listHead = nodeAddr;

    uint32_t* captionCount = &::captionCount();
    *captionCount = *captionCount + 1;

    int32_t scriptObj;
    if (parentScriptObj == 0) {
        scriptObj = gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaptiontable)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(nodeAddr)), static_cast<int>(::kernel::rootPtn), 0x1000,
            0, 10,
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStDispcaptiontableDirect)));
    } else {
        scriptObj = _gcCreateChildScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaptiontable), node,
            ::kernel::rootPtn, 0x1000u, 0, 10, cell::gamecore::strStDispcaptiontableDirect,
            reinterpret_cast<void*>(static_cast<uintptr_t>(parentScriptObj)));
    }

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(scriptObj))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCaptionNode), nodeAddr);

    return scriptObj;
}

// Exact port of deleteCaptionLine (RETAIL GAMECORE 0x401122B8), unnamed FUN_401122b8
// Name invented: not in the binary
// UPGRADED: mods -- deleteCaptionLine is hookable
inline void deleteCaptionLine(uint32_t obj, uint32_t line) {
    AOM_MOD_HOOK(deleteCaptionLine, obj, line);
    uint32_t* const w = ::kernel::ps2mem::ps2ptr<uint32_t>(line);
    if (w[11] != 0)
        aomcc_scriptObj_execDeleteCallback(w[11], static_cast<int32_t>(obj), static_cast<int32_t>(line));
    --*::kernel::ps2mem::ps2ptr<int32_t>(w[12]);
    ::kernel::iosFree(w);
}

// Exact port of st_dispcaption (RETAIL GAMECORE 0x40111588), unnamed FUN_40111588
// Name invented: not in the binary
// UPGRADED: coop -- a line of a player's hint is left out of the other player's half
// UPGRADED: coop_split_render -- full split draws a player's line into that player's half only
// UPGRADED: options_ui -- each line drawn notes its table, layer and fade, for the legend under a first-clear caption
// UPGRADED: mods -- st_dispcaption is hookable
inline void st_dispcaption(uint32_t line) {
    AOM_MOD_HOOK(st_dispcaption, line);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t L[52];  // sp+0: the task runs on a copy of its work
    std::memcpy(L, ps2ptr<uint8_t>(line), sizeof L);
    auto u = [&L](int off) {
        uint32_t v;
        std::memcpy(&v, L + off, 4);
        return v;
    };
    auto f = [&L](int off) {
        float v;
        std::memcpy(&v, L + off, 4);
        return v;
    };
    auto setU = [&L](int off, uint32_t v) { std::memcpy(L + off, &v, 4); };
    auto setF = [&L](int off, float v) { std::memcpy(L + off, &v, 4); };
    auto sx = [](int32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(v)); };

    const volatile int32_t& running = captionSubThreadRunning();
    if (running == 0)
        return;
    bool more = true;  // s4
    do {
        const float delta = gcGlobal()->gameDelta;  // gcGlobalVar
        if (*ps2ptr<uint32_t>(u(0x04)) != 0) {
            const float a = f(0x24) - ::vu0::ps2_div(delta, f(0x20));
            setF(0x24, a);
            if (a <= 0.0f)
                setF(0x24, 0.0f);
            setU(0x08, 1);
        } else {
            setF(0x28, f(0x28) + delta);
            switch (u(0x08)) {
            case 1: {
                const float a = f(0x24) + ::vu0::ps2_div(delta, f(0x1C));
                setF(0x24, a);
                if (1.0f <= a) {
                    setF(0x24, 1.0f);
                    setU(0x08, 2);
                }
                break;
            }
            case 2:
                if (f(0x18) - f(0x20) < f(0x28) || ::captionQuitFlag() != 0)
                    setU(0x08, 3);
                break;
            case 3: {
                const float a = f(0x24) - ::vu0::ps2_div(delta, f(0x20));
                setF(0x24, a);
                if (a <= 0.0f) {
                    setF(0x24, 0.0f);
                    setU(0x08, 4);
                }
                break;
            }
            case 4:
                more = false;  // 0x40111750, then this frame still draws
                break;
            default:
                break;
            }

            // w[1] is the table node's +0x14; node[1] the table's parent, an event demo's caption task.
            const int owner = ::kernel::platform::coop::ownerOfCaptionTask(*ps2ptr<uint32_t>(u(0x04) - 0x14u + 4u));
            ::kernel::platform::coop::noteStrip(u(0x00), u(0x0C), owner);
            if (::kernel::platform::coop::hiddenInView(owner)) {
                ::gamecore::scrRun();
                continue;
            }
            const ::kernel::platform::coop::DrawRoute route(owner);
            const uint64_t z = 0x00FFFFFF00000000ull;
            ::kernel::iosDlPushLayer(static_cast<int32_t>(u(0x14)));
            const int32_t w = ::kernel::getDrawScreenWidth();
            const int32_t h = ::kernel::getDrawScreenHeight();
            const int32_t halfH = h >> 1;                             // s0
            const int32_t x0 = (w >> 1) << 4;                         // s1
            const int32_t row = static_cast<int32_t>(u(0x0C)) << 10;  // sp+0x44
            const int32_t yoff = static_cast<int32_t>(u(0x10));
            const int32_t alpha = static_cast<int32_t>(f(0x24) * 128.0f);  // cvt.w.s
            ::kernel::iosSetRootDC();
            ::manager::texTransRequest(static_cast<int32_t>(u(0x00)), 0, 0);
            ::kernel::gsRegBegin();
            ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
            ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000008000000080ll);
            ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
            ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                           (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 0);
            ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
            ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x156);
            ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                            static_cast<int64_t>(((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00808080ull) |
                                                 (sx(alpha) << ::kernel::gsp1::RGBAQ_A_SHIFT)));
            ::kernel::gsReg(::kernel::gsp1::R_UV,
                            static_cast<int64_t>(sx(8) | (sx(row + 8) << ::kernel::gsp1::UV_V_SHIFT)));
            ::kernel::gsReg(
                ::kernel::gsp1::R_XYZF2,
                static_cast<int64_t>(sx(0x8000 - x0) |
                                     (sx((halfH - yoff - 64) * 16 + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT) | z));
            ::kernel::gsReg(::kernel::gsp1::R_UV,
                            static_cast<int64_t>(sx(8192 + 8) | (sx(row + 1024 + 8) << ::kernel::gsp1::UV_V_SHIFT)));
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                            static_cast<int64_t>(sx(0xA000 - x0) |
                                                 (sx(0x8000 + (halfH - yoff) * 16) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 z));
            ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x50000);
            ::kernel::gsRegEnd();
            ::kernel::iosDlPopLayer();
            aom_captionLineDrawn(u(0x04) - 0x14u, u(0x14), f(0x24));
        }
        ::gamecore::scrRun();
    } while (running != 0 && more);
}

// Exact port of deleteCaptionNode (RETAIL GAMECORE 0x40112300), unnamed FUN_40112300
// Name invented: not in the binary
// UPGRADED: mods -- deleteCaptionNode is hookable
inline void deleteCaptionNode(uint32_t obj, uint32_t node) {
    AOM_MOD_HOOK(deleteCaptionNode, obj, node);
    using ::kernel::ps2mem::ps2ptr;
    if (node == 0)
        return;
    uint32_t* const head = &captionListHead();
    int32_t* const count = reinterpret_cast<int32_t*>(&::captionCount());
    uint32_t p = *head;
    if (p == node) {
        *head = ps2ptr<uint32_t>(p)[6];
        ::kernel::iosFree(ps2ptr<void>(p));
        --*count;
        return;
    }
    while (p != 0) {
        const uint32_t next = ps2ptr<uint32_t>(p)[6];
        if (next == node) {
            ps2ptr<uint32_t>(p)[6] = ps2ptr<uint32_t>(next)[6];
            ::kernel::iosFree(ps2ptr<void>(next));
            --*count;
            return;
        }
        p = next;
    }
}

// Exact port of st_dispcaptiontable (RETAIL GAMECORE 0x401119B8), unnamed FUN_401119b8
// Name invented: not in the binary
// UPGRADED: mods -- st_dispcaptiontable is hookable
inline void st_dispcaptiontable(uint32_t node) {
    AOM_MOD_HOOK(st_dispcaptiontable, node);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto deref = [undef](uint32_t ref) {  // the packed reference's container, 0 when unresolved
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t c = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        return c == undef ? 0u : c;
    };
    uint32_t* const n = ps2ptr<uint32_t>(node);

    uint32_t entry = 0;  // s2
    if (const uint32_t c = deref(n[0]))
        entry =
            ps2ptr<::kernel::SheetHeader>(c)->dataAdrs +
            ((*ps2ptr<uint32_t>(n[0]) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ps2ptr<::kernel::SheetHeader>(c)->type->recordSize;
    int32_t remaining = 0;  // s7
    if (const uint32_t c = deref(n[0]))
        remaining = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count);

    // sp+0, the live-line count: each line holds its address as a PS2 word (+0x30), so the
    // cell is in the low-4GB arena.
    int32_t& live = *reinterpret_cast<int32_t*>(::kernel::ps2mem::createPartition(0x10, 0x10));
    live = 0;
    const uint32_t parent = n[1];
    const uint32_t statusCell = n[2];
    const volatile int32_t& running = captionSubThreadRunning();
    float elapsed = 0.0f;  // f23
    if (running != 0) {
        do {
            bool suppressed = true;
            if (reinterpret_cast<uint32_t&>(captionPauseFlag()) == 0) {  // pause flag
                uint32_t top = 0;
                int32_t best = -1;
                for (uint32_t p = captionListHead(); p != 0; p = ps2ptr<uint32_t>(p)[6]) {
                    const int32_t priority = ps2ptr<int32_t>(p)[3];
                    if (!(priority < best)) {
                        best = priority;
                        top = p;
                    }
                }
                suppressed = top != node;
            }
            n[5] = suppressed;
            if (!suppressed)
                elapsed += gcGlobal()->gameDelta;  // gcGlobalVar

            if (remaining > 0 && ps2ptr<SSpriteCaptionTable>(entry)->startTime < elapsed) {
                const uint32_t capC = deref(entry);
                const uint32_t langTable = capC != 0 ? ps2ptr<::kernel::SheetHeader>(capC)->dataAdrs : 0u;
                if (langTable != 0) {
                    const uint32_t langC = deref(langTable + static_cast<uint32_t>(sheetFsLanguageCode) * 4u - 4u);
                    const uint32_t caption = langC != 0 ? ps2ptr<::kernel::SheetHeader>(langC)->dataAdrs : 0u;
                    const uint32_t texture = ps2ptr<::manager::TexListDef>(caption)->texture;  // no null test
                    const float start = ps2ptr<SSpriteCaptionTable>(entry)->startTime;
                    float fadeIn = ps2ptr<SSpriteCaptionTable>(entry)->fadeIn;
                    if (!(0.0f <= fadeIn))
                        fadeIn = 0.25f;
                    const float span = ps2ptr<SSpriteCaptionTable>(entry)->endTime - start;
                    float fadeOut = ps2ptr<SSpriteCaptionTable>(entry)->fadeOut;
                    if (!(0.0f <= fadeOut))
                        fadeOut = 0.25f;
                    uint32_t* const w = static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 52, 16));
                    const uint32_t lineAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w));
                    w[2] = 1;
                    w[5] = n[4];
                    w[0] = texture;
                    w[3] = ps2ptr<SSpriteCaptionTable>(entry)->priority;
                    w[4] = ps2ptr<SSpriteCaptionTable>(entry)->yOffset;
                    std::memcpy(&w[6], &span, 4);
                    std::memcpy(&w[7], &fadeIn, 4);
                    std::memcpy(&w[8], &fadeOut, 4);
                    w[11] = 0;
                    w[1] = node + 0x14;
                    w[12] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&live));
                    w[10] = 0;
                    w[9] = 0;
                    ++live;
                    const uint32_t entryHandle =
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaption);
                    int32_t obj;
                    if (parent == 0) {
                        obj = gcCreateScriptObj(reinterpret_cast<void*>(static_cast<uintptr_t>(entryHandle)), w,
                                                static_cast<int>(::kernel::rootPtn), 0x1000, 0, 10,
                                                ::kernel::ps2mem::ps2ptr<void>(
                                                    static_cast<std::uint32_t>(cell::gamecore::strStDispcaption)));
                    } else {
                        obj = _gcCreateChildScriptObj(entryHandle, w, ::kernel::rootPtn, 0x1000u, 0, 10,
                                                      cell::gamecore::strStDispcaption,
                                                      reinterpret_cast<void*>(static_cast<uintptr_t>(parent)));
                    }
                    ::manager::SetScriptObjDeleteCallBackFunc(
                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCaptionLine),
                        lineAddr);
                }
                entry += sizeof(SSpriteCaptionTable);
                --remaining;
            }
            if (live == 0 && remaining == 0)
                break;
            ::gamecore::scrRun();
        } while (running != 0);
    }
    if (statusCell != 0)
        *ps2ptr<uint32_t>(statusCell) = 1;
}

}  // namespace gamecore
