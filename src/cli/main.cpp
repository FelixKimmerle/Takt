#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "score.hpp"
#include "takt_format.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{

std::string lower_ext(const std::string& path)
{
    const auto dot = path.rfind('.');
    if (dot == std::string::npos)
    {
        return {};
    }
    std::string ext = path.substr(dot);
    for (char& c : ext)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return ext;
}

void print_usage()
{
    std::printf("Takt CLI: LaTeX-like sheet music compiler\n\n"
                "Usage:\n"
                "  takt_cli <input.takt | -> -o <output.{pdf|svg|png|jpg|mp3|takt}> [options]\n\n"
                "Options:\n"
                "  -o, --output <path>   Output file (.pdf, .svg, .png, .jpg, .mp3, .takt)\n"
                "  --dpi <float>         Raster DPI for PNG/JPG (default: 200)\n"
                "  --quality <1-100>     JPG quality (default: 92)\n"
                "  --bitrate <kbps>      MP3 bitrate in kbps (default: 192; 128/192/256/320)\n"
                "  --sample-rate <hz>    MP3 sample rate in Hz (default: 44100; 32000/44100/48000)\n"
                "  --paper <a4|letter>   Paper size (default: a4)\n"
                "  --dark                Dark mode paper & light ink\n"
                "  --transparent         Transparent background (SVG/PNG)\n"
                "  --page <n>            Export only 1-based page <n> (SVG/PNG/JPG)\n"
                "  --stitch              Stitch multi-page SVG/PNG/JPG into one tall file\n"
                "  --sample <ode|nocturne|entchen|jingle> Render a built-in sample score\n"
                "  -h, --help            Show this help\n\n"
                "Formatting:\n"
                "  takt_cli --format [options] <file.takt... | ->\n"
                "  Prints the canonical formatting to stdout (comments and line breaks are kept).\n"
                "  -i, --in-place        Rewrite the files instead of printing them\n"
                "  --check               Exit with 1 if any file is not formatted (CI use)\n"
                "  --width <n>           Wrap music lines after a barline beyond <n> columns (default: 100)\n");
}

// Numeric option value; exits with a message instead of throwing on input like `--dpi abc`.
double number_arg(const char* option, const char* text)
{
    char* end = nullptr;
    const double value = std::strtod(text, &end);
    if (end == text || *end != '\0' || !std::isfinite(value))
    {
        std::fprintf(stderr, "takt_cli: invalid number for %s: %s\n", option, text);
        std::exit(2);
    }
    return value;
}

int int_arg(const char* option, const char* text)
{
    const double value = number_arg(option, text);
    if (value != std::floor(value) || std::abs(value) > 1e9)
    {
        std::fprintf(stderr, "takt_cli: invalid whole number for %s: %s\n", option, text);
        std::exit(2);
    }
    return static_cast<int>(value);
}

bool read_whole(std::istream& in, std::string& out)
{
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return !in.bad();
}

// `takt_cli --format ...`: canonical source formatting, usable as a Helix `formatter` command.
int run_format(int argc, char** argv)
{
    takt::FormatOptions options;
    bool in_place = false;
    bool check = false;
    std::vector<std::string> paths;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--format")
        {
            continue;
        }
        if (arg == "-i" || arg == "--in-place")
        {
            in_place = true;
        }
        else if (arg == "--check")
        {
            check = true;
        }
        else if (arg == "--width" && i + 1 < argc)
        {
            options.max_width = int_arg("--width", argv[++i]);
        }
        else if (arg == "-h" || arg == "--help")
        {
            print_usage();
            return 0;
        }
        else
        {
            paths.push_back(arg);
        }
    }
    if (paths.empty())
    {
        paths.push_back("-");
    }

    int status = 0;
    for (const auto& path : paths)
    {
        std::string src;
        const bool from_stdin = path == "-";
        if (from_stdin)
        {
            read_whole(std::cin, src);
        }
        else
        {
            if (!takt::read_text_file(path, src))
            {
                std::fprintf(stderr, "takt_cli: cannot read %s\n", path.c_str());
                status = 1;
                continue;
            }
        }

        const takt::FormatResult result = takt::format_takt_source(src, options);
        if (!result.ok)
        {
            std::fprintf(stderr, "%s: %s\n", from_stdin ? "stdin" : path.c_str(), result.error.c_str());
            status = 1;
        }
        if (check)
        {
            if (result.changed)
            {
                std::fprintf(stderr, "%s: not formatted\n", from_stdin ? "stdin" : path.c_str());
                status = 1;
            }
        }
        else if (in_place && !from_stdin)
        {
            if (result.changed)
            {
                if (!takt::save_takt_source(path, result.text))
                {
                    std::fprintf(stderr, "takt_cli: cannot write %s\n", path.c_str());
                    status = 1;
                }
            }
        }
        else
        {
            std::cout << result.text; // unchanged input on failure, so editors never lose text
        }
    }
    return status;
}

