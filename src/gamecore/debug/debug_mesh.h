#pragma once

#include "../../kernel/render/render_backend.h"
#include "../../kernel/math/vec.h"
#include "../../kernel/kernel_decls.h"  // ::kernel::iosDlPushLayer/iosDlPopLayer/iosGetSinCosf
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/player_markers_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1}
#include "../gamecore_cells_scalar.h"
#include <bgfx/bgfx.h>
#include <cstdarg>
#include <cstdio>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {
inline int32_t iosInitKPrintfContext3D(float* ctx, const float* pos, int32_t alpha, int32_t dynamics, float r, float g,
                                       float b, float a);
}

#include "../../manager/render/gl.h"  // MANAGER's GL layer: ::glEnd/glColor*/glVertex*, ::manager::glBegin
#include "../game_util/attack_effect_rec_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geo_dynamics_struct.h"
namespace gamecore {
inline void scrRun();
}
namespace manager {
inline int32_t glBegin(int32_t primType);
void glBlendFunc(int32_t srcFactor, int64_t dstFactor);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
}

namespace gamecore {
// UNRECOVERABLE: sect=0 import, sym.addr=0x00000000, the external PS2 debug module is absent
// from this GAMECORE.XFF image, so there is no code to match).
void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);

// 0x4020A3CC..0x4020A404: GAMECORE .data cells shared with setgrip / setrollup; read in place.
inline float& g_circleScaleFactor =
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::circleScaleFactor));
inline int32_t& gripDecreasingFlag =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::gripDecreasingFlag));
inline float& gripDecreaseStartTime =
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::gripDecreaseStartTime));
inline float& g_circleBlendControl =
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::circleBlendControl));
inline float& gripGaugeBlend =
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::gripGaugeBlend));
inline float& rollUpBlend = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::rollUpBlend));
inline float& gripGaugeValue =
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::gripGaugeValue));
inline float& rollUpValue = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(cell::gamecore::rollUpValue));
inline int32_t& rollUpTrailCount =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::rollUpTrailCount));
inline int32_t& rollUpTrailFading =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::rollUpTrailFading));

// Bound to its PS2 cell in link_globals.cpp.
extern uint32_t (&gAttackEffectWork)[0x30 / 4];  // .bss+0x1B560: records A, B (stride 0x18)
}

namespace manager {
// texSearchMopByName  MANAGER 0x4022CD88 (reloc @0x401a8f88 names it, sym.addr 0x0002CD88)
// texTransRequest     MANAGER 0x4022C7A8 (reloc @0x401a8f98, sym.addr 0x0002C7A8)
// seSetVol            MANAGER 0x402D1708 (reloc sym.addr 0x000D1708) -- arity TWO
void* texSearchMopByName(const char* name);
void texTransRequest(int32_t, int32_t, int32_t);
void seSetVol(int32_t* sfx, float volume);
}

namespace gamecore {
float getPlayerMaxGripRatio();
}

namespace manager {
inline void kprintfContextCentering(void* ctx, const char* fmt, ...);
}
using ::manager::kprintfContextCentering;

namespace render {

// Embedded vertex/fragment shader bytecode for simple colored mesh.
// bgfx requires compiled shaders — for now we use bgfx debug draw which needs no shaders.
// This creates a wireframe cube using bgfx debug lines.

class DebugMesh {
public:
    void drawWireCube(math::Vec3 center, float size, uint32_t color = 0xffffffff) {
        float h = size * 0.5f;
        // 8 vertices of a cube
        math::Vec3 v[8] = {
            {center.x - h, center.y - h, center.z - h}, {center.x + h, center.y - h, center.z - h},
            {center.x + h, center.y + h, center.z - h}, {center.x - h, center.y + h, center.z - h},
            {center.x - h, center.y - h, center.z + h}, {center.x + h, center.y - h, center.z + h},
            {center.x + h, center.y + h, center.z + h}, {center.x - h, center.y + h, center.z + h},
        };

        // 12 edges
        int edges[][2] = {
            {0, 1}, {1, 2}, {2, 3}, {3, 0},  // front face
            {4, 5}, {5, 6}, {6, 7}, {7, 4},  // back face
            {0, 4}, {1, 5}, {2, 6}, {3, 7},  // connecting edges
        };

        for (auto& e : edges) {
            drawLine(v[e[0]], v[e[1]], color);
        }
    }

    void drawGrid(float size, int divisions, uint32_t color = 0x404040ff) {
        float half = size * 0.5f;
        float step = size / static_cast<float>(divisions);
        for (int i = 0; i <= divisions; ++i) {
            float offset = -half + step * static_cast<float>(i);
            drawLine({offset, 0, -half}, {offset, 0, half}, color);
            drawLine({-half, 0, offset}, {half, 0, offset}, color);
        }
    }

    void drawAxes(float length = 2.0f) {
        drawLine({0, 0, 0}, {length, 0, 0}, 0xff0000ff);  // X = red
        drawLine({0, 0, 0}, {0, length, 0}, 0x00ff00ff);  // Y = green
        drawLine({0, 0, 0}, {0, 0, length}, 0x0000ffff);  // Z = blue
    }

    void flush() {
        // bgfx debug draw submits immediately — nothing to flush
    }

private:
    void drawLine(math::Vec3 a, math::Vec3 b, uint32_t color) {
        // Use bgfx debug draw — available without shaders
        bgfx::TransientVertexBuffer tvb;
        bgfx::VertexLayout layout;
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();

        if (bgfx::getAvailTransientVertexBuffer(2, layout) >= 2) {
            bgfx::allocTransientVertexBuffer(&tvb, 2, layout);
            float* data = reinterpret_cast<float*>(tvb.data);
            data[0] = a.x;
            data[1] = a.y;
            data[2] = a.z;
            reinterpret_cast<uint32_t*>(tvb.data)[3] = color;
            data[4] = b.x;
            data[5] = b.y;
            data[6] = b.z;
            reinterpret_cast<uint32_t*>(tvb.data)[7] = color;

            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_PT_LINES | BGFX_STATE_BLEND_ALPHA);
            bgfx::setVertexBuffer(0, &tvb);
            // Note: this requires a shader program — we'll need embedded shaders
            // For now, just use bgfx::dbgTextPrintf for visual feedback
        }
    }
};

// Exact port of debugDrawHeightMarkers (PREVIEW GAMECORE 0x40101C58)
// Name invented: not in the binary
// UPGRADED: mods -- debugDrawHeightMarkers is hookable
inline void debugDrawHeightMarkers(void* characterObj) {
    AOM_MOD_HOOK(debugDrawHeightMarkers, characterObj);
    const ::manager::LayoutClass* const layout = reinterpret_cast<const ::manager::LayoutClass*>(characterObj);
    const float value = layout->geoDynamics->groundVelocityDeltaLen;

    int32_t remaining = 15;          // s1
    float markerY = 128.0f;          // f22, walked down by 16.0f per advance
    const float lateral = 60.0f;     // f23
    alignas(16) float ctx[16] = {};  // sp+0..0x3F

    for (;;) {
        const bool negative = (value < 0.0f);
        const float colorR = negative ? 0.2f : 1.0f;
        const float colorG = negative ? 0.5f : 0.2f;
        const float colorB = negative ? 1.0f : 0.2f;
        const float colorA = 1.0f;

        const float* pos = layout->posPtr.get();

        if (::manager::iosInitKPrintfContext3D(ctx, pos, 1, 0, colorR, colorG, colorB, colorA) != 0) {
            ctx[0] += lateral;
            ctx[2] += lateral;
            ctx[1] += markerY;
            ::kernel::iosDlPushLayer(24);
            ::glEnable(kGlCapBlend);
            // fptodp (reloc name at 0x40101d5c) IS static_cast<double> on a host FPU.
            ::manager::kprintfContextCentering(ctx, "%+.3f", static_cast<double>(value));
            ::kernel::iosDlPopLayer();
        }

        if (gcGlobal()->gameDelta != 0.0f) {
            --remaining;
            markerY -= 16.0f;
        }
        if (remaining < 0) {
            return;
        }
        ::gamecore::scrRun();
    }
}

constexpr float kGaugeRingStep = 0x1.745d16p-6f;  // 0x3CBA2E8B
constexpr float kGaugeRingPi = 0x1.921fb4p+1f;    // 0x40490FDA
constexpr float kGaugeRingYScl = 0x1.2aaab0p+0f;  // 0x3F955558

