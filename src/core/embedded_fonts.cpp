#include "embedded_fonts.hpp"

namespace takt::detail
{

#ifdef TAKT_EMBED_FONTS
namespace
{
const uint8_t kBravuraBytes[] = {
#include "takt_font_bravura.inc"
};
const uint8_t kSerifBytes[] = {
#include "takt_font_serif.inc"
};
const uint8_t kSansBytes[] = {
#include "takt_font_sans.inc"
};
const uint8_t kMonoBytes[] = {
#include "takt_font_mono.inc"
};
} // namespace

std::span<const uint8_t> embedded_bravura_bytes()
{
    return kBravuraBytes;
}
std::span<const uint8_t> embedded_serif_bytes()
{
    return kSerifBytes;
}
std::span<const uint8_t> embedded_sans_bytes()
{
    return kSansBytes;
}
std::span<const uint8_t> embedded_mono_bytes()
{
    return kMonoBytes;
}
#else
std::span<const uint8_t> embedded_bravura_bytes()
{
    return {};
}
std::span<const uint8_t> embedded_serif_bytes()
{
    return {};
}
std::span<const uint8_t> embedded_sans_bytes()
{
    return {};
}
std::span<const uint8_t> embedded_mono_bytes()
{
    return {};
}
#endif

} // namespace takt::detail
