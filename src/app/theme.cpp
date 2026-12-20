#include "theme.hpp"

#include "embedded_fonts.hpp"

#include <cstring>
#include <filesystem>

namespace takt::ui
{

UiPalette get_palette(ThemeMode mode)
{
    if (mode == ThemeMode::Light)
    {
        return UiPalette{
            .canvas_bg = ImVec4(0.935f, 0.941f, 0.953f, 1.0f),   // #EEF0F3 desk canvas
            .surface_bg = ImVec4(0.985f, 0.987f, 0.992f, 1.0f),  // #FBFBFD panel surface
            .surface_alt = ImVec4(0.945f, 0.950f, 0.960f, 1.0f), // #F1F2F5 recessed controls
            .border = ImVec4(0.840f, 0.850f, 0.870f, 1.0f),      // #D6D9DE hairline
            .accent = ImVec4(0.208f, 0.518f, 0.894f, 1.0f),      // #3584E4 Adwaita blue
            .accent_soft = ImVec4(0.208f, 0.518f, 0.894f, 0.16f),
            .text_primary = ImVec4(0.115f, 0.125f, 0.145f, 1.0f),
            .text_muted = ImVec4(0.420f, 0.445f, 0.495f, 1.0f),
            .success = ImVec4(0.150f, 0.635f, 0.410f, 1.0f),
            .danger = ImVec4(0.840f, 0.220f, 0.240f, 1.0f),
            .page_shadow = ImVec4(0.08f, 0.10f, 0.14f, 0.14f),
        };
    }
    return UiPalette{
        .canvas_bg = ImVec4(0.098f, 0.102f, 0.114f, 1.0f),   // #191A1D deep charcoal desk
        .surface_bg = ImVec4(0.141f, 0.145f, 0.161f, 1.0f),  // #242529 Adwaita dark panel
        .surface_alt = ImVec4(0.184f, 0.190f, 0.212f, 1.0f), // #2F3036 elevated controls
        .border = ImVec4(0.255f, 0.265f, 0.295f, 1.0f),      // #41444B subtle border
        .accent = ImVec4(0.384f, 0.627f, 0.918f, 1.0f),      // #62A0EA luminous blue
        .accent_soft = ImVec4(0.384f, 0.627f, 0.918f, 0.22f),
        .text_primary = ImVec4(0.935f, 0.942f, 0.958f, 1.0f),
        .text_muted = ImVec4(0.600f, 0.625f, 0.675f, 1.0f),
        .success = ImVec4(0.290f, 0.780f, 0.540f, 1.0f),
        .danger = ImVec4(0.940f, 0.360f, 0.380f, 1.0f),
        .page_shadow = ImVec4(0.00f, 0.00f, 0.00f, 0.42f),
    };
}

void apply_theme(ThemeMode mode)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const UiPalette p = get_palette(mode);

    // Clean, minimal Adwaita / Apple HIG geometry
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.CellPadding = ImVec2(6.0f, 4.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.IndentSpacing = 18.0f;
    style.ScrollbarSize = 11.0f;
    style.GrabMinSize = 10.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.TabBorderSize = 0.0f;

    style.WindowRounding = 8.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 6.0f;
    style.TabRounding = 6.0f;

    style.WindowTitleAlign = ImVec2(0.02f, 0.5f);
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.SeparatorTextBorderSize = 1.0f;
    style.SeparatorTextPadding = ImVec2(4.0f, 3.0f);

    auto* c = style.Colors;
    c[ImGuiCol_Text] = p.text_primary;
    c[ImGuiCol_TextDisabled] = p.text_muted;
    c[ImGuiCol_WindowBg] = p.surface_bg;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = p.surface_bg;
    c[ImGuiCol_Border] = p.border;
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);

    c[ImGuiCol_FrameBg] = p.surface_alt;
    c[ImGuiCol_FrameBgHovered] =
        (mode == ThemeMode::Light) ? ImVec4(0.905f, 0.915f, 0.935f, 1.0f) : ImVec4(0.225f, 0.233f, 0.260f, 1.0f);
    c[ImGuiCol_FrameBgActive] =
        (mode == ThemeMode::Light) ? ImVec4(0.865f, 0.885f, 0.920f, 1.0f) : ImVec4(0.255f, 0.268f, 0.305f, 1.0f);

