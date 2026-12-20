#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "score.hpp"
#include "takt_format.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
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
            options.max_width = std::stoi(argv[++i]);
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
            std::ifstream in(path, std::ios::binary);
            if (!in || !read_whole(in, src))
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
                std::ofstream out(path, std::ios::binary | std::ios::trunc);
                out << result.text;
                if (!out)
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

} // namespace

int main(int argc, char** argv)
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

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--format") == 0)
        {
            return run_format(argc, argv);
        }
    }

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help")
        {
            print_usage();
            return 0;
        }
        else if ((arg == "-o" || arg == "--output") && i + 1 < argc)
        {
            output_path = argv[++i];
        }
        else if (arg == "--dpi" && i + 1 < argc)
        {
            dpi = std::stof(argv[++i]);
        }
        else if (arg == "--quality" && i + 1 < argc)
        {
            quality = std::stoi(argv[++i]);
        }
        else if (arg == "--bitrate" && i + 1 < argc)
        {
            bitrate = std::stoi(argv[++i]);
        }
        else if (arg == "--sample-rate" && i + 1 < argc)
        {
            sample_rate = std::stoi(argv[++i]);
        }
        else if (arg == "--paper" && i + 1 < argc)
        {
            const std::string p = argv[++i];
            paper = (p == "letter" || p == "Letter") ? takt::PaperSize::Letter : takt::PaperSize::A4;
        }
        else if (arg == "--dark")
        {
            dark = true;
        }
        else if (arg == "--transparent")
        {
            transparent = true;
        }
        else if (arg == "--stitch")
        {
            stitch_pages = true;
        }
        else if (arg == "--page" && i + 1 < argc)
        {
            page_index = std::max(1, std::stoi(argv[++i])) - 1;
        }
        else if (arg == "--sample" && i + 1 < argc)
        {
            sample_name = argv[++i];
        }
        else if (input_path.empty())
        {
            input_path = arg;
        }
        else
        {
            std::fprintf(stderr, "takt_cli: unexpected argument: %s\n", arg.c_str());
            return 1;
        }
    }

    if (input_path.empty() && sample_name.empty())
    {
        print_usage();
        return 1;
    }

    takt::Score score;
    if (!sample_name.empty())
    {
        if (sample_name == "ode")
        {
            score = takt::make_sample_ode_to_joy();
        }
        else if (sample_name == "entchen")
        {
            score = takt::make_sample_alle_meine_entchen();
        }
        else if (sample_name == "jingle")
        {
            score = takt::make_sample_jingle_bells();
        }
        else
        {
            score = takt::make_sample_piano_nocturne();
        }
    }
    else if (input_path == "-")
    {
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        auto parsed = takt::parse_takt(ss.str());
        for (const auto& e : parsed.errors)
        {
            std::fprintf(stderr, "stdin:%d:%d: error: %s\n", e.line, e.col, e.message.c_str());
        }
        if (!parsed.ok)
        {
            return 1;
        }
        score = std::move(parsed.score);
    }
    else
    {
        takt::ParseResult parsed;
        std::string io_err;
        if (!takt::load_takt_file(input_path, parsed, &io_err))
        {
            std::fprintf(stderr, "takt_cli: %s\n", io_err.c_str());
            return 1;
        }
        for (const auto& e : parsed.errors)
        {
            std::fprintf(stderr, "%s:%d:%d: error: %s\n", input_path.c_str(), e.line, e.col, e.message.c_str());
        }
        if (!parsed.ok)
        {
            return 1;
        }
        score = std::move(parsed.score);
    }

    if (output_path.empty())
    {
        std::cout << takt::format_serialized(score);
        return 0;
    }

    const std::string ext = lower_ext(output_path);
    if (ext == ".takt")
    {
        std::string err;
        if (!takt::save_takt_file(output_path, score, &err))
        {
            std::fprintf(stderr, "takt_cli: %s\n", err.c_str());
            return 1;
        }
        std::printf("Wrote %s\n", output_path.c_str());
        return 0;
    }

    if (ext == ".mp3")
    {
        std::string err;
        if (!takt::export_mp3(output_path, score, bitrate, sample_rate, &err))
        {
            std::fprintf(stderr, "takt_cli: export failed: %s\n", err.c_str());
            return 1;
        }
        std::printf("Exported %s (%d kbps, %d Hz, %zu measures)\n", output_path.c_str(), bitrate, sample_rate,
                    static_cast<size_t>(score.measure_count()));
        return 0;
    }

    takt::FontBundle fonts;
    std::string ferr;
    if (!fonts.load_default(&ferr))
    {
        std::fprintf(stderr, "takt_cli: font error: %s\n", ferr.c_str());
        return 1;
    }

    takt::LayoutOptions lopt;
    lopt.paper = paper;
    if (dark)
    {
        lopt.paper_bg = {30, 30, 35, 255};
        lopt.ink = {236, 238, 244, 255};
        lopt.muted = {152, 158, 170, 255};
    }

    const takt::SheetLayout layout = takt::layout_score(score, fonts, lopt);
    std::string err;
    std::vector<std::string> written_files;
    bool ok = false;
    if (ext == ".pdf")
    {
        ok = takt::export_pdf(output_path, layout, fonts, &err);
    }
    else if (ext == ".svg")
    {
        ok = takt::export_svg(output_path, layout, fonts, page_index, transparent, &err, stitch_pages, &written_files);
    }
    else if (ext == ".png")
    {
        ok = takt::export_png(output_path, layout, fonts, dpi, transparent, page_index, &err, stitch_pages,
                              &written_files);
    }
    else if (ext == ".jpg" || ext == ".jpeg")
    {
        ok = takt::export_jpg(output_path, layout, fonts, dpi, quality, page_index, &err, stitch_pages, &written_files);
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

    if (written_files.size() > 1)
    {
        std::printf("Exported %s .. %s (%zu pages, %zu measures)\n", written_files.front().c_str(),
                    written_files.back().c_str(), written_files.size(), static_cast<size_t>(score.measure_count()));
    }
    else
    {
        std::printf("Exported %s (%zu page%s, %zu measures)\n", output_path.c_str(), layout.pages.size(),
                    layout.pages.size() == 1 ? "" : "s", static_cast<size_t>(score.measure_count()));
    }
    return 0;
}
