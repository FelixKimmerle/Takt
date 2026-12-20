#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace takt
{

namespace smufl
{
// Standard Music Font Layout (SMuFL) Unicode codepoints (Bravura)
inline constexpr uint32_t kBrace = 0xE000;
inline constexpr uint32_t kGClef = 0xE050;
inline constexpr uint32_t kCClef = 0xE05C;
inline constexpr uint32_t kFClef = 0xE062;

inline constexpr uint32_t kTimeSig0 = 0xE080;

inline constexpr uint32_t kNoteheadWhole = 0xE0A2;
inline constexpr uint32_t kNoteheadHalf = 0xE0A3;
inline constexpr uint32_t kNoteheadBlack = 0xE0A4;

inline constexpr uint32_t kAugmentationDot = 0xE1E7;

inline constexpr uint32_t kFlag8thUp = 0xE240;
inline constexpr uint32_t kFlag8thDown = 0xE241;
inline constexpr uint32_t kFlag16thUp = 0xE242;
inline constexpr uint32_t kFlag16thDown = 0xE243;
inline constexpr uint32_t kFlag32ndUp = 0xE244;
inline constexpr uint32_t kFlag32ndDown = 0xE245;

inline constexpr uint32_t kAccFlat = 0xE260;
inline constexpr uint32_t kAccNatural = 0xE261;
inline constexpr uint32_t kAccSharp = 0xE262;
inline constexpr uint32_t kAccDoubleSharp = 0xE263;
inline constexpr uint32_t kAccDoubleFlat = 0xE264;

inline constexpr uint32_t kArticAccentAbove = 0xE4A0;
inline constexpr uint32_t kArticAccentBelow = 0xE4A1;
inline constexpr uint32_t kArticStaccatoAbove = 0xE4A2;
inline constexpr uint32_t kArticStaccatoBelow = 0xE4A3;
inline constexpr uint32_t kArticTenutoAbove = 0xE4A4;
inline constexpr uint32_t kArticTenutoBelow = 0xE4A5;
inline constexpr uint32_t kFermataAbove = 0xE4C0;
inline constexpr uint32_t kFermataBelow = 0xE4C1;

inline constexpr uint32_t kRestWhole = 0xE4E3;
inline constexpr uint32_t kRestHalf = 0xE4E4;
inline constexpr uint32_t kRestQuarter = 0xE4E5;
inline constexpr uint32_t kRest8th = 0xE4E6;
inline constexpr uint32_t kRest16th = 0xE4E7;
inline constexpr uint32_t kRest32nd = 0xE4E8;

inline constexpr uint32_t kDynPiano = 0xE520;
inline constexpr uint32_t kDynMezzo = 0xE521;
inline constexpr uint32_t kDynForte = 0xE522;
inline constexpr uint32_t kDynPP = 0xE52B;
inline constexpr uint32_t kDynMP = 0xE52C;
inline constexpr uint32_t kDynMF = 0xE52D;
inline constexpr uint32_t kDynFF = 0xE52F;

inline constexpr uint32_t kMetNoteQuarterUp = 0xECA5;
} // namespace smufl

struct GlyphBox
{
    float x0 = 0.0f;
    float y0 = 0.0f; // upward relative to baseline (y-up)
    float x1 = 0.0f;
    float y1 = 0.0f;
};

class FontFace
{
  public:
    FontFace();
    ~FontFace();
    FontFace(FontFace&&) noexcept;
    FontFace& operator=(FontFace&&) noexcept;
    FontFace(const FontFace&) = delete;
    FontFace& operator=(const FontFace&) = delete;

    bool load_memory(std::span<const uint8_t> bytes, std::string* err = nullptr);
    bool load_file(const std::string& path, std::string* err = nullptr);

    bool is_loaded() const
    {
        return loaded_;
    }

    uint32_t glyph_index(uint32_t codepoint) const;
    int units_per_em() const
    {
        return units_per_em_;
    }
    float scale_for_em(float em_pt) const;
    float advance_width(uint32_t glyph_id, float em_pt) const;
    GlyphBox glyph_bbox(uint32_t glyph_id, float em_pt) const;
    float measure_text(const std::string& utf8, float em_pt) const;

    const void* stb_fontinfo() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::vector<uint8_t> owned_bytes_;
    bool loaded_ = false;
    int units_per_em_ = 1000;
};

enum class FontKind : uint8_t
{
    Music = 0,
    Text = 1,
    Sans = 2
};

struct FontBundle
{
    FontFace music; // Bravura (SMuFL)
    FontFace text;  // DejaVu Serif (score titles, tempo, lyrics, bar numbers)
    FontFace sans;  // DejaVu Sans (clean labels)

    bool load_default(std::string* err = nullptr);
    const FontFace& get(FontKind kind) const;
};

// Decode next UTF-8 codepoint from string, advancing index
uint32_t decode_utf8_next(const std::string& s, size_t& i);

} // namespace takt
