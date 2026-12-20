// Rewrites .takt source text after a visual edit without losing what the author wrote.
//
// The parser stores in every Measure the source line its content starts on. To describe the
// edited Score we walk the old text line by line and keep everything that is not music as it
// was: comments, blank lines, unchanged header lines and unchanged `staff:` lines stay verbatim.
// Each music line is re-emitted with the measures (from the edited Score) that lived on it, so
// the author's grouping of measures into lines survives as well. Measures inserted by the
// editor (source_line == -1) join the line of the measure before them.
//
// The result is checked by parsing it back. If it does not describe exactly the edited Score
// (some exotic construct the walk does not model), we fall back to a fresh serialization and
// still keep every comment, collected at the top of the file.

#include "takt_format.hpp"
#include "takt_source_parts.hpp"
#include "text_util.hpp"

#include <algorithm>
#include <sstream>

namespace takt
{
namespace
{

using detail::trim;

std::vector<std::string> split_lines(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

// Position of a `//` comment that is not inside a lyric string, or npos.
size_t find_line_comment(const std::string& line)
{
    for (size_t i = 0; i + 1 < line.size(); ++i)
    {
        if (line[i] == '"')
        {
            i += detail::scan_quoted_string(line, i).length - 1;
        }
        else if (line[i] == '/' && line[i + 1] == '/')
        {
            return i;
        }
    }
    return std::string::npos;
}

bool header_field_changed(const std::string& key, const Score& a, const Score& b)
{
    if (key == "title")
    {
        return a.title != b.title;
    }
    if (key == "subtitle")
    {
        return a.subtitle != b.subtitle;
    }
    if (key == "composer")
    {
        return a.composer != b.composer;
    }
    if (key == "tempo")
    {
        return a.tempo_bpm != b.tempo_bpm;
    }
    if (key == "time")
    {
        return a.time_sig.to_string() != b.time_sig.to_string();
    }
    if (key == "key")
    {
        return a.key_sig.to_string() != b.key_sig.to_string();
    }
    if (key == "clef")
    {
        return a.default_clef != b.default_clef;
    }
    if (key == "instrument")
    {
        return a.default_instrument != b.default_instrument;
    }
    return false;
}

bool staff_attrs_equal(const Staff& a, const Staff& b)
{
    return a.name == b.name && a.clef == b.clef && a.instrument == b.instrument;
}

bool describes(const std::string& text, const Score& score)
{
    const ParseResult parsed = parse_takt(text);
    return parsed.ok && serialize_takt(parsed.score) == serialize_takt(score);
}

// Fresh serialization that still carries every comment of the old text.
std::string fallback_with_comments(const std::string& old_text, const Score& score)
{
    std::string comments;
    for (const auto& line : split_lines(old_text))
    {
        const size_t pos = find_line_comment(line);
        if (pos != std::string::npos)
        {
            comments += trim(line.substr(pos)) + "\n";
        }
    }
    return comments + (comments.empty() ? "" : "\n") + format_serialized(score);
}

class SourceUpdater
{
  public:
    SourceUpdater(const std::vector<std::string>& lines, const Score& old_score, const Score& score)
        : lines_(lines), old_score_(old_score), score_(score), next_measure_(score.staves.size(), 0)
    {
    }

    std::string run()
    {
        for (size_t i = 0; i < lines_.size(); ++i)
        {
            process_line(static_cast<int>(i) + 1, lines_[i]);
        }
        leave_global_section();
        flush_staff(cur_staff_);
        // Staves the old text never declared (e.g. a staff added in the Inspector).
        for (size_t si = static_cast<size_t>(std::max(0, cur_staff_ + 1)); si < score_.staves.size(); ++si)
        {
            out_.emplace_back();
            out_.push_back(detail::staff_declaration(score_, si));
            flush_staff(static_cast<int>(si));
        }

        std::string text;
        for (const auto& line : out_)
        {
            text += line;
            text += '\n';
        }
        return text;
    }

  private:
    void process_line(int line_no, const std::string& raw)
    {
        const std::string text = trim(raw);
        std::string key;
        std::string value;
        if (text.empty() || text.rfind("//", 0) == 0)
        {
            out_.push_back(text);
            return;
        }
        if (detail::split_header_line(text, key, value))
        {
            if (key == "staff")
            {
                process_staff_line(text);
            }
            else
            {
                process_header_line(text, key);
            }
            return;
        }
        process_music_line(line_no, text);
    }

    void process_header_line(const std::string& text, const std::string& key)
    {
        if (in_global_)
        {
            if (!header_field_changed(key, old_score_, score_))
            {
                out_.push_back(text);
            }
            else if (const std::string* value = new_header_value(key))
            {
                out_.push_back(detail::header_line(key, *value) + trailing_comment(text));
            }
            // else: the field went back to its default (e.g. subtitle cleared) and the line goes.
            handled_headers_.push_back(key);
            global_insert_pos_ = out_.size();
            return;
        }
        // Inside a staff section the `staff:` line carries clef and instrument, so those
        // per-staff lines would only repeat (or contradict) it. Anything else stays.
        if (key != "clef" && key != "instrument")
        {
            out_.push_back(text);
        }
    }

    void process_staff_line(const std::string& text)
    {
        leave_global_section();
        flush_staff(cur_staff_);
        ++cur_staff_;
        const size_t si = static_cast<size_t>(cur_staff_);
        if (si >= score_.staves.size())
        {
            return; // staff removed in the editor: drop its declaration (its music goes too)
        }
        const bool unchanged =
            si < old_score_.staves.size() && staff_attrs_equal(old_score_.staves[si], score_.staves[si]);
        out_.push_back(unchanged ? text : (detail::staff_declaration(score_, si) + trailing_comment(text)));
    }

    void process_music_line(int line_no, const std::string& text)
    {
        leave_global_section();
        if (cur_staff_ < 0)
        {
            // Music without a `staff:` line belongs to the first staff.
            cur_staff_ = 0;
            if (!score_.staves.empty() && detail::staff_needs_declaration(score_, 0))
            {
                out_.push_back(detail::staff_declaration(score_, 0));
            }
        }
        const size_t comment_pos = find_line_comment(text);
        const std::string comment = (comment_pos == std::string::npos) ? "" : trim(text.substr(comment_pos));

        std::string music;
        if (static_cast<size_t>(cur_staff_) < score_.staves.size())
        {
            const auto& measures = score_.staves[static_cast<size_t>(cur_staff_)].measures;
            size_t& next = next_measure_[static_cast<size_t>(cur_staff_)];
            // Last measure that lives on this line, then any editor-inserted measures after it.
            size_t last = next;
            bool found = false;
            for (size_t mi = next; mi < measures.size(); ++mi)
            {
                if (measures[mi].source_line == line_no)
                {
                    last = mi;
                    found = true;
                }
            }
            if (found)
            {
                while (last + 1 < measures.size() && measures[last + 1].source_line < 0)
                {
                    ++last;
                }
                for (size_t mi = next; mi <= last; ++mi)
                {
                    music += (mi == next ? "" : " ") +
                             detail::measure_text(score_, static_cast<size_t>(cur_staff_), mi, mi == next);
                }
                next = last + 1;
            }
        }
        if (!music.empty() || !comment.empty())
        {
            out_.push_back(music + (music.empty() || comment.empty() ? "" : "  ") + comment);
        }
    }

    // Emits the measures of staff `si` that no source line claimed (e.g. appended at the end).
    void flush_staff(int si)
    {
        if (si < 0 || static_cast<size_t>(si) >= score_.staves.size())
        {
            return;
        }
        constexpr size_t kMeasuresPerLine = 4;
        const auto& measures = score_.staves[static_cast<size_t>(si)].measures;
        size_t& next = next_measure_[static_cast<size_t>(si)];
        while (next < measures.size())
        {
            std::string music;
            for (size_t count = 0; count < kMeasuresPerLine && next < measures.size(); ++count, ++next)
            {
                music +=
                    (count == 0 ? "" : " ") + detail::measure_text(score_, static_cast<size_t>(si), next, count == 0);
            }
            insert_before_trailing_blanks(music);
        }
    }

    // Adds header lines whose values changed but had no line in the old text.
    void leave_global_section()
    {
        if (!in_global_)
        {
            return;
        }
        in_global_ = false;
        size_t insert_at = handled_headers_.empty() ? out_.size() : global_insert_pos_;
        if (handled_headers_.empty())
        {
            while (insert_at > 0 && out_[insert_at - 1].empty())
            {
                --insert_at; // keep the blank line between header and music after the new lines
            }
        }
        for (const auto& [key, value] : detail::header_entries(score_))
        {
            const bool handled =
                std::find(handled_headers_.begin(), handled_headers_.end(), key) != handled_headers_.end();
            if (!handled && header_field_changed(key, old_score_, score_))
            {
                out_.insert(out_.begin() + static_cast<std::ptrdiff_t>(insert_at++), detail::header_line(key, value));
            }
        }
    }

    const std::string* new_header_value(const std::string& key) const
    {
        for (const auto& entry : new_headers_)
        {
            if (entry.first == key)
            {
                return &entry.second;
            }
        }
        return nullptr;
    }

    static std::string trailing_comment(const std::string& text)
    {
        const size_t pos = find_line_comment(text);
        return (pos == std::string::npos) ? "" : ("  " + trim(text.substr(pos)));
    }

    void insert_before_trailing_blanks(const std::string& line)
    {
        size_t pos = out_.size();
        while (pos > 0 && out_[pos - 1].empty())
        {
            --pos;
        }
        out_.insert(out_.begin() + static_cast<std::ptrdiff_t>(pos), line);
    }

    const std::vector<std::string>& lines_;
    const Score& old_score_;
    const Score& score_;
    const std::vector<std::pair<std::string, std::string>> new_headers_ = detail::header_entries(score_);
    std::vector<std::string> out_;
    std::vector<size_t> next_measure_;
    std::vector<std::string> handled_headers_;
    size_t global_insert_pos_ = 0;
    bool in_global_ = true;
    int cur_staff_ = -1;
};

// update_takt_source() with '\n' line endings.
std::string update_source_lf(const std::string& old_text, const Score& score)
{
    const ParseResult old_parse = parse_takt(old_text);
    if (!old_parse.ok)
    {
        return fallback_with_comments(old_text, score);
    }
    std::string updated = SourceUpdater(split_lines(old_text), old_parse.score, score).run();
    if (!describes(updated, score))
    {
        return fallback_with_comments(old_text, score);
    }
    FormatResult formatted = format_takt_source(updated);
    return formatted.ok ? std::move(formatted.text) : updated;
}

} // namespace

std::string update_takt_source(const std::string& old_text, const Score& score)
{
    return detail::match_line_endings(update_source_lf(old_text, score), old_text);
}

} // namespace takt
