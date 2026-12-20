#include "theme.hpp"

#include "embedded_fonts.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

namespace takt::ui
{
namespace
{

// Active card layout state used by begin_card()/end_card() via ImDrawListSplitter.
struct CardContext
{
    ImDrawList* dl = nullptr;
    ImDrawListSplitter splitter;
    ImVec2 p0{};
    float width = 0.0f;
};

CardContext& active_card()
{
    static CardContext ctx;
    return ctx;
}

} // namespace

UiPalette get_palette(ThemeMode mode)
{
    if (mode == ThemeMode::Light)
    {
        return UiPalette{
            .canvas_bg = ImVec4(0.906f, 0.918f, 0.937f, 1.0f),    // #E7EAF0 cool studio desk
            .sidebar_bg = ImVec4(0.953f, 0.957f, 0.969f, 1.0f),   // #F3F4F7 Adwaita/macOS sidebar
            .surface_bg = ImVec4(1.000f, 1.000f, 1.000f, 1.0f),   // #FFFFFF pure card surface
            .surface_alt = ImVec4(0.918f, 0.925f, 0.945f, 1.0f),  // #EAECF1 recessed pill/input
            .border = ImVec4(0.000f, 0.000f, 0.000f, 0.095f),     // subtle translucent border
            .hairline = ImVec4(0.000f, 0.000f, 0.000f, 0.065f),   // whisper-thin card divider
            .accent = ImVec4(0.110f, 0.486f, 0.960f, 1.0f),       // #1C7CF5 Apple/Adwaita blue
            .accent_soft = ImVec4(0.110f, 0.486f, 0.960f, 0.13f), // soft accent wash
            .text_primary = ImVec4(0.110f, 0.120f, 0.145f, 1.0f), // deep slate ink
            .text_muted = ImVec4(0.425f, 0.450f, 0.505f, 1.0f),   // secondary label
            .success = ImVec4(0.130f, 0.620f, 0.390f, 1.0f),      // emerald
            .danger = ImVec4(0.840f, 0.210f, 0.235f, 1.0f),       // crimson
            .page_shadow = ImVec4(0.060f, 0.090f, 0.160f, 0.11f), // soft diffused shadow
            .glass_top = ImVec4(1.000f, 1.000f, 1.000f, 0.88f),   // frosted light glass top
            .glass_bot = ImVec4(0.945f, 0.960f, 0.985f, 0.82f),   // frosted light glass bottom
            .glass_rim = ImVec4(1.000f, 1.000f, 1.000f, 0.92f),   // specular glass rim
            .glass_specular = ImVec4(1.000f, 1.000f, 1.000f, 0.55f),
        };
    }
    return UiPalette{
        .canvas_bg = ImVec4(0.082f, 0.086f, 0.102f, 1.0f),    // #15161A deep studio desk
        .sidebar_bg = ImVec4(0.114f, 0.118f, 0.137f, 1.0f),   // #1D1E23 Adwaita dark sidebar
        .surface_bg = ImVec4(0.153f, 0.161f, 0.188f, 1.0f),   // #272930 elevated card
        .surface_alt = ImVec4(0.196f, 0.206f, 0.239f, 1.0f),  // #32343D recessed control
        .border = ImVec4(1.000f, 1.000f, 1.000f, 0.085f),     // luminous subtle dark hairline
        .hairline = ImVec4(1.000f, 1.000f, 1.000f, 0.055f),   // inset card divider
        .accent = ImVec4(0.320f, 0.620f, 0.990f, 1.0f),       // #529EFC luminous blue
        .accent_soft = ImVec4(0.320f, 0.620f, 0.990f, 0.20f), // dark accent wash
        .text_primary = ImVec4(0.945f, 0.953f, 0.973f, 1.0f), // crisp light text
        .text_muted = ImVec4(0.585f, 0.615f, 0.675f, 1.0f),   // muted secondary text
        .success = ImVec4(0.280f, 0.790f, 0.540f, 1.0f),      // mint
        .danger = ImVec4(0.950f, 0.365f, 0.390f, 1.0f),       // coral red
        .page_shadow = ImVec4(0.000f, 0.000f, 0.000f, 0.42f), // deep drop shadow
        .glass_top = ImVec4(0.200f, 0.215f, 0.260f, 0.86f),   // frosted dark glass top
        .glass_bot = ImVec4(0.135f, 0.145f, 0.180f, 0.82f),   // frosted dark glass bottom
        .glass_rim = ImVec4(1.000f, 1.000f, 1.000f, 0.16f),   // luminous glass rim
        .glass_specular = ImVec4(1.000f, 1.000f, 1.000f, 0.10f),
    };
}

void apply_theme(ThemeMode mode)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const UiPalette p = get_palette(mode);