// Exact port of debugDrawCircle (RETAIL GAMECORE 0x401BB830)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A7418 -- f12 scales the two colours; every vertex is raised by half the 448-line shortfall
// UPGRADED: mods -- debugDrawCircle is hookable
inline void debugDrawCircle(int32_t* inner, int32_t* outer, float colorScale) {
    AOM_MOD_HOOK(debugDrawCircle, inner, outer, colorScale);
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    const int64_t r = static_cast<int32_t>(colorScale * 35.0f);
    const int64_t g = static_cast<int32_t>(colorScale * 42.0f);
    const int64_t b = static_cast<int32_t>(colorScale * 50.0f);
    const int64_t grey = static_cast<int32_t>(colorScale * 16.0f);

    auto ring = [](int32_t* out, float radius) {
        for (int32_t i = 0; i < 44; ++i, out += 4) {
            float a = static_cast<float>(i);
            a = a + a;
            a = a * kGaugeRingPi;
            a = a * kGaugeRingStep;
            a = a + 0.0f;
            const float c = ::kernel::iosGetCosf(a);
            const float s = ::kernel::iosGetSinf(a);
            float y = radius * kGaugeRingYScl;
            float x = radius * c;
            y = y * s;
            float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
            v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);
            ::kernel::iosFTOI4Vector(out, v);
            out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
            out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
        }
    };
    ring(inner, ::gamecore::g_circleScaleFactor * 20.0f);
    ring(outer, ::gamecore::g_circleScaleFactor * 20.0f + 2.0f);

    auto xyz = [](const int32_t* v) {
        return static_cast<int64_t>(v[0]) | (static_cast<int64_t>(v[1]) << 16) |
               static_cast<int64_t>(0xFFFE524F00000000ull);
    };
    auto rgbaq = [](int64_t rgb, float alpha) {
        return static_cast<int64_t>(
            static_cast<uint64_t>(rgb | static_cast<int64_t>((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT))) |
            (static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(alpha))) << 24));
    };

    int64_t prim = (G->alpha * ::gamecore::g_circleBlendControl == 1.0f) ? 13 : 77;  // 401bbb08
    if (G->alpha * ::gamecore::g_circleBlendControl == 1.0f)
        prim |= 128;
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, prim);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    rgbaq(r | (b << ::kernel::gsp1::RGBAQ_B_SHIFT) | (g << ::kernel::gsp1::RGBAQ_G_SHIFT),
                          G->alpha * ::gamecore::g_circleBlendControl * 64.0f));
    {
        const int32_t cy = (2208 - ((448 - ::kernel::getDrawScreenHeight()) >> 1)) << 4;  // 401bbbc8
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, (static_cast<int64_t>(cy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFE524F00008A00ull));
    }
    for (int32_t i = 0; i < 44; ++i)
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(inner + i * 4));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(inner));
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 76);
    const int64_t greyRgb = grey | (grey << 16) | (grey << 8);
    for (int32_t i = 0; i < 44; ++i) {
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(greyRgb, G->alpha * ::gamecore::g_circleBlendControl * 128.0f));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(inner + i * 4));
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(greyRgb, G->alpha * ::gamecore::g_circleBlendControl * 64.0f));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(outer + i * 4));
    }
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(greyRgb, G->alpha * ::gamecore::g_circleBlendControl * 128.0f));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(inner));
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq(greyRgb, G->alpha * ::gamecore::g_circleBlendControl * 64.0f));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(outer));
}

// Exact port of debugDrawAnimatedCircle (RETAIL GAMECORE 0x401BBE88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A7990 -- no decrease pulse; alpha from the second blend cell; vertices raised
// UPGRADED: coop -- player 2's ring is blue-green: centre (0x5A, 0xB4, 0xA8), rim (80 + 30k, 150 + 45k, 140 + 45k);
// players 3 and 4 take their marker ink as the centre and 3/4 of it plus k/4 as the rim
// UPGRADED: mods -- debugDrawAnimatedCircle is hookable
inline void debugDrawAnimatedCircle(int32_t* verts) {
    AOM_MOD_HOOK(debugDrawAnimatedCircle, verts);
    const int player = ::kernel::platform::coop::activePlayer();
    const bool p2 = player == 1;
    const bool inked = player >= 2;
    const std::uint8_t* const ink =
        ::kernel::platform::markers::kMarkerInk[player % ::kernel::platform::markers::kMaxMarkers];
    const std::uint64_t inkCentre = (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) |
                                    static_cast<std::uint64_t>(ink[2]) << 16 | static_cast<std::uint64_t>(ink[1]) << 8 |
                                    ink[0];
    auto inkRim = [ink](int c, float k) { return static_cast<int32_t>(ink[c] * (0.75f + 0.25f * k)); };
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    const float radius = (::gamecore::g_circleScaleFactor * 20.0f) * ::gamecore::gripGaugeValue;  // 401bbf18

    int32_t* out = verts;
    for (int32_t i = 0; i < 44; ++i, out += 4) {
        float a = static_cast<float>(i);
        a = a + a;
        a = a * kGaugeRingPi;
        a = a * kGaugeRingStep;
        a = a + 0.0f;
        const float c = ::kernel::iosGetCosf(a);
        const float s = ::kernel::iosGetSinf(a);
        float y = radius * kGaugeRingYScl;
        float x = radius * c;
        y = y * s;
        float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
        v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);
        ::kernel::iosFTOI4Vector(out, v);
        out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
        out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
    }

    auto xyz = [](const int32_t* v) {
        return static_cast<int64_t>(v[0]) | (static_cast<int64_t>(v[1]) << 16) |
               static_cast<int64_t>(0xFFFE524F00000000ull);
    };

    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 77);  // 401bc008
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(
                                              static_cast<int32_t>(G->alpha * ::gamecore::gripGaugeBlend * 128.0f)))
                                          << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                                         (inked ? inkCentre
                                          : p2  ? ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00A8B45Aull)
                                                : ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00A393B9ull))));
    {
        const int32_t cy = (2208 - ((448 - ::kernel::getDrawScreenHeight()) >> 1)) << 4;  // 401bc068
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, (static_cast<int64_t>(cy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFE524F00008A00ull));
    }
    {
        const float k = 1.0f - ::gamecore::gripGaugeValue;  // 401bc0c8
        const float alpha = (((k * 0.0f) + 128.0f) - 0.0f) * (G->alpha * ::gamecore::gripGaugeBlend);
        const int32_t g8 = inked ? inkRim(1, k)
                           : p2  ? static_cast<int32_t>(k * 45.0f + 150.0f)
                                 : static_cast<int32_t>(k * 38.0f + 109.0f);
        const int32_t b16 = inked ? inkRim(2, k)
                            : p2  ? static_cast<int32_t>(k * 45.0f + 140.0f)
                                  : static_cast<int32_t>(k * 42.0f + 121.0f);
        const int32_t r0 = inked ? inkRim(0, k)
                           : p2  ? static_cast<int32_t>(k * 30.0f + 80.0f)
                                 : static_cast<int32_t>(k * 46.0f + 139.0f);
        const uint64_t word = static_cast<uint64_t>(static_cast<int64_t>(r0)) |
                              (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) |
                              ((static_cast<uint64_t>(static_cast<int64_t>(b16)) << 16) |
                               (static_cast<uint64_t>(static_cast<int64_t>(g8)) << 8)) |
                              (static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(alpha))) << 24);
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(word));  // 401bc168
    }
    for (int32_t i = 0; i < 44; ++i)
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(verts + i * 4));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(verts));
    int64_t prim = (G->alpha * ::gamecore::gripGaugeBlend == 1.0f) ? 10 : 74;  // 401bc1e0
    if (G->alpha * ::gamecore::gripGaugeBlend == 1.0f)
        prim |= 128;
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, prim);
    for (int32_t i = 0; i < 44; ++i)
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(verts + i * 4));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(verts));
}

// Exact port of debugDrawCircleScaled (RETAIL GAMECORE 0x401BC2E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A7E20 -- vertices raised by half the 448-line shortfall
// UPGRADED: mods -- debugDrawCircleScaled is hookable
inline void debugDrawCircleScaled(int32_t* verts) {
    AOM_MOD_HOOK(debugDrawCircleScaled, verts);
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    const float phase = (::gamecore::gripGaugeValue * 4.0f) * kGaugeRingPi;
    const float radius = ::gamecore::g_circleScaleFactor * 20.0f;

    int32_t* out = verts;
    for (int32_t i = 0; i < 44; ++i, out += 4) {
        float a = static_cast<float>(i);
        a = a + a;
        a = a * kGaugeRingPi;
        a = a * kGaugeRingStep;
        a = a + phase;
        const float c = ::kernel::iosGetCosf(a);
        const float s = ::kernel::iosGetSinf(a);
        float y = radius * kGaugeRingYScl;
        float x = radius * c;
        y = y * s;
        float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
        v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);  // 401bc40c
        ::kernel::iosFTOI4Vector(out, v);
        out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
        out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
    }

    int64_t prim = (G->alpha * ::gamecore::g_circleBlendControl == 1.0f) ? 2 : 66;  // 401bc464
    if (G->alpha * ::gamecore::g_circleBlendControl == 1.0f)
        prim |= 128;
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, prim);
    {
        const float a = G->alpha * ::gamecore::g_circleBlendControl * 128.0f;
        ::kernel::gsReg(
            ::kernel::gsp1::R_RGBAQ,
            static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(a))) << 24) |
                                 ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull)));
    }
    for (int32_t i = 0; i < 44; ++i) {
        const int32_t* v = verts + i * 4;
        ::kernel::gsReg((i & 1) == 0 ? 4 : 12,  // 401bc528 movz
                        static_cast<int64_t>(v[0]) | (static_cast<int64_t>(v[1]) << 16) |
                            static_cast<int64_t>(0xFFFE524F00000000ull));
    }
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(verts[0]) |
                                                 (static_cast<int64_t>(verts[1]) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                 static_cast<int64_t>(0xFFFE524F00000000ull));
}

