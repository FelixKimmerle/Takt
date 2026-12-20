#include "export.hpp"

#include <stb_truetype.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace takt
{
namespace
{

void append_fmt(std::string& dst, const char* fmt, double a)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), fmt, a);
    dst += buf;
}

void append_rgb(std::string& dst, ColorRGBA c, bool stroke)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.4f %.4f %.4f %s\n", static_cast<double>(c.r) / 255.0,
                  static_cast<double>(c.g) / 255.0, static_cast<double>(c.b) / 255.0, stroke ? "RG" : "rg");
    dst += buf;
}

std::string build_page_stream(const PageDrawList& page, const FontBundle& fonts)
{
    std::string s;
    s.reserve(16384);
    const double H = static_cast<double>(page.height_pt);
    char buf[256];

    // Background fill
    if (page.bg.a > 0)
    {
        append_rgb(s, page.bg, false);
        std::snprintf(buf, sizeof(buf), "0 0 %.2f %.2f re f\n", static_cast<double>(page.width_pt), H);
        s += buf;
    }

    // Round line caps and joins
    s += "1 J 1 j\n";

    // Lines
    for (const auto& l : page.lines)
    {
        append_rgb(s, l.color, true);
        std::snprintf(buf, sizeof(buf), "%.3f w %.2f %.2f m %.2f %.2f l S\n", static_cast<double>(l.thickness),
                      static_cast<double>(l.x0), H - static_cast<double>(l.y0), static_cast<double>(l.x1),
                      H - static_cast<double>(l.y1));
        s += buf;
    }

    // Quads (beams, thick barlines, dots)
    for (const auto& q : page.quads)
    {
        append_rgb(s, q.color, false);
        std::snprintf(buf, sizeof(buf), "%.2f %.2f m %.2f %.2f l %.2f %.2f l %.2f %.2f l h f\n",
                      static_cast<double>(q.x[0]), H - static_cast<double>(q.y[0]), static_cast<double>(q.x[1]),
                      H - static_cast<double>(q.y[1]), static_cast<double>(q.x[2]), H - static_cast<double>(q.y[2]),
                      static_cast<double>(q.x[3]), H - static_cast<double>(q.y[3]));
        s += buf;
    }

    // Cubic Bezier curves (ties, slurs, braces)
    for (const auto& c : page.curves)
    {
        append_rgb(s, c.color, true);
        std::snprintf(buf, sizeof(buf), "%.3f w %.2f %.2f m %.2f %.2f %.2f %.2f %.2f %.2f c S\n",
                      static_cast<double>(c.thickness), static_cast<double>(c.x0), H - static_cast<double>(c.y0),
                      static_cast<double>(c.cx0), H - static_cast<double>(c.cy0), static_cast<double>(c.cx1),
                      H - static_cast<double>(c.cy1), static_cast<double>(c.x1), H - static_cast<double>(c.y1));
        s += buf;
    }

    // Vector glyph outlines (music & text)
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

        const double sc = static_cast<double>(face.scale_for_em(g.size_pt));
        const double ox = static_cast<double>(g.x);
        const double oy_pdf = H - static_cast<double>(g.y);

        append_rgb(s, g.color, false);
        double cur_x = 0.0;
        double cur_y = 0.0;
        bool has_path = false;

        for (int i = 0; i < nverts; ++i)
        {
            const auto& v = verts[i];
            const double x = ox + static_cast<double>(v.x) * sc;
            const double y = oy_pdf + static_cast<double>(v.y) * sc;
            switch (v.type)
            {
            case STBTT_vmove:
                if (has_path)
                {
                    s += "h\n";
                }
                std::snprintf(buf, sizeof(buf), "%.2f %.2f m\n", x, y);
                s += buf;
                has_path = true;
                break;
            case STBTT_vline:
                std::snprintf(buf, sizeof(buf), "%.2f %.2f l\n", x, y);
                s += buf;
                break;
            case STBTT_vcurve: {
                // Exact quadratic-to-cubic Bezier degree elevation
                const double qx = ox + static_cast<double>(v.cx) * sc;
                const double qy = oy_pdf + static_cast<double>(v.cy) * sc;
                const double c1x = cur_x + (2.0 / 3.0) * (qx - cur_x);
                const double c1y = cur_y + (2.0 / 3.0) * (qy - cur_y);
                const double c2x = x + (2.0 / 3.0) * (qx - x);
                const double c2y = y + (2.0 / 3.0) * (qy - y);
                std::snprintf(buf, sizeof(buf), "%.2f %.2f %.2f %.2f %.2f %.2f c\n", c1x, c1y, c2x, c2y, x, y);
                s += buf;
                break;
            }
            case STBTT_vcubic: {
                const double c1x = ox + static_cast<double>(v.cx) * sc;
                const double c1y = oy_pdf + static_cast<double>(v.cy) * sc;
                const double c2x = ox + static_cast<double>(v.cx1) * sc;
                const double c2y = oy_pdf + static_cast<double>(v.cy1) * sc;
                std::snprintf(buf, sizeof(buf), "%.2f %.2f %.2f %.2f %.2f %.2f c\n", c1x, c1y, c2x, c2y, x, y);
                s += buf;
                break;
            }
            default:
                break;
            }
            cur_x = x;
            cur_y = y;
        }
        stbtt_FreeShape(fi, verts);

        if (has_path)
        {
            s += "h f\n";
        }
    }

    (void)append_fmt;
    return s;
}

} // namespace

