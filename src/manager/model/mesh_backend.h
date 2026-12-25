#pragma once

#include <bgfx/bgfx.h>
#include "../render/gl.h"
#include "../../kernel/render/render_backend.h"
#include "../../kernel/isys/isys_backend.h"

#include <cstdint>
#include <vector>

namespace manager {

// Debug line rendering system
// The PS2 version uses display list chains. We use simple transient vertex buffers.
constexpr int MAX_DEBUG_LINE_OBJECTS = 26;  // 0x1a from lineObjectInit loop

struct LineVertex {
    float x, y, z;
    uint32_t color;
};

struct LineObject {
    std::vector<LineVertex> vertices;
    float matrix[16] = {};  // model transform
    bool hasMatrix = false;
    bool active = false;
    uint32_t color = 0xffffffff;  // default white

    void setMatrix(const float* mtx) {
        for (int i = 0; i < 16; i++)
            matrix[i] = mtx[i];
        hasMatrix = true;
    }

    void addLine(float x0, float y0, float z0, float x1, float y1, float z1, uint32_t col) {
        vertices.push_back({x0, y0, z0, col});
        vertices.push_back({x1, y1, z1, col});
    }

    void clear() { vertices.clear(); }
};

struct MeshBackend {
    bgfx::ProgramHandle colorProgram = BGFX_INVALID_HANDLE;

    // Debug line objects (from lineObjectInit)
    LineObject lineObjects[MAX_DEBUG_LINE_OBJECTS];

    // Line vertex layout
    bgfx::VertexLayout lineLayout;

    bool initialized = false;

    void init(bgfx::ProgramHandle colorProg) {
        colorProgram = colorProg;

        lineLayout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();

        initialized = true;
    }
};

// Global mesh backend instance
inline MeshBackend& getMeshBackend() {
    static MeshBackend instance;
    return instance;
}

// ============================================================================
// PS2 Hardware Connector Stubs (call backend methods above)
// ============================================================================

inline void meshTransMatrix(const float* /*matrix*/) {
    // The transform reaches the GPU through bgfx::setTransform per draw call, not through a
    // VIF UNPACK into VU1 memory.
}

inline void meshTransLightMatrix(const float* matrix) {
    // Lighting calculated in vertex shader
    (void)matrix;
}

}  // namespace manager

#include "mesh_free.h"

#include "../debug/debug_line_object.h"
#include "line_object_create_delete.h"
#include "mesh_includes.h"
#include "../model/model_displaylist_init.h"
#include "../model/model_init_dispatch.h"
// === end transitional wrapper ===
