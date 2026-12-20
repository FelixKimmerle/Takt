#include "export.hpp"

#include <stb_image_write.h>
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

namespace takt
{
namespace
{

inline void blend_pixel(uint8_t* dst, ColorRGBA fg, float cov)
{
    const float src_a = (static_cast<float>(fg.a) / 255.0f) * std::clamp(cov, 0.0f, 1.0f);
    if (src_a <= 0.0f)
    {
        return;
    }
    if (src_a >= 0.999f)
    {
        dst[0] = fg.r;
        dst[1] = fg.g;
        dst[2] = fg.b;
        dst[3] = 255;
        return;
    }
    const float dst_a = static_cast<float>(dst[3]) / 255.0f;
    const float out_a = src_a + dst_a * (1.0f - src_a);
    if (out_a <= 0.0f)
    {
        return;
    }
    const float inv_out = 1.0f / out_a;
    const float k_dst = dst_a * (1.0f - src_a);
    dst[0] = static_cast<uint8_t>(std::clamp((fg.r * src_a + dst[0] * k_dst) * inv_out + 0.5f, 0.0f, 255.0f));
    dst[1] = static_cast<uint8_t>(std::clamp((fg.g * src_a + dst[1] * k_dst) * inv_out + 0.5f, 0.0f, 255.0f));
    dst[2] = static_cast<uint8_t>(std::clamp((fg.b * src_a + dst[2] * k_dst) * inv_out + 0.5f, 0.0f, 255.0f));
    dst[3] = static_cast<uint8_t>(std::clamp(out_a * 255.0f + 0.5f, 0.0f, 255.0f));
}

// Antialiased capsule line segment
void draw_aa_segment(ImageRGBA& img, float x0, float y0, float x1, float y1, float half_w, ColorRGBA col)
{
    const float pad = half_w + 1.25f;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min(x0, x1) - pad)));
    const int max_x = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(std::max(x0, x1) + pad)));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min(y0, y1) - pad)));
    const int max_y = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(std::max(y0, y1) + pad)));

    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len2 = dx * dx + dy * dy;

    for (int py = min_y; py <= max_y; ++py)
    {
        const float cy = static_cast<float>(py) + 0.5f;
        for (int px = min_x; px <= max_x; ++px)
        {
            const float cx = static_cast<float>(px) + 0.5f;
            float t = 0.0f;
            if (len2 > 1e-6f)
            {
                t = std::clamp(((cx - x0) * dx + (cy - y0) * dy) / len2, 0.0f, 1.0f);
            }
            const float rx = cx - (x0 + t * dx);
            const float ry = cy - (y0 + t * dy);
            const float dist = std::sqrt(rx * rx + ry * ry);
            const float cov = std::clamp(half_w + 0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.0f)
            {
                blend_pixel(&img.pixels[(static_cast<size_t>(py) * img.width + static_cast<size_t>(px)) * 4u], col,
                            cov);
            }
        }
    }
}

// Antialiased convex quad (4 vertices in clockwise or counter-clockwise order)
void draw_aa_quad(ImageRGBA& img, const float qx[4], const float qy[4], ColorRGBA col)
{
    float fx0 = qx[0], fx1 = qx[0], fy0 = qy[0], fy1 = qy[0];
    for (int i = 1; i < 4; ++i)
    {
        fx0 = std::min(fx0, qx[i]);
        fx1 = std::max(fx1, qx[i]);
        fy0 = std::min(fy0, qy[i]);
        fy1 = std::max(fy1, qy[i]);
    }
    const int min_x = std::max(0, static_cast<int>(std::floor(fx0 - 1.0f)));
    const int max_x = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(fx1 + 1.0f)));
    const int min_y = std::max(0, static_cast<int>(std::floor(fy0 - 1.0f)));
    const int max_y = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(fy1 + 1.0f)));

    // Compute signed area to orient outward normals consistently
    float area2 = 0.0f;
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) & 3;
        area2 += qx[i] * qy[j] - qx[j] * qy[i];
    }
    const float orient = (area2 >= 0.0f) ? 1.0f : -1.0f;

    // Precompute normalized inward edge normals
    float nx[4], ny[4], d[4];
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) & 3;
        const float ex = qx[j] - qx[i];
        const float ey = qy[j] - qy[i];
        const float len = std::max(1e-5f, std::sqrt(ex * ex + ey * ey));
        // For y-down CW (area2 > 0), inward normal is (-ey, ex)
        nx[i] = (-ey / len) * orient;
        ny[i] = (ex / len) * orient;
        d[i] = -(nx[i] * qx[i] + ny[i] * qy[i]);
    }

    for (int py = min_y; py <= max_y; ++py)
    {
        const float cy = static_cast<float>(py) + 0.5f;
        for (int px = min_x; px <= max_x; ++px)
        {
            const float cx = static_cast<float>(px) + 0.5f;
            float min_dist = 1e9f;
            for (int i = 0; i < 4; ++i)
            {
                const float sd = nx[i] * cx + ny[i] * cy + d[i];
                min_dist = std::min(min_dist, sd);
            }
            const float cov = std::clamp(min_dist + 0.5f, 0.0f, 1.0f);
            if (cov > 0.0f)
            {
                blend_pixel(&img.pixels[(static_cast<size_t>(py) * img.width + static_cast<size_t>(px)) * 4u], col,
                            cov);
            }
        }
    }
}

