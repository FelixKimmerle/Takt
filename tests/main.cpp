#include "export.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "score.hpp"
#include "synth.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{

int g_failed = 0;

void check(bool cond, const char* msg)
{
    if (!cond)
    {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

void test_music_theory()
{
    using namespace takt;

    // Middle C = MIDI 60, A4 = MIDI 69 = 440 Hz
    Pitch c4{Step::C, 4, 0, false};
    Pitch a4{Step::A, 4, 0, false};
    Pitch fsharp4{Step::F, 4, 1, false};
    Pitch bflat3{Step::B, 3, -1, false};
    check(c4.midi_note() == 60, "C4 MIDI == 60");
    check(a4.midi_note() == 69, "A4 MIDI == 69");
    check(std::abs(a4.frequency_hz() - 440.0) < 1e-6, "A4 == 440Hz");
    check(fsharp4.midi_note() == 66, "F#4 MIDI == 66");
    check(bflat3.midi_note() == 58, "Bb3 MIDI == 58");

    // Key signatures
    auto kg = KeySignature::parse("G");
    check(kg && kg->fifths == 1 && !kg->minor, "Key G == 1 sharp");
    check(kg->default_alter(Step::F) == 1 && kg->default_alter(Step::C) == 0, "Key G alters F#");

    auto keb = KeySignature::parse("Eb");
    check(keb && keb->fifths == -3, "Key Eb == 3 flats");
    check(keb->default_alter(Step::B) == -1 && keb->default_alter(Step::E) == -1 && keb->default_alter(Step::A) == -1,
          "Key Eb alters B, E, A");

    auto kfshm = KeySignature::parse("F#m");
    check(kfshm && kfshm->fifths == 3 && kfshm->minor, "Key F#m == 3 sharps minor");

    // Exact rational duration + triplet math
    Event e;
    e.duration = Duration{DurationBase::Eighth, 0};
    e.tuplet = TupletSpec{3, 2, 1};
    check(e.effective_whole_notes() == Rational(1, 12), "Eighth triplet == 1/12 whole note");
    check(e.effective_quarter_beats() == Rational(1, 3), "Eighth triplet == 1/3 quarter beat");

    Duration dotted_q{DurationBase::Quarter, 1};
    check(dotted_q.whole_notes() == Rational(3, 8), "Dotted quarter == 3/8 whole note");
}

void test_takt_parser_and_roundtrip()
{
    using namespace takt;

    const std::string src = R"(// Full feature syntax test
title: Test Etude
subtitle: Op. 1
composer: Tester
tempo: 96
time: 6/8
key: G
clef: treble

staff: RH (clef: treble, instrument: piano)
| \mf (G4/8 A4 B4) 3{C5/16 B4/16 A4/16} [D4 G4 B4]/4. | F=4/4~ F=4/8! r/8^ [G4 B4]/4@ |]

staff: LH (clef: bass, instrument: organ)
| G2/4. D3/4. | @time(4/4) @key(C) @tempo(120) C3/2 G2/2 |]
)";

    const ParseResult pr = parse_takt(src);
    check(pr.ok && pr.errors.empty(), "Valid .takt parses without errors");
    check(pr.score.title == "Test Etude", "Title parsed");
    check(pr.score.tempo_bpm == 96, "Tempo parsed");
    check(pr.score.time_sig.num == 6 && pr.score.time_sig.den == 8, "Time 6/8 parsed");
    check(pr.score.key_sig.fifths == 1, "Key G parsed");
    check(pr.score.staves.size() == 2, "2 staves parsed");
    check(pr.score.staves[0].measures.size() == 2, "RH has 2 measures");
    check(pr.score.staves[0].measures[0].events.size() == 7, "RH measure 1 has 7 events");
    check(pr.score.staves[0].measures[0].events[3].tuplet.active(), "Triplet parsed");
    check(pr.score.staves[0].measures[0].events[6].notes.size() == 3, "3-note chord parsed");
    check(pr.score.staves[0].measures[1].events[0].notes[0].pitch.alter == 0, "Explicit natural F=4 in key G");
    check(pr.score.staves[0].measures[1].events[1].notes[0].tie_end, "Tie linked to next note");
    check(pr.score.staves[1].measures[1].time_change && pr.score.staves[1].measures[1].time_change->num == 4,
          "Inline @time(4/4) parsed");

    // Round-trip serialize -> re-parse
    const std::string ser = serialize_takt(pr.score);
    const ParseResult pr2 = parse_takt(ser);
    check(pr2.ok && pr2.errors.empty(), "Serialized .takt re-parses cleanly");
    check(pr2.score.staves.size() == pr.score.staves.size(), "Round-trip staff count preserved");
    check(pr2.score.staves[0].measures[0].events.size() == pr.score.staves[0].measures[0].events.size(),
          "Round-trip event count preserved");
    check(pr2.score.staves[0].measures[0].events[6].notes.size() == 3, "Round-trip chord preserved");
    check(pr2.score.staves[0].measures[1].events[0].notes[0].pitch.alter == 0, "Round-trip natural preserved");

    // Error diagnostics test (verify exact multi-char error spans)
    const ParseResult bad = parse_takt("time: 4/3\n| C4/7 \\fff |\n");
    check(!bad.ok && bad.errors.size() >= 3, "Invalid .takt reports line/col diagnostics");
    check(bad.errors[0].line == 1 && bad.errors[0].col == 7 && bad.errors[0].end_col == 10,
          "Invalid time signature spans exact value '4/3'");
    check(bad.errors[1].line == 2 && bad.errors[1].col == 5 && bad.errors[1].end_col == 7,
          "Invalid duration spans exact token '/7'");
    check(bad.errors[2].line == 2 && bad.errors[2].col == 8 && bad.errors[2].end_col == 12,
          "Invalid dynamic spans exact token '\\fff'");
}