// Exact port of debugDrawDoubleCircle (RETAIL GAMECORE 0x401BC5B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A80D8 -- trail alpha from a new blend cell; no third pass; vertices raised
// UPGRADED: mods -- debugDrawDoubleCircle is hookable
// The trail is 16 {radius, alpha} pairs at .bss 0x4024D0B0.
inline void debugDrawDoubleCircle(int32_t* ringA, int32_t* ringB) {
    AOM_MOD_HOOK(debugDrawDoubleCircle, ringA, ringB);
    float* const trail = &coopHudB();
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    int32_t& count = ::gamecore::rollUpTrailCount;
    int32_t& flag = ::gamecore::rollUpTrailFading;

    if (0.0f < ::gamecore::rollUpValue) {  // 401bc61c
        if (flag != 0) {
            flag = 0;
            count = 0;
        }
        for (int32_t k = 15; k >= 1; --k) {  // 401bc660
            const float a = trail[(k - 1) * 2 + 1] - 0.0625f;
            trail[k * 2 + 0] = trail[(k - 1) * 2 + 0];
            trail[k * 2 + 1] = a;
        }
        const int32_t n = count + 1;
        trail[0] = ::gamecore::rollUpValue;
        trail[1] = 1.0f;
        count = n;
        if (!(n < 17))
            count = 16;
    } else {
        const int32_t c = count;
        if (c <= 0) {  // 401bc6d4
            flag = 0;
            for (int32_t k = 0; k < 16; ++k) {
                trail[k * 2 + 0] = 0.0f;
                trail[k * 2 + 1] = 0.0f;
            }
            return;
        }
        count = c - 1;
        flag = 1;  // 401bc6f0
        if (c - 1 == 0) {
            for (int32_t k = 0; k < 16; ++k) {
                trail[k * 2 + 0] = 0.0f;
                trail[k * 2 + 1] = 0.0f;
            }
            flag = 0;  // 401bc720
        } else {
            for (int32_t k = 0; k < 16; ++k)
                trail[k * 2 + 1] = trail[k * 2 + 1] - 0.0625f;
        }
    }

    auto ring = [](int32_t* out, float radius) {
        for (int32_t i = 0; i < 44; ++i, out += 4) {
            float a = static_cast<float>(i);
            a = a + a;
            a = a * kGaugeRingPi;
            a = a * kGaugeRingStep;
            a = a + 0.0f;
            const float c = ::kernel::iosGetCosf(a);
            const float s = ::kernel::iosGetSinf(a);
            float y = radius * kGaugeRingYScl;
            float x = radius * c;
            y = y * s;
            float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
            v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);
            ::kernel::iosFTOI4Vector(out, v);
            out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
            out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
        }
    };
    ring(ringA, trail[0] * 20.0f);  // 401bc7c4

    if (7.0f <= trail[0]) {  // 401bc8b4
        ::gamecore::rollUpBlend = 0.0f;
    } else if (trail[0] <= 1.0f) {
        ::gamecore::rollUpBlend = 1.0f;
    } else {
        ::gamecore::rollUpBlend = -(trail[0] - 1.0f) / 6.0f + 1.0f;
    }
    if (!(0.0f < trail[1]))
        return;  // 401bc920
    ring(ringB, trail[(count - 1) * 2] * 20.0f);

    auto xyz = [](const int32_t* v) {
        return static_cast<int64_t>(v[0]) | (static_cast<int64_t>(v[1]) << 16) |
               static_cast<int64_t>(0xFFFE524F00000000ull);
    };
    auto trailAlpha = [&]() {
        return static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(
                                         static_cast<int32_t>(G->alpha * ::gamecore::rollUpBlend * 64.0f * trail[1])))
                                     << 24) |
                                    ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull));
    };
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    static_cast<int64_t>((128ull << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 76);
    for (int32_t i = 0; i < 44; ++i) {
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                        static_cast<int64_t>(((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull)));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringB + i * 4));
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, trailAlpha());
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringA + i * 4));
    }
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>(((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull)));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringB));
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, trailAlpha());
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringA));
}

// Exact port of debugDrawIndexedGeometry (RETAIL GAMECORE 0x401BCC48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A87B8 -- alpha scaled by the gauge highlight and blend; vertices raised
// UPGRADED: mods -- debugDrawIndexedGeometry is hookable
// rec is attack-effect record A; its +0x14 is the pulse the caller tested.
inline void debugDrawIndexedGeometry(const uint8_t* rec, int32_t* ringA, int32_t* ringB) {
    AOM_MOD_HOOK(debugDrawIndexedGeometry, rec, ringA, ringB);
    const uint64_t* const st = &gaugeHighlightTexSt();
    const uint64_t st0 = st[0], st1 = st[1];  // 401bccbc/c0
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    const int32_t alpha =
        static_cast<int32_t>((reinterpret_cast<const ::gamecore::AttackEffectRec*>(rec)->pulse * 128.0f) *
                             (G->alpha * ::gamecore::g_circleBlendControl));  // 401bcd30

    auto ring = [](int32_t* out, float radius) {
        for (int32_t i = 0; i < 44; ++i, out += 4) {
            float a = static_cast<float>(i);
            a = a + a;
            a = a * kGaugeRingPi;
            a = a * kGaugeRingStep;
            a = a + 0.0f;
            const float c = ::kernel::iosGetCosf(a);
            const float s = ::kernel::iosGetSinf(a);
            float y = radius * kGaugeRingYScl;
            float x = radius * c;
            y = y * s;
            float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
            v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);
            ::kernel::iosFTOI4Vector(out, v);
            out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
            out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
        }
    };
    ring(ringA, ::gamecore::g_circleScaleFactor * 20.0f);
    ring(ringB, ::gamecore::g_circleScaleFactor * 20.0f + 8.0f);

    auto xyz = [](const int32_t* v) {
        return static_cast<int64_t>(v[0]) | (static_cast<int64_t>(v[1]) << 16) |
               static_cast<int64_t>(0xFFFE524F00000000ull);
    };
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    static_cast<int64_t>((128ull << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 84);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(alpha)) << 24) |
                                         ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00808080ull)));
    for (int32_t i = 0; i < 44; ++i) {
        ::kernel::gsReg(::kernel::gsp1::R_ST, static_cast<int64_t>(st0));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringA + i * 4));
        ::kernel::gsReg(::kernel::gsp1::R_ST, static_cast<int64_t>(st1));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringB + i * 4));
    }
    ::kernel::gsReg(::kernel::gsp1::R_ST, static_cast<int64_t>(st0));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringA));
    ::kernel::gsReg(::kernel::gsp1::R_ST, static_cast<int64_t>(st1));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyz(ringB));
}

// Exact port of debugDrawVisualizationGeometry (RETAIL GAMECORE 0x401BD090)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A8BA0 -- alpha scaled by the gauge highlight and blend; one fan, no outline; vertices raised
// UPGRADED: mods -- debugDrawVisualizationGeometry is hookable
// rec is attack-effect record B: +0x0C the radius scale, +0x14 the pulse.
inline void debugDrawVisualizationGeometry(const uint8_t* rec, int32_t* ring) {
    AOM_MOD_HOOK(debugDrawVisualizationGeometry, rec, ring);
    const ::gamecore::GaugeHighlightRec* const G = ::gaugeHighlightWork();
    const float pulse = reinterpret_cast<const ::gamecore::AttackEffectRec*>(rec)->pulse;
    const float hl = G->alpha * ::gamecore::g_circleBlendControl;        // 401bd108
    const int32_t alphaOff = static_cast<int32_t>((pulse * 0.0f) * hl);  // 401bd16c
    const int32_t alpha = static_cast<int32_t>((pulse * 128.0f) * hl);
    const float radius = (::gamecore::g_circleScaleFactor * 20.0f) *
                         reinterpret_cast<const ::gamecore::AttackEffectRec*>(rec)->scale;  // 401bd168

    int32_t* out = ring;
    for (int32_t i = 0; i < 44; ++i, out += 4) {
        float a = static_cast<float>(i);
        a = a + a;
        a = a * kGaugeRingPi;
        a = a * kGaugeRingStep;
        a = a + 0.0f;
        const float c = ::kernel::iosGetCosf(a);
        const float s = ::kernel::iosGetSinf(a);
        float y = radius * kGaugeRingYScl;
        float x = radius * c;
        y = y * s;
        float v[4] = {x + 160.0f, y + 160.0f, 0.0f, 1.0f};
        v[1] = v[1] - static_cast<float>((448 - ::kernel::getDrawScreenHeight()) >> 1);
        ::kernel::iosFTOI4Vector(out, v);
        out[0] = static_cast<int32_t>(static_cast<uint32_t>(out[0]) + 0x8000u);
        out[1] = static_cast<int32_t>(static_cast<uint32_t>(out[1]) + 0x8000u);
    }

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    static_cast<int64_t>((128ull << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 77);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(alpha)) << 24) |
                                         ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull)));
    {
        const int32_t cy = (2208 - ((448 - ::kernel::getDrawScreenHeight()) >> 1)) << 4;  // 401bd280
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, (static_cast<int64_t>(cy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFE524F00008A00ull));
    }
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(alphaOff)) << 24) |
                                         ((0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00FFFFFFull)));
    for (int32_t i = 0; i < 44; ++i)
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                        (static_cast<int64_t>(ring[i * 4]) |
                         (static_cast<int64_t>(ring[i * 4 + 1]) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                         static_cast<int64_t>(0xFFFE524F00000000ull)));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    (static_cast<int64_t>(ring[0]) | (static_cast<int64_t>(ring[1]) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                     static_cast<int64_t>(0xFFFE524F00000000ull)));
}