struct CliOptions
{
    std::string input_path;
    std::string output_path;
    std::string sample_name;
    float dpi = 200.0f;
    int quality = 92;
    int bitrate = 192;
    int sample_rate = 44100;
    bool dark = false;
    bool transparent = false;
    bool stitch_pages = false;
    int page_index = -1;
    takt::PaperSize paper = takt::PaperSize::A4;
};

// Parses the compile/export arguments. Returns an exit code when the program should stop (help,
// bad arguments), otherwise -1.
int parse_cli_options(int argc, char** argv, CliOptions& opt)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        const bool has_value = i + 1 < argc;
        if (arg == "-h" || arg == "--help")
        {
            print_usage();
            return 0;
        }
        else if ((arg == "-o" || arg == "--output") && has_value)
        {
            opt.output_path = argv[++i];
        }
        else if (arg == "--dpi" && has_value)
        {
            opt.dpi = static_cast<float>(number_arg("--dpi", argv[++i]));
        }
        else if (arg == "--quality" && has_value)
        {
            opt.quality = int_arg("--quality", argv[++i]);
        }
        else if (arg == "--bitrate" && has_value)
        {
            opt.bitrate = int_arg("--bitrate", argv[++i]);
        }
        else if (arg == "--sample-rate" && has_value)
        {
            opt.sample_rate = int_arg("--sample-rate", argv[++i]);
        }
        else if (arg == "--paper" && has_value)
        {
            const std::string p = argv[++i];
            opt.paper = (p == "letter" || p == "Letter") ? takt::PaperSize::Letter : takt::PaperSize::A4;
        }
        else if (arg == "--dark")
        {
            opt.dark = true;
        }
        else if (arg == "--transparent")
        {
            opt.transparent = true;
        }
        else if (arg == "--stitch")
        {
            opt.stitch_pages = true;
        }
        else if (arg == "--page" && has_value)
        {
            opt.page_index = std::max(1, int_arg("--page", argv[++i])) - 1;
        }
        else if (arg == "--sample" && has_value)
        {
            opt.sample_name = argv[++i];
        }
        else if (opt.input_path.empty())
        {
            opt.input_path = arg;
        }
        else
        {
            std::fprintf(stderr, "takt_cli: unexpected argument: %s\n", arg.c_str());
            return 1;
        }
    }
    if (opt.input_path.empty() && opt.sample_name.empty())
    {
        print_usage();
        return 1;
    }
    return -1;
}

takt::Score make_sample(const std::string& name)
{
    if (name == "ode")
    {
        return takt::make_sample_ode_to_joy();
    }
    if (name == "entchen")
    {
        return takt::make_sample_alle_meine_entchen();
    }
    if (name == "jingle")
    {
        return takt::make_sample_jingle_bells();
    }
    return takt::make_sample_piano_nocturne();
}

// Loads the score from a built-in sample, stdin ("-") or a file; prints parse errors.
bool load_input_score(const CliOptions& opt, takt::Score& score)
{
    if (!opt.sample_name.empty())
    {
        score = make_sample(opt.sample_name);
        return true;
    }
    takt::ParseResult parsed;
    std::string source_name = opt.input_path;
    if (opt.input_path == "-")
    {
        std::string text;
        read_whole(std::cin, text);
        parsed = takt::parse_takt(text);
        source_name = "stdin";
    }
    else
    {
        std::string io_err;
        if (!takt::load_takt_file(opt.input_path, parsed, &io_err))
        {
            std::fprintf(stderr, "takt_cli: %s\n", io_err.c_str());
            return false;
        }
    }
    for (const auto& e : parsed.errors)
    {
        std::fprintf(stderr, "%s:%d:%d: error: %s\n", source_name.c_str(), e.line, e.col, e.message.c_str());
    }
    if (!parsed.ok)
    {
        return false;
    }
    score = std::move(parsed.score);
    return true;
}

