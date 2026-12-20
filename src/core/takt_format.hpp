#pragma once

#include "score.hpp"

#include <string>
#include <vector>

namespace takt
{

struct ParseError
{
    int line = 1;     // 1-based start line
    int col = 1;      // 1-based start column
    int end_line = 1; // 1-based end line
    int end_col = 2;  // 1-based exclusive end column
    std::string message;
};

struct ParseResult
{
    bool ok = false;
    Score score;
    std::vector<ParseError> errors;
};

ParseResult parse_takt(const std::string& text);
std::string serialize_takt(const Score& score);

struct FormatOptions
{
    int max_width = 100; // music lines longer than this wrap after a barline
};

struct FormatResult
{
    bool ok = false;      // false: `text` is the unchanged input and `error` says why
    bool changed = false; // formatting produced different text
    std::string text;
    std::string error;
};

// Canonical formatting of .takt source text (see takt_formatter.cpp for the rules). Keeps
// comments and the author's line breaks; refuses to format sources with parse errors.
FormatResult format_takt_source(const std::string& src, const FormatOptions& options = {});

// serialize_takt() followed by format_takt_source(): the canonical text for a Score.
std::string format_serialized(const Score& score, const FormatOptions& options = {});

// Rewrites `old_text` so it describes `score` (typically `old_text`'s score after a visual
// edit), keeping comments, blank lines, the grouping of measures into lines and unchanged
// header lines. Relies on Measure::source_line from parsing `old_text`. Always returns text
// that parses to `score`; comments are never dropped.
std::string update_takt_source(const std::string& old_text, const Score& score);

// Reads a whole file byte for byte (no line-ending conversion, so CRLF files stay CRLF).
bool read_text_file(const std::string& path, std::string& out, std::string* io_err = nullptr);
// Reads and parses a .takt file; `out_text` (optional) receives the raw file contents.
bool load_takt_file(const std::string& path, ParseResult& out, std::string* io_err = nullptr,
                    std::string* out_text = nullptr);
bool save_takt_file(const std::string& path, const Score& score, std::string* io_err = nullptr);
// Writes .takt text verbatim (the editor's source, including comments).
bool save_takt_source(const std::string& path, const std::string& text, std::string* io_err = nullptr);

} // namespace takt
