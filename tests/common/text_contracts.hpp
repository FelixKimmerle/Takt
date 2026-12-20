// The contracts every .takt text must satisfy, shared by the unit tests (on all data files) and the
// libFuzzer target (on generated input). The editor relies on them: visual edits re-serialize
// measures, the formatter runs on save, and the source updater rewrites the user's file.
#pragma once

#include "takt_format.hpp"
#include "takt_lang.hpp"

#include <string>

namespace takt::test
{

// Returns "" when all contracts hold, else a description of the first violation.
inline std::string check_text_contracts(const std::string& text)
{
    const ParseResult parsed = parse_takt(text);
    const AnalysisResult analysis = analyze_takt(text);
    const FormatResult formatted = format_takt_source(text);
    if (analysis.parse_ok != parsed.ok)
    {
        return "analyzer and parser disagree on validity";
    }
    if (!parsed.ok)
    {
        return (!formatted.ok && formatted.text == text) ? "" : "formatter changed invalid input";
    }

    const std::string canonical = serialize_takt(parsed.score);
    const ParseResult reparsed = parse_takt(canonical);
    if (!reparsed.ok)
    {
        return "serialized score does not parse: " + reparsed.errors[0].message;
    }
    if (serialize_takt(reparsed.score) != canonical)
    {
        return "serializer does not round-trip";
    }
    if (!formatted.ok)
    {
        return "valid input does not format: " + formatted.error;
    }
    const ParseResult formatted_parse = parse_takt(formatted.text);
    if (!formatted_parse.ok || serialize_takt(formatted_parse.score) != canonical)
    {
        return "formatting changes the score";
    }
    const FormatResult twice = format_takt_source(formatted.text);
    if (!twice.ok || twice.changed)
    {
        return "formatting is not idempotent";
    }
    const ParseResult updated = parse_takt(update_takt_source(text, parsed.score));
    if (!updated.ok || serialize_takt(updated.score) != canonical)
    {
        return "source update does not describe the score";
    }
    return "";
}

} // namespace takt::test