ImageRGBA build_combined_image(const SheetLayout& layout, const FontBundle& fonts, float dpi, bool transparent_bg,
                               int page_index)
{
    if (layout.pages.empty())
    {
        return {};
    }
    if (page_index >= 0 && static_cast<size_t>(page_index) < layout.pages.size())
    {
        return rasterize_page(layout.pages[static_cast<size_t>(page_index)], fonts, dpi, transparent_bg);
    }
    if (layout.pages.size() == 1)
    {
        return rasterize_page(layout.pages[0], fonts, dpi, transparent_bg);
    }

    std::vector<ImageRGBA> imgs;
    uint32_t max_w = 0;
    uint32_t total_h = 0;
    const uint32_t gap = static_cast<uint32_t>(std::max(8.0f, dpi * 0.15f));
    for (size_t i = 0; i < layout.pages.size(); ++i)
    {
        imgs.push_back(rasterize_page(layout.pages[i], fonts, dpi, transparent_bg));
        max_w = std::max(max_w, imgs.back().width);
        total_h += imgs.back().height + (i > 0 ? gap : 0u);
    }

    ImageRGBA out;
    out.width = max_w;
    out.height = total_h;
    out.pixels.assign(static_cast<size_t>(max_w) * static_cast<size_t>(total_h) * 4u, 0u);
    if (!transparent_bg)
    {
        const ColorRGBA bg = layout.pages[0].bg;
        for (size_t i = 0; i < static_cast<size_t>(max_w) * static_cast<size_t>(total_h); ++i)
        {
            out.pixels[i * 4 + 0] = bg.r;
            out.pixels[i * 4 + 1] = bg.g;
            out.pixels[i * 4 + 2] = bg.b;
            out.pixels[i * 4 + 3] = 255;
        }
    }

    uint32_t y_off = 0;
    for (const auto& pimg : imgs)
    {
        const uint32_t x_off = (max_w - pimg.width) / 2u;
        for (uint32_t y = 0; y < pimg.height; ++y)
        {
            const uint8_t* src_row = &pimg.pixels[static_cast<size_t>(y) * pimg.width * 4u];
            uint8_t* dst_row = &out.pixels[(static_cast<size_t>(y_off + y) * max_w + x_off) * 4u];
            std::copy_n(src_row, static_cast<size_t>(pimg.width) * 4u, dst_row);
        }
        y_off += pimg.height + gap;
    }
    return out;
}

} // namespace

