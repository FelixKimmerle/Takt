#include "takt_format.hpp"
#include "text_util.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace takt
{
namespace
{

using detail::parse_duration_base;
using detail::parse_step_char;
using detail::to_lower;
using detail::trim;

struct Parser
{
    const std::string& src;
    size_t pos = 0;
    int line = 1;
    int col = 1;
    Score score;
    std::vector<ParseError> errors;

    int cur_staff = -1;
    Duration sticky_dur{DurationBase::Quarter, 0};
    int sticky_octave = 4;
    Dynamic pending_dynamic = Dynamic::None;
    bool pending_slur_start = false;
    TupletSpec active_tuplet{};
    bool has_open_measure = false;

    explicit Parser(const std::string& s) : src(s)
    {
        score.title = "Untitled";
    }

    bool eof() const
    {
        return pos >= src.size();
    }

    char peek(size_t offset = 0) const
    {
        return (pos + offset < src.size()) ? src[pos + offset] : '\0';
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
            col = 1;
        }
        else
        {
            ++col;
        }
        return c;
    }

    void add_error(int l, int c, int end_l, int end_c, std::string msg)
    {
        if (end_l < l || (end_l == l && end_c <= c))
        {
            end_l = l;
            end_c = c + 1;
        }
        errors.push_back(ParseError{l, c, end_l, end_c, std::move(msg)});
    }

    void add_error(int l, int c, std::string msg)
    {
        add_error(l, c, l, c + 1, std::move(msg));
    }

    void skip_spaces_inline()
    {
        while (!eof() && (peek() == ' ' || peek() == '\t' || peek() == '\r'))
        {
            advance();
        }
    }

    void skip_line()
    {
        while (!eof() && peek() != '\n')
        {
            advance();
        }
        if (!eof() && peek() == '\n')
        {
            advance();
        }
    }

    void skip_ws_and_comments()
    {
        while (!eof())
        {
            if (std::isspace(static_cast<unsigned char>(peek())))
            {
                advance();
            }
            else if (peek() == '/' && peek(1) == '/')
            {
                skip_line();
            }
            else
            {
                break;
            }
        }
    }

    Staff& ensure_staff()
    {
        if (cur_staff < 0 || static_cast<size_t>(cur_staff) >= score.staves.size())
        {
            Staff st;
            st.clef = score.default_clef;
            st.instrument = score.default_instrument;
            score.staves.push_back(std::move(st));
            cur_staff = static_cast<int>(score.staves.size()) - 1;
        }
        return score.staves[static_cast<size_t>(cur_staff)];
    }

    Measure& ensure_measure()
    {
        Staff& st = ensure_staff();
        if (!has_open_measure || st.measures.empty())
        {
            st.measures.push_back(Measure{});
            st.measures.back().source_line = line;
            has_open_measure = true;
        }
        return st.measures.back();
    }

    KeySignature current_key() const
    {
        if (cur_staff < 0 || static_cast<size_t>(cur_staff) >= score.staves.size())
        {
            return score.key_sig;
        }
        const auto& st = score.staves[static_cast<size_t>(cur_staff)];
        if (st.measures.empty())
        {
            return score.key_sig;
        }
        return score.effective_key(static_cast<size_t>(cur_staff), st.measures.size() - 1);
    }

    bool line_looks_like_header() const
    {
        size_t i = pos;
        while (i < src.size() && (src[i] == ' ' || src[i] == '\t'))
        {
            ++i;
        }
        const size_t start = i;
        while (i < src.size() && (std::isalpha(static_cast<unsigned char>(src[i])) || src[i] == '_'))
        {
            ++i;
        }
        if (i == start || i >= src.size() || src[i] != ':')
        {
            return false;
        }
        // Make sure it's not a single note or something weird; check known keys
        const std::string key = to_lower(src.substr(start, i - start));
        return key == "title" || key == "subtitle" || key == "composer" || key == "tempo" || key == "time" ||
               key == "key" || key == "clef" || key == "instrument" || key == "staff";
    }

    void parse_header_line()
    {
        skip_spaces_inline();
        const int err_line = line;
        const int err_col = col;
        std::string key;
        while (!eof() && peek() != ':' && peek() != '\n')
        {
            key.push_back(advance());
        }
        if (peek() == ':')
        {
            advance();
        }
        skip_spaces_inline();
        const int val_line = line;
        const int val_col = col;
        std::string val;
        while (!eof() && peek() != '\n')
        {
            if (peek() == '/' && peek(1) == '/')
            {
                while (!eof() && peek() != '\n')
                {
                    advance();
                }
                break;
            }
            val.push_back(advance());
        }
        if (peek() == '\n')
        {
            advance();
        }

        key = to_lower(trim(key));
        val = trim(val);
        const int val_end_col = val_col + std::max(1, static_cast<int>(val.size()));
        (void)err_line;
        (void)err_col;

        if (key == "title")
        {
            score.title = val;
        }
        else if (key == "subtitle")
        {
            score.subtitle = val;
        }
        else if (key == "composer")
        {
            score.composer = val;
        }
        else if (key == "tempo")
        {
            // Support "120" or "4=120"
            std::string num_str = val;
            const auto eq = val.find('=');
            if (eq != std::string::npos)
            {
                num_str = trim(val.substr(eq + 1));
            }
            try
            {
                const int bpm = std::stoi(num_str);
                if (bpm >= 20 && bpm <= 360)
                {
                    score.tempo_bpm = bpm;
                }
                else
                {
                    add_error(val_line, val_col, val_line, val_end_col, "tempo out of range (20..360): " + val);
                }
            }
            catch (...)
            {
                add_error(val_line, val_col, val_line, val_end_col, "invalid tempo: " + val);
            }
        }
        else if (key == "time")
        {
            if (auto ts = TimeSignature::parse(val))
            {
                score.time_sig = *ts;
            }
            else
            {
                add_error(val_line, val_col, val_line, val_end_col, "invalid time signature: " + val);
            }
        }
        else if (key == "key")
        {
            if (auto ks = KeySignature::parse(val))
            {
                score.key_sig = *ks;
            }
            else
            {
                add_error(val_line, val_col, val_line, val_end_col, "invalid key signature: " + val);
            }
        }
        else if (key == "clef")
        {
            if (auto c = clef_from_string(val))
            {
                score.default_clef = *c;
                if (cur_staff >= 0 && score.staves[static_cast<size_t>(cur_staff)].measures.empty())
                {
                    score.staves[static_cast<size_t>(cur_staff)].clef = *c;
                }
            }
            else
            {
                add_error(val_line, val_col, val_line, val_end_col, "invalid clef: " + val);
            }
        }
        else if (key == "instrument")
        {
            if (auto inst = instrument_from_string(val))
            {
                score.default_instrument = *inst;
                if (cur_staff >= 0)
                {
                    score.staves[static_cast<size_t>(cur_staff)].instrument = *inst;
                }
            }
            else
            {
                add_error(val_line, val_col, val_line, val_end_col, "unknown instrument: " + val);
            }
        }
        else if (key == "staff")
        {
            // Syntax: staff: Name (clef: bass, instrument: piano)
            Staff st;
            st.clef = score.default_clef;
            st.instrument = score.default_instrument;

            const auto lp = val.find('(');
            const auto rp = val.rfind(')');
            if (lp != std::string::npos && rp != std::string::npos && rp > lp)
            {
                st.name = trim(val.substr(0, lp));
                const std::string attrs = val.substr(lp + 1, rp - lp - 1);
                size_t part_off = 0;
                while (part_off <= attrs.size())
                {
                    size_t comma = attrs.find(',', part_off);
                    if (comma == std::string::npos)
                    {
                        comma = attrs.size();
                    }
                    const std::string part = attrs.substr(part_off, comma - part_off);
                    const auto colon = part.find(':');
                    if (colon != std::string::npos)
                    {
                        const std::string ak = to_lower(trim(part.substr(0, colon)));
                        const std::string av = trim(part.substr(colon + 1));
                        const int av_col =
                            val_col + static_cast<int>(lp + 1 + part_off + colon + 1) +
                            static_cast<int>(part.substr(colon + 1).find_first_not_of(" \t") == std::string::npos
                                                 ? 0
                                                 : part.substr(colon + 1).find_first_not_of(" \t"));
                        const int av_end = av_col + std::max(1, static_cast<int>(av.size()));
                        if (ak == "clef")
                        {
                            if (auto c = clef_from_string(av))
                            {
                                st.clef = *c;
                            }
                            else
                            {
                                add_error(val_line, av_col, val_line, av_end, "invalid staff clef: " + av);
                            }
                        }
                        else if (ak == "instrument")
                        {
                            if (auto inst = instrument_from_string(av))
                            {
                                st.instrument = *inst;
                            }
                            else
                            {
                                add_error(val_line, av_col, val_line, av_end, "unknown staff instrument: " + av);
                            }
                        }
                    }
                    if (comma >= attrs.size())
                    {
                        break;
                    }
                    part_off = comma + 1;
                }
            }
            else
            {
                st.name = val;
            }

            score.staves.push_back(std::move(st));
            cur_staff = static_cast<int>(score.staves.size()) - 1;
            has_open_measure = false;
            sticky_dur = {DurationBase::Quarter, 0};
            sticky_octave = (score.staves.back().clef == Clef::Bass) ? 3 : 4;
            pending_dynamic = Dynamic::None;
            pending_slur_start = false;
            active_tuplet = {};
        }
    }

    bool parse_pitch(Pitch& out)
    {
        const int err_line = line;
        const int err_col = col;
        Step st = Step::C;
        if (!parse_step_char(peek(), st))
        {
            return false;
        }
        advance();

        bool explicit_acc = false;
        int alter = 0;
        bool force_acc = false;

        if (peek() == '#')
        {
            advance();
            explicit_acc = true;
            if (peek() == '#')
            {
                advance();
                alter = 2;
            }
            else
            {
                alter = 1;
            }
        }
        else if (peek() == 'b')
        {
            advance();
            explicit_acc = true;
            if (peek() == 'b')
            {
                advance();
                alter = -2;
            }
            else
            {
                alter = -1;
            }
        }
        else if (peek() == '=')
        {
            advance();
            explicit_acc = true;
            alter = 0;
            force_acc = true;
        }

        int octave = sticky_octave;
        if (std::isdigit(static_cast<unsigned char>(peek())))
        {
            const int oct_line = line;
            const int oct_col = col;
            octave = advance() - '0';
            if (octave < 0 || octave > 8)
            {
                add_error(oct_line, oct_col, oct_line, col, "octave out of range (0..8)");
                octave = std::clamp(octave, 0, 8);
            }
            sticky_octave = octave;
        }
        (void)err_line;
        (void)err_col;

        if (!explicit_acc)
        {
            alter = current_key().default_alter(st);
        }

        out.step = st;
        out.octave = octave;
        out.alter = alter;
        out.force_accidental = force_acc;
        return true;
    }

    Duration parse_optional_duration()
    {
        Duration dur = sticky_dur;
        if (peek() == '/')
        {
            const int err_line = line;
            const int err_col = col;
            advance();
            int val = 0;
            int digits = 0;
            while (std::isdigit(static_cast<unsigned char>(peek())))
            {
                val = val * 10 + (advance() - '0');
                ++digits;
            }
            if (digits == 0)
            {
                add_error(err_line, err_col, line, col, "expected duration denominator after '/'");
            }
            else if (auto base = parse_duration_base(val))
            {
                dur.base = *base;
                dur.dots = 0;
            }
            else
            {
                add_error(err_line, err_col, line, col,
                          "unsupported duration /" + std::to_string(val) + " (use 1,2,4,8,16,32)");
            }
            int dots = 0;
            while (peek() == '.' && dots < 2)
            {
                advance();
                ++dots;
            }
            dur.dots = dots;
            sticky_dur = dur;
        }
        else if (peek() == '.')
        {
            int dots = 0;
            while (peek() == '.' && dots < 2)
            {
                advance();
                ++dots;
            }
            dur.dots = dots;
            sticky_dur = dur;
        }
        return dur;
    }

    bool parse_lyric_string(std::string& out)
    {
        if (peek() != '"')
        {
            return false;
        }
        const int err_line = line;
        const int err_col = col;
        detail::QuotedString quoted = detail::scan_quoted_string(src, pos);
        for (size_t i = 0; i < quoted.length; ++i)
        {
            advance();
        }
        if (!quoted.closed)
        {
            add_error(err_line, err_col, line, col, "unterminated lyric string '\"'");
            return false;
        }
        out = std::move(quoted.text);
        return true;
    }

    void parse_event_suffixes(Event& ev)
    {
        while (!eof())
        {
            const char c = peek();
            if (c == '~')
            {
                advance();
                for (auto& n : ev.notes)
                {
                    n.tie_start = true;
                }
            }
            else if (c == '!')
            {
                advance();
                ev.articulations |= ArticStaccato;
            }
            else if (c == '^')
            {
                advance();
                ev.articulations |= ArticAccent;
            }
            else if (c == '_')
            {
                advance();
                ev.articulations |= ArticTenuto;
            }
            else if (c == '@')
            {
                // Only treat '@' as fermata if not followed by an inline directive like @time(
                if (!std::isalpha(static_cast<unsigned char>(peek(1))))
                {
                    advance();
                    ev.articulations |= ArticFermata;
                }
                else
                {
                    break;
                }
            }
            else if (c == '"')
            {
                std::string text;
                if (parse_lyric_string(text))
                {
                    ev.lyric = std::move(text);
                }
            }
            else
            {
                break;
            }
        }
    }

    void parse_directive()
    {
        const int err_line = line;
        const int err_col = col;
        advance(); // '@'
        std::string name;
        while (!eof() && std::isalpha(static_cast<unsigned char>(peek())))
        {
            name.push_back(advance());
        }
        name = to_lower(name);
        if (peek() != '(')
        {
            add_error(err_line, err_col, line, col, "expected '(' after @" + name);
            return;
        }
        advance(); // '('
        skip_spaces_inline();
        const int arg_line = line;
        const int arg_col = col;
        std::string arg;
        while (!eof() && peek() != ')' && peek() != '\n')
        {
            arg.push_back(advance());
        }
        if (peek() == ')')
        {
            advance();
        }
        arg = trim(arg);
        const int arg_end_col = arg_col + std::max(1, static_cast<int>(arg.size()));

        Measure& m = ensure_measure();
        if (name == "time")
        {
            if (auto ts = TimeSignature::parse(arg))
            {
                m.time_change = *ts;
            }
            else
            {
                add_error(arg_line, arg_col, arg_line, arg_end_col, "invalid @time(" + arg + ")");
            }
        }
        else if (name == "key")
        {
            if (auto ks = KeySignature::parse(arg))
            {
                m.key_change = *ks;
            }
            else
            {
                add_error(arg_line, arg_col, arg_line, arg_end_col, "invalid @key(" + arg + ")");
            }
        }
        else if (name == "clef")
        {
            if (auto cl = clef_from_string(arg))
            {
                m.clef_change = *cl;
            }
            else
            {
                add_error(arg_line, arg_col, arg_line, arg_end_col, "invalid @clef(" + arg + ")");
            }
        }
        else if (name == "tempo")
        {
            try
            {
                const int bpm = std::stoi(arg);
                if (bpm >= 20 && bpm <= 360)
                {
                    m.tempo_change = bpm;
                }
                else
                {
                    add_error(arg_line, arg_col, arg_line, arg_end_col, "tempo out of range in @tempo(" + arg + ")");
                }
            }
            catch (...)
            {
                add_error(arg_line, arg_col, arg_line, arg_end_col, "invalid @tempo(" + arg + ")");
            }
        }
        else
        {
            add_error(err_line, err_col, line, col, "unknown directive @" + name);
        }
    }

    void parse_barline()
    {
        Barline bl = Barline::Normal;
        if (peek() == ':' && peek(1) == '|')
        {
            advance();
            advance();
            if (peek() == ':')
            {
                advance();
                bl = Barline::RepeatBoth;
            }
            else
            {
                bl = Barline::RepeatEnd;
            }
        }
        else if (peek() == '|')
        {
            advance();
            if (peek() == '|')
            {
                advance();
                bl = Barline::Double;
            }
            else if (peek() == ']')
            {
                advance();
                bl = Barline::Final;
            }
            else if (peek() == ':')
            {
                advance();
                bl = Barline::RepeatStart;
            }
        }

        Staff& st = ensure_staff();
        if (!has_open_measure)
        {
            // Opening barline of a line/section
            st.measures.push_back(Measure{});
            st.measures.back().source_line = line;
            st.measures.back().start_barline = bl;
            has_open_measure = true;
        }
        else
        {
            Measure& cur = st.measures.back();
            const bool cur_empty =
                cur.events.empty() && !cur.time_change && !cur.key_change && !cur.clef_change && !cur.tempo_change;
            if (cur_empty)
            {
                cur.start_barline = bl;
            }
            else
            {
                cur.end_barline = bl;
                // Close current measure; next token will open a new one if needed
                has_open_measure = false;
                if (bl == Barline::RepeatBoth)
                {
                    st.measures.push_back(Measure{});
                    st.measures.back().source_line = line;
                    st.measures.back().start_barline = Barline::RepeatStart;
                    has_open_measure = true;
                }
            }
        }
    }

    void commit_event(Event ev)
    {
        if (pending_dynamic != Dynamic::None)
        {
            ev.dynamic = pending_dynamic;
            pending_dynamic = Dynamic::None;
        }
        if (pending_slur_start)
        {
            ev.slur_start = true;
            pending_slur_start = false;
        }
        if (active_tuplet.active())
        {
            ev.tuplet = active_tuplet;
        }
        if (!ev.is_rest)
        {
            ev.sort_notes();
        }
        Measure& measure = ensure_measure();
        if (measure.events.empty())
        {
            measure.source_line = line; // the first event decides where the measure "lives"
        }
        measure.events.push_back(std::move(ev));
    }

    void run()
    {
        while (!eof())
        {
            skip_ws_and_comments();
            if (eof())
            {
                break;
            }

            if (col == 1 && line_looks_like_header())
            {
                parse_header_line();
                continue;
            }

            const char c = peek();

            if (c == '|' || (c == ':' && peek(1) == '|'))
            {
                parse_barline();
                continue;
            }

            if (c == '@')
            {
                parse_directive();
                continue;
            }

            if (c == '\\')
            {
                const int err_line = line;
                const int err_col = col;
                advance();
                std::string tok;
                while (!eof() && std::isalpha(static_cast<unsigned char>(peek())))
                {
                    tok.push_back(advance());
                }
                if (auto d = dynamic_from_string(tok))
                {
                    pending_dynamic = *d;
                }
                else
                {
                    add_error(err_line, err_col, line, col, "unknown dynamic \\" + tok);
                }
                continue;
            }

            if (c == '(')
            {
                advance();
                pending_slur_start = true;
                continue;
            }

            if (c == ')')
            {
                advance();
                if (cur_staff >= 0)
                {
                    auto& st = score.staves[static_cast<size_t>(cur_staff)];
                    for (auto mit = st.measures.rbegin(); mit != st.measures.rend(); ++mit)
                    {
                        if (!mit->events.empty())
                        {
                            mit->events.back().slur_end = true;
                            break;
                        }
                    }
                }
                continue;
            }

            if (c == '"')
            {
                const int err_line = line;
                const int err_col = col;
                std::string text;
                if (parse_lyric_string(text))
                {
                    bool attached = false;
                    if (cur_staff >= 0)
                    {
                        auto& st = score.staves[static_cast<size_t>(cur_staff)];
                        if (has_open_measure && !st.measures.empty() && !st.measures.back().events.empty())
                        {
                            st.measures.back().events.back().lyric = std::move(text);
                            attached = true;
                        }
                    }
                    if (!attached)
                    {
                        add_error(err_line, err_col, line, col, "lyric string must follow a note or chord");
                    }
                }
                continue;
            }

            // Tuplet: 3{...} or 5:4{...}
            if (std::isdigit(static_cast<unsigned char>(c)))
            {
                const int err_line = line;
                const int err_col = col;
                int actual = 0;
                while (std::isdigit(static_cast<unsigned char>(peek())))
                {
                    actual = actual * 10 + (advance() - '0');
                }
                int normal = 2;
                if (peek() == ':')
                {
                    advance();
                    normal = 0;
                    while (std::isdigit(static_cast<unsigned char>(peek())))
                    {
                        normal = normal * 10 + (advance() - '0');
                    }
                }
                else
                {
                    if (actual == 3)
                    {
                        normal = 2;
                    }
                    else if (actual == 2)
                    {
                        normal = 3;
                    }
                    else if (actual >= 5 && actual <= 7)
                    {
                        normal = 4;
                    }
                    else
                    {
                        normal = std::max(1, actual - 1);
                    }
                }
                skip_spaces_inline();
                if (peek() == '{')
                {
                    advance();
                    active_tuplet = TupletSpec{std::max(2, actual), std::max(1, normal), score.next_tuplet_id++};
                }
                else
                {
                    add_error(err_line, err_col, line, col,
                              "expected '{' to start tuplet after " + std::to_string(actual));
                }
                continue;
            }

            if (c == '}')
            {
                advance();
                active_tuplet = {};
                continue;
            }

            // Chord: [C4 E4 G4]/4
            if (c == '[')
            {
                const int err_line = line;
                const int err_col = col;
                advance();
                Event ev;
                ev.is_rest = false;
                while (!eof())
                {
                    skip_ws_and_comments();
                    if (peek() == ']' || eof())
                    {
                        break;
                    }
                    Pitch p;
                    if (parse_pitch(p))
                    {
                        Note n;
                        n.pitch = p;
                        if (peek() == '~')
                        {
                            advance();
                            n.tie_start = true;
                        }
                        ev.notes.push_back(n);
                    }
                    else
                    {
                        add_error(line, col, std::string("unexpected character inside chord: '") + peek() + "'");
                        advance();
                    }
                }
                if (peek() == ']')
                {
                    advance();
                }
                else
                {
                    add_error(err_line, err_col, line, col, "unclosed chord '['");
                }
                ev.duration = parse_optional_duration();
                parse_event_suffixes(ev);
                if (!ev.notes.empty())
                {
                    commit_event(std::move(ev));
                }
                else
                {
                    add_error(err_line, err_col, line, col, "empty chord '[]'");
                }
                continue;
            }

            // Rest: r or R
            if (c == 'r' || c == 'R')
            {
                const bool whole_m = (c == 'R');
                advance();
                Event ev;
                ev.is_rest = true;
                ev.is_whole_measure_rest = whole_m;
                if (whole_m && peek() != '/' && peek() != '.')
                {
                    ev.duration = Duration{DurationBase::Whole, 0};
                }
                else
                {
                    ev.duration = parse_optional_duration();
                }
                parse_event_suffixes(ev);
                commit_event(std::move(ev));
                continue;
            }

            // Single note: A..G
            Step dummy_step = Step::C;
            if (parse_step_char(c, dummy_step))
            {
                Pitch p;
                if (parse_pitch(p))
                {
                    Event ev;
                    ev.is_rest = false;
                    Note n;
                    n.pitch = p;
                    ev.notes.push_back(n);
                    ev.duration = parse_optional_duration();
                    parse_event_suffixes(ev);
                    commit_event(std::move(ev));
                    continue;
                }
            }

            const int bad_l = line;
            const int bad_c = col;
            std::string bad_tok;
            while (!eof() && !std::isspace(static_cast<unsigned char>(peek())) && peek() != '|' && peek() != '[' &&
                   peek() != ']' && peek() != '(' && peek() != ')' && peek() != '{' && peek() != '}' && peek() != '"')
            {
                bad_tok.push_back(advance());
            }
            if (bad_tok.empty())
            {
                bad_tok.push_back(advance());
            }
            add_error(bad_l, bad_c, line, col, "unexpected token '" + bad_tok + "'");
        }

        // Remove trailing empty measure if an opening barline wasn't followed by notes
        for (auto& st : score.staves)
        {
            while (st.measures.size() > 1 && st.measures.back().events.empty() && !st.measures.back().time_change &&
                   !st.measures.back().key_change && !st.measures.back().clef_change)
            {
                st.measures.pop_back();
            }
        }

        score.ensure_non_empty();
        score.relink_ties();
    }
};

} // namespace

