#include "font.hpp"

#include "embedded_fonts.hpp"

#include <stb_truetype.h>

#include <filesystem>
#include <fstream>

namespace takt
{

struct FontFace::Impl
{
    stbtt_fontinfo info{};
};

FontFace::FontFace() : impl_(std::make_unique<Impl>())
{
}

FontFace::~FontFace() = default;
FontFace::FontFace(FontFace&&) noexcept = default;
FontFace& FontFace::operator=(FontFace&&) noexcept = default;

bool FontFace::load_memory(std::span<const uint8_t> bytes, std::string* err)
{
    if (bytes.empty())
    {
        if (err)
        {
            *err = "empty font data";
        }
        return false;
    }
    stbtt_fontinfo tmp{};
    const int offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
    if (offset < 0 || !stbtt_InitFont(&tmp, bytes.data(), offset))
    {
        if (err)
        {
            *err = "stbtt_InitFont failed";
        }
        return false;
    }

    if (!impl_)
    {
        impl_ = std::make_unique<Impl>();
    }
    impl_->info = tmp;

    // Extract unitsPerEm from head table via stb_truetype's scale API
    const float s = stbtt_ScaleForMappingEmToPixels(&impl_->info, 1000.0f);
    units_per_em_ = (s > 0.0f) ? static_cast<int>(1000.0f / s + 0.5f) : 1000;
    loaded_ = true;
    return true;
}

bool FontFace::load_file(const std::string& path, std::string* err)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
    {
        if (err)
        {
            *err = "cannot open font file: " + path;
        }
        return false;
    }
    const std::streamsize sz = in.tellg();
    if (sz <= 0)
    {
        if (err)
        {
            *err = "empty font file: " + path;
        }
        return false;
    }
    owned_bytes_.resize(static_cast<size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(owned_bytes_.data()), sz))
    {
        if (err)
        {
            *err = "failed reading font file: " + path;
        }
        return false;
    }
    return load_memory(owned_bytes_, err);
}

uint32_t FontFace::glyph_index(uint32_t codepoint) const
{
    if (!loaded_ || !impl_)
    {
        return 0;
    }
    return static_cast<uint32_t>(stbtt_FindGlyphIndex(&impl_->info, static_cast<int>(codepoint)));
}

float FontFace::scale_for_em(float em_pt) const
{
    if (!loaded_ || !impl_)
    {
        return 0.0f;
    }
    return stbtt_ScaleForMappingEmToPixels(&impl_->info, em_pt);
}

float FontFace::advance_width(uint32_t glyph_id, float em_pt) const
{
    if (!loaded_ || !impl_)
    {
        return 0.0f;
    }
    int adv = 0;
    int lsb = 0;
    stbtt_GetGlyphHMetrics(&impl_->info, static_cast<int>(glyph_id), &adv, &lsb);
    return static_cast<float>(adv) * scale_for_em(em_pt);
}

GlyphBox FontFace::glyph_bbox(uint32_t glyph_id, float em_pt) const
{
    GlyphBox box{};
    if (!loaded_ || !impl_)
    {
        return box;
    }
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (stbtt_GetGlyphBox(&impl_->info, static_cast<int>(glyph_id), &x0, &y0, &x1, &y1))
    {
        const float s = scale_for_em(em_pt);
        box.x0 = static_cast<float>(x0) * s;
        box.y0 = static_cast<float>(y0) * s;
        box.x1 = static_cast<float>(x1) * s;
        box.y1 = static_cast<float>(y1) * s;
    }
    return box;
}

