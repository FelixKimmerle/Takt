// File-driven tests: every file in tests/data is a test case, so adding a case means adding a file.
//
//   tests/data/format/NAME.in.takt   formatter input; NAME.out.takt is the expected output
//   tests/data/parse_errors/*.takt   invalid input; "// expect-error: LINE:COL message part" lines
//   tests/data/layout/NAME.txt       engraving of examples/NAME.takt (draw commands, see dump_layout)
//   tests/data/roundtrip/*.takt      regressions (often fuzzer findings) for the text contracts
//
// Golden files are rewritten from the current output with TAKT_UPDATE_GOLDEN=1; review the diff.

#include "font.hpp"
#include "layout.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"
#include "test_support.hpp"
#include "text_contracts.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

using namespace takt;
using takt::test::check;

const std::string kInExt = ".in.takt";

bool same_score(const std::string& a, const std::string& b)
{
    const ParseResult pa = parse_takt(a);
    const ParseResult pb = parse_takt(b);
    return pa.ok && pb.ok && serialize_takt(pa.score) == serialize_takt(pb.score);
}

// Checks the formatter contract on one input: output parses to the same score and is a fixed point.
void check_format_contract(const std::string& name, const std::string& input, const std::string& formatted)
{
    check(same_score(input, formatted), name + ": formatting must not change the score");
    const FormatResult again = format_takt_source(formatted);
    check(again.ok && !again.changed, name + ": formatting is idempotent");
}

std::vector<std::filesystem::path> example_files()
{
    return takt::test::files_with_extension(takt::test::source_dir() / "examples", ".takt");
}

} // namespace

TAKT_TEST(formatter_golden_files)
{
    const auto dir = takt::test::data_dir() / "format";
    const auto inputs = takt::test::files_with_extension(dir, kInExt);
    check(!inputs.empty(), "no formatter cases found in " + dir.string());
    for (const auto& in_path : inputs)
    {
        const std::string file = in_path.filename().string();
        const std::string name = file.substr(0, file.size() - kInExt.size());
        const std::string input = takt::test::read_file(in_path);
        const FormatResult result = format_takt_source(input);
        check(result.ok, name + ": formats without error (" + result.error + ")");
        takt::test::check_golden(dir / (name + ".out.takt"), result.text);
        check_format_contract(name, input, result.text);
    }
}

TAKT_TEST(examples_are_canonical)
{
    const auto examples = example_files();
    check(!examples.empty(), "no examples found");
    for (const auto& path : examples)
    {
        const std::string text = takt::test::read_file(path);
        const FormatResult result = format_takt_source(text);
        check(result.ok && !result.changed, path.filename().string() + " is formatted (takt_cli --format -i)");
        check_format_contract(path.filename().string(), text, result.text);
    }
}

TAKT_TEST(parse_error_files)
{
    const auto dir = takt::test::data_dir() / "parse_errors";
    const auto files = takt::test::files_with_extension(dir, ".takt");
    check(!files.empty(), "no parse error cases found in " + dir.string());
    for (const auto& path : files)
    {
        const std::string name = path.filename().string();
        const std::string text = takt::test::read_file(path);
        const ParseResult parsed = parse_takt(text);
        const AnalysisResult analysis = analyze_takt(text);
        check(!parsed.ok, name + ": must not parse");

        int expectations = 0;
        constexpr std::string_view kMarker = "// expect-error: ";
        for (size_t pos = text.find(kMarker); pos != std::string::npos; pos = text.find(kMarker, pos + 1))
        {
            const size_t eol = text.find('\n', pos);
            const std::string spec = text.substr(pos + kMarker.size(), eol - pos - kMarker.size());
            int line = 0;
            int col = 0;
            int consumed = 0;
            if (std::sscanf(spec.c_str(), "%d:%d %n", &line, &col, &consumed) != 2)
            {
                check(false, name + ": malformed expect-error line: " + spec);
                continue;
            }
            const std::string message = spec.substr(static_cast<size_t>(consumed));
            ++expectations;

            bool parser_reports = false;
            for (const auto& e : parsed.errors)
            {
                parser_reports |= e.line == line && e.col == col && e.message.find(message) != std::string::npos;
            }
            check(parser_reports,
                  name + ": parser reports \"" + message + "\" at " + std::to_string(line) + ":" + std::to_string(col));

            // The editor and the LSP show the analyzer's diagnostics (0-based positions).
            bool analyzer_reports = false;
            for (const auto& d : analysis.diagnostics)
            {
                analyzer_reports |= d.severity == DiagnosticSeverity::Error && d.line == line - 1 && d.col == col - 1 &&
                                    d.message.find(message) != std::string::npos;
            }
            check(analyzer_reports, name + ": analyzer reports the same error");
        }
        check(expectations > 0, name + ": needs at least one \"// expect-error: LINE:COL message\" line");

        // Invalid input must never be rewritten by the formatter.
        const FormatResult formatted = format_takt_source(text);
        check(!formatted.ok && formatted.text == text, name + ": formatter leaves invalid input untouched");
    }
}