    // Generous, airy Libadwaita / macOS proportions with borderless recessed controls
    style.WindowPadding = ImVec2(14.0f, 12.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.CellPadding = ImVec2(6.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.IndentSpacing = 14.0f;
    style.ScrollbarSize = 9.0f;
    style.GrabMinSize = 10.0f;

    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f; // removes the signature boxed ImGui button/input look
    style.TabBorderSize = 0.0f;

    style.WindowRounding = 10.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 8.0f;
    style.PopupRounding = 12.0f;
    style.ScrollbarRounding = 9.0f;
    style.GrabRounding = 8.0f;
    style.TabRounding = 8.0f;

    style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.DockingSeparatorSize = 1.0f;

    auto* c = style.Colors;
    c[ImGuiCol_Text] = p.text_primary;
    c[ImGuiCol_TextDisabled] = p.text_muted;
    c[ImGuiCol_WindowBg] = p.sidebar_bg;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = p.surface_bg;
    c[ImGuiCol_Border] = p.border;
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);

    c[ImGuiCol_FrameBg] = p.surface_alt;
    c[ImGuiCol_FrameBgHovered] =
        (mode == ThemeMode::Light) ? ImVec4(0.875f, 0.890f, 0.920f, 1.0f) : ImVec4(0.240f, 0.252f, 0.292f, 1.0f);
    c[ImGuiCol_FrameBgActive] =
        (mode == ThemeMode::Light) ? ImVec4(0.840f, 0.865f, 0.915f, 1.0f) : ImVec4(0.275f, 0.292f, 0.340f, 1.0f);

    c[ImGuiCol_TitleBg] = p.sidebar_bg;
    c[ImGuiCol_TitleBgActive] = p.sidebar_bg;
    c[ImGuiCol_TitleBgCollapsed] = p.sidebar_bg;
    c[ImGuiCol_MenuBarBg] = p.sidebar_bg;

    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.28f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.48f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(p.text_muted.x, p.text_muted.y, p.text_muted.z, 0.68f);

    c[ImGuiCol_CheckMark] = p.accent;
    c[ImGuiCol_SliderGrab] = p.accent;
    c[ImGuiCol_SliderGrabActive] = p.accent;

    c[ImGuiCol_Button] = p.surface_alt;
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered];
    c[ImGuiCol_ButtonActive] = p.accent_soft;

    c[ImGuiCol_Header] = p.accent_soft;
    c[ImGuiCol_HeaderHovered] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.20f);
    c[ImGuiCol_HeaderActive] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.32f);

    c[ImGuiCol_Separator] = p.border;
    c[ImGuiCol_SeparatorHovered] = p.accent;
    c[ImGuiCol_SeparatorActive] = p.accent;

    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = p.accent_soft;
    c[ImGuiCol_ResizeGripActive] = p.accent;

    c[ImGuiCol_Tab] = p.sidebar_bg;
    c[ImGuiCol_TabHovered] = p.surface_alt;
    c[ImGuiCol_TabSelected] = p.surface_bg;
    c[ImGuiCol_TabSelectedOverline] = p.accent;
    c[ImGuiCol_TabDimmed] = p.sidebar_bg;
    c[ImGuiCol_TabDimmedSelected] = p.surface_bg;
    c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.40f);

    c[ImGuiCol_DockingPreview] = p.accent_soft;
    c[ImGuiCol_DockingEmptyBg] = p.canvas_bg;
    c[ImGuiCol_TextSelectedBg] = ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.26f);
    c[ImGuiCol_NavCursor] = ImVec4(0, 0, 0, 0);
}

