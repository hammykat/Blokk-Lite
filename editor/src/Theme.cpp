#include "Theme.hpp"

namespace {
float g_scale = 1.0f;

bool FileExists(const std::string& p) {
    std::error_code ec;
    return fs::exists(PathFromUtf8(p), ec);
}

// Base path of the executable (SDL_GetBasePath allocates; must be freed).
std::string AppDir() {
    char* p = SDL_GetBasePath();
    std::string s = p ? p : "./";
    if (p) SDL_free(p);
    return s;
}
} // namespace

float Theme::Scale() { return g_scale; }

void Theme::LoadFonts(SDL_Window* window) {
    // SDL2 has no per-window DPI scale; approximate it from the display's DPI (96 = 100%).
    float ddpi = 96.0f;
    const int display = window ? SDL_GetWindowDisplayIndex(window) : 0;
    SDL_GetDisplayDPI(display, &ddpi, nullptr, nullptr);
    g_scale = std::max(1.0f, ddpi / 96.0f);

    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    const float px = std::round(14.0f * g_scale);
    const std::string appDir = AppDir();
    // Drop Inter-Regular.ttf next to the executable (fonts/) to use it. Otherwise use a system UI font.
    const std::vector<std::string> candidates = {
        appDir + "fonts/Inter-Regular.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    };
    for (const std::string& path : candidates) {
        if (FileExists(path) && io.Fonts->AddFontFromFileTTF(path.c_str(), px) != nullptr) return;
    }
    ImFontConfig cfg;
    cfg.SizePixels = px;
    io.Fonts->AddFontDefault(&cfg);
}

void Theme::ApplyStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st = ImGuiStyle();

    st.WindowPadding = ImVec2(8, 8);
    st.FramePadding = ImVec2(6, 3);
    st.ItemSpacing = ImVec2(8, 4);
    st.ItemInnerSpacing = ImVec2(4, 4);
    st.CellPadding = ImVec2(6, 3);
    st.IndentSpacing = 16;
    st.ScrollbarSize = 12;
    st.GrabMinSize = 10;

    st.WindowBorderSize = 1;
    st.ChildBorderSize = 1;
    st.PopupBorderSize = 1;
    st.FrameBorderSize = 1;
    st.TabBorderSize = 0;

    st.WindowRounding = 0;
    st.ChildRounding = 0;
    st.FrameRounding = 2;
    st.PopupRounding = 2;
    st.ScrollbarRounding = 2;
    st.GrabRounding = 2;
    st.TabRounding = 2;

    st.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    st.WindowMenuButtonPosition = ImGuiDir_None;
    st.ScaleAllSizes(g_scale);

    ImVec4* c = st.Colors;
    const ImVec4 clear(0, 0, 0, 0);
    c[ImGuiCol_Text] = V4(kText);
    c[ImGuiCol_TextDisabled] = V4(kTextDim);
    c[ImGuiCol_WindowBg] = V4(kPanel);
    c[ImGuiCol_ChildBg] = clear;
    c[ImGuiCol_PopupBg] = V4(0x2E2E2E);
    c[ImGuiCol_Border] = V4(kBorder);
    c[ImGuiCol_BorderShadow] = clear;
    c[ImGuiCol_FrameBg] = V4(kInput);
    c[ImGuiCol_FrameBgHovered] = V4(0x333333);
    c[ImGuiCol_FrameBgActive] = V4(0x1E1E1E);
    c[ImGuiCol_TitleBg] = V4(kBase);
    c[ImGuiCol_TitleBgActive] = V4(kBase);
    c[ImGuiCol_TitleBgCollapsed] = V4(kBase);
    c[ImGuiCol_MenuBarBg] = V4(kMenuBar);
    c[ImGuiCol_ScrollbarBg] = clear;
    c[ImGuiCol_ScrollbarGrab] = V4(0x4A4A4A);
    c[ImGuiCol_ScrollbarGrabHovered] = V4(0x5A5A5A);
    c[ImGuiCol_ScrollbarGrabActive] = V4(0x6A6A6A);
    c[ImGuiCol_CheckMark] = V4(kText);
    c[ImGuiCol_SliderGrab] = V4(0x7A7A7A);
    c[ImGuiCol_SliderGrabActive] = V4(0x9A9A9A);
    c[ImGuiCol_Button] = V4(kButton);
    c[ImGuiCol_ButtonHovered] = V4(kButtonHot);
    c[ImGuiCol_ButtonActive] = V4(kButtonDown);
    c[ImGuiCol_Header] = V4(0x424242);
    c[ImGuiCol_HeaderHovered] = V4(0x4A4A4A);
    c[ImGuiCol_HeaderActive] = V4(0x505050);
    c[ImGuiCol_Separator] = V4(kBorder);
    c[ImGuiCol_SeparatorHovered] = V4(kAccent);
    c[ImGuiCol_SeparatorActive] = V4(kAccent);
    c[ImGuiCol_ResizeGrip] = clear;
    c[ImGuiCol_ResizeGripHovered] = V4(kAccent, 0.5f);
    c[ImGuiCol_ResizeGripActive] = V4(kAccent);
    c[ImGuiCol_Tab] = V4(0x2D2D2D);
    c[ImGuiCol_TabHovered] = V4(0x484848);
#if IMGUI_VERSION_NUM >= 19090
    c[ImGuiCol_TabSelected] = V4(kPanel);
    c[ImGuiCol_TabSelectedOverline] = V4(kAccent);
    c[ImGuiCol_TabDimmed] = V4(0x2D2D2D);
    c[ImGuiCol_TabDimmedSelected] = V4(0x333333);
    c[ImGuiCol_TabDimmedSelectedOverline] = clear;
#else
    c[ImGuiCol_TabActive] = V4(kPanel);
    c[ImGuiCol_TabUnfocused] = V4(0x2D2D2D);
    c[ImGuiCol_TabUnfocusedActive] = V4(0x333333);
#endif
    c[ImGuiCol_DockingPreview] = V4(kSelect, 0.7f);
    c[ImGuiCol_DockingEmptyBg] = V4(kBase);
    c[ImGuiCol_TextSelectedBg] = V4(kSelect, 0.6f);
    c[ImGuiCol_DragDropTarget] = V4(kAccent);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.5f);

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.ConfigDragClickToInputText = true; // click a drag field to type, drag to scrub (like Unity)
}