// Exact port of debugDrawVisualizationGS (RETAIL GAMECORE 0x401BD378)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A8EC8 -- new blend curves, a pulsing ring colour, retail texture name
// UPGRADED: mods -- debugDrawVisualizationGS is hookable
inline void debugDrawVisualizationGS(float deltaTime) {
    AOM_MOD_HOOK(debugDrawVisualizationGS, deltaTime);
    const float grip = ::gamecore::getPlayerMaxGripRatio();
    ::gamecore::g_circleScaleFactor = grip;  // 401bd3c0, the bc1f delay slot
    if (7.0f <= grip) {
        ::gamecore::g_circleBlendControl = 0.0f;
    } else if (grip <= 1.0f) {
        ::gamecore::g_circleBlendControl = 1.0f;
    } else {
        ::gamecore::g_circleBlendControl = -(grip - 1.0f) / 6.0f + 1.0f;
    }
    const float gauge = ::gamecore::gripGaugeValue * ::gamecore::g_circleScaleFactor;  // 401bd424
    if (7.0f <= gauge) {
        ::gamecore::gripGaugeBlend = 0.0f;
    } else if (gauge <= 1.0f) {
        ::gamecore::gripGaugeBlend = 1.0f;
    } else {
        ::gamecore::gripGaugeBlend = -(gauge - 1.0f) / 6.0f + 1.0f;
    }

    float colorScale = 1.0f;
    const float low = (0.5f - ::gamecore::gripGaugeValue) + (0.5f - ::gamecore::gripGaugeValue);  // 401bd4a4
    if (!(low <= 0.0f)) {
        float& phase = attackGaugePulsePhase();  // sect 11 + 0x19220
        phase = phase + ::vu0::ps2_div((deltaTime * kGaugeRingPi) * 30.0f, (1.0f - low) * 10.0f + low * 3.0f);
        colorScale = (((::kernel::iosGetSinf(phase) + 1.0f) * 0.5f) * 1.5f) + 1.0f;
    }

    int32_t ringA[44 * 4];  // sp+0
    int32_t ringB[44 * 4];  // sp+704
    ::kernel::iosDlPushLayer(25);
    void* tex = ::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(
        static_cast<std::uint32_t>(cell::gamecore::strGaugeGradation)));  // "gauge_gradation"
    ::manager::texTransRequest(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(tex)), 0, 0);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    static_cast<int64_t>((128ull << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT)));
    debugDrawCircle(ringA, ringB, colorScale);
    debugDrawAnimatedCircle(ringA);
    debugDrawDoubleCircle(ringA, ringB);
    debugDrawCircleScaled(ringA);
    ::kernel::gsRegEnd();

    uint8_t* const recA = reinterpret_cast<uint8_t*>(::gamecore::gAttackEffectWork);
    uint8_t* const recB = recA + sizeof(::gamecore::AttackEffectRec);
    if (0.0f < reinterpret_cast<const ::gamecore::AttackEffectRec*>(recA)->pulse ||
        0.0f < reinterpret_cast<const ::gamecore::AttackEffectRec*>(recB)->pulse) {  // 401bd5c8 bc1t / 401bd5dc bc1f
        ::kernel::gsRegBegin();
        ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 0);
        if (0.0f < reinterpret_cast<const ::gamecore::AttackEffectRec*>(recA)->pulse)
            debugDrawIndexedGeometry(recA, ringA, ringB);
        if (0.0f < reinterpret_cast<const ::gamecore::AttackEffectRec*>(recB)->pulse)
            debugDrawVisualizationGeometry(recB, ringA);
        ::kernel::gsRegEnd();
    }
    ::kernel::iosDlPopLayer();
}

// Exact port of debugDrawVisualizationStub (RETAIL GAMECORE 0x401C2890)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ADAC0 -- sizes from getDrawScreenWidth/Height and the frame/draw buffer getters instead of width * height products
// UPGRADED: mods -- debugDrawVisualizationStub is hookable
inline void debugDrawVisualizationStub() {
    AOM_MOD_HOOK(debugDrawVisualizationStub);
    constexpr int32_t k2048 = 2048;

    ::kernel::gsRegBegin();

    int32_t w = ::kernel::getDrawScreenWidth();   // s0
    int32_t h = ::kernel::getDrawScreenHeight();  // s2
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getFrameBufferSizeFBP() | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT)));

    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, 0x0000'7800'0000'7800LL);
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x00FF'0000'00FF'0000LL);
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000'0080'0000'0080LL);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0003'1001LL);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);

    const uint64_t texData[2] = {
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(cell::gamecore::debugVisTexData)),
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(cell::gamecore::debugVisTexData + 0x8u))};

    alignas(16) int32_t stk[12];
    stk[0] = -2048;
    stk[1] = -2048;
    stk[2] = 4096;
    stk[3] = 4096;
    *reinterpret_cast<uint64_t*>(&stk[4]) = texData[0];
    *reinterpret_cast<uint64_t*>(&stk[6]) = texData[1];
    stk[8] = 4;  // jal delay slot
    stk[9] = 4;
    stk[10] = w << 4;
    stk[11] = h << 4;

    const int32_t tbp = ::kernel::getDrawBufferAddressTBP();
    const int32_t wParam = (w < 0 ? w + 63 : w) >> 6;  // movn: round towards zero
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(static_cast<uint64_t>(static_cast<int64_t>(tbp)) |
                                                                   (static_cast<uint64_t>(static_cast<int64_t>(wParam))
                                                                    << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                                   (0xCC82ULL << 19)));

    // a0..a3 = stk[0..3], t0 = 0x00FFFFFF, t1 = sp+32 = &stk[8] (uv), t2 = sp+16 = &stk[4] (rgba), t3 = 0
    ::kernel::spriteTexFast(stk[0], stk[1], stk[2], stk[3], 0x00FF'FFFF, &stk[8], &stk[4], 0);

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005'000DLL);
    ::kernel::gsReg(
        ::kernel::gsp1::R_TEX0_1,
        static_cast<int64_t>(static_cast<uint64_t>(static_cast<int64_t>(::kernel::getFrameBufferSizeTBP() |
                                                                        (4 << ::kernel::gsp1::TEX0_TBW_SHIFT))) |
                             (0xC400ULL << 19)));
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP() |
                                                                    (((w >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                                     << ::kernel::gsp1::FRAME_FBW_SHIFT)));

    const int32_t wRound = (w + static_cast<int32_t>(static_cast<uint32_t>(w) >> 31)) >> 1;
    const int32_t hRound = (h + static_cast<int32_t>(static_cast<uint32_t>(h) >> 31)) >> 1;
    const int32_t xCoord = (k2048 - wRound) << 4;
    const int32_t yCoord = (k2048 - hRound) << 4;
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>(
                        (static_cast<uint64_t>(static_cast<uint32_t>(yCoord)) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT) |
                        static_cast<uint32_t>(xCoord)));

    w -= 1;
    h -= 1;
    ::kernel::gsReg(
        ::kernel::gsp1::R_SCISSOR_1,
        static_cast<int64_t>((static_cast<uint64_t>(static_cast<int64_t>(h)) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT) |
                             (static_cast<uint64_t>(static_cast<int64_t>(w)) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)));

    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsRegEnd();
}