UiFonts load_ui_fonts(float dpi_scale)
{
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    const float scale = (dpi_scale > 0.5f && dpi_scale < 4.0f) ? dpi_scale : 1.0f;
    const float ui_px = 14.5f * scale;
    const float small_px = 11.5f * scale;
    const float mono_px = 14.0f * scale;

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

    const char* const sans_paths[] = {
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/cantarell/Cantarell-VF.otf",
        "/System/Library/Fonts/SFNS.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    std::string chosen_sans;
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
                chosen_sans = path;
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

    // Load a crisp smaller font for uppercase section headings
    if (!chosen_sans.empty())
    {
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        out.sans_small = io.Fonts->AddFontFromFileTTF(chosen_sans.c_str(), small_px, &cfg);
    }
    if (!out.sans_small)
    {
        out.sans_small = add_font_from_span(takt::detail::embedded_sans_bytes(), small_px);
    }
    if (!out.sans_small)
    {
        out.sans_small = out.sans;
    }

    const char* const bold_paths[] = {
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "C:/Windows/Fonts/segoeuib.ttf",
    };
    for (const char* path : bold_paths)
    {
        if (std::filesystem::exists(path))
        {
            ImFontConfig cfg;
            cfg.OversampleH = 2;
            cfg.OversampleV = 2;
            out.sans_bold = io.Fonts->AddFontFromFileTTF(path, ui_px, &cfg);
            if (out.sans_bold)
            {
                break;
            }
        }
    }
    if (!out.sans_bold)
    {
        out.sans_bold = out.sans;
    }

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

void draw_glass_capsule(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, const UiPalette& pal, ThemeMode mode)
{
    // Soft diffused ambient shadow beneath the glass pill
    const float sh_a = (mode == ThemeMode::Light) ? 0.08f : 0.34f;
    const ImU32 sh_outer = ImGui::ColorConvertFloat4ToU32(ImVec4(0.04f, 0.06f, 0.12f, sh_a * 0.55f));
    const ImU32 sh_inner = ImGui::ColorConvertFloat4ToU32(ImVec4(0.04f, 0.06f, 0.12f, sh_a));
    dl->AddRectFilled(ImVec2(p0.x - 1.0f, p0.y + 4.0f), ImVec2(p1.x + 1.0f, p1.y + 9.0f), sh_outer, rounding + 2.0f);
    dl->AddRectFilled(ImVec2(p0.x, p0.y + 2.0f), ImVec2(p1.x, p1.y + 4.5f), sh_inner, rounding);

    // Translucent frosted glass base
    dl->AddRectFilled(p0, p1, ImGui::ColorConvertFloat4ToU32(pal.glass_bot), rounding);

    // Upper Liquid Glass specular sheen band (clipped to capsule)
    const float mid_y = p0.y + (p1.y - p0.y) * 0.52f;
    dl->AddRectFilled(ImVec2(p0.x + 1.0f, p0.y + 1.0f), ImVec2(p1.x - 1.0f, mid_y),
                      ImGui::ColorConvertFloat4ToU32(pal.glass_specular), rounding, ImDrawFlags_RoundCornersTop);

    // Outer hairline + inner luminous glass rim
    const ImU32 outer_edge = ImGui::ColorConvertFloat4ToU32(
        (mode == ThemeMode::Light) ? ImVec4(0.05f, 0.08f, 0.16f, 0.11f) : ImVec4(0.0f, 0.0f, 0.0f, 0.45f));
    dl->AddRect(ImVec2(p0.x - 0.5f, p0.y - 0.5f), ImVec2(p1.x + 0.5f, p1.y + 0.5f), outer_edge, rounding + 0.5f, 0,
                1.0f);
    dl->AddRect(ImVec2(p0.x + 0.5f, p0.y + 0.5f), ImVec2(p1.x - 0.5f, p1.y - 0.5f),
                ImGui::ColorConvertFloat4ToU32(pal.glass_rim), rounding, 0, 1.0f);
}

void section_heading(const char* label, const UiPalette& pal, ImFont* small_font)
{
    ImGui::Spacing();
    if (small_font)
    {
        ImGui::PushFont(small_font);
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f);
    ImGui::TextColored(pal.text_muted, "%s", label);
    if (small_font)
    {
        ImGui::PopFont();
    }
}

void begin_card(const char* id, const UiPalette& pal, ThemeMode /*mode*/)
{
    (void)pal;
    ImGui::PushID(id);
    auto& card = active_card();
    card.dl = ImGui::GetWindowDrawList();
    card.p0 = ImGui::GetCursorScreenPos();
    card.width = ImGui::GetContentRegionAvail().x;

    // Channel 0 = card background & shadow; Channel 1 = card widgets drawn on top
    card.splitter.Split(card.dl, 2);
    card.splitter.SetCurrentChannel(card.dl, 1);

    ImGui::BeginGroup();
    constexpr float kPadX = 10.0f;
    constexpr float kPadY = 9.0f;
    ImGui::SetCursorScreenPos(ImVec2(card.p0.x + kPadX, card.p0.y + kPadY));
    ImGui::PushItemWidth(std::max(60.0f, card.width - 2.0f * kPadX));
    ImGui::BeginGroup();
}

void end_card(const UiPalette& pal, ThemeMode mode)
{
    ImGui::EndGroup();
    ImGui::PopItemWidth();

    auto& card = active_card();
    constexpr float kPadY = 9.0f;
    const float content_bottom = ImGui::GetItemRectMax().y;
    const ImVec2 p0 = card.p0;
    const ImVec2 p1(card.p0.x + card.width, content_bottom + kPadY);

    ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y));
    ImGui::Dummy(ImVec2(card.width, 0.0f));
    ImGui::EndGroup();

    // Paint the elevated Libadwaita/Apple card behind the widgets
    card.splitter.SetCurrentChannel(card.dl, 0);
    constexpr float kRadius = 11.0f;
    if (mode == ThemeMode::Light)
    {
        card.dl->AddRectFilled(ImVec2(p0.x, p0.y + 1.5f), ImVec2(p1.x, p1.y + 3.0f),
                               ImGui::ColorConvertFloat4ToU32(ImVec4(0.05f, 0.08f, 0.15f, 0.055f)), kRadius);
    }
    card.dl->AddRectFilled(p0, p1, ImGui::ColorConvertFloat4ToU32(pal.surface_bg), kRadius);
    card.dl->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(pal.border), kRadius, 0, 1.0f);
    if (mode == ThemeMode::Dark)
    {
        // Subtle luminous top highlight edge on dark cards
        card.dl->AddLine(ImVec2(p0.x + kRadius, p0.y + 0.5f), ImVec2(p1.x - kRadius, p0.y + 0.5f),
                         ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, 0.08f)), 1.0f);
    }

    card.splitter.Merge(card.dl);
    ImGui::PopID();
    ImGui::Dummy(ImVec2(1.0f, 3.0f));
}