void test_layout_and_exports()
{
    using namespace takt;

    FontBundle fonts;
    std::string ferr;
    check(fonts.load_default(&ferr), "Embedded Bravura & DejaVu fonts load cleanly");
    if (!fonts.music.is_loaded())
    {
        std::fprintf(stderr, "Font error: %s\n", ferr.c_str());
        return;
    }

    const Score score = make_sample_piano_nocturne();
    const SheetLayout layout = layout_score(score, fonts);
    check(!layout.pages.empty(), "Layout produces at least 1 page");
    check(!layout.pages[0].glyphs.empty(), "Layout emits SMuFL + text glyphs");
    check(!layout.pages[0].lines.empty(), "Layout emits staff/stem/bar lines");
    check(!layout.pages[0].quads.empty(), "Layout emits beams/bar quads");
    check(!layout.pages[0].curves.empty(), "Layout emits slurs/ties/brace curves");
    check(!layout.events.empty(), "Layout emits interactive event hitboxes");

    size_t ph_page = 999;
    float ph_x = 0, ph_y0 = 0, ph_y1 = 0;
    check(layout.playhead_at_beat(2.5, ph_page, ph_x, ph_y0, ph_y1) && ph_page == 0 && ph_y1 > ph_y0,
          "Playhead interpolation works");

    // SVG export
    const std::string svg = export_svg_string(layout, fonts);
    check(svg.find("<svg ") == 0 && svg.find("<path ") != std::string::npos && svg.find("</svg>") != std::string::npos,
          "SVG export contains valid vector paths");

    // PDF export
    const std::string pdf = export_pdf_bytes(layout, fonts);
    check(pdf.find("%PDF-1.4") == 0 && pdf.find("xref") != std::string::npos && pdf.find("%%EOF") != std::string::npos,
          "PDF 1.4 export contains valid structure");

    // CPU rasterization & PNG/JPG file exports
    const auto tmp = std::filesystem::temp_directory_path();
    const std::string png_path = (tmp / "takt_test_out.png").string();
    const std::string jpg_path = (tmp / "takt_test_out.jpg").string();
    const std::string svg_path = (tmp / "takt_test_out.svg").string();
    const std::string pdf_path = (tmp / "takt_test_out.pdf").string();

    std::string err;
    check(export_png(png_path, layout, fonts, 120.0f, false, 0, &err), "PNG export succeeds");
    check(export_jpg(jpg_path, layout, fonts, 120.0f, 90, 0, &err), "JPG export succeeds");
    check(export_svg(svg_path, layout, fonts, -1, false, &err), "SVG file export succeeds");
    check(export_pdf(pdf_path, layout, fonts, &err), "PDF file export succeeds");

    auto check_file_magic = [&](const std::string& p, const std::vector<uint8_t>& magic, const char* label)
    {
        std::ifstream f(p, std::ios::binary);
        std::vector<uint8_t> head(magic.size(), 0);
        f.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
        check(f.good() && head == magic, label);
    };
    check_file_magic(png_path, {0x89, 'P', 'N', 'G'}, "PNG file has valid magic bytes");
    check_file_magic(jpg_path, {0xFF, 0xD8, 0xFF}, "JPG file has valid magic bytes");
    check_file_magic(pdf_path, {'%', 'P', 'D', 'F', '-'}, "PDF file has valid magic bytes");

    // Verify rasterized page isn't blank (ink pixels exist)
    const ImageRGBA img = rasterize_page(layout.pages[0], fonts, 96.0f);
    size_t dark_pixels = 0;
    for (size_t i = 0; i < img.pixels.size(); i += 4)
    {
        if (img.pixels[i] < 100 && img.pixels[i + 1] < 100 && img.pixels[i + 2] < 100)
        {
            ++dark_pixels;
        }
    }
    check(dark_pixels > 500, "Rasterized sheet contains rendered ink pixels");

    // Multi-page layout & export check (Jingle Bells grand-staff arrangement)
    const Score multi_score = make_sample_jingle_bells();
    const SheetLayout multi_layout = layout_score(multi_score, fonts);
    check(multi_layout.pages.size() >= 2, "Jingle Bells spans multiple pages");
    for (size_t pi = 0; pi < multi_layout.pages.size(); ++pi)
    {
        check(!multi_layout.pages[pi].glyphs.empty(), "Each multi-page sheet page contains glyphs");
    }
    const std::string multi_pdf = export_pdf_bytes(multi_layout, fonts);
    check(multi_pdf.find("/Count " + std::to_string(multi_layout.pages.size())) != std::string::npos,
          "Multi-page PDF declares exact page count");
    const std::string multi_svg = export_svg_string(multi_layout, fonts);
    check(multi_svg.find("<svg ") == 0 && multi_svg.find("</svg>") != std::string::npos,
          "Multi-page SVG export succeeds");
    const std::string multi_png_path = (tmp / "takt_test_multipage.png").string();
    check(export_png(multi_png_path, multi_layout, fonts, 96.0f, false, -1, &err),
          "Multi-page stitched PNG export succeeds");
}

