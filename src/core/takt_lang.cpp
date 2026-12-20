#include "takt_lang.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace takt
{
namespace
{

std::string trim_str(std::string s)
{
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a])))
    {
        ++a;
    }
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
    {
        --b;
    }
    return s.substr(a, b - a);
}

std::string lower_str(std::string s)
{
    for (char& c : s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool is_step_letter(char c, Step& out)
{
    switch (std::toupper(static_cast<unsigned char>(c)))
    {
    case 'C':
        out = Step::C;
        return true;
    case 'D':
        out = Step::D;
        return true;
    case 'E':
        out = Step::E;
        return true;
    case 'F':
        out = Step::F;
        return true;
    case 'G':
        out = Step::G;
        return true;
    case 'A':
        out = Step::A;
        return true;
    case 'B':
        out = Step::B;
        return true;
    default:
        return false;
    }
}

bool is_known_header_key(const std::string& k)
{
    return k == "title" || k == "subtitle" || k == "composer" || k == "tempo" || k == "time" || k == "key" ||
           k == "clef" || k == "instrument" || k == "staff";
}

const char* duration_name(int den)
{
    switch (den)
    {
    case 1:
        return "whole note";
    case 2:
        return "half note";
    case 4:
        return "quarter note";
    case 8:
        return "eighth note";
    case 16:
        return "sixteenth note";
    case 32:
        return "thirty-second note";
    default:
        return "note";
    }
}

struct Lexer
{
    const std::string& src;
    bool compute_hover = false;
    size_t pos = 0;
    int line = 0; // 0-based
    int col = 0;  // 0-based

    std::vector<Token> tokens;
    std::vector<DocumentSymbol> symbols;
    std::vector<Diagnostic> extra_diags;

    // Lightweight musical context for rich hover & measure-fill diagnostics
    KeySignature cur_key{0, false};
    TimeSignature cur_time{4, 4};
    Clef cur_clef = Clef::Treble;
    int sticky_octave = 4;
    Duration sticky_dur{DurationBase::Quarter, 0};
    TupletSpec active_tuplet{};
    int cur_measure_idx = 0;
    int measure_start_line = 0;
    int measure_start_col = 0;
    Rational measure_beats{0, 1};
    bool measure_has_events = false;
    bool measure_has_whole_rest = false;

    Lexer(const std::string& s, bool hover) : src(s), compute_hover(hover)
    {
    }

    bool eof() const
    {
        return pos >= src.size();
    }

    char peek(size_t off = 0) const
    {
        return (pos + off < src.size()) ? src[pos + off] : '\0';
    }

    char advance()
    {
        if (eof())
        {
            return '\0';
        }
        const char c = src[pos++];
        if (c == '\n')
        {
            ++line;
            col = 0;
        }
        else
        {
            ++col;
        }
        return c;
    }

    void emit(TokenKind kind, size_t start_pos, int start_line, int start_col, std::string hover = {})
    {
        if (pos <= start_pos)
        {
            return;
        }
        Token t;
        t.kind = kind;
        t.offset = static_cast<uint32_t>(start_pos);
        t.length = static_cast<uint32_t>(pos - start_pos);
        t.line = start_line;
        t.col = start_col;
        if (compute_hover)
        {
            t.hover_md = std::move(hover);
        }
        tokens.push_back(std::move(t));
    }

    void finish_measure_check(int end_line, int end_col)
    {
        if (!compute_hover || !measure_has_events || measure_has_whole_rest)
        {
            measure_beats = Rational(0, 1);
            measure_has_events = false;
            measure_has_whole_rest = false;
            return;
        }
        const Rational expected = cur_time.measure_quarter_beats();
        if (measure_beats != expected)
        {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "Measure %d has %.2f beats (expected %.2f for %s)", cur_measure_idx + 1,
                          measure_beats.to_double(), expected.to_double(), cur_time.to_string().c_str());
            extra_diags.push_back(
                Diagnostic{DiagnosticSeverity::Warning, measure_start_line, measure_start_col, end_line, end_col, buf});
        }
        ++cur_measure_idx;
        measure_beats = Rational(0, 1);
        measure_has_events = false;
        measure_has_whole_rest = false;
    }

    bool line_starts_header() const
    {
        if (col != 0)
        {
            return false;
        }
        size_t i = pos;
        while (i < src.size() && (src[i] == ' ' || src[i] == '\t'))
        {
            ++i;
        }
        const size_t k0 = i;
        while (i < src.size() && (std::isalpha(static_cast<unsigned char>(src[i])) || src[i] == '_'))
        {
            ++i;
        }
        if (i == k0 || i >= src.size() || src[i] != ':')
        {
            return false;
        }
        return is_known_header_key(lower_str(src.substr(k0, i - k0)));
    }

    void lex_header_line()
    {
        while (!eof() && (peek() == ' ' || peek() == '\t'))
        {
            advance();
        }
        const size_t k0 = pos;
        const int kl = line;
        const int kc = col;
        while (!eof() && peek() != ':' && peek() != '\n')
        {
            advance();
        }
        const std::string key = lower_str(trim_str(src.substr(k0, pos - k0)));
        if (peek() == ':')
        {
            advance();
        }
        std::string khover;
        if (compute_hover)
        {
            khover = "**Header `" + key + "`** — score metadata";
        }
        emit(TokenKind::HeaderKey, k0, kl, kc, std::move(khover));

        while (!eof() && (peek() == ' ' || peek() == '\t'))
        {
            advance();
        }
        const size_t v0 = pos;
        const int vl = line;
        const int vc = col;
        while (!eof() && peek() != '\n' && !(peek() == '/' && peek(1) == '/'))
        {
            advance();
        }
        const std::string val = trim_str(src.substr(v0, pos - v0));

        // Update musical context from header
        if (key == "key")
        {
            if (auto ks = KeySignature::parse(val))
            {
                cur_key = *ks;
            }
        }
        else if (key == "time")
        {
            if (auto ts = TimeSignature::parse(val))
            {
                cur_time = *ts;
            }
        }
        else if (key == "clef")
        {
            if (auto cl = clef_from_string(val))
            {
                cur_clef = *cl;
            }
        }
        else if (key == "staff")
        {
            cur_measure_idx = 0;
            measure_beats = Rational(0, 1);
            measure_has_events = false;
            measure_has_whole_rest = false;
            const auto lp = val.find('(');
            if (lp != std::string::npos)
            {
                const std::string attrs = lower_str(val.substr(lp));
                if (attrs.find("bass") != std::string::npos)
                {
                    cur_clef = Clef::Bass;
                    sticky_octave = 3;
                }
                else if (attrs.find("alto") != std::string::npos)
                {
                    cur_clef = Clef::Alto;
                    sticky_octave = 4;
                }
                else if (attrs.find("tenor") != std::string::npos)
                {
                    cur_clef = Clef::Tenor;
                    sticky_octave = 3;
                }
                else
                {
                    cur_clef = Clef::Treble;
                    sticky_octave = 4;
                }
            }
            if (compute_hover)
            {
                symbols.push_back(
                    DocumentSymbol{val.empty() ? "Staff" : val, clef_to_string(cur_clef), 2, kl, kc, line, col});
            }
        }
        else if (key == "title" && compute_hover && !val.empty())
        {
            symbols.push_back(DocumentSymbol{val, "title", 7, kl, kc, line, col});
        }

        if (pos > v0)
        {
            std::string vhover;
            if (compute_hover)
            {
                if (key == "key")
                {
                    vhover = "**Key signature `" + cur_key.to_string() + "`** (" +
                             std::to_string(std::abs(cur_key.fifths)) +
                             (cur_key.fifths >= 0 ? " sharp(s))" : " flat(s))");
                }
                else if (key == "time")
                {
                    vhover = "**Time signature `" + cur_time.to_string() + "`** (" +
                             std::to_string(cur_time.measure_quarter_beats().to_double()) + " quarter beats/bar)";
                }
                else if (key == "staff")
                {
                    vhover = "**Staff** — clef: `" + std::string(clef_to_string(cur_clef)) + "`";
                }
            }
            emit(key == "staff" ? TokenKind::StaffAttr : TokenKind::HeaderValue, v0, vl, vc, std::move(vhover));
        }

        // Trailing comment on header line
        if (peek() == '/' && peek(1) == '/')
        {
            const size_t c0 = pos;
            const int cl = line;
            const int cc = col;
            while (!eof() && peek() != '\n')
            {
                advance();
            }
            emit(TokenKind::Comment, c0, cl, cc);
        }
    }

    Duration lex_optional_duration(bool update_sticky = true)
    {
        Duration dur = sticky_dur;
        if (peek() == '/')
        {
            const size_t d0 = pos;
            const int dl = line;
            const int dc = col;
            advance();
            int val = 0;
            while (std::isdigit(static_cast<unsigned char>(peek())))
            {
                val = val * 10 + (advance() - '0');
            }
            int dots = 0;
            while (peek() == '.' && dots < 2)
            {
                advance();
                ++dots;
            }
            if (val == 1 || val == 2 || val == 4 || val == 8 || val == 16 || val == 32)
            {
                dur.base = static_cast<DurationBase>(val);
                dur.dots = dots;
                if (update_sticky)
                {
                    sticky_dur = dur;
                }
                std::string hover;
                if (compute_hover)
                {
                    char buf[128];
                    std::snprintf(buf, sizeof(buf), "**Duration `/%d%s`** — %s (%.3g quarter beats)", val,
                                  dots == 2 ? ".." : (dots == 1 ? "." : ""), duration_name(val),
                                  dur.quarter_beats().to_double());
                    hover = buf;
                }
                emit(TokenKind::Duration, d0, dl, dc, std::move(hover));
            }
            else
            {
                emit(TokenKind::Error, d0, dl, dc, "Invalid duration denominator (use 1, 2, 4, 8, 16, or 32)");
            }
        }
        else if (peek() == '.')
        {
            const size_t d0 = pos;
            const int dl = line;
            const int dc = col;
            int dots = 0;
            while (peek() == '.' && dots < 2)
            {
                advance();
                ++dots;
            }
            dur.dots = dots;
            if (update_sticky)
            {
                sticky_dur = dur;
            }
            emit(TokenKind::Duration, d0, dl, dc, "Augmentation dot");
        }
        return dur;
    }

    Pitch lex_pitch(bool& ok)
    {
        Pitch p;
        Step st = Step::C;
        ok = false;
        if (!is_step_letter(peek(), st))
        {
            return p;
        }
        ok = true;
        const size_t p0 = pos;
        const int pl = line;
        const int pc = col;
        advance(); // step char

        // Optional accidental
        bool has_acc = false;
        int alter = 0;
        bool force_nat = false;
        size_t a0 = pos;
        int al = line;
        int ac = col;
        size_t a1 = pos;

        if (peek() == '#')
        {
            has_acc = true;
            advance();
            alter = 1;
            if (peek() == '#')
            {
                advance();
                alter = 2;
            }
            a1 = pos;
        }
        else if (peek() == 'b')
        {
            has_acc = true;
            advance();
            alter = -1;
            if (peek() == 'b')
            {
                advance();
                alter = -2;
            }
            a1 = pos;
        }
        else if (peek() == '=')
        {
            has_acc = true;
            advance();
            alter = 0;
            force_nat = true;
            a1 = pos;
        }

        // Optional octave digit
        size_t o0 = pos;
        int ol = line;
        int oc = col;
        int octave = sticky_octave;
        bool has_oct = false;
        if (std::isdigit(static_cast<unsigned char>(peek())))
        {
            has_oct = true;
            octave = advance() - '0';
            sticky_octave = std::clamp(octave, 0, 8);
        }

        if (!has_acc)
        {
            alter = cur_key.default_alter(st);
        }
        p.step = st;
        p.octave = std::clamp(octave, 0, 8);
        p.alter = alter;
        p.force_accidental = force_nat;

        std::string hover;
        if (compute_hover)
        {
            char buf[220];
            std::snprintf(buf, sizeof(buf),
                          "**Note `%s`**\n\n- MIDI: `%d`\n- Frequency: `%.2f Hz`\n- Measure %d · Beat %.2f / %.2f",
                          p.to_string().c_str(), p.midi_note(), p.frequency_hz(), cur_measure_idx + 1,
                          measure_beats.to_double() + 1.0, cur_time.measure_quarter_beats().to_double());
            hover = buf;
        }

        if (has_acc)
        {
            // Emit step, accidental, and optional octave as clean contiguous tokens
            Token t_step{TokenKind::NotePitch, static_cast<uint32_t>(p0), 1u, pl, pc, hover};
            Token t_acc{
                TokenKind::Accidental, static_cast<uint32_t>(a0), static_cast<uint32_t>(a1 - a0), al, ac, hover};
            tokens.push_back(std::move(t_step));
            tokens.push_back(std::move(t_acc));
            if (has_oct)
            {
                Token t_oct{TokenKind::NotePitch, static_cast<uint32_t>(o0), 1u, ol, oc, hover};
                tokens.push_back(std::move(t_oct));
            }
        }
        else
        {
            emit(TokenKind::NotePitch, p0, pl, pc, std::move(hover));
        }

        return p;
    }

    void lex_suffixes()
    {
        while (!eof())
        {
            const char c = peek();
            if (c == '~')
            {
                const size_t s0 = pos;
                const int sl = line;
                const int sc = col;
                advance();
                emit(TokenKind::TieSlur, s0, sl, sc, "**Tie (`~`)** — sustains pitch into the next matching note");
            }
            else if (c == '!' || c == '^' || c == '_' ||
                     (c == '@' && !std::isalpha(static_cast<unsigned char>(peek(1)))))
            {
                const size_t s0 = pos;
                const int sl = line;
                const int sc = col;
                advance();
                const char* desc = (c == '!')   ? "**Staccato (`!`)**"
                                   : (c == '^') ? "**Accent (`^`)**"
                                   : (c == '_') ? "**Tenuto (`_`)**"
                                                : "**Fermata (`@`)**";
                emit(TokenKind::Articulation, s0, sl, sc, desc);
            }
            else
            {
                break;
            }
        }
    }

    void run()
    {
        bool in_chord = false;
        while (!eof())
        {
            if (std::isspace(static_cast<unsigned char>(peek())))
            {
                advance();
                continue;
            }

            if (peek() == '/' && peek(1) == '/')
            {
                const size_t c0 = pos;
                const int cl = line;
                const int cc = col;
                while (!eof() && peek() != '\n')
                {
                    advance();
                }
                emit(TokenKind::Comment, c0, cl, cc);
                continue;
            }

            if (!in_chord && line_starts_header())
            {
                lex_header_line();
                continue;
            }

            const char c = peek();
            const size_t s0 = pos;
            const int sl = line;
            const int sc = col;

            // Barlines
            if (c == '|' || (c == ':' && peek(1) == '|'))
            {
                if (c == ':' && peek(1) == '|')
                {
                    advance();
                    advance();
                    if (peek() == ':')
                    {
                        advance();
                    }
                }
                else
                {
                    advance();
                    if (peek() == '|' || peek() == ']' || peek() == ':')
                    {
                        advance();
                    }
                }
                finish_measure_check(sl, sc);
                measure_start_line = sl;
                measure_start_col = sc;
                emit(TokenKind::Barline, s0, sl, sc, "**Barline**");
                continue;
            }

            // Inline directives: @time(...), @key(...), @clef(...), @tempo(...)
            if (c == '@' && std::isalpha(static_cast<unsigned char>(peek(1))))
            {
                advance();
                std::string dname;
                while (!eof() && std::isalpha(static_cast<unsigned char>(peek())))
                {
                    dname.push_back(advance());
                }
                std::string darg;
                if (peek() == '(')
                {
                    advance();
                    while (!eof() && peek() != ')' && peek() != '\n')
                    {
                        darg.push_back(advance());
                    }
                    if (peek() == ')')
                    {
                        advance();
                    }
                }
                const std::string dl = lower_str(dname);
                const std::string da = trim_str(darg);
                if (dl == "time")
                {
                    if (auto ts = TimeSignature::parse(da))
                    {
                        cur_time = *ts;
                    }
                }
                else if (dl == "key")
                {
                    if (auto ks = KeySignature::parse(da))
                    {
                        cur_key = *ks;
                    }
                }
                else if (dl == "clef")
                {
                    if (auto cl = clef_from_string(da))
                    {
                        cur_clef = *cl;
                    }
                }
                emit(TokenKind::Directive, s0, sl, sc, "**Directive `@" + dl + "(" + da + ")`**");
                continue;
            }

            // Dynamics: \pp, \p, \mp, \mf, \f, \ff
            if (c == '\\')
            {
                advance();
                std::string tok;
                while (!eof() && std::isalpha(static_cast<unsigned char>(peek())))
                {
                    tok.push_back(advance());
                }
                if (dynamic_from_string(tok).has_value())
                {
                    emit(TokenKind::Dynamic, s0, sl, sc, "**Dynamic `\\" + tok + "`**");
                }
                else
                {
                    emit(TokenKind::Error, s0, sl, sc, "Unknown dynamic `\\" + tok + "`");
                }
                continue;
            }

            // Slurs
            if (c == '(' || c == ')')
            {
                advance();
                emit(TokenKind::TieSlur, s0, sl, sc, c == '(' ? "**Slur start**" : "**Slur end**");
                continue;
            }

            // Chord brackets
            if (c == '[')
            {
                advance();
                in_chord = true;
                emit(TokenKind::ChordBracket, s0, sl, sc, "**Chord start (`[...]`)**");
                continue;
            }
            if (c == ']')
            {
                advance();
                in_chord = false;
                emit(TokenKind::ChordBracket, s0, sl, sc, "**Chord end**");
                const Duration d = lex_optional_duration(true);
                lex_suffixes();
                Rational q = d.quarter_beats();
                if (active_tuplet.active())
                {
                    q = q * Rational(active_tuplet.normal, active_tuplet.actual);
                }
                measure_beats += q;
                measure_has_events = true;
                continue;
            }

            // Tuplet prefix: 3{ or 5:4{
            if (std::isdigit(static_cast<unsigned char>(c)))
            {
                int actual = 0;
                while (std::isdigit(static_cast<unsigned char>(peek())))
                {
                    actual = actual * 10 + (advance() - '0');
                }
                int normal = (actual == 3) ? 2 : (actual >= 5 && actual <= 7 ? 4 : std::max(1, actual - 1));
                if (peek() == ':')
                {
                    advance();
                    normal = 0;
                    while (std::isdigit(static_cast<unsigned char>(peek())))
                    {
                        normal = normal * 10 + (advance() - '0');
                    }
                }
                while (!eof() && (peek() == ' ' || peek() == '\t'))
                {
                    advance();
                }
                if (peek() == '{')
                {
                    advance();
                    active_tuplet = TupletSpec{std::max(2, actual), std::max(1, normal), 1};
                    emit(TokenKind::Tuplet, s0, sl, sc,
                         "**Tuplet `" + std::to_string(actual) + ":" + std::to_string(normal) + "`**");
                }
                else
                {
                    emit(TokenKind::Error, s0, sl, sc, "Expected `{` after tuplet ratio");
                }
                continue;
            }

            if (c == '}')
            {
                advance();
                active_tuplet = {};
                emit(TokenKind::Tuplet, s0, sl, sc, "**Tuplet end**");
                continue;
            }

            // Rests: r or R
            if (c == 'r' || c == 'R')
            {
                const bool whole_m = (c == 'R');
                advance();
                emit(TokenKind::Rest, s0, sl, sc, whole_m ? "**Whole-measure rest (`R`)**" : "**Rest (`r`)**");
                if (whole_m && peek() != '/' && peek() != '.')
                {
                    measure_has_whole_rest = true;
                    measure_has_events = true;
                }
                else
                {
                    const Duration d = lex_optional_duration(true);
                    Rational q = d.quarter_beats();
                    if (active_tuplet.active())
                    {
                        q = q * Rational(active_tuplet.normal, active_tuplet.actual);
                    }
                    measure_beats += q;
                    measure_has_events = true;
                }
                lex_suffixes();
                continue;
            }

            // Pitch
            Step dummy = Step::C;
            if (is_step_letter(c, dummy))
            {
                bool ok = false;
                lex_pitch(ok);
                if (in_chord)
                {
                    if (peek() == '~')
                    {
                        const size_t t0 = pos;
                        const int tl = line;
                        const int tc = col;
                        advance();
                        emit(TokenKind::TieSlur, t0, tl, tc, "**Tie (`~`)**");
                    }
                }
                else
                {
                    const Duration d = lex_optional_duration(true);
                    lex_suffixes();
                    Rational q = d.quarter_beats();
                    if (active_tuplet.active())
                    {
                        q = q * Rational(active_tuplet.normal, active_tuplet.actual);
                    }
                    measure_beats += q;
                    measure_has_events = true;
                }
                continue;
            }

            // Unknown token
            advance();
            emit(TokenKind::Error, s0, sl, sc, std::string("Unexpected character `") + c + "`");
        }
    }
};

} // namespace