// Exact port of DebugPrintf3D_Context (PREVIEW GAMECORE 0x40102210)
// The text buffer is sp+0..sp+0xFF (s0 is saved at sp+0x100); the binary calls unbounded vsprintf,
// so the 256-byte vsnprintf bound is the host choice that replaces an overflow.
inline void DebugPrintf3D_Context(void* ctx, const char* fmt, ...) {
    char textBuf[256];
    std::va_list args;
    va_start(args, fmt);
    std::vsnprintf(textBuf, sizeof(textBuf), fmt, args);  // 4010225c jal vsprintf(sp, a1, sp+304)
    va_end(args);
    ::manager::kprintfContextCentering(ctx, textBuf);  // 40102268 jal kprintfContextCentering(s0, sp)
}

// Exact port of DebugPrintf3D (PREVIEW GAMECORE 0x40102280):
// UPGRADED: mods -- DebugPrintf3D is hookable
inline void DebugPrintf3D(const void* screenPos, const void* formatData, uint64_t va0, uint64_t va1, uint64_t va2,
                          uint64_t va3, uint64_t va4, uint64_t va5) {
    AOM_MOD_HOOK(DebugPrintf3D, screenPos, formatData, va0, va1, va2, va3, va4, va5);
    // Stack layout matching assembly (432 bytes = 0x1B0)
    alignas(16) uint8_t screenBuf[64] = {};               // sp+0x000 to sp+0x03F
    alignas(16) uint8_t textBuf[256];                     // sp+0x040 to sp+0x13F
    uint64_t vaArgs[6] = {va0, va1, va2, va3, va4, va5};  // sp+0x180

    // f14 = f15 = 1.0f: set at the entry, 0x40102280, before the frame setup.
    int32_t result = ::manager::iosInitKPrintfContext3D(
        reinterpret_cast<float*>(screenBuf), reinterpret_cast<const float*>(screenPos), 0, 1, 0.5f, 0.75f, 1.0f, 1.0f);
    if (result != 0) {
        extern void vsprintfDebugText(void* out, const void* fmt, const void* vaArgs);
        vsprintfDebugText(textBuf, formatData, vaArgs);

        // 40102320 `jal 0x40015080` with delay slot `daddu a0,sp,zero`, and a1 = s1 = sp+64 --
        // so (screenBuf, textBuf), matching the variadic manager:: definition's (ctx, fmt, ...).
        ::manager::kprintfContextCentering(screenBuf, reinterpret_cast<const char*>(textBuf));
    }
}

// Exact port of debugAnimatedTextLoop (PREVIEW GAMECORE 0x40104798)
// Name invented: not in the binary
// UPGRADED: mods -- debugAnimatedTextLoop is hookable
inline void debugAnimatedTextLoop(uint64_t* textParams) {
    AOM_MOD_HOOK(debugAnimatedTextLoop, textParams);
    uint64_t params[6];
    params[5] = textParams[5];  // 401047b4 ld t0,40(a0)
    params[0] = textParams[0];
    params[1] = textParams[1];
    params[2] = textParams[2];
    params[3] = textParams[3];
    params[4] = textParams[4];

    uint8_t* const block = reinterpret_cast<uint8_t*>(params);
    float* const rgba = reinterpret_cast<float*>(block);
    const char* const text = reinterpret_cast<const char*>(block + 0x10);

    float markerY = 128.0f;          // f20
    alignas(16) float ctx[16] = {};  // sp+0x30..0x6F

    for (;;) {
        if (gcGlobal()->gameDelta != 0.0f) {
            rgba[3] -= 0.099999994f;  // 4010488c, 0x3DCCCCCC
            markerY -= 16.0f;         // 40104890, 0x41800000
        }
        if (rgba[3] < 0.0f) {  // 4010489c c.olt.s / 401048a0 bc1f
            return;
        }

        const float* pos = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(*reinterpret_cast<const uint32_t*>(block + 0x20)));  // 401047f4 lw a1,32(sp)

        if (::manager::iosInitKPrintfContext3D(ctx, pos, 0, 1, rgba[0], rgba[1], rgba[2], rgba[3]) != 0) {
            ctx[0] += 120.0f;  // 4010483c, 0x42F00000
            ctx[2] += 120.0f;
            ctx[1] += markerY;
            ::manager::kprintfContextCentering(ctx, "%s", text);
        }
        ::gamecore::scrRun();  // 40104858, runs on BOTH paths
    }
}

// UNRECOVERABLE: parameter ORDER relative to the GPR pool. a0 (GPR) = colorPtr; f12/f13 (FPR
// pool, in that relative order) = angle, radius. GPR and FPR pools are independent on PS2, so
// (color*, angle, radius) compiles identically in any position relative to the floats.
// CHOICE: color* first -- matches the established convention already used by every sibling
// (the descriptor-pointer-first shape).
//
//   f24 = negAngle = (angle <= 0) ? angle : 0.0      ; 40102358-40102388
//   f23 = posAngle = (angle >= 0) ? angle : 0.0      ; 4010238c-40102398
//   sincos(angle) -> {cos, sin, 0, 0}                 ; iosGetSinCosf, out[0]=cos out[1]=sin
//                                                        (kernel/math/ios_math.h:462-468)
//
//   iosDlPushLayer(23)
//   glBegin(8); manager::glBlendFunc(5, 6); glEnd()   ; 401023c8-401023e8 -- a type-8 packet
//     holding only ALPHA_1 (the usual blend), chained into layer 23 ahead of the strokes.
//   glColor4f(0.5, 0.5, 0.5, 1.0)                     ; 401023ec-40102400 -- 50% gray
//
//   glBegin(1)                                        ; 40102404-40102408 -- "spoke" primitive
//     kPi = 0x40490FDA (truncated float pi -- ONE ULP below kernel's own kPi 0x40490FDB,
//     a DIFFERENT baked constant, not to be confused with ios_math.h's kPi)
//     if -kPi < angle < kPi:
//       glVertex3fv(ZeroPoint)
//       glVertex3fv(sin(angle)*radius, 0, cos(angle)*radius, 1)
//       glVertex3fv(ZeroPoint)
//     else:
//       glVertex3fv(ZeroPoint); glVertex3fv(ZeroPoint)     ; degenerate pair beyond +-pi
//     glVertex3fv(0, 0, radius, 1)                    ; forward reference point (== angle=0)
//   glEnd()
//
//   glBegin(2)                                        ; 401024ac.. -- arc "curve" outline
//     kStep = 0x3E20D97A (truncated ~PI/20)
//     for (a = negAngle; a < posAngle; a += kStep) glVertex3fv(sin(a)*radius, 0, cos(a)*radius, 1)
//     glVertex3fv(sin(posAngle)*radius, 0, cos(posAngle)*radius, 1)   ; exact endpoint, 4010250c..
//   glEnd()
//
//   glColor4fv(colorPtr)                              ; 40102540 -- restore caller's color
//   glBegin(6)                                        ; 40102548 -- filled fan
//     glVertex3fv(ZeroPoint)                          ; fan center
//     [same negAngle->posAngle sweep as above, kStep=~PI/20, exact posAngle endpoint]
//   glEnd()
//
//   iosDlPopLayer()
inline void disphalfarc(const float* colorPtr, float angle, float radius) {
    constexpr float kPi = 0x1.921fb4p+1f;    // 0x40490FDA (this function's own truncation)
    constexpr float kStep = 0x1.41b2f4p-3f;  // 0x3E20D97A (~PI/20, truncated)

    const float negAngle = (angle <= 0.0f) ? angle : 0.0f;
    const float posAngle = (angle >= 0.0f) ? angle : 0.0f;

    float sc[4];
    ::kernel::iosGetSinCosf(sc, angle);  // sc[0]=cos(angle), sc[1]=sin(angle)

    ::kernel::iosDlPushLayer(23);

    ::manager::glBegin(8);
    ::manager::glBlendFunc(5, 6);
    glEnd();

    glColor4f(0.5f, 0.5f, 0.5f, 1.0f);

    ::manager::glBegin(1);
    if (angle > -kPi && angle < kPi) {
        glVertex3fv(::ZeroPoint);
        const float arcPt[4] = {sc[1] * radius, 0.0f, sc[0] * radius, 1.0f};
        glVertex3fv(arcPt);
        glVertex3fv(::ZeroPoint);
    } else {
        glVertex3fv(::ZeroPoint);
        glVertex3fv(::ZeroPoint);
    }
    const float fwdPt[4] = {0.0f, 0.0f, radius, 1.0f};
    glVertex3fv(fwdPt);
    glEnd();

    ::manager::glBegin(2);
    if (negAngle < posAngle) {
        for (float a = negAngle; a < posAngle; a += kStep) {
            ::kernel::iosGetSinCosf(sc, a);
            const float p[4] = {sc[1] * radius, 0.0f, sc[0] * radius, 1.0f};
            glVertex3fv(p);
        }
    }
    ::kernel::iosGetSinCosf(sc, posAngle);
    {
        const float p[4] = {sc[1] * radius, 0.0f, sc[0] * radius, 1.0f};
        glVertex3fv(p);
    }
    glEnd();

    glColor4fv(colorPtr);
    ::manager::glBegin(6);
    glVertex3fv(::ZeroPoint);
    if (negAngle < posAngle) {
        for (float a = negAngle; a < posAngle; a += kStep) {
            ::kernel::iosGetSinCosf(sc, a);
            const float p[4] = {sc[1] * radius, 0.0f, sc[0] * radius, 1.0f};
            glVertex3fv(p);
        }
    }
    ::kernel::iosGetSinCosf(sc, posAngle);
    {
        const float p[4] = {sc[1] * radius, 0.0f, sc[0] * radius, 1.0f};
        glVertex3fv(p);
    }
    glEnd();

    ::kernel::iosDlPopLayer();
}