    c[ImGuiCol_TitleBg] = p.surface_bg;
    c[ImGuiCol_TitleBgActive] = p.surface_bg;
    c[ImGuiCol_TitleBgCollapsed] = p.surface_bg;
    c[ImGuiCol_MenuBarBg] = p.surface_bg;

    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.35f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.55f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.75f);

    c[ImGuiCol_CheckMark] = p.accent;
    c[ImGuiCol_SliderGrab] = p.accent;
    c[ImGuiCol_SliderGrabActive] = p.accent;

    c[ImGuiCol_Button] = p.surface_alt;
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered];
    c[ImGuiCol_ButtonActive] = p.accent_soft;

    c[ImGuiCol_Header] = p.accent_soft;
    c[ImGuiCol_HeaderHovered] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.26f);
    c[ImGuiCol_HeaderActive] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.38f);

    c[ImGuiCol_Separator] = p.border;
    c[ImGuiCol_SeparatorHovered] = p.accent;
    c[ImGuiCol_SeparatorActive] = p.accent;

    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = p.accent_soft;
    c[ImGuiCol_ResizeGripActive] = p.accent;

    c[ImGuiCol_Tab] = p.surface_bg;
    c[ImGuiCol_TabHovered] = p.surface_alt;
    c[ImGuiCol_TabSelected] = p.surface_alt;
    c[ImGuiCol_TabSelectedOverline] = p.accent;
    c[ImGuiCol_TabDimmed] = p.surface_bg;
    c[ImGuiCol_TabDimmedSelected] = p.surface_alt;
    c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.45f);

    c[ImGuiCol_DockingPreview] = p.accent_soft;
    c[ImGuiCol_DockingEmptyBg] = p.canvas_bg;
    c[ImGuiCol_TextSelectedBg] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.30f);
    c[ImGuiCol_NavCursor] = p.accent;
}

UiFonts load_ui_fonts(float dpi_scale)
{
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    const float scale = (dpi_scale > 0.5f && dpi_scale < 4.0f) ? dpi_scale : 1.0f;
    const float ui_px = 15.0f * scale;
    const float mono_px = 14.5f * scale;

    UiFonts out;

    auto add_font_from_span = [&](std::span<const uint8_t> bytes, float px) -> ImFont*
    {
        if (bytes.empty())
        {
            return nullptr;
        }
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        return io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(bytes.data()), static_cast<int>(bytes.size()), px,
                                              &cfg);
    };

    // Prefer crisp system AdwaitaSans / Inter / SF, fallback cleanly to embedded DejaVuSans
    const char* const sans_paths[] = {
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/cantarell/Cantarell-VF.otf",
        "/System/Library/Fonts/SFNS.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    for (const char* path : sans_paths)
    {
        if (std::filesystem::exists(path))
        {
            ImFontConfig cfg;
            cfg.OversampleH = 2;
            cfg.OversampleV = 2;
            out.sans = io.Fonts->AddFontFromFileTTF(path, ui_px, &cfg);
            if (out.sans)
            {
                break;
            }
        }
    }
    if (!out.sans)
    {
        out.sans = add_font_from_span(takt::detail::embedded_sans_bytes(), ui_px);
    }
    if (!out.sans)
    {
        out.sans = io.Fonts->AddFontDefault();
    }
    out.sans_bold = out.sans;

    const char* const mono_paths[] = {
        "/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "C:/Windows/Fonts/consola.ttf",
    };
    for (const char* path : mono_paths)
    {
        if (std::filesystem::exists(path))
        {
            ImFontConfig cfg;
            cfg.OversampleH = 2;
            cfg.OversampleV = 2;
            out.mono = io.Fonts->AddFontFromFileTTF(path, mono_px, &cfg);
            if (out.mono)
            {
                break;
            }
        }
    }
    if (!out.mono)
    {
        out.mono = add_font_from_span(takt::detail::embedded_mono_bytes(), mono_px);
    }
    if (!out.mono)
    {
        out.mono = out.sans;
    }

    io.FontGlobalScale = 1.0f / scale;
    return out;
}

bool pill_button(const char* label, bool active, const UiPalette& pal, ImVec2 size)
{
    if (active)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, pal.accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                              ImVec4(pal.accent.x * 1.06f, pal.accent.y * 1.06f, pal.accent.z * 1.06f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, pal.accent);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Border, pal.accent);
    }
    const bool clicked = ImGui::Button(label, size);
    if (active)
    {
        ImGui::PopStyleColor(5);
    }
    return clicked;
}

} // namespace takt::ui
