#pragma once

// Building blocks of serialize_takt(), shared with the source updater (takt_source_update.cpp)
// so that both produce identical text for the same musical content.

#include "score.hpp"

#include <string>
#include <utility>
#include <vector>

namespace takt::detail
{

// Score-level header lines as serialize_takt() writes them, in order: {key, value}.
// The title is always listed (empty when cleared), so that an empty title does not read back as
// the parser's "Untitled" default.
std::vector<std::pair<std::string, std::string>> header_entries(const Score& score);

// `key: value`, or just `key:` for an empty value (no trailing space).
std::string header_line(const std::string& key, const std::string& value);

// Whether staff `si` needs an explicit `staff:` line, and that line (without newline).
bool staff_needs_declaration(const Score& score, size_t si);
std::string staff_declaration(const Score& score, size_t si);

// One measure: opening barline (at a line start, or when it is not a plain `|`), directives,
// events and the closing barline. No surrounding whitespace.
std::string measure_text(const Score& score, size_t si, size_t mi, bool at_line_start);

// Splits a trimmed `key: value` header line (known keys only, as the parser accepts them).
// The key is lower-cased; the value is trimmed and may still contain a trailing `// comment`.
bool split_header_line(const std::string& line, std::string& key, std::string& value);

} // namespace takt::detail