const Token* AnalysisResult::token_at(int line, int col) const
{
    for (const auto& t : tokens)
    {
        if (t.line == line && col >= t.col && col < t.col + static_cast<int>(t.length))
        {
            return &t;
        }
    }
    return nullptr;
}

std::vector<Token> tokenize_takt(const std::string& text)
{
    Lexer lex(text, /*hover=*/false);
    lex.run();
    return std::move(lex.tokens);
}

AnalysisResult analyze_takt(const std::string& text)
{
    AnalysisResult res;

    Lexer lex(text, /*hover=*/true);
    lex.run();
    res.tokens = std::move(lex.tokens);
    res.symbols = std::move(lex.symbols);

    ParseResult parsed = parse_takt(text);
    res.parse_ok = parsed.ok;
    res.score = std::move(parsed.score);

    for (const auto& e : parsed.errors)
    {
        const int l = std::max(0, e.line - 1);
        const int c = std::max(0, e.col - 1);
        const int el = std::max(l, e.end_line - 1);
        const int ec = (el == l) ? std::max(c + 1, e.end_col - 1) : std::max(0, e.end_col - 1);
        res.diagnostics.push_back(Diagnostic{DiagnosticSeverity::Error, l, c, el, ec, e.message});
    }
    for (auto& w : lex.extra_diags)
    {
        res.diagnostics.push_back(std::move(w));
    }

    return res;
}

