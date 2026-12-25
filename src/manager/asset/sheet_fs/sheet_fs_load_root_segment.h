extern "C" void aomcc_sheet_execCompletionCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

// Exact port of GetScreenRadius (PREVIEW MANAGER 0x402D9958)
// UPGRADED: mods -- GetScreenRadius is hookable
inline float GetScreenRadius(const CameraContext* ctx, const float* point, float boundingRadius) {
    AOM_MOD_HOOK(GetScreenRadius, ctx, point, boundingRadius);
    using namespace vu0;
    const uint8_t* viewMat = reinterpret_cast<const uint8_t*>(ctx->viewMatrix);  // 0x4012995c: addiu v1,a0,416

    // --- transform #1 through the view matrix (0x40129964..0x40129988) ---
    vec4f vf8 = load(point);  // 0x40129964: lqc2 vf8,0(a1)
    vec4f row0 = load(viewMat);
    vec4f row1 = load(viewMat + 0x10);
    vec4f row2 = load(viewMat + 0x20);
    vec4f row3 = load(viewMat + 0x30);
    vec4f acc = vmulbc_x(row0, vf8);            // vmulabc.xyzw.x  ACC,vf14,vf8
    acc = vmaddbc_y(acc, row1, vf8);            // vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddbc_z(acc, row2, vf8);            // vmaddabc.xyzw.z ACC,vf16,vf8
    vec4f viewPos = vmaddbc_w(acc, row3, vf8);  // vmaddbc.xyzw.w  vf10,vf17,vf8

    float viewZ;
    if (viewPos.z < 0.0f) {  // 0x40129998/9c: c.olt.s f1,f0 / bc1f
        // 0x401299a4..0x401299d4 — the SAME viewMatrix again, result negated.
        vf8 = load(point);  // 0x401299a4: lqc2 vf8,0(a1)
        row0 = load(viewMat);
        row1 = load(viewMat + 0x10);
        row2 = load(viewMat + 0x20);
        row3 = load(viewMat + 0x30);
        acc = vmulbc_x(row0, vf8);
        acc = vmaddbc_y(acc, row1, vf8);
        acc = vmaddbc_z(acc, row2, vf8);
        vec4f negPos = vmaddbc_w(acc, row3, vf8);
        viewZ = -negPos.z;  // 0x401299cc/d4: lwc1 f0,56(sp) / neg.s f1,f0
    } else {
        // 0x401299d8..0x40129a00 — the same transform a third time, taken as-is.
        vf8 = load(point);  // 0x401299d8: lqc2 vf8,0(a1)
        row0 = load(viewMat);
        row1 = load(viewMat + 0x10);
        row2 = load(viewMat + 0x20);
        row3 = load(viewMat + 0x30);
        acc = vmulbc_x(row0, vf8);
        acc = vmaddbc_y(acc, row1, vf8);
        acc = vmaddbc_z(acc, row2, vf8);
        vec4f pos = vmaddbc_w(acc, row3, vf8);
        viewZ = pos.z;  // 0x40129a00: lwc1 f1,88(sp) = (sp+80)+8
    }

    // The quad staged at sp+112 (0x40129a18..0x40129a24).
    alignas(16) float sv[4];
    sv[0] = boundingRadius;
    sv[1] = 0.0f;
    sv[2] = viewZ;
    sv[3] = 1.0f;

    // --- final transform, through matrixC0 (0x40129a28..0x40129a4c) ---
    const uint8_t* projMat = reinterpret_cast<const uint8_t*>(ctx->matrixC0);  // 0x40129a0c: addiu a0,a0,192
    const vec4f svq = load(sv);                                                // 0x40129a28: lqc2 vf8,0(v0)
    row0 = load(projMat);
    row1 = load(projMat + 0x10);
    row2 = load(projMat + 0x20);
    row3 = load(projMat + 0x30);
    acc = vmulbc_x(row0, svq);
    acc = vmaddbc_y(acc, row1, svq);
    acc = vmaddbc_z(acc, row2, svq);  // 0x40129a44 vmaddabc.xyzw.z — .z broadcast
    vec4f finalPos = vmaddbc_w(acc, row3, svq);

    // 0x40129a68/6c: div.s f0,f0,f1 / sub.s f0,f0,f2  (f2 = 2048.0f, lui at,0x4500)
    return ::vu0::ps2_div(finalPos.x, finalPos.w) - 2048.0f;
}

