#pragma once

#include "score.hpp"

#include <string>
#include <vector>

namespace takt
{

struct ParseError
{
    int line = 1;     // 1-based start line
    int col = 1;      // 1-based start column
    int end_line = 1; // 1-based end line
    int end_col = 2;  // 1-based exclusive end column
    std::string message;
};

struct ParseResult
{
    bool ok = false;
    Score score;
    std::vector<ParseError> errors;
};

ParseResult parse_takt(const std::string& text);
std::string serialize_takt(const Score& score);

bool load_takt_file(const std::string& path, ParseResult& out, std::string* io_err = nullptr);
bool save_takt_file(const std::string& path, const Score& score, std::string* io_err = nullptr);

} // namespace takt