ImageRGBA rasterize_page(const PageDrawList& page, const FontBundle& fonts, float dpi, bool transparent_bg)
{
    const float scale = std::max(0.25f, dpi / 72.0f);
    ImageRGBA img;
    img.width = std::max(1u, static_cast<uint32_t>(std::ceil(page.width_pt * scale)));
    img.height = std::max(1u, static_cast<uint32_t>(std::ceil(page.height_pt * scale)));
    img.pixels.resize(static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 4u);

    const ColorRGBA bg = transparent_bg ? ColorRGBA{0, 0, 0, 0} : page.bg;
    for (size_t i = 0; i < static_cast<size_t>(img.width) * static_cast<size_t>(img.height); ++i)
    {
        img.pixels[i * 4 + 0] = bg.r;
        img.pixels[i * 4 + 1] = bg.g;
        img.pixels[i * 4 + 2] = bg.b;
        img.pixels[i * 4 + 3] = bg.a;
    }

    // Lines
    for (const auto& l : page.lines)
    {
        const float half_w = std::max(0.45f, l.thickness * scale * 0.5f);
        draw_aa_segment(img, l.x0 * scale, l.y0 * scale, l.x1 * scale, l.y1 * scale, half_w, l.color);
    }

    // Quads
    for (const auto& q : page.quads)
    {
        float qx[4], qy[4];
        for (int i = 0; i < 4; ++i)
        {
            qx[i] = q.x[i] * scale;
            qy[i] = q.y[i] * scale;
        }
        draw_aa_quad(img, qx, qy, q.color);
    }

    // Cubic Bezier curves
    for (const auto& c : page.curves)
    {
        const float x0 = c.x0 * scale, y0 = c.y0 * scale;
        const float cx0 = c.cx0 * scale, cy0 = c.cy0 * scale;
        const float cx1 = c.cx1 * scale, cy1 = c.cy1 * scale;
        const float x1 = c.x1 * scale, y1 = c.y1 * scale;
        const float approx_len = std::hypot(x1 - x0, y1 - y0);
        const int steps = std::clamp(static_cast<int>(approx_len * 0.35f), 10, 48);
        const float half_w = std::max(0.5f, c.thickness * scale * 0.5f);

        float px = x0, py = y0;
        for (int i = 1; i <= steps; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const float u = 1.0f - t;
            const float nx = u * u * u * x0 + 3.0f * u * u * t * cx0 + 3.0f * u * t * t * cx1 + t * t * t * x1;
            const float ny = u * u * u * y0 + 3.0f * u * u * t * cy0 + 3.0f * u * t * t * cy1 + t * t * t * y1;
            draw_aa_segment(img, px, py, nx, ny, half_w, c.color);
            px = nx;
            py = ny;
        }
    }

    // Glyphs (subpixel antialiased via stb_truetype)
    std::vector<uint8_t> scratch;
    for (const auto& g : page.glyphs)
    {
        const FontFace& face = fonts.get(g.font);
        const auto* fi = static_cast<const stbtt_fontinfo*>(face.stb_fontinfo());
        if (!fi)
        {
            continue;
        }
        const float s = face.scale_for_em(g.size_pt * scale);
        const float fx = g.x * scale;
        const float fy = g.y * scale;
        const int ix_base = static_cast<int>(std::floor(fx));
        const int iy_base = static_cast<int>(std::floor(fy));
        const float shift_x = fx - static_cast<float>(ix_base);
        const float shift_y = fy - static_cast<float>(iy_base);

        int ix0 = 0, iy0 = 0, ix1 = 0, iy1 = 0;
        stbtt_GetGlyphBitmapBoxSubpixel(fi, static_cast<int>(g.glyph_id), s, s, shift_x, shift_y, &ix0, &iy0, &ix1,
                                        &iy1);
        const int bw = ix1 - ix0;
        const int bh = iy1 - iy0;
        if (bw <= 0 || bh <= 0)
        {
            continue;
        }
        scratch.assign(static_cast<size_t>(bw) * static_cast<size_t>(bh), 0u);
        stbtt_MakeGlyphBitmapSubpixel(fi, scratch.data(), bw, bh, bw, s, s, shift_x, shift_y,
                                      static_cast<int>(g.glyph_id));

        const int dst_x0 = ix_base + ix0;
        const int dst_y0 = iy_base + iy0;
        for (int y = 0; y < bh; ++y)
        {
            const int py = dst_y0 + y;
            if (py < 0 || py >= static_cast<int>(img.height))
            {
                continue;
            }
            for (int x = 0; x < bw; ++x)
            {
                const int px = dst_x0 + x;
                if (px < 0 || px >= static_cast<int>(img.width))
                {
                    continue;
                }
                const uint8_t a = scratch[static_cast<size_t>(y) * static_cast<size_t>(bw) + static_cast<size_t>(x)];
                if (a > 0)
                {
                    blend_pixel(&img.pixels[(static_cast<size_t>(py) * img.width + static_cast<size_t>(px)) * 4u],
                                g.color, static_cast<float>(a) / 255.0f);
                }
            }
        }
    }

    return img;
}