// UNRECOVERABLE: interleaving of the GPR pool (a0, a1) with the FPR pool (f12..f15) --
// independent register pools on PS2. Within EACH pool the relative order IS recoverable:
// a0 precedes a1, and f12/f13/f14/f15 precede each other in that order. CHOICE: GPR-pool
// args first (wallColor, ringColor), matching disphalfarc's color-pointer-first convention.
//   a0 -> s3 = wallColor  (glColor4fv'd before the end-cap + wall strips, 0x40102a54)
//   a1 -> s2 = ringColor  (glColor4fv'd before the ring/double-wall strips, 0x40102704)
//   f12 -> f28 = angle;  f13 -> f21 = outerRadius;  f14 -> f25 = innerRadius;  f15 -> f26 = height
//
//   negAngle/posAngle: same split as disphalfarc (40102624-40102698)
//   iosGetSinCosf(sc, angle) once, result unread before the next sincos call overwrites it
//     (dead per control flow, kept for byte-faithfulness -- iosGetSinCosf is a pure function)
//   iosDlPushLayer(23); glBegin(8); manager::glBlendFunc(5,6); glEnd()   ; same no-op bracket
//   glColor4fv(ringColor)                                                ; 40102704
//
//   if innerRadius == 0.0f:                            ; 4010270c c.eq.s f25,f22(=0.0)
//     glBegin(6)                                        ; 4010272c -- simple ring/fan
//     glVertex3f(0, +height, 0)                         ; top cap center, 4010273c
//     [sweep negAngle..posAngle at radius=outerRadius, Y=+height, glVertex3fv]  ; 40102750-27d4
//     glEnd()
//     glBegin(6); glVertex3f(0, -height, 0)             ; bottom cap center, 401027e0-27f0
//     [same sweep at Y=-height]                          ; 401027fc-40102880
//     glEnd()                                            ; 40102884
//   else:                                                ; innerRadius != 0.0f
//     glBegin(5)                                         ; 4010271c -- top double-wall strip
//     [sweep negAngle..posAngle: glVertex3fv(inner ring point, Y=+height) THEN
//                                glVertex3fv(outer ring point, Y=+height), per iteration]
//     glEnd()                                            ; 4010295c
//     glBegin(5)                                         ; 40102964 -- bottom double-wall strip
//     [same sweep, inner+outer pairs at Y=-height]
//     glEnd()                                            ; 40102a4c
//
//   glColor4fv(wallColor)                                ; 40102a54
//   glBegin(5)                                            ; 40102a5c -- end-cap quad (may be empty)
//     if -kPi < angle < kPi:                              ; SAME truncated-pi threshold as disphalfarc
//       reuse the LAST computed sc (== cos/sin(posAngle) -- both paths above end their final
//       sweep vertex with iosGetSinCosf(sc, posAngle), so this is a genuine register-level
//       reuse in the binary, not a fresh sincos(angle) call: 40102ab4 onward never calls
//       iosGetSinCosf again before reading sc)
//       glVertex3f(sin*innerRadius, +height, cos*innerRadius)   ; inner-top
//       glVertex3f(sin*outerRadius, +height, cos*outerRadius)   ; outer-top
//       glVertex3f(sin*innerRadius, -height, cos*innerRadius)   ; inner-bottom
//       glVertex3f(sin*outerRadius, -height, cos*outerRadius)   ; outer-bottom
//   glEnd()                                               ; 40102b14
//
//   glBegin(5)                                            ; 40102b1c -- OUTER wall strip (always)
//     [sweep negAngle..posAngle: glVertex3f(sin*outerRadius,+height,cos*outerRadius) THEN
//                                glVertex3f(sin*outerRadius,-height,cos*outerRadius)]
//   glEnd()                                               ; 40102bd0
//
//   if innerRadius > 0.0f:                                ; 40102bdc c.olt.s f0(0.0),f25
//     glBegin(5)                                          ; 40102bec -- INNER wall strip
//       [same sweep, using innerRadius instead of outerRadius]
//     glEnd()                                             ; 40102c9c
//
//   iosDlPopLayer()                                       ; 40102ca8
inline void disphalfarcpillar(const float* wallColor, const float* ringColor, float angle, float outerRadius,
                              float innerRadius, float height) {
    constexpr float kPi = 0x1.921fb4p+1f;  // 0x40490FDA -- same truncation as disphalfarc
    // 0x3EA0D97A (~PI/10, truncated) -- ONE constant; every sweep in this function (ring, top/
    // bottom double-wall, outer wall, inner wall) uses this SAME bit pattern in the binary.
    constexpr float kStep = 0x1.41b2f4p-2f;

    const float negAngle = (angle <= 0.0f) ? angle : 0.0f;
    const float posAngle = (angle >= 0.0f) ? angle : 0.0f;

    float sc[4];
    ::kernel::iosGetSinCosf(sc, angle);  // dead per control flow (see banner) -- kept faithful

    ::kernel::iosDlPushLayer(23);

    ::manager::glBegin(8);
    ::manager::glBlendFunc(5, 6);
    glEnd();

    glColor4fv(ringColor);

    if (innerRadius == 0.0f) {
        // Simple single-wall cylinder: top ring, then bottom ring.
        ::manager::glBegin(6);
        glVertex3f(0.0f, height, 0.0f);
        if (negAngle < posAngle) {
            for (float a = negAngle; a < posAngle; a += kStep) {
                ::kernel::iosGetSinCosf(sc, a);
                const float p[4] = {sc[1] * outerRadius, height, sc[0] * outerRadius, 1.0f};
                glVertex3fv(p);
            }
        }
        ::kernel::iosGetSinCosf(sc, posAngle);
        {
            const float p[4] = {sc[1] * outerRadius, height, sc[0] * outerRadius, 1.0f};
            glVertex3fv(p);
        }
        glEnd();

        ::manager::glBegin(6);
        glVertex3f(0.0f, -height, 0.0f);
        if (negAngle < posAngle) {
            for (float a = negAngle; a < posAngle; a += kStep) {
                ::kernel::iosGetSinCosf(sc, a);
                const float p[4] = {sc[1] * outerRadius, -height, sc[0] * outerRadius, 1.0f};
                glVertex3fv(p);
            }
        }
        ::kernel::iosGetSinCosf(sc, posAngle);
        {
            const float p[4] = {sc[1] * outerRadius, -height, sc[0] * outerRadius, 1.0f};
            glVertex3fv(p);
        }
        glEnd();
    } else {
        // Double-walled pillar: top strip (inner/outer alternating), bottom strip.
        ::manager::glBegin(5);
        if (negAngle < posAngle) {
            for (float a = negAngle; a < posAngle; a += kStep) {
                ::kernel::iosGetSinCosf(sc, a);
                const float pIn[4] = {sc[1] * innerRadius, height, sc[0] * innerRadius, 1.0f};
                const float pOut[4] = {sc[1] * outerRadius, height, sc[0] * outerRadius, 1.0f};
                glVertex3fv(pIn);
                glVertex3fv(pOut);
            }
        }
        ::kernel::iosGetSinCosf(sc, posAngle);
        {
            const float pIn[4] = {sc[1] * innerRadius, height, sc[0] * innerRadius, 1.0f};
            const float pOut[4] = {sc[1] * outerRadius, height, sc[0] * outerRadius, 1.0f};
            glVertex3fv(pIn);
            glVertex3fv(pOut);
        }
        glEnd();

        ::manager::glBegin(5);
        if (negAngle < posAngle) {
            for (float a = negAngle; a < posAngle; a += kStep) {
                ::kernel::iosGetSinCosf(sc, a);
                const float pIn[4] = {sc[1] * innerRadius, -height, sc[0] * innerRadius, 1.0f};
                const float pOut[4] = {sc[1] * outerRadius, -height, sc[0] * outerRadius, 1.0f};
                glVertex3fv(pIn);
                glVertex3fv(pOut);
            }
        }
        ::kernel::iosGetSinCosf(sc, posAngle);
        {
            const float pIn[4] = {sc[1] * innerRadius, -height, sc[0] * innerRadius, 1.0f};
            const float pOut[4] = {sc[1] * outerRadius, -height, sc[0] * outerRadius, 1.0f};
            glVertex3fv(pIn);
            glVertex3fv(pOut);
        }
        glEnd();
    }

    glColor4fv(wallColor);

    ::manager::glBegin(5);
    if (angle > -kPi && angle < kPi) {
        const float sinB = sc[1];
        const float cosB = sc[0];
        const float innerTop[4] = {sinB * innerRadius, height, cosB * innerRadius, 1.0f};
        const float outerTop[4] = {sinB * outerRadius, height, cosB * outerRadius, 1.0f};
        const float innerBottom[4] = {sinB * innerRadius, -height, cosB * innerRadius, 1.0f};
        const float outerBottom[4] = {sinB * outerRadius, -height, cosB * outerRadius, 1.0f};
        glVertex3f(innerTop[0], innerTop[1], innerTop[2]);
        glVertex3f(outerTop[0], outerTop[1], outerTop[2]);
        glVertex3f(innerBottom[0], innerBottom[1], innerBottom[2]);
        glVertex3f(outerBottom[0], outerBottom[1], outerBottom[2]);
    }
    glEnd();

    // Outer connecting wall (always drawn).
    ::manager::glBegin(5);
    if (negAngle < posAngle) {
        for (float a = negAngle; a < posAngle; a += kStep) {
            ::kernel::iosGetSinCosf(sc, a);
            glVertex3f(sc[1] * outerRadius, height, sc[0] * outerRadius);
            glVertex3f(sc[1] * outerRadius, -height, sc[0] * outerRadius);
        }
    }
    ::kernel::iosGetSinCosf(sc, posAngle);
    {
        glVertex3f(sc[1] * outerRadius, height, sc[0] * outerRadius);
        glVertex3f(sc[1] * outerRadius, -height, sc[0] * outerRadius);
    }
    glEnd();

    // Inner connecting wall (only when the pillar is double-walled).
    if (innerRadius > 0.0f) {
        ::manager::glBegin(5);
        if (negAngle < posAngle) {
            for (float a = negAngle; a < posAngle; a += kStep) {
                ::kernel::iosGetSinCosf(sc, a);
                glVertex3f(sc[1] * innerRadius, height, sc[0] * innerRadius);
                glVertex3f(sc[1] * innerRadius, -height, sc[0] * innerRadius);
            }
        }
        ::kernel::iosGetSinCosf(sc, posAngle);
        {
            glVertex3f(sc[1] * innerRadius, height, sc[0] * innerRadius);
            glVertex3f(sc[1] * innerRadius, -height, sc[0] * innerRadius);
        }
        glEnd();
    }

    ::kernel::iosDlPopLayer();
}