ParseResult parse_takt(const std::string& text)
{
    Parser p(text);
    p.run();
    ParseResult res;
    res.ok = p.errors.empty();
    res.score = std::move(p.score);
    res.errors = std::move(p.errors);
    return res;
}

bool load_takt_file(const std::string& path, ParseResult& out, std::string* io_err, std::string* out_text)
{
    std::ifstream in(path);
    if (!in)
    {
        if (io_err)
        {
            *io_err = "failed to open file: " + path;
        }
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = parse_takt(ss.str());
    if (out_text)
    {
        *out_text = ss.str();
    }
    return true;
}

bool save_takt_source(const std::string& path, const std::string& text, std::string* io_err)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
    {
        if (io_err)
        {
            *io_err = "failed to write file: " + path;
        }
        return false;
    }
    out << text;
    if (!out.good())
    {
        if (io_err)
        {
            *io_err = "write error: " + path;
        }
        return false;
    }
    return true;
}

bool save_takt_file(const std::string& path, const Score& score, std::string* io_err)
{
    return save_takt_source(path, format_serialized(score), io_err);
}

Score make_sample_ode_to_joy()
{
    static const char* kOde = R"(// Ode to Joy (Beethoven / Schiller)
title: Ode to Joy
subtitle: Symphony No. 9, Op. 125
composer: Ludwig van Beethoven
tempo: 116
time: 4/4
key: C
clef: treble
instrument: piano

| \mf E4/4 "Freu-" E4 "de," F4 "schö-" G4 "ner" | G4 "Göt-" F4 "ter-" E4 "fun-" D4 "ken," | C4 "Toch-" C4 "ter" D4 "aus" E4 "E-" | E4/4. "ly-" D4/8 "si-" D4/2 "um!" |
| E4/4 "Wir" E4 "be-" F4 "tre-" G4 "ten" | G4 "feu-" F4 "er-" E4 "trun-" D4 "ken," | C4 "Himm-" C4 "li-" D4 "sche," E4 "dein" | D4/4. "Hei-" C4/8 "lig-" C4/2 "tum!" |
| \mp D4/4 "Dei-" D4 "ne" E4 "Zau-" C4 "ber" | D4/4 "bin-" (E4/8 "den" F4/8) E4/4 "wie-" C4 "der," | D4/4 "was" (E4/8 "die" F4/8) E4/4 "Mo-" D4 "de" | C4 "streng" D4 "ge-" G3/2 "teilt;" |
| \f E4/4 "Al-" E4 "le" F4 "Men-" G4 "schen" | G4 "wer-" F4 "den" E4 "Brü-" D4 "der," | [C4 E4]/4 "wo" C4 "dein" D4 "sanf-" E4 "ter" | D4/4. "Flü-" C4/8 "gel" [C4 E4 G4]/2 "weilt." |]
)";
    return parse_takt(kOde).score;
}