std::string numbered_page_path(const std::string& base_path, size_t page_1based)
{
    const std::filesystem::path p(base_path);
    const std::string stem = p.stem().string();
    const std::string ext = p.extension().string();
    const std::filesystem::path out = p.parent_path() / (stem + "-" + std::to_string(page_1based) + ext);
    return out.string();
}

bool export_png(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, float dpi,
                bool transparent_bg, int page_index, std::string* err, bool stitch_pages,
                std::vector<std::string>* written_paths)
{
    if (layout.pages.empty())
    {
        if (err)
        {
            *err = "nothing to export";
        }
        return false;
    }

    if (page_index < 0 && layout.pages.size() > 1 && !stitch_pages)
    {
        for (size_t i = 0; i < layout.pages.size(); ++i)
        {
            const std::string page_path = numbered_page_path(path, i + 1);
            if (!export_png(page_path, layout, fonts, dpi, transparent_bg, static_cast<int>(i), err, true,
                            written_paths))
            {
                return false;
            }
        }
        return true;
    }

    const ImageRGBA img = build_combined_image(layout, fonts, dpi, transparent_bg, page_index);
    if (img.width == 0 || img.height == 0)
    {
        if (err)
        {
            *err = "nothing to export";
        }
        return false;
    }
    const int ok = stbi_write_png(path.c_str(), static_cast<int>(img.width), static_cast<int>(img.height), 4,
                                  img.pixels.data(), static_cast<int>(img.width * 4u));
    if (!ok)
    {
        if (err)
        {
            *err = "failed writing PNG file: " + path;
        }
        return false;
    }
    if (written_paths)
    {
        written_paths->push_back(path);
    }
    return true;
}

bool export_jpg(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, float dpi, int quality,
                int page_index, std::string* err, bool stitch_pages, std::vector<std::string>* written_paths)
{
    if (layout.pages.empty())
    {
        if (err)
        {
            *err = "nothing to export";
        }
        return false;
    }

    if (page_index < 0 && layout.pages.size() > 1 && !stitch_pages)
    {
        for (size_t i = 0; i < layout.pages.size(); ++i)
        {
            const std::string page_path = numbered_page_path(path, i + 1);
            if (!export_jpg(page_path, layout, fonts, dpi, quality, static_cast<int>(i), err, true, written_paths))
            {
                return false;
            }
        }
        return true;
    }

    const ImageRGBA img = build_combined_image(layout, fonts, dpi, /*transparent_bg=*/false, page_index);
    if (img.width == 0 || img.height == 0)
    {
        if (err)
        {
            *err = "nothing to export";
        }
        return false;
    }
    std::vector<uint8_t> rgb(static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 3u);
    for (size_t i = 0; i < static_cast<size_t>(img.width) * static_cast<size_t>(img.height); ++i)
    {
        rgb[i * 3 + 0] = img.pixels[i * 4 + 0];
        rgb[i * 3 + 1] = img.pixels[i * 4 + 1];
        rgb[i * 3 + 2] = img.pixels[i * 4 + 2];
    }
    const int ok = stbi_write_jpg(path.c_str(), static_cast<int>(img.width), static_cast<int>(img.height), 3,
                                  rgb.data(), std::clamp(quality, 1, 100));
    if (!ok)
    {
        if (err)
        {
            *err = "failed writing JPG file: " + path;
        }
        return false;
    }
    if (written_paths)
    {
        written_paths->push_back(path);
    }
    return true;
}

bool write_png_rgba(const std::string& path, uint32_t width, uint32_t height, const uint8_t* rgba_pixels,
                    int stride_bytes, std::string* err)
{
    if (!rgba_pixels || width == 0 || height == 0)
    {
        if (err)
        {
            *err = "empty RGBA buffer";
        }
        return false;
    }
    const int stride = (stride_bytes > 0) ? stride_bytes : static_cast<int>(width * 4u);
    const int ok =
        stbi_write_png(path.c_str(), static_cast<int>(width), static_cast<int>(height), 4, rgba_pixels, stride);
    if (!ok)
    {
        if (err)
        {
            *err = "failed writing PNG file: " + path;
        }
        return false;
    }
    return true;
}

} // namespace takt