// GAMECORE .bss 0x4020FA08 (sect 11 0x4020FA00 + 8); updateVuColiDispWork reads the same block.
// RETAIL layout: the collision finder at +0x8 is 0x14 bytes, so the flag after it is +0x1C.
struct VuColiDispWork {
    uint32_t _pad0[2];    // +0x00
    uint32_t count1;      // +0x08
    uint32_t count2;      // +0x0c
    uint32_t relyNumber;  // +0x10
    uint32_t entryArray;  // +0x14, PS2 address
    uint32_t linkArray;   // +0x18
    uint32_t enableFlag;  // +0x1C
};
static_assert(sizeof(VuColiDispWork) == 8 + sizeof(::manager::CollisionFinder) + 4);

// Exact port of dispVuColiDispWork (RETAIL GAMECORE 0x4010E6D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010DF40 -- collision finder offsets (VuColiDispWork); microcode index 7 (retail table)
// UPGRADED: mods -- dispVuColiDispWork is hookable
inline void dispVuColiDispWork() {
    AOM_MOD_HOOK(dispVuColiDispWork);
    VuColiDispWork* const work =
        ::kernel::ps2mem::ps2ptr<VuColiDispWork>(static_cast<std::uint32_t>(cell::gamecore::vuColiDispWork));
    if (work->enableFlag == 0) {  // 4010df6c lw v1,24(s0); retail +0x1C
        return;
    }

    // Allocate render mode setup buffer
    ::kernel::iosDlPushLayer(0x17);

    // Count valid entries (min of two counts)
    int maxCount = (work->count1 < work->count2) ? work->count1 : work->count2;

    if (maxCount <= 0) {
        ::kernel::iosDlPopLayer();  // flush and return
        return;
    }

    int validCount = 0;
    uint8_t* const entryBase = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(work->entryArray));
    for (int i = 0; i < maxCount; i++) {
        if (*reinterpret_cast<uint32_t*>(entryBase + i * 8) != 0) {  // 0x4010dfa8 lw v1,0(a0)
            validCount++;
        }
    }

    if (validCount <= 0) {
        ::kernel::iosDlPopLayer();  // flush and return
        return;
    }

    // Allocate output buffer (0x30 bytes per valid entry)
    void* outputBuffer = reinterpret_cast<void*>(::manager::ptclDisplayListGet(validCount));
    if (outputBuffer == nullptr) {
        ::kernel::iosDlPopLayer();  // flush and return
        return;
    }

    // Process each valid collision entry.  0x4010dff4 `lw v0,16(s5)` reloads the array base
    // each iteration and 0x4010dff8 `sll a0,s0,3` re-derives the 8-byte-strided slot.
    uint8_t* outPtr = reinterpret_cast<uint8_t*>(outputBuffer);
    for (int i = 0; i < maxCount; i++) {
        uint8_t* const entry = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(work->entryArray)) + i * 8;
        if (*reinterpret_cast<uint32_t*>(entry) != 0) {                            // 0x4010e000 lw v1,0(a0)
            ::manager::dispVuCollisionDB(reinterpret_cast<const int32_t*>(entry),  // 0x4010E010
                                         reinterpret_cast<int32_t*>(outPtr));
            outPtr += 0x30;  // Advance by 48 bytes per entry
        }
    }

    // The stack frame this tail uses: sp+0x00..0x0F is MEMSET to 0, sp+0x10..0x1F receives
    // the 16-byte constant, sp+0x20 is the matrix iosUnitMatrix fills.
    float zeroBlock[4];  // sp+0x00..0x0F
    float constCopy[4];  // sp+0x10..0x1F
    std::memset(zeroBlock, 0, 0x10);

    std::memcpy(constCopy, reinterpret_cast<const void*>(&vuColiDispConstVec()), 16);

    // 0x4010e060 `swc1 f20,12(sp)` -- f20 = 1.0f lands at sp+0x0C, inside the MEMSET block,
    // NOT in the constant copy.  (It sits in the always-executed delay slot of the jal
    // below.)
    zeroBlock[3] = 1.0f;

    float transformedMatrix[16];  // sp+0x20
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(transformedMatrix));

    // Begin render batch
    ::manager::ptclDisplayListPut(validCount);

    ::manager::transMicroCode(7);

    // Get render state (returns float in f13)
    ::manager::ptclmanBegin();

    // Set render parameters (mode 2, both params = 1.0)
    // (alpha1, alpha2, blendMode) -- was (blendMode, alpha1, alpha2).
    ::manager::ptclmanBuildMatPacket(1.0f, 1.0f, 2);

    ::manager::ptclmanBuildEnvPacket(1.0f, constCopy, 8, transformedMatrix, 0, 0);

    // Submit draw batch
    ::manager::ptclmanBuildVtxPacket(outputBuffer, validCount);  // jal 0x4021D8C8

    // End render batch
    ::manager::ptclmanEnd();

    // Flush rendering
    ::kernel::iosDlPopLayer();
}

// UNRECOVERABLE: the GPR a1=1 set immediately before each DebugDispRadiusIndicator tail/plain
// call has no slot in its only in-tree declaration (pos, f12..f15 -- derived from a DIFFERENT
// call site, DebugDispObjectStatus, which sets a1 = 1 too). The callee's body is itself
// UNRECOVERABLE (external debug module absent, sym.addr=0x00000000), so nothing observable
// depends on it; dropped here rather than inventing a second overload for one GPR.
// Exact port of dispgpinfo (PREVIEW GAMECORE 0x40107110)
// UPGRADED: mods -- dispgpinfo is hookable
inline void dispgpinfo(const char* label, int32_t geoHandle, float r, float g, float b) {
    AOM_MOD_HOOK(dispgpinfo, label, geoHandle, r, g, b);
    float pos1[4];
    ::manager::GetGeometryPointerPosition(
        pos1, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoHandle)));

    alignas(16) float ctx[16] = {};  // sp+0x10..0x4F
    const int32_t ok = ::manager::iosInitKPrintfContext3D(ctx, pos1, /*alpha*/ 0, /*dynamics*/ 1, r, g, b, /*a*/ 1.0f);
    if (ok != 0) {
        kprintfContextCentering(ctx, "%s\n", label);
    }

    glColor4f(r, g, b, 1.0f);

    float pos2[4];
    ::manager::GetGeometryPointerPosition(
        pos2, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoHandle)));
    ::gamecore::DebugDispRadiusIndicator(pos2, 0x1.999998p-4f /*0x3DCCCCCC, ~0.1f*/, 0.0f, 0.0f, 0.0f);
    ::gamecore::DebugDispRadiusIndicator(pos2, 0x1.eb851ep-6f /*0x3CF5C28F, ~0.03f*/, 0.0f, 0.0f, 0.0f);
}

