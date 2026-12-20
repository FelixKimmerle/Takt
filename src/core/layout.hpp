#pragma once

#include "font.hpp"
#include "score.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace takt
{

struct ColorRGBA
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;
};

enum class PaperSize : uint8_t
{
    A4 = 0,
    Letter = 1
};

struct LayoutOptions
{
    PaperSize paper = PaperSize::A4;
    float staff_space_pt = 5.0f; // 1 staff space = 5pt -> staff height = 20pt
    float margin_left = 42.0f;
    float margin_right = 42.0f;
    float margin_top = 44.0f;
    float margin_bottom = 44.0f;
    ColorRGBA paper_bg{255, 255, 255, 255};
    ColorRGBA ink{24, 24, 28, 255};
    ColorRGBA muted{120, 124, 134, 255};
    bool show_measure_numbers = true;
    bool show_page_numbers = true;

    // Switches to light ink on dark paper (shared by the editor and `takt_cli --dark`).
    void use_dark_paper()
    {
        paper_bg = {32, 34, 40, 255};
        ink = {236, 239, 245, 255};
        muted = {148, 154, 168, 255};
    }
};

struct GlyphCmd
{
    FontKind font = FontKind::Music;
    uint32_t glyph_id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float size_pt = 20.0f;
    ColorRGBA color{};
};

struct LineCmd
{
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float thickness = 0.6f;
    ColorRGBA color{};
};

struct QuadCmd
{
    float x[4]{};
    float y[4]{};
    ColorRGBA color{};
};

struct BezierStrokeCmd
{
    float x0 = 0.0f, y0 = 0.0f;
    float cx0 = 0.0f, cy0 = 0.0f;
    float cx1 = 0.0f, cy1 = 0.0f;
    float x1 = 0.0f, y1 = 0.0f;
    float thickness = 1.0f;
    ColorRGBA color{};
};

struct NoteHit
{
    size_t note_idx = 0;
    float cx = 0.0f;
    float cy = 0.0f;
    float radius_x = 4.0f;
    float radius_y = 3.0f;
    int staff_pos = 0;
    Pitch pitch;
};

struct EventHit
{
    size_t page_idx = 0;
    size_t system_idx = 0;
    size_t staff_idx = 0;
    size_t measure_idx = 0;
    size_t event_idx = 0;
    float x_center = 0.0f;
    float x0 = 0.0f;
    float x1 = 0.0f;
    float y0 = 0.0f;
    float y1 = 0.0f;
    double beat_start = 0.0; // global quarter-note beat from start of piece
    double beat_end = 0.0;
    bool is_rest = false;
    std::vector<NoteHit> notes;
};

struct MeasureHit
{
    size_t page_idx = 0;
    size_t system_idx = 0;
    size_t staff_idx = 0;
    size_t measure_idx = 0;
    float x0 = 0.0f;
    float x1 = 0.0f;
    float content_x0 = 0.0f;
    float content_x1 = 0.0f;
    float y_top = 0.0f;
    float y_bottom = 0.0f; // bottom staff line (staff_pos = 0)
    float sp = 5.0f;
    double beat_start = 0.0;
    double beat_end = 0.0;
    Clef clef = Clef::Treble;
    KeySignature key{};
};

struct SystemHit
{
    size_t page_idx = 0;
    size_t system_idx = 0;
    size_t measure_start = 0;
    size_t measure_end = 0; // exclusive
    float x0 = 0.0f;
    float x1 = 0.0f;
    float y_top = 0.0f;
    float y_bottom = 0.0f;
    double beat_start = 0.0;
    double beat_end = 0.0;
};

struct PageDrawList
{
    float width_pt = 595.28f;
    float height_pt = 841.89f;
    ColorRGBA bg{255, 255, 255, 255};
    std::vector<LineCmd> lines;
    std::vector<QuadCmd> quads;
    std::vector<BezierStrokeCmd> curves;
    std::vector<GlyphCmd> glyphs;
};

struct SheetLayout
{
    std::vector<PageDrawList> pages;
    std::vector<SystemHit> systems;
    std::vector<MeasureHit> measures;
    std::vector<EventHit> events;
    double total_beats = 0.0;

    // Helper: find X/Y playhead position for a given quarter-note beat
    bool playhead_at_beat(double beat, size_t& out_page, float& out_x, float& out_y0, float& out_y1) const;
};

SheetLayout layout_score(const Score& score, const FontBundle& fonts, const LayoutOptions& opt = {});

} // namespace takt