void card_divider(const UiPalette& pal)
{
    auto& card = active_card();
    const float y = ImGui::GetCursorScreenPos().y + 2.0f;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(card.p0.x + 10.0f, y), ImVec2(card.p0.x + card.width - 10.0f, y),
                                        ImGui::ColorConvertFloat4ToU32(pal.hairline), 1.0f);
    ImGui::Dummy(ImVec2(1.0f, 4.0f));
}

void row_label(const char* label, const UiPalette& pal, float label_width)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(pal.text_muted, "%s", label);
    ImGui::SameLine();
    const float x_start = active_card().p0.x + 10.0f + label_width;
    if (ImGui::GetCursorScreenPos().x < x_start)
    {
        ImGui::SetCursorScreenPos(ImVec2(x_start, ImGui::GetCursorScreenPos().y));
    }
    const float remaining =
        std::max(50.0f, (active_card().p0.x + active_card().width - 10.0f) - ImGui::GetCursorScreenPos().x);
    ImGui::SetNextItemWidth(remaining);
}

bool toggle_switch_row(const char* label, bool* value, const UiPalette& pal, ThemeMode mode)
{
    ImGui::PushID(label);
    const auto& card = active_card();
    const float row_w = std::max(100.0f, card.width - 20.0f);
    const float row_h = 24.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton("##SwitchRow", ImVec2(row_w, row_h));
    if (clicked && value)
    {
        *value = !(*value);
    }
    const bool hovered = ImGui::IsItemHovered();
    const bool on = value && *value;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Label on the left
    const float text_y = p0.y + (row_h - ImGui::GetTextLineHeight()) * 0.5f;
    dl->AddText(ImVec2(p0.x, text_y), ImGui::ColorConvertFloat4ToU32(pal.text_primary), label);

    // Pill toggle switch on the right (36x20px)
    const float sw_w = 36.0f;
    const float sw_h = 20.0f;
    const ImVec2 sp0(p0.x + row_w - sw_w, p0.y + (row_h - sw_h) * 0.5f);
    const ImVec2 sp1(sp0.x + sw_w, sp0.y + sw_h);

    ImVec4 track_col =
        on ? pal.accent
           : ((mode == ThemeMode::Light) ? ImVec4(0.79f, 0.81f, 0.85f, 1.0f) : ImVec4(0.28f, 0.30f, 0.35f, 1.0f));
    if (hovered)
    {
        track_col.x = std::min(1.0f, track_col.x * 1.05f);
        track_col.y = std::min(1.0f, track_col.y * 1.05f);
        track_col.z = std::min(1.0f, track_col.z * 1.05f);
    }
    dl->AddRectFilled(sp0, sp1, ImGui::ColorConvertFloat4ToU32(track_col), sw_h * 0.5f);

    const float knob_r = 8.0f;
    const float knob_x = on ? (sp1.x - knob_r - 2.0f) : (sp0.x + knob_r + 2.0f);
    const float knob_y = sp0.y + sw_h * 0.5f;
    dl->AddCircleFilled(ImVec2(knob_x, knob_y + 1.0f), knob_r,
                        ImGui::ColorConvertFloat4ToU32(ImVec4(0.0f, 0.0f, 0.0f, 0.18f)), 20);
    dl->AddCircleFilled(ImVec2(knob_x, knob_y), knob_r, IM_COL32(255, 255, 255, 255), 20);

    ImGui::PopID();
    return clicked;
}

