#pragma once

// Exact port of push_camera_context (PREVIEW MANAGER 0x402d9d18):
// UPGRADED: mods -- push_camera_context is hookable
//   Pushes new camera context onto stack and applies it.
//   Stores context pointer at array[depth+1], increments depth,
//   then tail-calls SetVSMatrix to apply the context.
inline void push_camera_context(CameraContext* ctx) {
    AOM_MOD_HOOK(push_camera_context, ctx);
    int32_t depth = *g_currentCameraContextIndex;

    if (depth >= 31) {
        return;  // Stack full
    }

    int32_t newDepth = depth + 1;
    g_cameraContextArray[newDepth] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ctx));
    *g_currentCameraContextIndex = newDepth;
    SetVSMatrix(reinterpret_cast<uint8_t*>(ctx));
}

// Exact port of pop_camera_context (PREVIEW MANAGER 0x402D9D70)
// UPGRADED: mods -- pop_camera_context is hookable
inline void pop_camera_context() {
    AOM_MOD_HOOK(pop_camera_context);
    int32_t depth = *g_currentCameraContextIndex;
    if (depth <= 0)
        return;                               // 40129d84 blez
    const int32_t newDepth = depth - 1;       // 40129d88 (delay slot)
    *g_currentCameraContextIndex = newDepth;  // 40129d8c
    SetVSMatrix(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(g_cameraContextArray[newDepth])));  // 40129da0/da4
}

// Exact port of get_cur_camera_context (PREVIEW MANAGER 0x402D9DC0):
// UPGRADED: mods -- get_cur_camera_context is hookable
//   Returns pointer to the current active camera context
inline CameraContext* get_cur_camera_context() {
    AOM_MOD_HOOK(get_cur_camera_context);
    int index = *g_currentCameraContextIndex;
    return reinterpret_cast<CameraContext*>(static_cast<uintptr_t>(g_cameraContextArray[index]));
}

// Exact port of SetViewContext (RETAIL MANAGER 0x402E7BD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9B20 -- f12..f16 are floats and the ratio stays a float
// UPGRADED: mods -- SetViewContext is hookable
// UNRECOVERABLE: how the five floats interleave with a0..a2 in the prototype; the EABI pools are independent.
// CHOICE: floats first, as this signature already had them. Retail has no caller to constrain it.
inline void SetViewContext(float distFromEyeToScreen, float zBufMin, float zBufMax, float nearClipZ, float farClipZ,
                           int32_t* ctx, int32_t width, int32_t height) {
    AOM_MOD_HOOK(SetViewContext, distFromEyeToScreen, zBufMin, zBufMax, nearClipZ, farClipZ, ctx, width, height);
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);
    c->farClipZ = farClipZ;
    c->distFromEyeToScreen = distFromEyeToScreen;
    c->zBufMin = zBufMin;
    c->zBufMax = zBufMax;
    c->nearClipZ = nearClipZ;
    c->screenWidth = width;
    c->screenHeight = height;
    c->aspectRatio = ::vu0::ps2_div(static_cast<float>(width), static_cast<float>(height));
}

inline void constructor_camera_context(uint32_t* ctx);

// Exact port of create_camera_context (RETAIL MANAGER 0x402E7C10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9B60 -- the retail camera context is 0x6A0 bytes
// UPGRADED: mods -- create_camera_context is hookable
//   Takes no arguments; the HI16/LO16 pair is reloc-named rootPtn.
inline int32_t create_camera_context() {
    AOM_MOD_HOOK(create_camera_context);
    int32_t ctx =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x6a0, 0x10)));
    constructor_camera_context(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(ctx))));
    return ctx;
}

// Exact port of getDebPcWinSw (PREVIEW MANAGER 0x402D9058):

// Exact port of GetDebPcWinSw (PREVIEW MANAGER 0x402D9068):
// UPGRADED: mods -- GetDebPcWinSw is hookable
//   Returns debug PC window switch from global at 0x40313998.
//   Direct global access (no parameter).
inline int32_t GetDebPcWinSw() {
    AOM_MOD_HOOK(GetDebPcWinSw);
    return debPcWinSw();
}

// Exact port of GetDebPcWinType (PREVIEW MANAGER 0x402D9088):
// UPGRADED: mods -- GetDebPcWinType is hookable
//   Returns debug PC window type from global at 0x4031399C.
//   Direct global access (no parameter).
//   0x4031399C from the reloc (sect=6); the image's decoded 0x4032399C is 0x10000 high.
inline int32_t GetDebPcWinType() {
    AOM_MOD_HOOK(GetDebPcWinType);
    return debPcWinType();
}

// Exact port of GetDebPcWinCategory (PREVIEW MANAGER 0x402D90A8):
constexpr int DEB_PC_WIN_CATEGORY_OFFSET = 0x9f20;
// Not a port: the binary takes no argument and reads 403139a0; this parameterised form is fabricated (0x9f20 is the reloc addend). Copy of record: GetDebPcWinCategory_direct in asset/sheet_fs/sheet_fs_load_root_segment.h.
inline int32_t GetDebPcWinCategory(const uint8_t* managerGlobals) {
    return *reinterpret_cast<const int32_t*>(managerGlobals + DEB_PC_WIN_CATEGORY_OFFSET);
}

// Exact port of SetVSMatrix (RETAIL MANAGER 0x402E7B28)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9A78 -- restores the tail call to setupViewScreenMatrix
// UPGRADED: mods -- SetVSMatrix is hookable
inline void SetVSMatrix(uint8_t* ctx) {
    AOM_MOD_HOOK(SetVSMatrix, ctx);
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);
    c->projectionDistance = c->distFromEyeToScreen;
    c->screenScaleY = c->aspectRatio;
    c->screenScaleX = 1.0f;
    ::manager::setupViewScreenMatrix(ctx);
}

// Exact port of SetDefaultViewContext (RETAIL MANAGER 0x402E7B60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9AB0 -- adds the +0x2C and +0x1C stores
// UPGRADED: mods -- SetDefaultViewContext is hookable
inline void SetDefaultViewContext(uint32_t* ctx, uint32_t param1, uint32_t param2) {
    AOM_MOD_HOOK(SetDefaultViewContext, ctx, param1, param2);
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);
    c->screenWidth = static_cast<int32_t>(param1);
    c->farClipZ = 65536.0f;
    c->screenHeight = static_cast<int32_t>(param2);
    c->aspectRatio = 0x1.e147aep-1f;  // 0x3F70A3D7
    c->projectionDistance = 500.0f;
    c->screenOffsetY = 2048.0f;
    c->zBufMin = 0.25f;
    c->zBufMax = 0x1.ffc7ap+23f;    // 0x4B7FE3D0
    c->nearClipZ = 0x1.999998p-5f;  // 0x3D4CCCCC
    c->screenOffsetX = 2048.0f;
}
