#pragma once

#include <bgfx/bgfx.h>
#include <SDL.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>

#include "../model/nmo_backend.h"
#include "../tex/nto_backend.h"
#include "../debug/loaded_textures.h"  // manager::registerLoadedTexture (texture inspector)

namespace manager {

struct LoadedModel {
    bgfx::VertexBufferHandle vbh = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle ibh = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle texh = BGFX_INVALID_HANDLE;  // diffuse texture (NTO2), optional
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;
    float bboxMin[3], bboxMax[3];
    std::string name;
    bool valid = false;
};

struct LoadedTexture {
    bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
    uint32_t width = 0, height = 0;
    std::string name;
    bool valid = false;
};

struct LoadedStageGeo {
    std::vector<LoadedModel> models;
    std::vector<LoadedTexture> textures;
    float bboxMin[3], bboxMax[3];

    void destroy() {
        for (auto& m : models) {
            if (bgfx::isValid(m.vbh))
                bgfx::destroy(m.vbh);
            if (bgfx::isValid(m.ibh))
                bgfx::destroy(m.ibh);
            if (bgfx::isValid(m.texh))
                bgfx::destroy(m.texh);
        }
        for (auto& t : textures) {
            if (bgfx::isValid(t.handle))
                bgfx::destroy(t.handle);
        }
        models.clear();
        textures.clear();
    }
};

// bgfx vertex layout for NMO vertices
inline bgfx::VertexLayout& getNMOVertexLayout() {
    static bgfx::VertexLayout layout;
    static bool inited = false;
    if (!inited) {
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
        inited = true;
    }
    return layout;
}

// Parse a group blob TOC and iterate over contained assets.
// For each asset, calls the visitor with (name, xffData, xffSize).
template <typename Visitor> inline void iterateGroupAssets(const uint8_t* blob, size_t blobSize, Visitor&& visit) {
    if (blobSize < 4)
        return;

    uint32_t entryCount;
    std::memcpy(&entryCount, blob, 4);
    if (entryCount > 100000)
        return;  // sanity

    // TOC entries: 16 bytes each, starting at offset 4
    size_t tocEnd = 4 + static_cast<size_t>(entryCount) * 16;
    if (tocEnd > blobSize)
        return;

    // Sequential asset data blocks after TOC
    size_t pos = tocEnd;
    for (uint32_t i = 0; i < entryCount && pos + 8 <= blobSize; i++) {
        uint32_t nameLen, xffSize;
        std::memcpy(&nameLen, blob + pos, 4);
        std::memcpy(&xffSize, blob + pos + 4, 4);
        pos += 8;

        if (nameLen > 1024 || xffSize > blobSize)
            break;

        std::string name;
        if (nameLen > 0 && pos + nameLen <= blobSize) {
            name.assign(reinterpret_cast<const char*>(blob + pos), nameLen);
            // Trim null terminator
            while (!name.empty() && name.back() == '\0')
                name.pop_back();
        }
        pos += nameLen;

        const uint8_t* xffData = (pos + xffSize <= blobSize) ? blob + pos : nullptr;
        if (xffData && xffSize > 0) {
            visit(name, xffData, xffSize);
        }
        pos += xffSize;
    }
}

// Upload a parsed NMO mesh to bgfx
inline LoadedModel uploadMesh(const ParsedMesh& mesh, const std::string& name) {
    LoadedModel model;
    if (!mesh.valid)
        return model;

    auto& layout = getNMOVertexLayout();

    const bgfx::Memory* vbMem = bgfx::alloc(static_cast<uint32_t>(mesh.vertices.size() * sizeof(Vertex)));
    std::memcpy(vbMem->data, mesh.vertices.data(), vbMem->size);
    model.vbh = bgfx::createVertexBuffer(vbMem, layout);

    const bgfx::Memory* ibMem = bgfx::alloc(static_cast<uint32_t>(mesh.indices.size() * sizeof(uint32_t)));
    std::memcpy(ibMem->data, mesh.indices.data(), ibMem->size);
    model.ibh = bgfx::createIndexBuffer(ibMem, BGFX_BUFFER_INDEX32);

    model.vertexCount = static_cast<uint32_t>(mesh.vertices.size());
    model.indexCount = static_cast<uint32_t>(mesh.indices.size());
    std::memcpy(model.bboxMin, mesh.bboxMin, 12);
    std::memcpy(model.bboxMax, mesh.bboxMax, 12);
    model.name = name;
    model.valid = bgfx::isValid(model.vbh) && bgfx::isValid(model.ibh);

    return model;
}

// Upload a parsed NTO2 texture to bgfx
inline LoadedTexture uploadTexture(const ParsedTexture& tex, const std::string& name) {
    LoadedTexture result;
    if (!tex.valid || tex.width == 0 || tex.height == 0)
        return result;

    const bgfx::Memory* mem = bgfx::alloc(static_cast<uint32_t>(tex.rgba.size()));
    std::memcpy(mem->data, tex.rgba.data(), mem->size);

    result.handle =
        bgfx::createTexture2D(static_cast<uint16_t>(tex.width), static_cast<uint16_t>(tex.height), false, 1,
                              bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT, mem);

    result.width = tex.width;
    result.height = tex.height;
    result.name = name;
    result.valid = bgfx::isValid(result.handle);

    registerLoadedTexture(name, result.handle, tex.width, tex.height, "asset");
    return result;
}

// Load all NMO/NTO assets from a NICO.DAT group blob
inline void loadGroupAssets(const uint8_t* blob, size_t blobSize, std::vector<LoadedModel>& models,
                            std::vector<LoadedTexture>& textures) {
    iterateGroupAssets(blob, blobSize, [&](const std::string& name, const uint8_t* xffData, size_t xffSize) {
        // Check extension
        size_t dot = name.rfind('.');
        if (dot == std::string::npos)
            return;
        std::string ext = name.substr(dot);

        if (ext == ".nmo") {
            ParsedMesh mesh = parseNMO(xffData, xffSize);
            if (mesh.valid) {
                LoadedModel m = uploadMesh(mesh, name);
                if (m.valid)
                    models.push_back(std::move(m));
            }
        } else if (ext == ".nto") {
            ParsedTexture tex = parseNTO2(xffData, xffSize);
            if (tex.valid) {
                LoadedTexture t = uploadTexture(tex, name);
                if (t.valid)
                    textures.push_back(std::move(t));
            }
        }
    });
}

// Load a complete stage from NICO.DAT via SheetBackend
// stageDataBlob = data segment group blob
// stageTexBlob = texture segment group blob
inline LoadedStageGeo loadStageFromBlobs(const std::vector<uint8_t>& dataBlob, const std::vector<uint8_t>& texBlob) {
    LoadedStageGeo stage;
    stage.bboxMin[0] = stage.bboxMin[1] = stage.bboxMin[2] = 1e30f;
    stage.bboxMax[0] = stage.bboxMax[1] = stage.bboxMax[2] = -1e30f;

    // Load textures first (from tex segment)
    if (!texBlob.empty()) {
        loadGroupAssets(texBlob.data(), texBlob.size(), stage.models, stage.textures);
    }

    // Load models (from data segment)
    if (!dataBlob.empty()) {
        loadGroupAssets(dataBlob.data(), dataBlob.size(), stage.models, stage.textures);
    }

    // Compute combined bbox
    for (const auto& m : stage.models) {
        for (int k = 0; k < 3; k++) {
            if (m.bboxMin[k] < stage.bboxMin[k])
                stage.bboxMin[k] = m.bboxMin[k];
            if (m.bboxMax[k] > stage.bboxMax[k])
                stage.bboxMax[k] = m.bboxMax[k];
        }
    }

    return stage;
}

}  // namespace manager