// Engraves the score and writes a PDF, SVG, PNG or JPG file.
int export_sheet(const CliOptions& opt, const takt::Score& score, const std::string& ext)
{
    takt::FontBundle fonts;
    std::string err;
    if (!fonts.load_default(&err))
    {
        std::fprintf(stderr, "takt_cli: font error: %s\n", err.c_str());
        return 1;
    }

    takt::LayoutOptions lopt;
    lopt.paper = opt.paper;
    if (opt.dark)
    {
        lopt.use_dark_paper();
    }
    const takt::SheetLayout layout = takt::layout_score(score, fonts, lopt);

    std::vector<std::string> written_files;
    bool ok = false;
    const std::string& out = opt.output_path;
    if (ext == ".pdf")
    {
        ok = takt::export_pdf(out, layout, fonts, &err);
    }
    else if (ext == ".svg")
    {
        ok = takt::export_svg(out, layout, fonts, opt.page_index, opt.transparent, &err, opt.stitch_pages,
                              &written_files);
    }
    else if (ext == ".png")
    {
        ok = takt::export_png(out, layout, fonts, opt.dpi, opt.transparent, opt.page_index, &err, opt.stitch_pages,
                              &written_files);
    }
    else if (ext == ".jpg" || ext == ".jpeg")
    {
        ok = takt::export_jpg(out, layout, fonts, opt.dpi, opt.quality, opt.page_index, &err, opt.stitch_pages,
                              &written_files);
    }
    else
    {
        std::fprintf(stderr, "takt_cli: unsupported output extension '%s' (use .pdf, .svg, .png, .jpg, .mp3, .takt)\n",
                     ext.c_str());
        return 1;
    }
    if (!ok)
    {
        std::fprintf(stderr, "takt_cli: export failed: %s\n", err.c_str());
        return 1;
    }

    const auto measures = static_cast<size_t>(score.measure_count());
    if (written_files.size() > 1)
    {
        std::printf("Exported %s .. %s (%zu pages, %zu measures)\n", written_files.front().c_str(),
                    written_files.back().c_str(), written_files.size(), measures);
    }
    else
    {
        std::printf("Exported %s (%zu page%s, %zu measures)\n", out.c_str(), layout.pages.size(),
                    layout.pages.size() == 1 ? "" : "s", measures);
    }
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--format") == 0)
        {
            return run_format(argc, argv);
        }
    }

    CliOptions opt;
    if (const int exit_code = parse_cli_options(argc, argv, opt); exit_code >= 0)
    {
        return exit_code;
    }
    takt::Score score;
    if (!load_input_score(opt, score))
    {
        return 1;
    }

    if (opt.output_path.empty())
    {
        std::cout << takt::format_serialized(score);
        return 0;
    }

    const std::string ext = lower_ext(opt.output_path);
    std::string err;
    if (ext == ".takt")
    {
        if (!takt::save_takt_file(opt.output_path, score, &err))
        {
            std::fprintf(stderr, "takt_cli: %s\n", err.c_str());
            return 1;
        }
        std::printf("Wrote %s\n", opt.output_path.c_str());
        return 0;
    }
    if (ext == ".mp3")
    {
        if (!takt::export_mp3(opt.output_path, score, opt.bitrate, opt.sample_rate, &err))
        {
            std::fprintf(stderr, "takt_cli: export failed: %s\n", err.c_str());
            return 1;
        }
        std::printf("Exported %s (%d kbps, %d Hz, %zu measures)\n", opt.output_path.c_str(), opt.bitrate,
                    opt.sample_rate, static_cast<size_t>(score.measure_count()));
        return 0;
    }
    return export_sheet(opt, score, ext);
}
