#pragma once

#include "../../debug/debug_hooks_backend.h"
#include <bgfx/bgfx.h>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "../../kernel/render/render_backend.h"

namespace manager {

// Pack RGBA floats (0-255 or 0-1 scale) into ABGR uint32 for bgfx
inline uint32_t debugColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);
}

// Unpack PS2 color int32 (0x00BBGGRR or packed format) to ABGR uint32
inline uint32_t debugColorFromPS2(int32_t ps2color) {
    uint8_t r = static_cast<uint8_t>((ps2color >> 0) & 0xFF);
    uint8_t g = static_cast<uint8_t>((ps2color >> 8) & 0xFF);
    uint8_t b = static_cast<uint8_t>((ps2color >> 16) & 0xFF);
    uint8_t a = static_cast<uint8_t>((ps2color >> 24) & 0xFF);
    if (a == 0)
        a = 255;  // PS2 often uses 0 alpha for opaque debug colors
    return debugColor(r, g, b, a);
}

struct DebugVertex {
    float x, y, z;
    uint32_t color;

    static bgfx::VertexLayout layout;
    static void initLayout() {
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
    }
    static bool layoutInitialized;
    static void ensureLayout() {
        if (!layoutInitialized) {
            initLayout();
            layoutInitialized = true;
        }
    }
};

// Inline storage for static members (C++17)
inline bgfx::VertexLayout DebugVertex::layout;
inline bool DebugVertex::layoutInitialized = false;

struct DebugDraw {
    static constexpr int MAX_VERTICES = 65536;

    DebugVertex vertices[MAX_VERTICES];
    int count = 0;
    bool active = false;

    // Start a new debug draw frame
    void begin() {
        count = 0;
        active = true;
    }

    // Add a single line segment
    void line(const float* a, const float* b, uint32_t color) {
        if (count + 2 > MAX_VERTICES)
            return;
        vertices[count++] = {a[0], a[1], a[2], color};
        vertices[count++] = {b[0], b[1], b[2], color};
    }

    // Add a line from individual coordinates
    void line(float ax, float ay, float az, float bx, float by, float bz, uint32_t color) {
        if (count + 2 > MAX_VERTICES)
            return;
        vertices[count++] = {ax, ay, az, color};
        vertices[count++] = {bx, by, bz, color};
    }

    // Draw a wireframe box defined by center, half-extents, and rotation quaternion.
    // PS2 original: quat→matrix, transform 8 corners, draw 12 edges.
    void box(const float* center, const float* halfExt, const float* quat, uint32_t color) {
        // Build rotation matrix from quaternion (IJKS order)
        float qi = quat[0], qj = quat[1], qk = quat[2], qs = quat[3];
        float ii = qi * qi, jj = qj * qj, kk = qk * qk;
        float ij = qi * qj, ik = qi * qk, jk = qj * qk;
        float si = qs * qi, sj = qs * qj, sk = qs * qk;
        // Rotation matrix columns (right, up, forward)
        float rx = 1 - 2 * (jj + kk), ry = 2 * (ij + sk), rz = 2 * (ik - sj);
        float ux = 2 * (ij - sk), uy = 1 - 2 * (ii + kk), uz = 2 * (jk + si);
        float fx = 2 * (ik + sj), fy = 2 * (jk - si), fz = 1 - 2 * (ii + jj);

        float hx = halfExt[0], hy = halfExt[1], hz = halfExt[2];
        float cx = center[0], cy = center[1], cz = center[2];

        // 8 corners: all combinations of ±half-extents, rotated and translated
        float corners[8][3];
        for (int i = 0; i < 8; i++) {
            float sx = (i & 1) ? hx : -hx;
            float sy = (i & 2) ? hy : -hy;
            float sz = (i & 4) ? hz : -hz;
            corners[i][0] = cx + rx * sx + ux * sy + fx * sz;
            corners[i][1] = cy + ry * sx + uy * sy + fy * sz;
            corners[i][2] = cz + rz * sx + uz * sy + fz * sz;
        }

        // 12 edges of a box
        static const int edges[12][2] = {
            {0, 1}, {2, 3}, {4, 5}, {6, 7},  // x-axis edges
            {0, 2}, {1, 3}, {4, 6}, {5, 7},  // y-axis edges
            {0, 4}, {1, 5}, {2, 6}, {3, 7},  // z-axis edges
        };
        for (int i = 0; i < 12; i++) {
            line(corners[edges[i][0]], corners[edges[i][1]], color);
        }
    }