std::string export_pdf_bytes(const SheetLayout& layout, const FontBundle& fonts)
{
    if (layout.pages.empty())
    {
        return {};
    }

    // Object numbering:
    // 1 = Catalog
    // 2 = Pages
    // For page i (0..N-1):
    //   Page obj    = 3 + 2*i
    //   Content obj = 4 + 2*i
    const size_t n_pages = layout.pages.size();
    const size_t total_objs = 2 + 2 * n_pages;
    std::vector<size_t> offsets(total_objs + 1, 0);

    std::string pdf;
    pdf.reserve(32768 * n_pages);
    pdf += "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";

    auto begin_obj = [&](size_t id)
    {
        offsets[id] = pdf.size();
        pdf += std::to_string(id) + " 0 obj\n";
    };

    // 1: Catalog
    begin_obj(1);
    pdf += "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";

    // 2: Pages
    begin_obj(2);
    pdf += "<< /Type /Pages /Kids [";
    for (size_t i = 0; i < n_pages; ++i)
    {
        if (i > 0)
        {
            pdf += ' ';
        }
        pdf += std::to_string(3 + 2 * i) + " 0 R";
    }
    pdf += "] /Count " + std::to_string(n_pages) + " >>\nendobj\n";

    // Page & Content objects
    char buf[256];
    for (size_t i = 0; i < n_pages; ++i)
    {
        const auto& page = layout.pages[i];
        const size_t page_id = 3 + 2 * i;
        const size_t content_id = 4 + 2 * i;
        const std::string stream = build_page_stream(page, fonts);

        begin_obj(page_id);
        std::snprintf(buf, sizeof(buf),
                      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.2f %.2f] /Contents %zu 0 R /Resources << >> >>\n"
                      "endobj\n",
                      static_cast<double>(page.width_pt), static_cast<double>(page.height_pt), content_id);
        pdf += buf;

        begin_obj(content_id);
        pdf += "<< /Length " + std::to_string(stream.size()) + " >>\nstream\n";
        pdf += stream;
        pdf += "endstream\nendobj\n";
    }

    // XRef table
    const size_t xref_pos = pdf.size();
    pdf += "xref\n0 " + std::to_string(total_objs + 1) + "\n";
    pdf += "0000000000 65535 f \n";
    for (size_t id = 1; id <= total_objs; ++id)
    {
        std::snprintf(buf, sizeof(buf), "%010zu 00000 n \n", offsets[id]);
        pdf += buf;
    }

    pdf += "trailer\n<< /Size " + std::to_string(total_objs + 1) + " /Root 1 0 R >>\n";
    pdf += "startxref\n" + std::to_string(xref_pos) + "\n%%EOF\n";
    return pdf;
}

bool export_pdf(const std::string& path, const SheetLayout& layout, const FontBundle& fonts, std::string* err)
{
    const std::string bytes = export_pdf_bytes(layout, fonts);
    if (bytes.empty())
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
            *err = "failed to open PDF output file: " + path;
        }
        return false;
    }
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out.good())
    {
        if (err)
        {
            *err = "failed writing PDF file: " + path;
        }
        return false;
    }
    return true;
}

} // namespace takt