bool segmented_control(const char* id, const char* const* labels, int count, int* current_idx, const UiPalette& pal,
                       ThemeMode mode, float height)
{
    if (count <= 0 || !current_idx)
    {
        return false;
    }
    ImGui::PushID(id);

    float seg_widths[8]{};
    float total_w = 6.0f;
    const int n = std::min(count, 8);
    for (int i = 0; i < n; ++i)
    {
        seg_widths[i] = std::max(58.0f, ImGui::CalcTextSize(labels[i]).x + 22.0f);
        total_w += seg_widths[i];
    }

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + total_w, p0.y + height);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Recessed capsule track
    const ImU32 track_col = ImGui::ColorConvertFloat4ToU32(
        (mode == ThemeMode::Light) ? ImVec4(0.06f, 0.09f, 0.16f, 0.065f) : ImVec4(1.0f, 1.0f, 1.0f, 0.07f));
    dl->AddRectFilled(p0, p1, track_col, height * 0.5f);

    bool changed = false;
    float cx = p0.x + 3.0f;
    for (int i = 0; i < n; ++i)
    {
        const ImVec2 s0(cx, p0.y + 3.0f);
        const ImVec2 s1(cx + seg_widths[i], p1.y - 3.0f);
        ImGui::SetCursorScreenPos(s0);
        ImGui::PushID(i);
        const bool clicked = ImGui::InvisibleButton("##Seg", ImVec2(seg_widths[i], height - 6.0f));
        const bool hov = ImGui::IsItemHovered();
        ImGui::PopID();

        const bool is_active = (*current_idx == i);
        if (clicked && !is_active)
        {
            *current_idx = i;
            changed = true;
        }

        const float pill_r = (height - 6.0f) * 0.5f;
        if (is_active)
        {
            if (mode == ThemeMode::Light)
            {
                dl->AddRectFilled(ImVec2(s0.x, s0.y + 1.0f), ImVec2(s1.x, s1.y + 2.5f),
                                  ImGui::ColorConvertFloat4ToU32(ImVec4(0.04f, 0.08f, 0.18f, 0.10f)), pill_r);
                dl->AddRectFilled(s0, s1, IM_COL32(255, 255, 255, 255), pill_r);
            }
            else
            {
                dl->AddRectFilled(s0, s1, ImGui::ColorConvertFloat4ToU32(ImVec4(0.28f, 0.30f, 0.36f, 1.0f)), pill_r);
                dl->AddRect(s0, s1, ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, 0.14f)), pill_r);
            }
        }
        else if (hov)
        {
            dl->AddRectFilled(s0, s1,
                              ImGui::ColorConvertFloat4ToU32((mode == ThemeMode::Light) ? ImVec4(0, 0, 0, 0.04f)
                                                                                        : ImVec4(1, 1, 1, 0.05f)),
                              pill_r);
        }

        const ImVec2 tsz = ImGui::CalcTextSize(labels[i]);
        const ImU32 tcol = ImGui::ColorConvertFloat4ToU32(is_active ? pal.text_primary : pal.text_muted);
        dl->AddText(ImVec2(s0.x + (seg_widths[i] - tsz.x) * 0.5f, s0.y + (height - 6.0f - tsz.y) * 0.5f), tcol,
                    labels[i]);
        cx += seg_widths[i];
    }

    ImGui::SetCursorScreenPos(p0);
    ImGui::Dummy(ImVec2(total_w, height));
    ImGui::PopID();
    return changed;
}