    // Draw a wireframe sphere as 3 orthogonal circles.
    // PS2 original: generates 10-segment circles via sin/cos, transforms by quat.
    void sphere(const float* center, float radius, uint32_t color, int segments = 16) {
        float cx = center[0], cy = center[1], cz = center[2];
        float step = 6.283185307f / static_cast<float>(segments);

        // XY circle (around Z axis)
        for (int i = 0; i < segments; i++) {
            float a0 = step * i, a1 = step * (i + 1);
            line(cx + radius * cosf(a0), cy + radius * sinf(a0), cz, cx + radius * cosf(a1), cy + radius * sinf(a1), cz,
                 color);
        }
        // XZ circle (around Y axis)
        for (int i = 0; i < segments; i++) {
            float a0 = step * i, a1 = step * (i + 1);
            line(cx + radius * cosf(a0), cy, cz + radius * sinf(a0), cx + radius * cosf(a1), cy, cz + radius * sinf(a1),
                 color);
        }
        // YZ circle (around X axis)
        for (int i = 0; i < segments; i++) {
            float a0 = step * i, a1 = step * (i + 1);
            line(cx, cy + radius * cosf(a0), cz + radius * sinf(a0), cx, cy + radius * cosf(a1), cz + radius * sinf(a1),
                 color);
        }
    }

    // Draw a wireframe cylinder between base and top positions.
    // PS2 original: two circles + 4 connecting lines.
    void cylinder(const float* base, const float* top, float radius, uint32_t color, int segments = 16) {
        // Compute cylinder axis
        float ax = top[0] - base[0], ay = top[1] - base[1], az = top[2] - base[2];
        float len = sqrtf(ax * ax + ay * ay + az * az);
        if (len < 1e-6f)
            return;
        ax /= len;
        ay /= len;
        az /= len;

        // Build orthonormal basis (axis, right, up)
        float rx, ry, rz;
        if (fabsf(ay) < 0.99f) {
            // Cross with world Y
            rx = az;
            ry = 0.0f;
            rz = -ax;
        } else {
            // Cross with world X
            rx = 0.0f;
            ry = -az;
            rz = ay;
        }
        float rlen = sqrtf(rx * rx + ry * ry + rz * rz);
        rx /= rlen;
        ry /= rlen;
        rz /= rlen;
        // Up = axis cross right
        float ux = ay * rz - az * ry;
        float uy = az * rx - ax * rz;
        float uz = ax * ry - ay * rx;

        float step = 6.283185307f / static_cast<float>(segments);
        float prevBx, prevBy, prevBz, prevTx, prevTy, prevTz;

        for (int i = 0; i <= segments; i++) {
            float angle = step * i;
            float c = cosf(angle) * radius, s = sinf(angle) * radius;
            float bx = base[0] + rx * c + ux * s;
            float by = base[1] + ry * c + uy * s;
            float bz = base[2] + rz * c + uz * s;
            float tx = top[0] + rx * c + ux * s;
            float ty = top[1] + ry * c + uy * s;
            float tz = top[2] + rz * c + uz * s;

            if (i > 0) {
                line(prevBx, prevBy, prevBz, bx, by, bz, color);  // base circle
                line(prevTx, prevTy, prevTz, tx, ty, tz, color);  // top circle
            }
            // Vertical lines at 0°, 90°, 180°, 270°
            if (i < segments && (i % (segments / 4)) == 0) {
                line(bx, by, bz, tx, ty, tz, color);
            }
            prevBx = bx;
            prevBy = by;
            prevBz = bz;
            prevTx = tx;
            prevTy = ty;
            prevTz = tz;
        }
    }

    // Flush all accumulated lines to bgfx
    void submit(bgfx::ViewId viewId, bgfx::ProgramHandle program) {
        if (count < 2 || !active || AOM_DBG_ON(Hide2d))
            return;
        DebugVertex::ensureLayout();

        uint32_t numVerts = static_cast<uint32_t>(count);
        if (!bgfx::getAvailTransientVertexBuffer(numVerts, DebugVertex::layout)) {
            count = 0;
            return;
        }

        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, numVerts, DebugVertex::layout);
        std::memcpy(tvb.data, vertices, numVerts * sizeof(DebugVertex));

        // Identity transform (debug lines are in world space)
        float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        bgfx::setTransform(identity);
        bgfx::setVertexBuffer(0, &tvb);

        uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_PT_LINES |
                         BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
        bgfx::setState(state);
        AOM_DBG_DRAW(viewId, state, numVerts);
        bgfx::submit(viewId, program);

        count = 0;
    }
};

// Global debug draw instance
inline DebugDraw& debugDraw() {
    static DebugDraw instance;
    return instance;
}

}  // namespace manager
