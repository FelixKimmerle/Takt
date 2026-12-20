#pragma once

#include "score.hpp"

#include <cctype>
#include <optional>
#include <string>
#include <string_view>

namespace takt::detail
{

inline std::string trim(std::string_view sv)
{
    size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start])))
    {
        ++start;
    }
    size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1])))
    {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

// Result of scanning a double-quoted lyric string such as "Al-" or "\"Hoh!\"".
struct QuotedString
{
    std::string text;    // decoded contents without the surrounding quotes
    size_t length = 0;   // bytes consumed from the opening quote (inclusive of the closing quote if any)
    bool closed = false; // false when the line ended before the closing quote
};

// Scans a single-line quoted string starting at src[start] == '"'. `\"` and `\\` are escapes;
// any other backslash is kept literally so text like "a\b" survives unchanged. Shared by the
// parser and the LSP lexer so both agree on what a lyric is.
inline QuotedString scan_quoted_string(std::string_view src, size_t start)
{
    QuotedString out;
    size_t i = start + 1; // skip the opening quote
    while (i < src.size() && src[i] != '\n' && src[i] != '\r')
    {
        const char c = src[i];
        if (c == '"')
        {
            ++i;
            out.closed = true;
            break;
        }
        if (c == '\\' && i + 1 < src.size() && (src[i + 1] == '"' || src[i + 1] == '\\'))
        {
            out.text.push_back(src[i + 1]);
            i += 2;
            continue;
        }
        out.text.push_back(c);
        ++i;
    }
    out.length = i - start;
    return out;
}

inline std::string to_lower(std::string_view sv)
{
    std::string out(sv);
    for (char& ch : out)
    {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

inline bool parse_step_char(char ch, Step& out_step)
{
    switch (std::toupper(static_cast<unsigned char>(ch)))
    {
    case 'C':
        out_step = Step::C;
        return true;
    case 'D':
        out_step = Step::D;
        return true;
    case 'E':
        out_step = Step::E;
        return true;
    case 'F':
        out_step = Step::F;
        return true;
    case 'G':
        out_step = Step::G;
        return true;
    case 'A':
        out_step = Step::A;
        return true;
    case 'B':
        out_step = Step::B;
        return true;
    default:
        return false;
    }
}

inline std::optional<DurationBase> parse_duration_base(int denominator)
{
    switch (denominator)
    {
    case 1:
        return DurationBase::Whole;
    case 2:
        return DurationBase::Half;
    case 4:
        return DurationBase::Quarter;
    case 8:
        return DurationBase::Eighth;
    case 16:
        return DurationBase::Sixteenth;
    case 32:
        return DurationBase::ThirtySecond;
    default:
        return std::nullopt;
    }
}

} // namespace takt::detail