Score make_sample_piano_nocturne()
{
    static const char* kNocturne = R"(// Takt Showcase: Chords, Triplets, Accidentals, Ties & Grand Staff
title: Nocturne in G
subtitle: Takt Showcase Study
composer: Takt Studio
tempo: 88
time: 3/4
key: G
clef: treble
instrument: piano

staff: Right Hand (clef: treble, instrument: piano)
| \mp (B4/4 D5/4 G5/4) | 3{F#5/8 E5/8 D5/8} B4/4 A4/4 | [G4 B4 D5]/2 C5/4 | B4/2~ B4/4 |
| \mf (C5/4 E5/4 G5/4) | 3{F#5/8 G5/8 A5/8} D5/4 C5/4 | [B4 D5]/4 A4/4 F=4/4 | [G4 B4 D5]/2. |]

staff: Left Hand (clef: bass, instrument: piano)
| G2/4 [D3 G3 B3]/2 | D2/4 [A2 D3 F#3]/2 | E2/4 [B2 E3 G3]/2 | G2/4 [D3 G3]/2 |
| C3/4 [E3 G3 C4]/2 | D3/4 [F#3 A3 D4]/2 | D2/4 [A2 C3 F#3]/2 | [G2 D3 G3]/2. |]
)";
    return parse_takt(kNocturne).score;
}

Score make_sample_alle_meine_entchen()
{
    static const char* kEntchen = R"(// Alle meine Entchen (Traditional German Folk Song)
title: Alle meine Entchen
subtitle: Traditional German Folk Song
composer: Traditional
tempo: 112
time: 4/4
key: C
clef: treble
instrument: piano

staff: Right Hand (clef: treble, instrument: piano)
| \mf C4/4 "Al-" D4/4 "le" E4/4 "mei-" F4/4 "ne" | G4/2 "Ent-" G4/2 "chen" | A4/4 "schwim-" A4/4 "men" A4/4 "auf" A4/4 "dem" | G4/1 "See," |
| \mp A4/4 "schwim-" A4/4 "men" A4/4 "auf" A4/4 "dem" | G4/1 "See;" | \mf F4/4 "Köpf-" F4/4 "chen" F4/4 "in" F4/4 "das" | E4/2 "Was-" E4/2 "ser," |
| D4/4 "Schwänz-" D4/4 "chen" D4/4 "in" D4/4 "die" | [C4 E4 G4]/1@ "Höh!" |]

staff: Left Hand (clef: bass, instrument: piano)
| C3/4 G3/4 E3/4 G3/4 | C3/4 G3/4 E3/4 G3/4 | F2/4 C3/4 A2/4 C3/4 | C3/4 G3/4 E3/4 G3/4 |
| F2/4 C3/4 A2/4 C3/4 | C3/4 G3/4 E3/4 G3/4 | G2/4 D3/4 B2/4 D3/4 | C3/4 G3/4 E3/4 G3/4 |
| G2/4 D3/4 B2/4 F3/4 | [C2 G2 C3]/1@ |]
)";
    return parse_takt(kEntchen).score;
}