std::vector<CompletionItem> complete_takt(const std::string& text, int line, int col)
{
    // Extract the current line prefix up to `col`
    int cur_line = 0;
    size_t line_start = 0;
    for (size_t i = 0; i < text.size() && cur_line < line; ++i)
    {
        if (text[i] == '\n')
        {
            ++cur_line;
            line_start = i + 1;
        }
    }
    size_t line_end = text.find('\n', line_start);
    if (line_end == std::string::npos)
    {
        line_end = text.size();
    }
    const size_t clamped_col = std::min<size_t>(static_cast<size_t>(std::max(0, col)), line_end - line_start);
    const std::string prefix = text.substr(line_start, clamped_col);
    const std::string low_prefix = lower_str(trim_str(prefix));

    std::vector<CompletionItem> items;

    // Dynamics after '\'
    if (!prefix.empty() && prefix.back() == '\\')
    {
        items.push_back({"pp", "pp ", "Pianissimo", 12});
        items.push_back({"p", "p ", "Piano", 12});
        items.push_back({"mp", "mp ", "Mezzo-piano", 12});
        items.push_back({"mf", "mf ", "Mezzo-forte", 12});
        items.push_back({"f", "f ", "Forte", 12});
        items.push_back({"ff", "ff ", "Fortissimo", 12});
        return items;
    }

    // Inline directives after '@'
    if (!prefix.empty() && prefix.back() == '@')
    {
        items.push_back({"time(4/4)", "time(4/4)", "Change time signature", 14});
        items.push_back({"key(G)", "key(G)", "Change key signature", 14});
        items.push_back({"clef(bass)", "clef(bass)", "Change clef", 14});
        items.push_back({"tempo(120)", "tempo(120)", "Change tempo (BPM)", 14});
        return items;
    }

    // Header value completions
    if (low_prefix.rfind("clef:", 0) == 0 || low_prefix.find("@clef(") != std::string::npos)
    {
        for (const char* c : {"treble", "bass", "alto", "tenor"})
        {
            items.push_back({c, c, "Clef", 12});
        }
        return items;
    }
    if (low_prefix.rfind("instrument:", 0) == 0)
    {
        for (const char* inst : {"piano", "epiano", "organ", "plucked", "harpsichord", "sine"})
        {
            items.push_back({inst, inst, "Synthesizer voice preset", 12});
        }
        return items;
    }
    if (low_prefix.rfind("key:", 0) == 0 || low_prefix.find("@key(") != std::string::npos)
    {
        for (const char* k : {"C", "G", "D", "A", "E", "B", "F#", "F", "Bb", "Eb", "Ab", "Db", "Gb", "Am", "Em", "Dm",
                              "Gm", "Cm", "F#m"})
        {
            items.push_back({k, k, "Key signature", 12});
        }
        return items;
    }
    if (low_prefix.rfind("time:", 0) == 0 || low_prefix.find("@time(") != std::string::npos)
    {
        for (const char* t : {"4/4", "3/4", "2/4", "6/8", "9/8", "12/8", "5/4", "7/8", "2/2"})
        {
            items.push_back({t, t, "Time signature", 12});
        }
        return items;
    }

    // Start of line: suggest header keys + staff declaration + measure template
    if (low_prefix.find('|') == std::string::npos && low_prefix.find(':') == std::string::npos)
    {
        items.push_back({"title:", "title: ", "Score title", 10});
        items.push_back({"subtitle:", "subtitle: ", "Score subtitle", 10});
        items.push_back({"composer:", "composer: ", "Composer name", 10});
        items.push_back({"tempo:", "tempo: 120", "Tempo in BPM", 10});
        items.push_back({"time:", "time: 4/4", "Time signature fraction", 10});
        items.push_back({"key:", "key: C", "Key signature", 10});
        items.push_back({"clef:", "clef: treble", "Default clef", 10});
        items.push_back({"instrument:", "instrument: piano", "Default synth instrument", 10});
        items.push_back({"staff:", "staff: Right Hand (clef: treble)", "Start a new staff", 15});
        items.push_back({"| ... |", "| C4/4 D4/4 E4/4 F4/4 |", "New measure", 15});
    }
    else
    {
        // Inside music measures: useful musical snippets
        items.push_back({"3{...}", "3{C4/8 D4/8 E4/8}", "Eighth-note triplet", 15});
        items.push_back({"[chord]", "[C4 E4 G4]/4", "Triad chord", 15});
        items.push_back({"r/4", "r/4", "Quarter rest", 12});
        items.push_back({"R", "R", "Whole-measure rest", 12});
        items.push_back({"@time(3/4)", "@time(3/4)", "Inline time signature change", 14});
        items.push_back({"@key(G)", "@key(G)", "Inline key signature change", 14});
        items.push_back({"@clef(bass)", "@clef(bass)", "Inline clef change", 14});
        items.push_back({"@tempo(120)", "@tempo(120)", "Inline tempo change", 14});
    }

    return items;
}

} // namespace takt
