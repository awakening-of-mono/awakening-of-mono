#include "../../debug/draw_counter.h"
#if defined(AOM_DEBUG_TOOLS) && AOM_DEBUG_TOOLS
#include "../../debug/log_channels.h"
#endif
#include "imgui_bgfx_backend.h"
#include "../platform/window_backend.h"
#include <bgfx/bgfx.h>
#include <bgfx/embedded_shader.h>
#include <bx/math.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../shaders/vs_ocornut_imgui.bin.h"
#include "../../shaders/fs_ocornut_imgui.bin.h"

static const bgfx::EmbeddedShader s_embeddedShaders[] = {
    BGFX_EMBEDDED_SHADER(vs_ocornut_imgui), BGFX_EMBEDDED_SHADER(fs_ocornut_imgui), BGFX_EMBEDDED_SHADER_END()};

namespace manager {

static bgfx::ProgramHandle s_program = BGFX_INVALID_HANDLE;
static bgfx::TextureHandle s_fontTexture = BGFX_INVALID_HANDLE;
static bgfx::UniformHandle s_texUniform = BGFX_INVALID_HANDLE;
static bgfx::VertexLayout s_layout;
static bgfx::ViewId s_viewId = 255;
static bool s_initialized = false;
static float s_pixelsPerUnit = 1.0f;

float imguiBgfxPixelsPerUnit() {
    return s_pixelsPerUnit;
}

// Game strings (stage, motion names) are Japanese; the default ProggyClean font has no CJK
// glyphs. Merge a system Japanese font into it when one exists; otherwise keep the default.
static bool fileExists(const std::string& path) {
    if (path.empty())
        return false;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f)
        return false;
    std::fclose(f);
    return true;
}

static void mergeJapaneseFont(ImFontAtlas& atlas, float px) {
    std::vector<std::string> candidates;
    if (const char* env = std::getenv("AOM_IMGUI_CJK_FONT"))
        candidates.emplace_back(env);
#ifdef _WIN32
    const char* windir = std::getenv("WINDIR");
    const std::string fonts = std::string(windir ? windir : "C:\\Windows") + "\\Fonts\\";
    for (const char* name : {"YuGothM.ttc", "meiryo.ttc", "msgothic.ttc"})
        candidates.push_back(fonts + name);
#else
    for (const char* path :
         {"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
          "/System/Library/Fonts/Hiragino Sans GB.ttc"})
        candidates.emplace_back(path);
#endif
    for (const std::string& path : candidates) {
        if (!fileExists(path))
            continue;
        ImFontConfig cfg;
        cfg.MergeMode = true;
        cfg.OversampleH = 1;
        cfg.OversampleV = 1;
        cfg.PixelSnapH = true;
        if (atlas.AddFontFromFileTTF(path.c_str(), px, &cfg, atlas.GetGlyphRangesJapanese()))
            return;
    }
}

static ImFont* s_overlayFont = nullptr;

// The performance overlay's font: assets/text/Lato-Bold.ttf beside the exe (the build fetches it), ASCII and the
// degree sign, baked large so the overlay's scale setting shrinks it rather than blurring it. nullptr: not found.
static void addOverlayFont(ImFontAtlas& atlas) {
    s_overlayFont = nullptr;
    char* base = SDL_GetBasePath();
    const std::string path = std::string(base ? base : "") + "assets/text/Lato-Bold.ttf";
    SDL_free(base);
    if (!fileExists(path))
        return;
    static const ImWchar kRanges[] = {0x0020, 0x007E, 0x00B0, 0x00B0, 0};
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 1;
    s_overlayFont = atlas.AddFontFromFileTTF(path.c_str(), 40.0f, &cfg, kRanges);
}

ImFont* imguiBgfxOverlayFont() {
    return s_overlayFont;
}

// The default font again at 2, 3, ... times its 13 px, for the debug windows on a dense display.
static std::vector<ImFont*> s_denseFonts;

