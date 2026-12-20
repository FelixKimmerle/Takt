#pragma once

#include "font.hpp"
#include "layout.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace takt
{

struct ImageRGBA
{
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> pixels; // RGBA8 straight alpha
};

// Rasterize a single page at the given DPI (72 DPI = 1px per pt; 150-300 DPI for crisp export)
ImageRGBA rasterize_page(const PageDrawList& page, const FontBundle& fonts, float dpi = 150.0f,
                         bool transparent_bg = false);

// Build a numbered page path (e.g. "score.png" -> "score-1.png")
std::string numbered_page_path(const std::string& base_path, size_t page_1based);

// Raster file exports. For multi-page layouts with page_index < 0, writes one file per page
// ("stem-1.png", "stem-2.png", ...) by default, or stitches vertically into `path` when stitch_pages=true.
bool export_png(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, float dpi = 200.0f,
                bool transparent_bg = false, int page_index = -1, std::string* err = nullptr, bool stitch_pages = false,
                std::vector<std::string>* written_paths = nullptr);

bool export_jpg(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, float dpi = 200.0f,
                int quality = 92, int page_index = -1, std::string* err = nullptr, bool stitch_pages = false,
                std::vector<std::string>* written_paths = nullptr);

// Low-level RGBA8 PNG writer (used by raster export & UI screenshot capture)
bool write_png_rgba(const std::string& path, uint32_t width, uint32_t height, const uint8_t* rgba_pixels,
                    int stride_bytes = 0, std::string* err = nullptr);

// Vector SVG export (self-contained glyph outlines, zero font dependency).
// For multi-page layouts with page_index < 0, writes one file per page by default unless stitch_pages=true.
std::string export_svg_string(const SheetLayout& layout, const FontBundle& fonts, int page_index = -1,
                              bool transparent_bg = false);
bool export_svg(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, int page_index = -1,
                bool transparent_bg = false, std::string* err = nullptr, bool stitch_pages = false,
                std::vector<std::string>* written_paths = nullptr);

// Vector PDF 1.4 export (multi-page vector outlines)
std::string export_pdf_bytes(const SheetLayout& layout, const FontBundle& fonts);
bool export_pdf(const std::string& path, const SheetLayout& layout, const FontBundle& fonts,
                std::string* err = nullptr);

// Offline audio MP3 export (rendered via built-in Synthesizer + shine MP3 encoder)
std::vector<uint8_t> export_mp3_bytes(const Score& score, int bitrate_kbps = 192, int sample_rate = 44100,
                                      std::string* err = nullptr);
bool export_mp3(const std::string& path, const Score& score, int bitrate_kbps = 192, int sample_rate = 44100,
                std::string* err = nullptr);

} // namespace takt
