#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/render/ios_gs.h"  // ::kernel::getDrawScreenWidth / getDrawScreenHeight
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
void glZOffset(float value);
void glEnable(int cap);
void glDisable(int cap);
void glColor4f(float r, float g, float b, float a);
void glVertex3fv(const float* v);

namespace kernel {
void iosDlPushLayer(int32_t layer);
int32_t iosDlPopLayer();
}

namespace manager {

extern int32_t cameraResetSw;
extern int32_t subObjDispSw;

int32_t glBegin(int32_t primType);
void glTexCoord2f(float u, float v);

extern "C" {
void reflectionGsBlitSetup(void);
}

extern int32_t DldSysUndefSymbol;

// Exact port of dispSkinReflection (RETAIL MANAGER 0x40279758)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402714B8 -- 0x34-byte node with a per-node blend weight at +0x30 (lerp factor and alpha divisor), UVs scaled by the draw-screen size, alpha clamp after the cull tests
// UPGRADED: mods -- dispSkinReflection is hookable
// a0 = GetLayoutClass(DispLayoutObjModel a0), a1 = character class, a2 = layout class.
extern "C" inline void dispSkinReflection(int64_t camLayoutAddr, int64_t charaAddr, int64_t layoutAddr) {
    AOM_MOD_HOOK(dispSkinReflection, camLayoutAddr, charaAddr, layoutAddr);
    ::manager::CharacterClass* const charaClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaAddr));
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutAddr));
    using namespace vu0;
    auto W = [](uint32_t a) -> uint32_t {
        return *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(a));
    };
    auto F = [](uint32_t a) -> float { return *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(a)); };
    auto H = [](uint32_t a) -> int32_t {
        return *::kernel::ps2mem::ps2ptr<const int16_t>(static_cast<std::uint32_t>(a));
    };

    ::manager::LayoutClass* const ctx =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(camLayoutAddr));
    ::manager::CharacterClass* const chara = charaClass;
    ::manager::LayoutClass* const layout = layoutClass;

    const uint32_t slot = chara->classDef + offsetof(::manager::CharacterClassDef, skinReflectionRef);
    const uint32_t packed = W(slot);
    uint32_t res = (packed & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                       ? W(slot - (packed & ::kernel::ps2mem::kBackRefOffsetMask))
                       : 0;
    int32_t count = 0;
    if (res != 0 && res != static_cast<uint32_t>(DldSysUndefSymbol))
        count = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->count);
    res = (packed & ::kernel::ps2mem::kBackRefOffsetMask) != 0
              ? W(slot - (packed & ::kernel::ps2mem::kBackRefOffsetMask))
              : 0;
    uint32_t node = 0;
    if (res != 0 && res != static_cast<uint32_t>(DldSysUndefSymbol))
        node = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->dataAdrs +
               ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->type->recordSize;

    const ::kernel::Mat4* const viewMtx = ctx->nodeMatrices40.get();
    ::glEnable(0);
    ::glEnable(20);
    ::glDisable(2);
    ::glEnable(3);
    ::glDisable(8);
    int32_t remaining = count - 1;
    ::glLoadMatrixf(::UnitMatrix);
    ::kernel::iosDlPushLayer(23);
    reflectionGsBlitSetup();
    ::glZOffset(0x1.0cccccp+0f);  // 0x3F866666

    const ::kernel::Mat4* const restMtx = layout->nodeMatrices4.get();
    const ::kernel::Mat4* const boneMtx = layout->nodeMatrices20.get();
    if (count != 0) {
        constexpr float kCull = 0x1.0624dcp-10f;  // 0x3A83126E
        const vec4f row3 = VF00;
        do {
            const vec4f p1 = {F(node + 12), F(node + 16), F(node + 20), 1.0f};
            const vec4f p2 = {F(node + 36), F(node + 40), F(node + 44), 1.0f};
            const int32_t b1 = H(node + 8);
            const int32_t b2 = H(node + 32);

            const vec4f scale = load(layout->scale);
            vec4f q1 = p1;
            q1.x *= scale.x;
            q1.y *= scale.y;
            q1.z *= scale.z;
            vec4f q2 = p2;
            q2.x *= scale.x;
            q2.y *= scale.y;
            q2.z *= scale.z;

            const vec4f v0 = load(viewMtx->m[0]);
            const vec4f v1 = load(viewMtx->m[1]);
            const vec4f v2 = load(viewMtx->m[2]);
            const vec4f v3 = load(viewMtx->m[3]);

            // Each bone: transpose the 3x3 (pextlw/pextuw/pcpyld/pcpyud against vf0) and rotate -t
            // through it, the inverse of a rigid matrix; then view * inverse * q.
            for (int k = 0; k < 2; ++k) {
                const ::kernel::Mat4& m = boneMtx[k == 0 ? b1 : b2];
                const vec4f r0 = load(m.m[0]);
                const vec4f r1 = load(m.m[1]);
                const vec4f r2 = load(m.m[2]);
                const vec4f t = load(m.m[3]);
                const vec4f n = {t.x * -1.0f, t.y * -1.0f, t.z * -1.0f, 0.0f};
                const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
                const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
                const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
                vec4f c3 = mat4_mul_vec4(c0, c1, c2, row3, n);
                c3.w = 0.0f;
                c3.w = c3.w + VF00.w;
                vec4f& q = (k == 0) ? q1 : q2;
                q = mat4_mul_vec4(c0, c1, c2, c3, q);
                q = mat4_mul_vec4(v0, v1, v2, v3, q);
            }

            auto restTimes = [&](int32_t bone, const vec4f& p) {
                const ::kernel::Mat4& m = restMtx[bone];
                return mat4_mul_vec4(load(m.m[0]), load(m.m[1]), load(m.m[2]), load(m.m[3]), p);
            };
            const vec4f restPos1 = restTimes(b1, p1);
            const vec4f restPos2 = restTimes(b2, p2);

            auto distSq = [](const vec4f& a, const vec4f& b) {
                const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
                return (dx * dx + dy * dy) + dz * dz;
            };
            const float dist1 = distSq(restPos1, q1);
            const float rad1 = F(node + 0);
            const float ratio1 = ps2_div(rad1 * rad1, dist1);
            const float dist2 = distSq(restPos2, q2);
            const float rad2 = F(node + 24);
            const float ratio2 = ps2_div(rad2 * rad2, dist2);
            if (ratio1 < kCull && ratio2 < kCull)
                continue;
            if (dist1 < kCull && dist2 < kCull)
                continue;

            float uv1[4];
            float uv2[4];
            ::manager::iosgluGetViewCoordPosition(uv1, &restPos1.x);
            const float weight = F(node + 48);
            auto toTexel = [](float* uv) {
                const int32_t halfW = ::kernel::getDrawScreenWidth() / 2;
                const int32_t w = ::kernel::getDrawScreenWidth();
                uv[0] = ps2_div((uv[0] + static_cast<float>(halfW)) * 256.0f, static_cast<float>(w));
                const int32_t halfH = ::kernel::getDrawScreenHeight() / 2;
                const int32_t h = ::kernel::getDrawScreenHeight();
                uv[1] = ps2_div((uv[1] + static_cast<float>(halfH)) * 256.0f, static_cast<float>(h));
                return uv[0] < 0.0f || uv[1] < 0.0f || 256.0f <= uv[0] || 256.0f <= uv[1];
            };
            if (toTexel(uv1))
                continue;
            ::manager::iosgluGetViewCoordPosition(uv2, &restPos2.x);
            if (toTexel(uv2))
                continue;

            const float invWeight = ps2_div(1.0f, weight);
            float alpha1 = ps2_sqrt(ratio1) * invWeight;
            float alpha2 = ps2_sqrt(ratio2) * invWeight;

            auto lerp = [](const vec4f& a, const vec4f& b, float k) {
                const float rest = VF00.w - k;
                return vec4f{a.x * k + b.x * rest, a.y * k + b.y * rest, a.z * k + b.z * rest, a.w};
            };
            const vec4f m1 = lerp(restPos1, q1, weight);
            const vec4f m2 = lerp(restPos2, q2, weight);
            const vec4f h1 = lerp(restPos1, m1, 0.5f);
            const vec4f h2 = lerp(restPos2, m2, 0.5f);

            if (!(alpha1 <= 1.0f))
                alpha1 = 1.0f;
            if (!(alpha2 <= 1.0f))
                alpha2 = 1.0f;

            ::manager::glBegin(5);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha1);
            ::manager::glTexCoord2f(uv1[0], uv1[1]);
            ::glVertex3fv(&restPos1.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha2);
            ::manager::glTexCoord2f(uv2[0], uv2[1]);
            ::glVertex3fv(&restPos2.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha1);
            ::manager::glTexCoord2f(uv1[0], uv1[1]);
            ::glVertex3fv(&h1.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha2);
            ::manager::glTexCoord2f(uv2[0], uv2[1]);
            ::glVertex3fv(&h2.x);
            ::glEnd();

            ::manager::glBegin(5);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha1);
            ::manager::glTexCoord2f(uv1[0], uv1[1]);
            ::glVertex3fv(&h1.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha2);
            ::manager::glTexCoord2f(uv2[0], uv2[1]);
            ::glVertex3fv(&h2.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha1 * 0.0f);
            ::manager::glTexCoord2f(uv1[0], uv1[1]);
            ::glVertex3fv(&m1.x);
            ::glColor4f(0.5f, 0.5f, 0.5f, alpha2 * 0.0f);
            ::manager::glTexCoord2f(uv2[0], uv2[1]);
            ::glVertex3fv(&m2.x);
            ::glEnd();
        } while (node += 0x34, --remaining != -1);
    }

    ::glZOffset(1.0f);
    ::glDisable(0);
    ::glDisable(20);
    ::glEnable(2);
    ::glEnable(3);
    ::glDisable(8);
    ::kernel::iosDlPopLayer();
}

}  // namespace manager