float imguiBgfxDisplayDensity() {
    static const float density = [] {
#ifdef __ANDROID__
        float dpi = 0.0f;
        if (SDL_GetDisplayDPI(0, &dpi, nullptr, nullptr) == 0 && dpi > 160.0f)
            return dpi / 160.0f;
#endif
        return 1.0f;
    }();
    return density;
}

static void addDenseFonts(ImFontAtlas& atlas) {
    s_denseFonts.clear();
    for (int n = 2; n < int(imguiBgfxDisplayDensity()) + 2 && imguiBgfxDisplayDensity() > 1.0f; ++n) {
        ImFontConfig cfg;
        cfg.SizePixels = 13.0f * float(n);
        cfg.OversampleH = cfg.OversampleV = 1;
        cfg.PixelSnapH = true;
        s_denseFonts.push_back(atlas.AddFontDefault(&cfg));
    }
}

ImFont* imguiBgfxDebugFont(float scale) {
    for (ImFont* f : s_denseFonts)
        if (f->FontSize >= 13.0f * scale - 0.01f) {
            f->Scale = 13.0f * scale / f->FontSize;
            return f;
        }
    return nullptr;
}

void imguiBgfxCreate(float fontSize) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.Alpha = 0.95f;

    // The default font has 13-pixel glyphs, sharp at whole multiples: baked at the next one for the display's scaling.
    s_pixelsPerUnit = kernel::platform::windowDisplayScale(kernel::platform::HostWindowBackend::get().window);
    const float bake = std::ceil(s_pixelsPerUnit);
    if (bake > 1.0f) {
        ImFontConfig cfg;
        cfg.SizePixels = 13.0f * bake;
        cfg.OversampleH = cfg.OversampleV = 1;
        cfg.PixelSnapH = true;
        ImFont* const font = io.Fonts->AddFontDefault(&cfg);
        mergeJapaneseFont(*io.Fonts, 13.0f * bake);
        font->Scale = 1.0f / bake;
    } else {
        io.Fonts->AddFontDefault();
        mergeJapaneseFont(*io.Fonts, 13.0f);
    }
    addOverlayFont(*io.Fonts);
    addDenseFonts(*io.Fonts);
    unsigned char* pixels;
    int width, height;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    const int maxTex = int(bgfx::getCaps()->limits.maxTextureSize);
    if (maxTex > 0 && (width > maxTex || height > maxTex)) {
        io.Fonts->Clear();
        io.Fonts->AddFontDefault();
        addOverlayFont(*io.Fonts);
        addDenseFonts(*io.Fonts);
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    }

    // Create bgfx font texture
    s_fontTexture = bgfx::createTexture2D(uint16_t(width), uint16_t(height), false, 1, bgfx::TextureFormat::BGRA8, 0,
                                          bgfx::copy(pixels, width * height * 4));

    io.Fonts->SetTexID(ImTextureID(uintptr_t(s_fontTexture.idx)));

    // Create shader program
    bgfx::RendererType::Enum type = bgfx::getRendererType();
    s_program = bgfx::createProgram(bgfx::createEmbeddedShader(s_embeddedShaders, type, "vs_ocornut_imgui"),
                                    bgfx::createEmbeddedShader(s_embeddedShaders, type, "fs_ocornut_imgui"), true);

    s_texUniform = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);

    // Vertex layout matches ImDrawVert: pos(2f) + uv(2f) + col(4u8)
    s_layout.begin()
        .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .end();

    s_initialized = true;
    (void)fontSize;
}

void imguiBgfxDestroy() {
    if (!s_initialized)
        return;
    ImGui::DestroyContext();
    s_overlayFont = nullptr;
    s_denseFonts.clear();
    if (bgfx::isValid(s_program))
        bgfx::destroy(s_program);
    if (bgfx::isValid(s_fontTexture))
        bgfx::destroy(s_fontTexture);
    if (bgfx::isValid(s_texUniform))
        bgfx::destroy(s_texUniform);
    s_initialized = false;
}

// A finger reaches SDL as a mouse (SDL_TOUCH_MOUSEID). ImGui gets it as queued events, so a tap shorter than a frame
// counts, and no pointer stays where the finger left. The mouse is polled instead (imguiBgfxBeginFrame).
static bool s_touch = false;