// Exact port of sheetFsLoadRootSegment (PREVIEW MANAGER 0x402D4C20)
// UPGRADED: mods -- sheetFsLoadRootSegment is hookable
inline void sheetFsLoadRootSegment(void (*callback)(int, int)) {
    AOM_MOD_HOOK(sheetFsLoadRootSegment, callback);
    // 0x40124c24/0x40124c30: MANAGER .bss + 0xA380, via the low-RAM shadow (see above).
    const int32_t startSector = sheetRootHeader();  // 0xA380
    ::kernel::iosCdStStart(startSector);  // 0x40124c38  jal -> KERNEL 0x40000460
    // 0x40124c44 jalr ra,s0 — unconditional, a0 = a1 = 0, and still no null test, because the
    // binary has none.  The word goes to the link-bridge seam instead of being cast to a
    // function pointer and executed at a raw PS2 module address, which the host commits as DATA.
    aomcc_sheet_execCompletionCallback(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callback)), 0, 0);
    ::kernel::iosCdStStop();  // 0x40124c54  j -> KERNEL 0x40000490 (tail call)
}

// Exact port of sheetFsLoadAdpcmInt (PREVIEW MANAGER 0x402D5170)
// 0x403255A4 holds a POINTER to the (lsn, size) table (40125178 `lw v0,-23644(v1)`), not the table.
// UPGRADED: mods -- sheetFsLoadAdpcmInt is hookable
inline void sheetFsLoadAdpcmInt(int unused, int slotIndex, int sectorOffset, int sectorCount, int iopAddr) {
    AOM_MOD_HOOK(sheetFsLoadAdpcmInt, unused, slotIndex, sectorOffset, sectorCount, iopAddr);
    const uint32_t table = sheetAdpcmIntTable();                                                    // 40125178
    const uint32_t* const entry = ::kernel::ps2mem::ps2ptr<uint32_t>(table + slotIndex * 8);           // 4012517c..88
    const uint32_t lsn = entry[0] + static_cast<uint32_t>(sectorOffset);                               // 4012518c/94
    ::kernel::iosIopRead(static_cast<int32_t>(lsn), sectorCount, iopAddr);                             // 4012519c j
}

extern "C" std::int64_t is_loop_camera_lws_animation(std::uint32_t* param);  // 0x402DAC88

// Exact port of is_main_type_camera_lws_animation (RETAIL MANAGER 0x402E8E90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAC98 -- the type is bits 3..5 of the word at +0x10 (preview the word at +4)
// UPGRADED: mods -- is_main_type_camera_lws_animation is hookable
inline bool is_main_type_camera_lws_animation(uint8_t* cameraLws) {
    AOM_MOD_HOOK(is_main_type_camera_lws_animation, cameraLws);
    return ((reinterpret_cast<::manager::SCameraLwsAnimationParam*>(cameraLws)->flags >> 3) & 7u) == 0;  // 402e8e90..98
}

// Exact port of is_fixed_point_type_camera_lws_animation (RETAIL MANAGER 0x402E8ED8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DACC8 -- the type is bits 3..5 of the word at +0x10 (preview the word at +4)
// UPGRADED: mods -- is_fixed_point_type_camera_lws_animation is hookable
inline bool is_fixed_point_type_camera_lws_animation(uint8_t* cameraLws) {
    AOM_MOD_HOOK(is_fixed_point_type_camera_lws_animation, cameraLws);
    return ((reinterpret_cast<::manager::SCameraLwsAnimationParam*>(cameraLws)->flags >> 3) & 7u) == 3;  // 402e8ed8..e0
}

void sheetFsDataRead(int sectorOffset, void* buffer, int sectorCount);  // 0x402D4B80 — body in manager/asset/sheet_fs_init.h

