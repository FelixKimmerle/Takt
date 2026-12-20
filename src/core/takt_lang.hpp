#pragma once

#include "score.hpp"
#include "takt_format.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace takt
{

enum class TokenKind : uint8_t
{
    Comment = 0,
    HeaderKey,
    HeaderValue,
    StaffAttr,
    NotePitch,
    Accidental,
    Duration,
    Rest,
    ChordBracket,
    Tuplet,
    Barline,
    Directive,
    Dynamic,
    TieSlur,
    Articulation,
    Lyric,
    Error
};

struct Token
{
    TokenKind kind = TokenKind::Comment;
    uint32_t offset = 0;
    uint32_t length = 0;
    int line = 0; // 0-based
    int col = 0;  // 0-based
    std::string hover_md;
};

enum class DiagnosticSeverity : uint8_t
{
    Error = 1,
    Warning = 2,
    Info = 3
};

struct Diagnostic
{
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    int line = 0; // 0-based
    int col = 0;  // 0-based
    int end_line = 0;
    int end_col = 0;
    std::string message;
};

struct DocumentSymbol
{
    std::string name;
    std::string detail;
    int lsp_kind = 2; // 2=Module/Staff, 7=Property, 12=Function/Measure
    int line = 0;
    int col = 0;
    int end_line = 0;
    int end_col = 0;
};

struct CompletionItem
{
    std::string label;
    std::string insert_text;
    std::string detail;
    int lsp_kind = 14; // 14=Keyword, 12=Value, 15=Snippet, 10=Property
};

struct AnalysisResult
{
    std::vector<Token> tokens;
    std::vector<Diagnostic> diagnostics;
    std::vector<DocumentSymbol> symbols;
    Score score;
    bool parse_ok = false;

    const Token* token_at(int line, int col) const;
};

// Fast lexical tokenization (for GUI syntax highlighting, semantic tokens, and LSP)
std::vector<Token> tokenize_takt(const std::string& text);

// Full semantic analysis: tokens with rich hover info + parse/measure diagnostics + symbols
AnalysisResult analyze_takt(const std::string& text);

// Context-aware completions at 0-based (line, col)
std::vector<CompletionItem> complete_takt(const std::string& text, int line, int col);

} // namespace takt