static void noteTouch(const SDL_Event& e) {
    const bool motion = e.type == SDL_MOUSEMOTION;
    if (!motion && e.type != SDL_MOUSEBUTTONDOWN && e.type != SDL_MOUSEBUTTONUP)
        return;
    s_touch = (motion ? e.motion.which : e.button.which) == SDL_TOUCH_MOUSEID;
    if (!s_touch)
        return;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(float(motion ? e.motion.x : e.button.x) / s_pixelsPerUnit,
                        float(motion ? e.motion.y : e.button.y) / s_pixelsPerUnit);
    if (motion)
        return;
    io.AddMouseButtonEvent(0, e.type == SDL_MOUSEBUTTONDOWN);
    if (e.type == SDL_MOUSEBUTTONUP)
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
}

bgfx::ProgramHandle imguiBgfxProgram() {
    static const bgfx::ProgramHandle program = [] {
        const bgfx::RendererType::Enum type = bgfx::getRendererType();
        return bgfx::createProgram(bgfx::createEmbeddedShader(s_embeddedShaders, type, "vs_ocornut_imgui"),
                                   bgfx::createEmbeddedShader(s_embeddedShaders, type, "fs_ocornut_imgui"), true);
    }();
    return program;
}

bool imguiBgfxWindowAt(float x, float y) {
    if (!s_initialized || !ImGui::GetCurrentContext())
        return false;
    if (GImGui->OpenPopupStack.Size > 0)
        return true;
    ImGuiWindow *window = nullptr, *under = nullptr;
    ImGui::FindHoveredWindowEx(ImVec2(x / s_pixelsPerUnit, y / s_pixelsPerUnit), true, &window, &under);
    return window != nullptr;
}

