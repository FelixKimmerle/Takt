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

// Appends a decimal digit to a number being scanned, saturating instead of overflowing on absurdly
// long digit runs (the caller then reports the value as out of range).
inline int append_digit(int value, char digit)
{
    constexpr int kSaturated = 1000000;
    return value >= kSaturated ? kSaturated : value * 10 + (digit - '0');
}

// `text` (written with '\n') with the line endings of `reference`: CRLF if `reference` uses CRLF
// (Windows checkouts and editors), else unchanged. Lines already ending in "\r\n" stay as they are.
inline std::string match_line_endings(std::string text, std::string_view reference)
{
    if (reference.find("\r\n") == std::string_view::npos)
    {
        return text;
    }
    std::string out;
    out.reserve(text.size() + text.size() / 16);
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r'))
        {
            out.push_back('\r');
        }
        out.push_back(text[i]);
    }
    return out;
}

// A small non-negative decimal number: only digits after trimming, at most `max_digits` of them.
// Returns -1 otherwise ("120abc", "", "-3", "1e3"). Used for tempo and time signatures.
inline int parse_small_number(std::string_view text, size_t max_digits = 4)
{
    const std::string digits = trim(text);
    if (digits.empty() || digits.size() > max_digits)
    {
        return -1;
    }
    int value = 0;
    for (const char c : digits)
    {
        if (c < '0' || c > '9')
        {
            return -1;
        }
        value = value * 10 + (c - '0');
    }
    return value;
}

// Beats per minute allowed in `tempo:` and `@tempo(...)`.
constexpr int kMinTempo = 20;
constexpr int kMaxTempo = 360;

// True for recognized `.takt` header line keys (expects lower-case `key`).
inline bool is_known_header_key(std::string_view key)
{
    return key == "title" || key == "subtitle" || key == "composer" || key == "tempo" || key == "time" ||
           key == "key" || key == "clef" || key == "instrument" || key == "staff";
}

// Tuplet numbers allowed in `N{...}` and `N:M{...}`.
constexpr int kMaxTupletNumber = 32;

// The normal count of a tuplet written as just `N{...}`: 3 in the time of 2, 2 in the time of 3,
// 5-7 in the time of 4, otherwise N in the time of N-1.
inline int default_tuplet_normal(int actual)
{
    if (actual == 3)
    {
        return 2;
    }
    if (actual == 2)
    {
        return 3;
    }
    if (actual >= 5 && actual <= 7)
    {
        return 4;
    }
    return actual > 1 ? actual - 1 : 1;
}

// A `staff:` header value split into name and property list: "Violin (I) (clef: treble)" gives
// name "Violin (I)" and attributes "clef: treble". The properties are the last parenthesized group
// at the end of the value, so names may contain parentheses. Shared by the parser and formatter.
struct StaffHeaderParts
{
    std::string name;
    std::string attributes;       // text inside the parentheses (untrimmed)
    size_t attributes_offset = 0; // position of `attributes` in the value (for error columns)
    bool has_attributes = false;
};

inline StaffHeaderParts split_staff_header(std::string_view value)
{
    StaffHeaderParts out;
    const size_t rp = (!value.empty() && value.back() == ')') ? value.size() - 1 : std::string_view::npos;
    const size_t lp = (rp == std::string_view::npos) ? std::string_view::npos : value.rfind('(', rp);
    if (lp == std::string_view::npos)
    {
        out.name = trim(value);
        return out;
    }
    out.name = trim(value.substr(0, lp));
    out.attributes = std::string(value.substr(lp + 1, rp - lp - 1));
    out.attributes_offset = lp + 1;
    out.has_attributes = true;
    return out;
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

// An inline directive such as `@time(3/4)`, scanned from src[start] == '@' within one line.
// Shared by the parser and the LSP lexer so both read the same name and argument.
struct DirectiveScan
{
    std::string name;        // lower-cased letters after '@', e.g. "time"
    std::string arg;         // trimmed text between the parentheses
    bool has_paren = false;  // '(' follows the name
    bool closed = false;     // ')' found before the end of the line
    size_t paren_offset = 0; // offset of '(' from `start`
    size_t arg_offset = 0;   // offset of the argument's first non-blank character from `start`
    size_t length = 0;       // bytes consumed: through ')', else to the line end (just the name without '(')
};

inline DirectiveScan scan_directive(std::string_view src, size_t start)
{
    DirectiveScan out;
    size_t i = start + 1; // skip '@'
    while (i < src.size() && std::isalpha(static_cast<unsigned char>(src[i])))
    {
        ++i;
    }
    out.name = to_lower(src.substr(start + 1, i - start - 1));
    if (i < src.size() && src[i] == '(')
    {
        out.has_paren = true;
        out.paren_offset = i - start;
        ++i;
        while (i < src.size() && (src[i] == ' ' || src[i] == '\t' || src[i] == '\r'))
        {
            ++i;
        }
        out.arg_offset = i - start;
        const size_t arg_begin = i;
        while (i < src.size() && src[i] != ')' && src[i] != '\n')
        {
            ++i;
        }
        out.arg = trim(src.substr(arg_begin, i - arg_begin));
        if (i < src.size() && src[i] == ')')
        {
            out.closed = true;
            ++i;
        }
    }
    out.length = i - start;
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