Score make_sample_jingle_bells()
{
    static const char* kJingle = R"(// Jingle Bells (Multi-Page Festive Grand-Staff Piano Arrangement with Lyrics)
title: Jingle Bells
subtitle: Festive Piano Arrangement
composer: James Lord Pierpont (1857)
tempo: 140
time: 4/4
key: G
clef: treble
instrument: piano

staff: Right Hand (clef: treble, instrument: piano)
// Intro
| \mf B5/4! B5/4! B5/2 | B5/4! B5/4! B5/2 | B5/4 D6/4 G5/4. A5/8 | [G5 B5]/2 r/2 ||
// Verse
| \mf D4/4 "Dash-" B4/4 "ing" A4/4 "through" G4/4 "the" | D4/2. "snow," D4/8 "in" D4/8 "a" | D4/4 "one-" B4/4 "horse" A4/4 "o-" G4/4 "pen" | E4/2. "sleigh," r/4 |
| E4/4 "O'er" C5/4 "the" B4/4 "fields" A4/4 "we" | F#4/2. "go," r/4 | D5/4 "laugh-" D5/4 "ing" C5/4 "all" A4/4 "the" | B4/2. "way!" r/4 |
| D4/4 "Bells" B4/4 "on" A4/4 "bob-" G4/4 "tail" | D4/2. "ring," r/4 | D4/4 "mak-" B4/4 "ing" A4/4 "spir-" G4/4 "its" | E4/2. "bright;" E4/4 "What" |
| E4/4 "fun" C5/4 "it" B4/4 "is" A4/4 "to" | D5/4 "ride" D5/4 "and" D5/4 "sing" D5/4 "a" | E5/4 "sleigh-" D5/4 "ing" C5/4 "song" A4/4 "to-" | G4/2 "night!" D5/2^ "Oh!" ||
// Chorus
| \f [G4 B4]/4! "Jin-" [G4 B4]/4! "gle" [G4 B4]/2 "bells," | [G4 B4]/4! "jin-" [G4 B4]/4! "gle" [G4 B4]/2 "bells," | [G4 B4]/4 "jin-" [B4 D5]/4 "gle" G4/4. "all" A4/8 "the" | [G4 B4]/1 "way!" |
| [G4 C5]/4 "Oh" [G4 C5]/4 "what" [G4 C5]/4. "fun" [G4 C5]/8 "it" | [G4 C5]/4 "is" [G4 B4]/4 "to" [G4 B4]/4 "ride" B4/8 "in" B4/8 "a" | [G4 B4]/4 "one-" [G4 A4]/4 "horse" [G4 A4]/4 "o-" [G4 B4]/4 "pen" | [F#4 A4]/2 "sleigh!" [F#4 A4 D5]/2^ "Hey!" |
| \ff [G4 B4]/4! "Jin-" [G4 B4]/4! "gle" [G4 B4]/2 "bells," | [G4 B4]/4! "jin-" [G4 B4]/4! "gle" [G4 B4]/2 "bells," | [G4 B4]/4 "jin-" [B4 D5]/4 "gle" G4/4. "all" A4/8 "the" | [G4 B4]/1 "way!" |
| [G4 C5]/4 "Oh" [G4 C5]/4 "what" [G4 C5]/4. "fun" [G4 C5]/8 "it" | [G4 C5]/4 "is" [G4 B4]/4 "to" [G4 B4]/4 "ride" B4/8 "in" B4/8 "a" | [A4 D5]/4 "one-" [A4 D5]/4 "horse" [A4 C5]/4 "o-" [F#4 A4]/4 "pen" | [D4 G4 B4]/2. "sleigh!" r/4 ||
// Festive Coda
| \f [B4 D5 G5]/4! [B4 D5 G5]/4! [B4 D5 G5]/2 | [A4 C5 F#5]/4! [A4 C5 F#5]/4! [A4 C5 F#5]/2 | (G5/8 A5/8 B5/8 C6/8) D6/4 [D5 F#5 A5]/4 | \ff [G4 B4 D5 G5]/1@^ |]

staff: Left Hand (clef: bass, instrument: piano)
// Intro
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [A2 C3 F#3]/4 | G2/4 [B2 D3 G3]/4 G2/2 ||
// Verse
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | C2/4 [G2 C3 E3]/4 G2/4 [G2 C3 E3]/4 |
| A2/4 [C3 E3 A3]/4 E2/4 [C3 E3 A3]/4 | D2/4 [A2 C3 F#3]/4 A2/4 [A2 C3 F#3]/4 | D2/4 [A2 C3 F#3]/4 A2/4 [A2 C3 F#3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 |
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | C2/4 [G2 C3 E3]/4 G2/4 [G2 C3 E3]/4 |
| A2/4 [C3 E3 A3]/4 E2/4 [C3 E3 A3]/4 | D2/4 [A2 D3 F#3]/4 A2/4 [A2 C3 F#3]/4 | D2/4 [A2 C3 F#3]/4 A2/4 [A2 C3 F#3]/4 | G2/4 [B2 D3 G3]/4 D2/2 ||
// Chorus
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 |
| C2/4 [G2 C3 E3]/4 G2/4 [G2 C3 E3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | A2/4 [C#3 E3 A3]/4 E2/4 [C#3 E3 A3]/4 | D2/4 [A2 D3 F#3]/4 D2/4 [A2 C3 F#3]/4 |
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 |
| C2/4 [G2 C3 E3]/4 G2/4 [G2 C3 E3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | D2/4 [A2 C3 F#3]/4 D2/4 [A2 C3 F#3]/4 | G2/4 [B2 D3 G3]/4 G2/2 ||
// Festive Coda
| G2/4 [B2 D3 G3]/4 D2/4 [B2 D3 G3]/4 | D2/4 [A2 C3 F#3]/4 A2/4 [A2 C3 F#3]/4 | G2/4 [B2 D3 G3]/4 D2/4 [A2 C3 F#3]/4 | [G2 B2 D3 G3]/1@^ |]
)";
    return parse_takt(kJingle).score;
}

} // namespace takt