void imguiBgfxBeginFrame(SDL_Window* window, bgfx::ViewId viewId) {
    s_viewId = viewId;
    ImGuiIO& io = ImGui::GetIO();

    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    s_pixelsPerUnit = kernel::platform::windowDisplayScale(window);
    io.DisplaySize = ImVec2(float(w) / s_pixelsPerUnit, float(h) / s_pixelsPerUnit);
    io.DisplayFramebufferScale = ImVec2(s_pixelsPerUnit, s_pixelsPerUnit);

    if (!s_touch) {
        int mx, my;
        uint32_t buttons = SDL_GetMouseState(&mx, &my);
        io.MousePos = ImVec2(float(mx) / s_pixelsPerUnit, float(my) / s_pixelsPerUnit);
        io.MouseDown[0] = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
        io.MouseDown[1] = (buttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
        io.MouseDown[2] = (buttons & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;
    }

    static uint64_t lastTime = 0;
    uint64_t now = SDL_GetPerformanceCounter();
    uint64_t freq = SDL_GetPerformanceFrequency();
    io.DeltaTime = lastTime > 0 ? float(double(now - lastTime) / double(freq)) : 1.0f / 60.0f;
    lastTime = now;

    ImGui::NewFrame();
}

// A title-bar click under the drag threshold toggles collapse. Must run after EndFrame: only there
// has a press on bare title bar (not its close/collapse buttons) made the window's MoveId active.
// The second click of a double click is skipped: Begin's native double-click toggle handles it.
static void toggleCollapseOnTitleBarClick() {
    static ImGuiID s_pressedWindow = 0;
    ImGuiContext& g = *GImGui;
    const ImGuiIO& io = g.IO;
    if (io.MouseReleased[0] && s_pressedWindow != 0) {
        ImGuiWindow* window = ImGui::FindWindowByID(s_pressedWindow);
        if (window && io.MouseDragMaxDistanceSqr[0] < io.MouseDragThreshold * io.MouseDragThreshold &&
            window->TitleBarRect().Contains(io.MousePos))
            window->WantCollapseToggle = true;
    }
    if (!io.MouseDown[0]) {
        s_pressedWindow = 0;
        return;
    }
    if (!io.MouseClicked[0])
        return;
    s_pressedWindow = 0;
    if (io.MouseClickedCount[0] == 2 || !g.ActiveIdWindow || g.ActiveId != g.ActiveIdWindow->MoveId)
        return;
    ImGuiWindow* root = g.ActiveIdWindow->RootWindow;
    if (root->Flags & (ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse))
        return;
    if (root->TitleBarRect().Contains(io.MouseClickedPos[0]))
        s_pressedWindow = root->ID;
}

// The draw data of the last ImGui::Render(), valid until the next NewFrame.
static void submitDrawData();
static bool s_quiet = false;

void imguiBgfxSetQuiet(bool quiet) {
    s_quiet = quiet;
}

void imguiBgfxEndFrame() {
    if (!s_initialized)
        return;

    ImGui::EndFrame();
    toggleCollapseOnTitleBarClick();
    ImGui::Render();
    if (!s_quiet)
        submitDrawData();
}

void imguiBgfxSubmitAgain() {
    if (s_initialized && ImGui::GetCurrentContext())
        submitDrawData();
}

static void submitDrawData() {
#if defined(AOM_DEBUG_TOOLS) && AOM_DEBUG_TOOLS
    if (aom::dbg::on(aom::dbg::Ch::Hide2d))
        return;
#endif
    ImDrawData* drawData = ImGui::GetDrawData();
    if (!drawData || !drawData->Valid || drawData->TotalVtxCount == 0)
        return;

    const float scale = drawData->FramebufferScale.x;

    // Orthographic projection
    const float L = drawData->DisplayPos.x;
    const float R = drawData->DisplayPos.x + drawData->DisplaySize.x;
    const float T = drawData->DisplayPos.y;
    const float B = drawData->DisplayPos.y + drawData->DisplaySize.y;
    float ortho[16];
    bx::mtxOrtho(ortho, L, R, B, T, 0.0f, 1000.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);

    bgfx::setViewMode(s_viewId, bgfx::ViewMode::Sequential);
    bgfx::setViewRect(s_viewId, 0, 0, uint16_t(std::lround(drawData->DisplaySize.x * scale)),
                      uint16_t(std::lround(drawData->DisplaySize.y * scale)));
    bgfx::setViewTransform(s_viewId, nullptr, ortho);

    const ImVec2 clipOff = drawData->DisplayPos;

    for (int n = 0; n < drawData->CmdListsCount; n++) {
        const ImDrawList* cmdList = drawData->CmdLists[n];
        uint32_t numVerts = uint32_t(cmdList->VtxBuffer.Size);
        uint32_t numIndices = uint32_t(cmdList->IdxBuffer.Size);

        if (!bgfx::getAvailTransientVertexBuffer(numVerts, s_layout) || !bgfx::getAvailTransientIndexBuffer(numIndices))
            break;

        bgfx::TransientVertexBuffer tvb;
        bgfx::TransientIndexBuffer tib;
        bgfx::allocTransientVertexBuffer(&tvb, numVerts, s_layout);
        bgfx::allocTransientIndexBuffer(&tib, numIndices);

        memcpy(tvb.data, cmdList->VtxBuffer.Data, numVerts * sizeof(ImDrawVert));
        memcpy(tib.data, cmdList->IdxBuffer.Data, numIndices * sizeof(ImDrawIdx));

        for (int ci = 0; ci < cmdList->CmdBuffer.Size; ci++) {
            const ImDrawCmd& cmd = cmdList->CmdBuffer[ci];
            if (cmd.UserCallback) {
                cmd.UserCallback(cmdList, &cmd);
            } else if (cmd.ElemCount > 0) {
                uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                                 BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
                bgfx::setState(state);

                ImVec2 clipMin((cmd.ClipRect.x - clipOff.x) * scale, (cmd.ClipRect.y - clipOff.y) * scale);
                ImVec2 clipMax((cmd.ClipRect.z - clipOff.x) * scale, (cmd.ClipRect.w - clipOff.y) * scale);
                if (clipMin.x < 0.0f)
                    clipMin.x = 0.0f;
                if (clipMin.y < 0.0f)
                    clipMin.y = 0.0f;
                if (clipMax.x <= clipMin.x || clipMax.y <= clipMin.y)
                    continue;
                bgfx::setScissor(uint16_t(clipMin.x), uint16_t(clipMin.y), uint16_t(clipMax.x - clipMin.x),
                                 uint16_t(clipMax.y - clipMin.y));

                bgfx::TextureHandle tex;
                tex.idx = uint16_t(uintptr_t(cmd.TextureId));
                bgfx::setTexture(0, s_texUniform, tex);

                bgfx::setVertexBuffer(0, &tvb, 0, numVerts);
                bgfx::setIndexBuffer(&tib, cmd.IdxOffset, cmd.ElemCount);
                ::aom::dbg::noteDraw(s_viewId, state, cmd.ElemCount);
                bgfx::submit(s_viewId, s_program);
            }
        }
    }
}

bool imguiBgfxProcessEvent(const SDL_Event& event) {
    ImGuiIO& io = ImGui::GetIO();
    noteTouch(event);
    switch (event.type) {
    case SDL_MOUSEWHEEL:
        io.MouseWheel += float(event.wheel.y);
        return io.WantCaptureMouse;
    case SDL_TEXTINPUT:
        io.AddInputCharactersUTF8(event.text.text);
        return io.WantTextInput;
    case SDL_KEYDOWN:
    case SDL_KEYUP: {
        ImGuiKey imkey = ImGuiKey_None;
        switch (event.key.keysym.sym) {
        case SDLK_TAB:
            imkey = ImGuiKey_Tab;
            break;
        case SDLK_LEFT:
            imkey = ImGuiKey_LeftArrow;
            break;
        case SDLK_RIGHT:
            imkey = ImGuiKey_RightArrow;
            break;
        case SDLK_UP:
            imkey = ImGuiKey_UpArrow;
            break;
        case SDLK_DOWN:
            imkey = ImGuiKey_DownArrow;
            break;
        case SDLK_PAGEUP:
            imkey = ImGuiKey_PageUp;
            break;
        case SDLK_PAGEDOWN:
            imkey = ImGuiKey_PageDown;
            break;
        case SDLK_HOME:
            imkey = ImGuiKey_Home;
            break;
        case SDLK_END:
            imkey = ImGuiKey_End;
            break;
        case SDLK_INSERT:
            imkey = ImGuiKey_Insert;
            break;
        case SDLK_DELETE:
            imkey = ImGuiKey_Delete;
            break;
        case SDLK_BACKSPACE:
            imkey = ImGuiKey_Backspace;
            break;
        case SDLK_SPACE:
            imkey = ImGuiKey_Space;
            break;
        case SDLK_RETURN:
            imkey = ImGuiKey_Enter;
            break;
        case SDLK_ESCAPE:
            imkey = ImGuiKey_Escape;
            break;
        case SDLK_a:
            imkey = ImGuiKey_A;
            break;
        case SDLK_c:
            imkey = ImGuiKey_C;
            break;
        case SDLK_v:
            imkey = ImGuiKey_V;
            break;
        case SDLK_x:
            imkey = ImGuiKey_X;
            break;
        case SDLK_y:
            imkey = ImGuiKey_Y;
            break;
        case SDLK_z:
            imkey = ImGuiKey_Z;
            break;
        default:
            break;
        }
        if (imkey != ImGuiKey_None)
            io.AddKeyEvent(imkey, event.type == SDL_KEYDOWN);
        io.AddKeyEvent(ImGuiMod_Ctrl, (SDL_GetModState() & KMOD_CTRL) != 0);
        io.AddKeyEvent(ImGuiMod_Shift, (SDL_GetModState() & KMOD_SHIFT) != 0);
        io.AddKeyEvent(ImGuiMod_Alt, (SDL_GetModState() & KMOD_ALT) != 0);
        return io.WantCaptureKeyboard;
    }
    }
    return false;
}

}  // namespace manager