namespace
{

// One line per draw command, coordinates in points with two decimals.
std::string dump_layout(const SheetLayout& layout)
{
    std::string out;
    char buf[256];
    auto add = [&](int n)
    {
        out.append(buf, static_cast<size_t>(std::max(0, std::min(n, static_cast<int>(sizeof(buf)) - 1))));
    };
    for (size_t p = 0; p < layout.pages.size(); ++p)
    {
        const PageDrawList& page = layout.pages[p];
        add(std::snprintf(buf, sizeof(buf), "page %zu %.2f %.2f\n", p + 1, page.width_pt, page.height_pt));
        for (const auto& l : page.lines)
        {
            add(std::snprintf(buf, sizeof(buf), "line %.2f %.2f %.2f %.2f w=%.2f\n", l.x0, l.y0, l.x1, l.y1,
                              l.thickness));
        }
        for (const auto& q : page.quads)
        {
            add(std::snprintf(buf, sizeof(buf), "quad %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f\n", q.x[0], q.y[0],
                              q.x[1], q.y[1], q.x[2], q.y[2], q.x[3], q.y[3]));
        }
        for (const auto& c : page.curves)
        {
            add(std::snprintf(buf, sizeof(buf), "curve %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f w=%.2f\n", c.x0, c.y0,
                              c.cx0, c.cy0, c.cx1, c.cy1, c.x1, c.y1, c.thickness));
        }
        for (const auto& g : page.glyphs)
        {
            add(std::snprintf(buf, sizeof(buf), "glyph %d %u %.2f %.2f size=%.2f\n", static_cast<int>(g.font),
                              g.glyph_id, g.x, g.y, g.size_pt));
        }
    }
    return out;
}

bool is_number_start(const std::string& s, size_t i)
{
    const auto digit = [&](size_t k)
    {
        return k < s.size() && s[k] >= '0' && s[k] <= '9';
    };
    return digit(i) || (s[i] == '-' && digit(i + 1));
}

// Text equal except that numbers may differ by `tolerance` (float noise between compilers).
bool equal_within_tolerance(const std::string& expected, const std::string& actual, double tolerance)
{
    size_t i = 0;
    size_t j = 0;
    while (i < expected.size() && j < actual.size())
    {
        if (is_number_start(expected, i) && is_number_start(actual, j))
        {
            char* end_e = nullptr;
            char* end_a = nullptr;
            const double e = std::strtod(expected.c_str() + i, &end_e);
            const double a = std::strtod(actual.c_str() + j, &end_a);
            if (std::abs(e - a) > tolerance)
            {
                return false;
            }
            i = static_cast<size_t>(end_e - expected.c_str());
            j = static_cast<size_t>(end_a - actual.c_str());
            continue;
        }
        if (expected[i] != actual[j])
        {
            return false;
        }
        ++i;
        ++j;
    }
    return i == expected.size() && j == actual.size();
}

} // namespace

TAKT_TEST(layout_golden_files)
{
    FontBundle fonts;
    if (!fonts.load_default())
    {
        std::printf("layout_golden_files: skipped (built without embedded fonts)\n");
        return;
    }
    for (const auto& path : example_files())
    {
        const std::string name = path.stem().string();
        const ParseResult parsed = parse_takt(takt::test::read_file(path));
        check(parsed.ok, name + " parses");
        const SheetLayout layout = layout_score(parsed.score, fonts);
        takt::test::check_golden(takt::test::data_dir() / "layout" / (name + ".txt"), dump_layout(layout),
                                 [](const std::string& expected, const std::string& actual)
                                 {
                                     return equal_within_tolerance(expected, actual, 0.021);
                                 });
    }
}

// tests/common/text_contracts.hpp on every .takt file we have: examples, test data and the fuzz corpus.
TAKT_TEST(text_contracts_hold_for_all_files)
{
    const auto root = takt::test::source_dir();
    int files = 0;
    for (const auto& dir :
         {root / "examples", root / "tests" / "data" / "format", root / "tests" / "data" / "roundtrip",
          root / "tests" / "data" / "parse_errors", root / "tests" / "fuzz" / "corpus"})
    {
        for (const auto& path : takt::test::files_with_extension(dir, ".takt"))
        {
            ++files;
            const std::string violation = takt::test::check_text_contracts(takt::test::read_file(path));
            check(violation.empty(), path.lexically_relative(root).string() + ": " + violation);
        }
    }
    check(files > 20, "contract corpus found");
}
