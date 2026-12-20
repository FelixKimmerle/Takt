// Canonical source formatter for .takt files.
//
// Works on the source text (not on the parsed Score) so comments, the author's line breaks and
// lyric escapes survive. The rules, in order of application:
//   * header lines become `key: value`, keys lower-cased, values of one header block aligned
//   * `staff:` attribute lists become `(clef: bass, instrument: piano)`
//   * music tokens are separated by exactly one space (`C4/4"Al-"` -> `C4/4 "Al-"`), with no
//     padding inside chords, tuplets and slurs (`[C4 E4]`, `3{C4/8 D4/8 E4/8}`, `(C4 D4)`)
//   * music lines longer than `max_width` are wrapped after a barline; the continuation line
//     starts with `| ` so it still reads like a row of measures
//   * runs of blank lines collapse to one; a blank line separates the header from the music and
//     precedes every `staff:` block (together with the comments directly above it)
// The result is verified by parsing both texts: if the music would change, the input is returned.

#include "takt_format.hpp"
#include "takt_source_parts.hpp"
#include "text_util.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace takt
{
namespace detail
{

static bool is_known_header_key(const std::string& key)
{
    return key == "title" || key == "subtitle" || key == "composer" || key == "tempo" || key == "time" ||
           key == "key" || key == "clef" || key == "instrument" || key == "staff";
}

// Mirrors Parser::line_looks_like_header(): letters/underscores immediately followed by ':'.
bool split_header_line(const std::string& line, std::string& key, std::string& value)
{
    size_t i = 0;
    while (i < line.size() && (std::isalpha(static_cast<unsigned char>(line[i])) || line[i] == '_'))
    {
        ++i;
    }
    if (i == 0 || i >= line.size() || line[i] != ':')
    {
        return false;
    }
    key = to_lower(line.substr(0, i));
    if (!is_known_header_key(key))
    {
        return false;
    }
    value = trim(line.substr(i + 1));
    return true;
}

} // namespace detail

namespace
{

using detail::split_header_line;

using detail::to_lower;
using detail::trim;

enum class LineKind
{
    Blank,
    Comment,
    Header,
    Staff,
    Music,
};

struct SourceLine
{
    LineKind kind = LineKind::Blank;
    std::string text; // trimmed original text
};

// Splits a header value into the value proper and a trailing `// comment` (empty if none).
void split_trailing_comment(const std::string& value, std::string& body, std::string& comment)
{
    const size_t pos = value.find("//");
    if (pos == std::string::npos)
    {
        body = value;
        comment.clear();
        return;
    }
    body = trim(value.substr(0, pos));
    comment = trim(value.substr(pos));
}

// `Right Hand (clef:bass ,instrument:  piano)` -> `Right Hand (clef: bass, instrument: piano)`
std::string format_staff_value(const std::string& value)
{
    const size_t lp = value.find('(');
    const size_t rp = value.rfind(')');
    if (lp == std::string::npos || rp == std::string::npos || rp < lp)
    {
        return value;
    }
    std::string out = trim(value.substr(0, lp));
    out += out.empty() ? "(" : " (";
    const std::string attrs = value.substr(lp + 1, rp - lp - 1);
    size_t start = 0;
    bool first = true;
    while (start <= attrs.size())
    {
        size_t comma = attrs.find(',', start);
        if (comma == std::string::npos)
        {
            comma = attrs.size();
        }
        const std::string part = trim(attrs.substr(start, comma - start));
        if (!part.empty())
        {
            const size_t colon = part.find(':');
            out += first ? "" : ", ";
            out += (colon == std::string::npos)
                       ? part
                       : (to_lower(trim(part.substr(0, colon))) + ": " + trim(part.substr(colon + 1)));
            first = false;
        }
        start = comma + 1;
    }
    out += ")";
    const std::string tail = trim(value.substr(rp + 1));
    return tail.empty() ? out : (out + " " + tail);
}

SourceLine classify(const std::string& raw)
{
    SourceLine line;
    line.text = trim(raw);
    std::string key;
    std::string value;
    if (line.text.empty())
    {
        line.kind = LineKind::Blank;
    }
    else if (line.text.rfind("//", 0) == 0)
    {
        line.kind = LineKind::Comment;
    }
    else if (split_header_line(line.text, key, value))
    {
        line.kind = (key == "staff") ? LineKind::Staff : LineKind::Header;
    }
    else
    {
        line.kind = LineKind::Music;
    }
    return line;
}

// ---- Music line tokenization ----

enum class WordKind
{
    Plain,
    Barline,
    Comment,
};

struct Word
{
    WordKind kind = WordKind::Plain;
    std::string text;
};

bool is_barline_start(const std::string& s, size_t i)
{
    return s[i] == '|' || (s[i] == ':' && i + 1 < s.size() && s[i + 1] == '|');
}

std::string scan_barline(const std::string& s, size_t& i)
{
    static const char* const kBarlines[] = {":|:", "||", "|]", "|:", ":|", "|"};
    for (const char* bl : kBarlines)
    {
        const std::string_view sv(bl);
        if (s.compare(i, sv.size(), sv) == 0)
        {
            i += sv.size();
            return std::string(sv);
        }
    }
    return std::string(1, s[i++]);
}

// Collapses inner whitespace of a chord: `[ C4   E4 G4 ]/2` -> `[C4 E4 G4]/2`.
std::string normalize_chord(const std::string& chord)
{
    std::string out;
    bool pending_space = false;
    for (char c : chord)
    {
        if (std::isspace(static_cast<unsigned char>(c)))
        {
            pending_space = true;
            continue;
        }
        if (pending_space && !out.empty() && out.back() != '[' && c != ']')
        {
            out.push_back(' ');
        }
        pending_space = false;
        out.push_back(c);
    }
    return out;
}

std::vector<Word> tokenize_music_line(const std::string& s)
{
    std::vector<Word> words;
    size_t i = 0;
    while (i < s.size())
    {
        const char c = s[i];
        if (std::isspace(static_cast<unsigned char>(c)))
        {
            ++i;
        }
        else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/')
        {
            words.push_back(Word{WordKind::Comment, trim(s.substr(i))});
            break;
        }
        else if (c == '"')
        {
            const detail::QuotedString quoted = detail::scan_quoted_string(s, i);
            words.push_back(Word{WordKind::Plain, s.substr(i, quoted.length)}); // keep escapes as written
            i += quoted.length;
        }
        else if (is_barline_start(s, i))
        {
            words.push_back(Word{WordKind::Barline, scan_barline(s, i)});
        }
        else
        {
            // A plain word runs until whitespace, a lyric, a comment or a barline. Chords are
            // scanned to their closing bracket so `[C4 E4]` stays one word.
            std::string word;
            while (i < s.size())
            {
                const char ch = s[i];
                if (ch == '[')
                {
                    const size_t close = s.find(']', i);
                    const size_t end = (close == std::string::npos) ? s.size() : close + 1;
                    word += normalize_chord(s.substr(i, end - i));
                    i = end;
                    continue;
                }
                if (std::isspace(static_cast<unsigned char>(ch)) || ch == '"' || is_barline_start(s, i) ||
                    (ch == '/' && i + 1 < s.size() && s[i + 1] == '/'))
                {
                    break;
                }
                word.push_back(ch);
                ++i;
            }
            words.push_back(Word{WordKind::Plain, word});
        }
    }
    return words;
}

// True when `next` should be glued to `prev` without a space (inside tuplet braces and slurs).
bool glue(const std::string& prev, const std::string& next)
{
    if (!prev.empty() && (prev.back() == '{' || prev.back() == '('))
    {
        return true;
    }
    return !next.empty() && (next.front() == '}' || next.front() == ')');
}

// Lays out one music line, wrapping after barlines when the line would exceed max_width.
void emit_music_line(const std::string& text, int max_width, std::vector<std::string>& out)
{
    const std::vector<Word> words = tokenize_music_line(text);
    const size_t width = static_cast<size_t>(std::max(20, max_width));

    // Group words into chunks that end with a barline (the last chunk may not).
    std::vector<std::vector<const Word*>> chunks(1);
    std::string comment;
    for (const Word& w : words)
    {
        if (w.kind == WordKind::Comment)
        {
            comment = w.text;
            continue;
        }
        chunks.back().push_back(&w);
        if (w.kind == WordKind::Barline)
        {
            chunks.emplace_back();
        }
    }
    if (chunks.back().empty())
    {
        chunks.pop_back();
    }

    auto join = [](std::string& line, const std::string& word)
    {
        if (!line.empty() && !glue(line, word))
        {
            line.push_back(' ');
        }
        line += word;
    };
    auto chunk_text = [&](const std::vector<const Word*>& chunk)
    {
        std::string s;
        for (const Word* w : chunk)
        {
            join(s, w->text);
        }
        return s;
    };

    std::string line;
    std::string prev_barline;
    bool line_has_music = false; // more than a lone leading barline
    for (const auto& chunk : chunks)
    {
        const std::string piece = chunk_text(chunk);
        const bool chunk_is_lone_barline = chunk.size() == 1 && chunk.front()->kind == WordKind::Barline;
        if (line_has_music && line.size() + 1 + piece.size() > width)
        {
            out.push_back(line);
            line.clear();
            line_has_music = false;
            // Re-open the row with a plain barline: after a closed measure `|` opens a new one
            // with a normal start barline, exactly like the implicit opening it replaces.
            // `:|:` already opened the next measure, and a chunk starting with its own barline
            // needs no prefix.
            if (prev_barline != ":|:" && chunk.front()->kind != WordKind::Barline)
            {
                line = "|";
            }
        }
        join(line, piece);
        line_has_music = line_has_music || !chunk_is_lone_barline;
        if (chunk.back()->kind == WordKind::Barline)
        {
            prev_barline = chunk.back()->text;
        }
    }
    if (!comment.empty())
    {
        line += line.empty() ? comment : ("  " + comment);
    }
    out.push_back(line);
}

std::string format_unchecked(const std::string& src, const FormatOptions& options)
{
    std::vector<SourceLine> lines;
    {
        std::istringstream in(src);
        std::string raw;
        while (std::getline(in, raw))
        {
            if (!raw.empty() && raw.back() == '\r')
            {
                raw.pop_back();
            }
            lines.push_back(classify(raw));
        }
    }

    std::vector<std::string> out;
    bool pending_blank = false;
    LineKind prev_kind = LineKind::Blank; // kind of the last emitted non-blank line
    auto start_block = [&]()
    {
        if (!out.empty())
        {
            pending_blank = true;
        }
    };

    for (size_t i = 0; i < lines.size(); ++i)
    {
        const SourceLine& line = lines[i];
        if (line.kind == LineKind::Blank)
        {
            pending_blank = !out.empty();
            continue;
        }

        // A comment block belongs to the line that follows it, so it moves with that line's
        // separating blank line (e.g. a `// Left hand` comment above `staff:`).
        LineKind owner = line.kind;
        if (line.kind == LineKind::Comment)
        {
            size_t j = i;
            while (j < lines.size() && lines[j].kind == LineKind::Comment)
            {
                ++j;
            }
            owner = (j < lines.size()) ? lines[j].kind : LineKind::Comment;
        }
        const bool starts_staff = owner == LineKind::Staff && prev_kind != LineKind::Comment;
        const bool header_to_music =
            owner == LineKind::Music && prev_kind == LineKind::Header && line.kind != LineKind::Comment;
        const bool header_to_music_via_comment =
            line.kind == LineKind::Comment && owner == LineKind::Music && prev_kind == LineKind::Header;
        if (starts_staff || header_to_music || header_to_music_via_comment)
        {
            start_block();
        }
        if (pending_blank)
        {
            out.emplace_back();
            pending_blank = false;
        }

        switch (line.kind)
        {
        case LineKind::Comment:
            out.push_back(line.text);
            break;
        case LineKind::Header: {
            // Align the values of this run of header lines.
            size_t j = i;
            size_t key_w = 0;
            while (j < lines.size() && lines[j].kind == LineKind::Header)
            {
                std::string key;
                std::string value;
                split_header_line(lines[j].text, key, value);
                key_w = std::max(key_w, key.size());
                ++j;
            }
            for (; i < j; ++i)
            {
                std::string key;
                std::string value;
                std::string body;
                std::string comment;
                split_header_line(lines[i].text, key, value);
                split_trailing_comment(value, body, comment);
                std::string text = key + ":" + std::string(key_w - key.size() + 1, ' ') + body;
                if (!comment.empty())
                {
                    text += "  " + comment;
                }
                out.push_back(trim(text));
            }
            --i;
            break;
        }
        case LineKind::Staff: {
            std::string key;
            std::string value;
            std::string body;
            std::string comment;
            split_header_line(line.text, key, value);
            split_trailing_comment(value, body, comment);
            std::string text = "staff: " + format_staff_value(body);
            if (!comment.empty())
            {
                text += "  " + comment;
            }
            out.push_back(text);
            break;
        }
        case LineKind::Music:
            emit_music_line(line.text, options.max_width, out);
            break;
        case LineKind::Blank:
            break;
        }
        prev_kind = lines[i].kind;
    }

    std::string result;
    for (const auto& l : out)
    {
        result += l;
        result += '\n';
    }
    return result;
}

} // namespace

FormatResult format_takt_source(const std::string& src, const FormatOptions& options)
{
    FormatResult result;
    const ParseResult before = parse_takt(src);
    if (!before.ok)
    {
        result.text = src;
        result.error = "source has parse errors; fix them before formatting";
        return result;
    }
    std::string formatted = format_unchecked(src, options);
    const ParseResult after = parse_takt(formatted);
    if (!after.ok || serialize_takt(after.score) != serialize_takt(before.score))
    {
        // Safety net: never let formatting change the music.
        result.text = src;
        result.error = "formatter would change the music; source left unchanged (please report this)";
        return result;
    }
    // Keep the file's line-ending style (Windows checkouts use CRLF).
    if (src.find("\r\n") != std::string::npos)
    {
        std::string crlf;
        crlf.reserve(formatted.size() + formatted.size() / 16);
        for (char c : formatted)
        {
            if (c == '\n')
            {
                crlf.push_back('\r');
            }
            crlf.push_back(c);
        }
        formatted = std::move(crlf);
    }
    result.ok = true;
    result.changed = formatted != src;
    result.text = std::move(formatted);
    return result;
}

std::string format_serialized(const Score& score, const FormatOptions& options)
{
    const std::string raw = serialize_takt(score);
    const FormatResult formatted = format_takt_source(raw, options);
    return formatted.ok ? formatted.text : raw;
}

} // namespace takt
