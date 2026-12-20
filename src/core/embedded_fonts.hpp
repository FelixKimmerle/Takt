#pragma once

#include <cstdint>
#include <span>

namespace takt::detail
{

std::span<const uint8_t> embedded_bravura_bytes();
std::span<const uint8_t> embedded_serif_bytes();
std::span<const uint8_t> embedded_sans_bytes();
std::span<const uint8_t> embedded_mono_bytes();

} // namespace takt::detail