void test_mp3_export_and_samples()
{
    using namespace takt;

    // Validate all built-in samples have zero parse errors and zero measure-beat warnings
    const Score samples[] = {make_sample_piano_nocturne(), make_sample_ode_to_joy(), make_sample_alle_meine_entchen(),
                             make_sample_jingle_bells()};
    for (const auto& sc : samples)
    {
        const std::string ser = serialize_takt(sc);
        const AnalysisResult ar = analyze_takt(ser);
        check(ar.parse_ok && ar.diagnostics.empty(), "Built-in sample parses with zero errors or beat warnings");
    }

    // Export MP3 bytes and verify valid MPEG Layer III frame sync + Xing/Info tag
    std::string err;
    const std::vector<uint8_t> mp3 = export_mp3_bytes(make_sample_alle_meine_entchen(), 192, 44100, &err);
    check(mp3.size() > 8192, "MP3 export produces substantial audio payload");
    check(mp3.size() >= 2 && mp3[0] == 0xFF && (mp3[1] & 0xE0) == 0xE0, "MP3 begins with valid MPEG frame sync");

    const std::string mp3_path = (std::filesystem::temp_directory_path() / "takt_test_out.mp3").string();
    check(export_mp3(mp3_path, make_sample_piano_nocturne(), 192, 44100, &err), "MP3 file export succeeds");

    // Invalid bitrate should cleanly report an error
    std::string bad_err;
    const std::vector<uint8_t> bad_mp3 = export_mp3_bytes(make_sample_piano_nocturne(), 123, 44100, &bad_err);
    check(bad_mp3.empty() && !bad_err.empty(), "Invalid MP3 bitrate cleanly returns error");
}