// Exact port of sheetFileRead (PREVIEW MANAGER 0x402D5EE8)
// UPGRADED: mods -- sheetFileRead is hookable
inline void sheetFileRead(uint32_t* handlePtr, uint64_t param2, int32_t bytesToRead) {
    AOM_MOD_HOOK(sheetFileRead, handlePtr, param2, bytesToRead);
    const uint32_t handle = *handlePtr;  // 0x40125efc  lw s0,0(a0)
    // 0x40125f00/f04: sheetFsDataRead(handle[0], param2 (a1), bytesToRead (a2)).
    sheetFsDataRead(static_cast<int>(::kernel::ps2mem::ps2ptr<SheetStreamDesc>(handle)->stream),
                    reinterpret_cast<void*>(static_cast<uintptr_t>(param2)), static_cast<int>(bytesToRead));
    const int32_t cursor =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<SheetStreamDesc>(handle)->cursor) + bytesToRead;    // f0c + f18
    const int32_t limit = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<SheetStreamDesc>(handle)->size);  // 0x40125f14
    ::kernel::ps2mem::ps2ptr<SheetStreamDesc>(handle)->cursor =
        static_cast<uint32_t>(cursor);  // 0x40125f24 — plain-beq delay slot, so
                                        // this store happens on BOTH paths
    if (limit < cursor) {               // 0x40125f1c/f20  slt v1,v1,v0 / beq
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errSheetFileSizeOver)));  // 402D5F34 j
    }
}

// Exact port of getSheetDebugNoLoadMode (PREVIEW MANAGER 0x402D8D28):

// Exact port of getDebPcWinType (PREVIEW MANAGER 0x402d9078):

// Exact port of getDebPcWinCategory (PREVIEW MANAGER 0x402d9098):

// Exact port of GetDebPcWinCategory (PREVIEW MANAGER 0x402D90A8):
inline int32_t GetDebPcWinCategory_direct() {
    return debPcWinCategory();
}

// Exact port of constructor_camera_context (PREVIEW MANAGER 0x402D9BC8):
// UPGRADED: mods -- constructor_camera_context is hookable
inline void constructor_camera_context(uint32_t* ctx) {
    AOM_MOD_HOOK(constructor_camera_context, ctx);
    using namespace kernel;
    int32_t screenConfig = ::kernel::iosGetCurrentDC();

    // Load screen dimensions (uint16)
    uint16_t screenWidth = ::kernel::ps2mem::ps2ptr<::kernel::IosDC>(static_cast<std::uint32_t>(screenConfig))->width;
    uint16_t screenHeight = ::kernel::ps2mem::ps2ptr<::kernel::IosDC>(static_cast<std::uint32_t>(screenConfig))->height;

    // Initialize context fields
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);
    c->screenWidth = static_cast<std::int32_t>(screenWidth);
    c->screenHeight = static_cast<std::int32_t>(screenHeight);
    c->aspectRatio = 0x1.e147aep-1f;  // 0x3F70A3D7
    c->projectionDistance = 500.0f;
    c->screenOffsetX = 2048.0f;
    c->screenOffsetY = 2048.0f;
    c->zBufMin = 0.25f;
    c->zBufMax = 0x1.ffc7ap+23f;    // 0x4B7FE3D0
    c->nearClipZ = 0x1.999998p-5f;  // 0x3D4CCCCC
    c->farClipZ = 65536.0f;
}

inline constexpr std::uint32_t rootCameraContext =
    cell::manager::rootCameraContext;  // .bss +0x16240, 0x80 above the array

// Exact port of init_camera_context_manager (PREVIEW MANAGER 0x402D9CD8)
// UPGRADED: mods -- init_camera_context_manager is hookable
inline void init_camera_context_manager() {
    AOM_MOD_HOOK(init_camera_context_manager);
    CameraContext* ctx =
        reinterpret_cast<CameraContext*>(static_cast<uintptr_t>(rootCameraContext));  // 0x40129ce0/e4
    constructor_camera_context(reinterpret_cast<uint32_t*>(ctx));                        // 0x40129cec
    g_cameraContextArray[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ctx));   // 0x40129d00
    *g_currentCameraContextIndex = 0;                                                    // 0x40129d08
}

}  // namespace manager

#include "../../camera/camera_context_struct.h"
#include "../../window/window.h"
// === end transitional wrapper ===