bool pill_button(const char* label, bool active, const UiPalette& pal, ImVec2 size, ThemeMode mode)
{
    if (active)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, pal.accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                              ImVec4(std::min(1.0f, pal.accent.x * 1.07f), std::min(1.0f, pal.accent.y * 1.07f),
                                     std::min(1.0f, pal.accent.z * 1.07f), 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, pal.accent);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    }
    else
    {
        const ImVec4 idle_bg =
            (mode == ThemeMode::Light) ? ImVec4(0.935f, 0.943f, 0.960f, 1.0f) : ImVec4(0.195f, 0.205f, 0.240f, 1.0f);
        const ImVec4 hov_bg =
            (mode == ThemeMode::Light) ? ImVec4(0.890f, 0.905f, 0.938f, 1.0f) : ImVec4(0.245f, 0.258f, 0.300f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, idle_bg);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov_bg);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, pal.accent_soft);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.text_primary);
    }
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return clicked;
}

bool thin_slider_int(const char* id, int* value, int min_v, int max_v, const UiPalette& pal, ThemeMode mode,
                     float width)
{
    if (!value || max_v <= min_v)
    {
        return false;
    }
    ImGui::PushID(id);
    const float h = 22.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##Slider", ImVec2(width, h));
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();

    const float pad_x = 7.0f;
    const float track_w = std::max(10.0f, width - 2.0f * pad_x);
    bool changed = false;
    if (active)
    {
        const float t = std::clamp((ImGui::GetMousePos().x - (p0.x + pad_x)) / track_w, 0.0f, 1.0f);
        const int nv = min_v + static_cast<int>(std::lround(t * static_cast<float>(max_v - min_v)));
        if (nv != *value)
        {
            *value = nv;
            changed = true;
        }
    }

    const float frac = std::clamp(static_cast<float>(*value - min_v) / static_cast<float>(max_v - min_v), 0.0f, 1.0f);
    const float cy = p0.y + h * 0.5f;
    const float x0 = p0.x + pad_x;
    const float x1 = p0.x + width - pad_x;
    const float kx = x0 + frac * track_w;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 track_bg = ImGui::ColorConvertFloat4ToU32(
        (mode == ThemeMode::Light) ? ImVec4(0.08f, 0.12f, 0.20f, 0.14f) : ImVec4(1.0f, 1.0f, 1.0f, 0.14f));
    dl->AddRectFilled(ImVec2(x0, cy - 2.0f), ImVec2(x1, cy + 2.0f), track_bg, 2.0f);
    dl->AddRectFilled(ImVec2(x0, cy - 2.0f), ImVec2(kx, cy + 2.0f), ImGui::ColorConvertFloat4ToU32(pal.accent), 2.0f);

    const float r = (hovered || active) ? 7.0f : 6.2f;
    dl->AddCircleFilled(ImVec2(kx, cy + 1.0f), r, ImGui::ColorConvertFloat4ToU32(ImVec4(0, 0, 0, 0.20f)), 20);
    dl->AddCircleFilled(ImVec2(kx, cy), r, IM_COL32(255, 255, 255, 255), 20);
    dl->AddCircle(ImVec2(kx, cy), r, ImGui::ColorConvertFloat4ToU32(pal.border), 20, 1.0f);

    if (hovered || active)
    {
        ImGui::SetTooltip("Volume %d%%", *value);
    }

    ImGui::PopID();
    return changed;
}