float FontFace::measure_text(const std::string& utf8, float em_pt) const
{
    if (!loaded_ || !impl_)
    {
        return 0.0f;
    }
    const float s = scale_for_em(em_pt);
    float w = 0.0f;
    uint32_t prev_g = 0;
    size_t i = 0;
    while (i < utf8.size())
    {
        const uint32_t cp = decode_utf8_next(utf8, i);
        const uint32_t g = glyph_index(cp);
        if (prev_g != 0 && g != 0)
        {
            w += static_cast<float>(
                     stbtt_GetGlyphKernAdvance(&impl_->info, static_cast<int>(prev_g), static_cast<int>(g))) *
                 s;
        }
        int adv = 0, lsb = 0;
        stbtt_GetGlyphHMetrics(&impl_->info, static_cast<int>(g), &adv, &lsb);
        w += static_cast<float>(adv) * s;
        prev_g = g;
    }
    return w;
}

const void* FontFace::stb_fontinfo() const
{
    return (loaded_ && impl_) ? static_cast<const void*>(&impl_->info) : nullptr;
}

bool FontBundle::load_default(std::string* err)
{
    const auto bravura = detail::embedded_bravura_bytes();
    if (!bravura.empty())
    {
        if (!music.load_memory(bravura, err))
        {
            return false;
        }
    }
    else
    {
        const char* const music_candidates[] = {
            "build/debug/generated/Bravura.otf",
            "build/release/generated/Bravura.otf",
            "/usr/share/fonts/bravura/Bravura.otf",
            "/usr/share/fonts/OTF/Bravura.otf",
        };
        bool ok = false;
        for (const char* p : music_candidates)
        {
            if (std::filesystem::exists(p) && music.load_file(p, err))
            {
                ok = true;
                break;
            }
        }
        if (!ok)
        {
            if (err)
            {
                *err = "Bravura.otf music font not found (build with --embed-fonts)";
            }
            return false;
        }
    }

    const auto serif = detail::embedded_serif_bytes();
    if (!serif.empty())
    {
        if (!text.load_memory(serif, err))
        {
            return false;
        }
    }
    else
    {
        const char* const text_candidates[] = {
            "/usr/share/fonts/TTF/DejaVuSerif.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
            "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        };
        for (const char* p : text_candidates)
        {
            if (std::filesystem::exists(p) && text.load_file(p, nullptr))
            {
                break;
            }
        }
    }

    const auto sans_bytes = detail::embedded_sans_bytes();
    if (!sans_bytes.empty())
    {
        sans.load_memory(sans_bytes, nullptr);
    }
    else
    {
        const char* const sans_candidates[] = {
            "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        };
        for (const char* p : sans_candidates)
        {
            if (std::filesystem::exists(p) && sans.load_file(p, nullptr))
            {
                break;
            }
        }
    }

    return true;
}

const FontFace& FontBundle::get(FontKind kind) const
{
    switch (kind)
    {
    case FontKind::Music:
        return music;
    case FontKind::Text:
        return text.is_loaded() ? text : sans;
    case FontKind::Sans:
        return sans.is_loaded() ? sans : text;
    }
    return music;
}

uint32_t decode_utf8_next(const std::string& s, size_t& i)
{
    if (i >= s.size())
    {
        return 0;
    }
    const uint8_t c0 = static_cast<uint8_t>(s[i++]);
    if (c0 < 0x80u)
    {
        return c0;
    }
    if ((c0 & 0xE0u) == 0xC0u && i < s.size())
    {
        const uint8_t c1 = static_cast<uint8_t>(s[i++]);
        return ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
    }
    if ((c0 & 0xF0u) == 0xE0u && i + 1 < s.size())
    {
        const uint8_t c1 = static_cast<uint8_t>(s[i++]);
        const uint8_t c2 = static_cast<uint8_t>(s[i++]);
        return ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
    }
    if ((c0 & 0xF8u) == 0xF0u && i + 2 < s.size())
    {
        const uint8_t c1 = static_cast<uint8_t>(s[i++]);
        const uint8_t c2 = static_cast<uint8_t>(s[i++]);
        const uint8_t c3 = static_cast<uint8_t>(s[i++]);
        return ((c0 & 0x07u) << 18) | ((c1 & 0x3Fu) << 12) | ((c2 & 0x3Fu) << 6) | (c3 & 0x3Fu);
    }
    return '?';
}

} // namespace takt
