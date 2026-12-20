#include "export.hpp"

#include <stb_truetype.h>

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace takt
{
namespace
{

std::string hex_rgb(ColorRGBA c)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", c.r, c.g, c.b);
    return buf;
}

void emit_page_svg(std::string& svg, const PageDrawList& page, const FontBundle& fonts, float y_offset,
                   bool transparent_bg)
{
    char buf[256];
    if (!transparent_bg && page.bg.a > 0)
    {
        std::snprintf(buf, sizeof(buf),
                      "  <rect x=\"0\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\" fill-opacity=\"%.4f\"/>\n",
                      y_offset, page.width_pt, page.height_pt, hex_rgb(page.bg).c_str(),
                      static_cast<double>(page.bg.a) / 255.0);
        svg += buf;
    }

    for (const auto& l : page.lines)
    {
        std::snprintf(buf, sizeof(buf),
                      "  <line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"%s\" stroke-opacity=\"%.4f\" "
                      "stroke-width=\"%.2f\" stroke-linecap=\"round\"/>\n",
                      l.x0, l.y0 + y_offset, l.x1, l.y1 + y_offset, hex_rgb(l.color).c_str(),
                      static_cast<double>(l.color.a) / 255.0, l.thickness);
        svg += buf;
    }

    for (const auto& q : page.quads)
    {
        std::snprintf(buf, sizeof(buf),
                      "  <polygon points=\"%.2f,%.2f %.2f,%.2f %.2f,%.2f %.2f,%.2f\" fill=\"%s\" "
                      "fill-opacity=\"%.4f\"/>\n",
                      q.x[0], q.y[0] + y_offset, q.x[1], q.y[1] + y_offset, q.x[2], q.y[2] + y_offset, q.x[3],
                      q.y[3] + y_offset, hex_rgb(q.color).c_str(), static_cast<double>(q.color.a) / 255.0);
        svg += buf;
    }

    for (const auto& c : page.curves)
    {
        std::snprintf(buf, sizeof(buf),
                      "  <path fill=\"none\" stroke=\"%s\" stroke-opacity=\"%.4f\" stroke-width=\"%.2f\" "
                      "stroke-linecap=\"round\" d=\"M%.2f %.2f C%.2f %.2f %.2f %.2f %.2f %.2f\"/>\n",
                      hex_rgb(c.color).c_str(), static_cast<double>(c.color.a) / 255.0, c.thickness, c.x0,
                      c.y0 + y_offset, c.cx0, c.cy0 + y_offset, c.cx1, c.cy1 + y_offset, c.x1, c.y1 + y_offset);
        svg += buf;
    }

    for (const auto& g : page.glyphs)
    {
        const FontFace& face = fonts.get(g.font);
        const auto* fi = static_cast<const stbtt_fontinfo*>(face.stb_fontinfo());
        if (!fi)
        {
            continue;
        }
        stbtt_vertex* verts = nullptr;
        const int nverts = stbtt_GetGlyphShape(fi, static_cast<int>(g.glyph_id), &verts);
        if (nverts <= 0 || !verts)
        {
            continue;
        }
        const float s = face.scale_for_em(g.size_pt);
        const float ox = g.x;
        const float oy = g.y + y_offset;

        std::string d;
        char seg[192];
        for (int i = 0; i < nverts; ++i)
        {
            const auto& v = verts[i];
            const double x = ox + static_cast<double>(v.x) * s;
            const double y = oy - static_cast<double>(v.y) * s;
            switch (v.type)
            {
            case STBTT_vmove:
                if (!d.empty())
                {
                    d += 'Z';
                }
                std::snprintf(seg, sizeof(seg), "M%.2f %.2f", x, y);
                d += seg;
                break;
            case STBTT_vline:
                std::snprintf(seg, sizeof(seg), "L%.2f %.2f", x, y);
                d += seg;
                break;
            case STBTT_vcurve: {
                const double cx = ox + static_cast<double>(v.cx) * s;
                const double cy = oy - static_cast<double>(v.cy) * s;
                std::snprintf(seg, sizeof(seg), "Q%.2f %.2f %.2f %.2f", cx, cy, x, y);
                d += seg;
                break;
            }
            case STBTT_vcubic: {
                const double cx = ox + static_cast<double>(v.cx) * s;
                const double cy = oy - static_cast<double>(v.cy) * s;
                const double cx1 = ox + static_cast<double>(v.cx1) * s;
                const double cy1 = oy - static_cast<double>(v.cy1) * s;
                std::snprintf(seg, sizeof(seg), "C%.2f %.2f %.2f %.2f %.2f %.2f", cx, cy, cx1, cy1, x, y);
                d += seg;
                break;
            }
            default:
                break;
            }
        }
        stbtt_FreeShape(fi, verts);

        if (!d.empty())
        {
            std::snprintf(buf, sizeof(buf), "  <path fill=\"%s\" fill-opacity=\"%.4f\" d=\"", hex_rgb(g.color).c_str(),
                          static_cast<double>(g.color.a) / 255.0);
            svg += buf;
            svg += d;
            svg += "Z\"/>\n";
        }
    }
}

} // namespace

std::string export_svg_string(const SheetLayout& layout, const FontBundle& fonts, int page_index, bool transparent_bg)
{
    if (layout.pages.empty())
    {
        return {};
    }

    std::vector<size_t> indices;
    if (page_index >= 0 && static_cast<size_t>(page_index) < layout.pages.size())
    {
        indices.push_back(static_cast<size_t>(page_index));
    }
    else
    {
        for (size_t i = 0; i < layout.pages.size(); ++i)
        {
            indices.push_back(i);
        }
    }

    const float gap = 16.0f;
    float total_w = 0.0f;
    float total_h = 0.0f;
    for (size_t k = 0; k < indices.size(); ++k)
    {
        const auto& p = layout.pages[indices[k]];
        total_w = std::max(total_w, p.width_pt);
        total_h += p.height_pt + (k > 0 ? gap : 0.0f);
    }

    std::string svg;
    svg.reserve(16384);
    char hdr[256];
    std::snprintf(hdr, sizeof(hdr),
                  "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.2fpt\" height=\"%.2fpt\" viewBox=\"0 0 %.2f "
                  "%.2f\">\n",
                  total_w, total_h, total_w, total_h);
    svg += hdr;

    float y_off = 0.0f;
    for (size_t k = 0; k < indices.size(); ++k)
    {
        const auto& p = layout.pages[indices[k]];
        emit_page_svg(svg, p, fonts, y_off, transparent_bg);
        y_off += p.height_pt + gap;
    }

    svg += "</svg>\n";
    return svg;
}

bool export_svg(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, int page_index,
                bool transparent_bg, std::string* err, bool stitch_pages, std::vector<std::string>* written_paths)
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
            if (!export_svg(page_path, layout, fonts, static_cast<int>(i), transparent_bg, err, true, written_paths))
            {
                return false;
            }
        }
        return true;
    }

    const std::string svg = export_svg_string(layout, fonts, page_index, transparent_bg);
    if (svg.empty())
    {
        if (err)
        {
            *err = "nothing to export";
        }
        return false;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
    {
        if (err)
        {
            *err = "failed to open SVG output file: " + path;
        }
        return false;
    }
    out.write(svg.data(), static_cast<std::streamsize>(svg.size()));
    if (!out.good())
    {
        if (err)
        {
            *err = "failed writing SVG file: " + path;
        }
        return false;
    }
    if (written_paths)
    {
        written_paths->push_back(path);
    }
    return true;
}

} // namespace takt