bool play_pause_button(const char* id, bool is_playing, const UiPalette& pal, float diameter)
{
    ImGui::PushID(id);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##PlayBtn", ImVec2(diameter, diameter));
    const bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const ImVec2 center(p0.x + diameter * 0.5f, p0.y + diameter * 0.5f);
    const float r = diameter * 0.5f;
    ImVec4 bg = pal.accent;
    if (hov)
    {
        bg.x = std::min(1.0f, bg.x * 1.08f);
        bg.y = std::min(1.0f, bg.y * 1.08f);
        bg.z = std::min(1.0f, bg.z * 1.08f);
    }
    dl->AddCircleFilled(ImVec2(center.x, center.y + 1.2f), r,
                        ImGui::ColorConvertFloat4ToU32(ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.30f)), 28);
    dl->AddCircleFilled(center, r, ImGui::ColorConvertFloat4ToU32(bg), 28);

    const ImU32 icon_col = IM_COL32(255, 255, 255, 255);
    if (is_playing)
    {
        const float bw = 2.6f;
        const float bh = diameter * 0.36f;
        const float gap = 2.4f;
        dl->AddRectFilled(ImVec2(center.x - gap - bw, center.y - bh * 0.5f),
                          ImVec2(center.x - gap, center.y + bh * 0.5f), icon_col, 1.0f);
        dl->AddRectFilled(ImVec2(center.x + gap, center.y - bh * 0.5f),
                          ImVec2(center.x + gap + bw, center.y + bh * 0.5f), icon_col, 1.0f);
    }
    else
    {
        const float tri_r = diameter * 0.24f;
        dl->AddTriangleFilled(ImVec2(center.x - tri_r * 0.55f, center.y - tri_r),
                              ImVec2(center.x - tri_r * 0.55f, center.y + tri_r),
                              ImVec2(center.x + tri_r * 1.15f, center.y), icon_col);
    }

    ImGui::PopID();
    return clicked;
}

bool stop_icon_button(const char* id, const UiPalette& pal, float diameter)
{
    ImGui::PushID(id);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##StopBtn", ImVec2(diameter, diameter));
    const bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const ImVec2 center(p0.x + diameter * 0.5f, p0.y + diameter * 0.5f);
    if (hov)
    {
        dl->AddCircleFilled(center, diameter * 0.5f, ImGui::ColorConvertFloat4ToU32(pal.surface_alt), 24);
    }
    const float sq = diameter * 0.34f;
    dl->AddRectFilled(ImVec2(center.x - sq * 0.5f, center.y - sq * 0.5f),
                      ImVec2(center.x + sq * 0.5f, center.y + sq * 0.5f),
                      ImGui::ColorConvertFloat4ToU32(pal.text_primary), 2.0f);
    ImGui::PopID();
    return clicked;
}

} // namespace takt::ui