inline void DebugDispPosition(void* posData, float scale) {
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    ::gamecore::DebugDispRadiusIndicator(posData, scale, 0.0f, 0.0f, 0.0f);
}

inline void DebugDispPositionColor(void* posData, const float* colorRGBA, float scale) {
    glColor4f(colorRGBA[0], colorRGBA[1], colorRGBA[2], colorRGBA[3]);
    ::gamecore::DebugDispRadiusIndicator(posData, scale, 0.0f, 0.0f, 0.0f);
}

// Exact port of updateAudioVisualEffectChannels (PREVIEW GAMECORE 0x401AACE8)
// Name invented: not in the binary
// UPGRADED: mods -- updateAudioVisualEffectChannels is hookable
inline void updateAudioVisualEffectChannels(float param1_f12, float param2_f13) {
    AOM_MOD_HOOK(updateAudioVisualEffectChannels, param1_f12, param2_f13);
    uint32_t s0, s1, s2;      // GPR registers
    float clampedRatio, f21;  // FP registers

    // Entry: save param2 to f21, check early-exit flag (401aace8-401aad10):
    f21 = param2_f13;                               // mov.s f21,f13 (401aacf8)
    uint32_t earlyExitFlag = swordFxCleanupDone();  // lw v1,0x4020a450 (401aacf0)
    if (earlyExitFlag != 0) {                       // bne v1,zero,0x401aaffc (401aad0c)
        return;                                     // b 0x401aaffc (401aad0c)
    }

    // Clamp param1 to [0.0, 1.0] -> f20 (401aad14-401aad40):
    clampedRatio = 0.0f;      // mtc1 zero,f0 (401aad14)
    if (param1_f12 < 0.0f) {  // c.olt.s f12,f20 (401aad1c)
        // param1 < 0, clamp to 0
    } else {
        constexpr float k1 = 1.0f;  // 0x3f800000 (401aad28)
        clampedRatio = k1;          // mov.s f20,f0 (401aad30)
        if (k1 < param1_f12) {      // c.olt.s f0,f12 (401aad34)
            // param1 > 1, keep f20=1.0
        } else {
            clampedRatio = param1_f12;  // mov.s f20,f12 (401aad3c)
        }
    }

    // Calculate blend value for channel 1 (401aad40-401aada4):
    constexpr float k1_0 = 1.0f;             // 0x3f800000 (401aad44)
    constexpr float k0_8 = 0x1.999998p-1f;   // 0x3f4ccccc (401aad54)
    constexpr float k1_25 = 0x1.4p+0f;       // 0x3fa00000 (401aad60)
    constexpr float k0_15 = 0x1.333332p-3f;  // 0x3E199999 (401aad68)
    constexpr float kPi = 0x1.921fb4p+1f;    // 0x40490FDA (401aadbc/c0)
    constexpr float k0_25 = 0x1.0p-2f;       // 0x3E800000 (401aadac)

    float blend1 = (k1_0 - clampedRatio) * k0_8;  // (1-f20)*0.8 (401aad5c-401aad7c)
    blend1 = blend1 * (k1_25 * f21);              // *1.25*f21 (401aad78)
    blend1 = blend1 + k0_15;                      // +0.15 (401aad84)

    // Clamp blend1 to [0.0, 1.0] (401aad88-401aada4):
    if (blend1 < 0.0f) {
        blend1 = 0.0f;
    } else if (blend1 > 1.0f) {
        blend1 = 1.0f;
    }

    avEffectBlend1() = blend1;  // swc1 f2,0x4020a4ec (401aada4)

    // Calculate angle and call iosGetSinf (401aadac-401aaddc):
    s0 = cell::gamecore::avEffectBlend1;           // addiu s0,s0,-23316 (401aada8)
    float angle1 = blend1 * k0_25 * kPi;           // blend1 * 0.25 * pi (401aadc8 then 401aadd0)
    float sinVal1 = ::kernel::iosGetSinf(angle1);  // jal 0x40010f28 (401aadd0)
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(s0)) = sinVal1;  // swc1 f0,0(s0) (401aadec)

    // Delta calculation with threshold clamping (401aaddc-401aae7c):
    uint32_t stateBase = cell::gamecore::avEffectPrev1;  // addiu v0,s1,-23308 (401aadd4)
    float prevVal1 =
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(stateBase));  // lwc1 f1,0(v0) (401aaddc)
    float delta1 = sinVal1 - prevVal1;                                            // sub.s f1,f0,f1 (401aade4)

    constexpr float kNegThresh = -0x1.999998p-4f;  // 0xBDCCCCCC (401aadf0)
    constexpr float kPosThresh = 0x1.999998p-4f;   // 0x3DCCCCCC (401aae10)

    if (delta1 < 0.0f) {
        if (delta1 < kNegThresh) {
            delta1 = kNegThresh;  // clamp to -0.1 (401aae38)
        }
    } else if (kPosThresh < delta1) {
        delta1 = kPosThresh;  // clamp to +0.1 (401aae68)
    }

    float newVal1 = prevVal1 + delta1;  // add.s f0,f0,f1 (401aae74/401aae78)
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(stateBase)) = newVal1;  // swc1 f0,0(v0) (401aae78)

    // Conditional calls to sound function (401aae80-401aaea8):
    s2 = cell::gamecore::swordSeCache;              // addiu v0,s2,-23336 (401aae84)
    uint32_t soundHandle1 = ::swordBossSeHandle();  // lw a0,8(s0) (401aae84)
    if (soundHandle1 != 0) {                        // beql a0,zero,... (401aae88)
        ::manager::seSetVol(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(soundHandle1)),
                            newVal1);  // jal 0x400d1708 (401aae90)
    }

    uint32_t soundHandle2 = ::swordWeakSeHandle();  // lw a0,12(s0) (401aae98)
    if (soundHandle2 != 0) {                        // beq a0,zero,... (401aae9c)
        ::manager::seSetVol(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(soundHandle2)),
                            newVal1);  // jal 0x400d1708 (401aaea4)
    }

    // Second channel calculation (similar to first, 401aaeac-401aafe4):
    float blend2 = clampedRatio * k0_8;  // f20*0.8 (401aaec8-401aaee0)
    blend2 = blend2 * (k1_25 * f21);     // *1.25*f21 (401aaed8)
    blend2 = blend2 + k0_15;             // +0.15 (401aaecc/d0, 401aaee4)

    // Clamp blend2 to [0.0, 1.0] (401aaee8-401aaf08):
    if (blend2 < 0.0f) {
        blend2 = 0.0f;
    } else if (blend2 > 1.0f) {
        blend2 = 1.0f;
    }

    avEffectBlend2() = blend2;  // swc1 f0,0(v0) (401aaf08)

    // Second angle/sine calculation (401aaf0c-401aaf34):
    s0 = cell::gamecore::avEffectBlend2;                                         // addiu s0,s0,-23320 (401aaf0c)
    float angle2 = blend2 * k0_25 * kPi;                                         // 401aaf10 lui 0x3e80 (0.25),
                                                                                 // 401aaf1c/20 lui/ori 0x40490FDA (pi)
    float sinVal2 = ::kernel::iosGetSinf(angle2);                                // jal 0x40010f28 (401aaf2c)
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(s0)) = sinVal2;  // swc1 f0,0(s0) (401aaf50)

    // Second delta calculation (401aaf34-401aafe0):
    uint32_t stateBase2 = cell::gamecore::avEffectPrev2;  // addiu v0,v1,-23312 (401aaf38)
    float prevVal2 =
        *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(stateBase2));  // lwc1 f1,0(v0) (401aaf40)
    float delta2 = sinVal2 - prevVal2;                                             // sub.s f1,f0,f1 (401aaf44)

    if (delta2 < 0.0f) {
        if (delta2 < kNegThresh) {
            delta2 = kNegThresh;  // 401aafa0
        }
    } else if (kPosThresh < delta2) {
        delta2 = kPosThresh;  // 401aafd0
    }

    float newVal2 = prevVal2 + delta2;  // add.s f0,f0,f1 (401aafdc/401aafe0)
    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(stateBase2)) = newVal2;  // swc1 f0,0(v0) (401aafe0)

    // Final conditional call (401aafe4-401aaff8):
    uint32_t soundHandle3 = ::swordSeHandle();  // lw a0,4(v0) (401aafe8)
    if (soundHandle3 != 0) {                    // beq a0,zero,... (401aafec)
        ::manager::seSetVol(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(soundHandle3)),
                            newVal2);  // jal 0x400d1708 (401aaff4)
    }

    // Epilogue: restore registers and return (401aaffc-401ab018)
    return;
}

}  // namespace render