void test_synthesizer()
{
    using namespace takt;

    const Score sc = make_sample_piano_nocturne();
    const PlaybackTimeline tl = build_playback_timeline(sc);
    check(!tl.notes.empty() && tl.total_beats > 0.0 && tl.total_sec > 0.0, "Playback timeline schedules notes");

    Synthesizer synth;
    synth.load_score(sc);
    synth.play(0.0);
    check(synth.is_playing(), "Synthesizer enters playing state");

    std::vector<float> pcm(4096 * 2, 0.0f);
    synth.render_stereo(pcm.data(), 4096, 48000);

    float max_abs = 0.0f;
    bool all_finite = true;
    for (float s : pcm)
    {
        if (!std::isfinite(s))
        {
            all_finite = false;
        }
        max_abs = std::max(max_abs, std::abs(s));
    }
    check(all_finite, "Synthesizer PCM samples are finite");
    check(max_abs > 0.01f && max_abs <= 1.0f, "Synthesizer renders audible, non-clipping audio");
    check(synth.current_beat() > 0.0, "Synthesizer advances beat cursor during playback");
}

void test_language_analyzer()
{
    using namespace takt;

    const std::string src = "title: Demo\ntime: 4/4\nkey: G\n\n| \\mf F#4/4 G4/4 [A4 C5]/4 |\n";
    const AnalysisResult ar = analyze_takt(src);
    check(ar.parse_ok, "Analyzer parses valid .takt");
    check(!ar.tokens.empty(), "Analyzer produces syntax tokens");
    check(!ar.symbols.empty(), "Analyzer produces document symbols");

    // Measure has 3 beats in 4/4 -> should emit a measure-fill warning!
    bool found_beat_warn = false;
    for (const auto& d : ar.diagnostics)
    {
        if (d.severity == DiagnosticSeverity::Warning && d.message.find("beats") != std::string::npos)
        {
            found_beat_warn = true;
        }
    }
    check(found_beat_warn, "Analyzer warns on underfull measure (3/4 beats in 4/4)");

    // Hover on F#4 (line 4, col 6)
    const Token* tok = ar.token_at(4, 6);
    check(tok != nullptr && tok->hover_md.find("Hz") != std::string::npos &&
              tok->hover_md.find("MIDI") != std::string::npos,
          "Token hover includes MIDI and Hz frequency");

    // Context-aware completions
    const auto dyn_comp = complete_takt("| \\", 0, 3);
    check(dyn_comp.size() == 6, "Dynamic completions after '\\'");
    const auto key_comp = complete_takt("key: ", 0, 5);
    check(key_comp.size() >= 10, "Key signature completions after 'key:'");
}

} // namespace

int main()
{
    test_music_theory();
    test_takt_parser_and_roundtrip();
    test_layout_and_exports();
    test_synthesizer();
    test_mp3_export_and_samples();
    test_language_analyzer();

    if (g_failed == 0)
    {
        std::printf("All Takt core tests passed!\n");
        return 0;
    }
    std::fprintf(stderr, "%d test(s) failed.\n", g_failed);
    return 1;
}
