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
