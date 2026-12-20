#include "json_mini.hpp"
#include "takt_format.hpp"
#include "takt_lang.hpp"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <map>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace
{

using namespace takt::lsp;

struct DocumentState
{
    std::string text;
    takt::AnalysisResult analysis;
};

// LSP semantic token legend indices
int token_kind_to_lsp_type(takt::TokenKind k)
{
    switch (k)
    {
    case takt::TokenKind::Comment:
        return 0; // comment
    case takt::TokenKind::HeaderKey:
        return 1; // keyword
    case takt::TokenKind::HeaderValue:
        return 2; // string
    case takt::TokenKind::StaffAttr:
        return 3; // namespace
    case takt::TokenKind::NotePitch:
        return 4; // variable
    case takt::TokenKind::Accidental:
        return 5; // operator
    case takt::TokenKind::Duration:
        return 6; // number
    case takt::TokenKind::Rest:
        return 7; // type
    case takt::TokenKind::ChordBracket:
        return 5; // operator
    case takt::TokenKind::Tuplet:
        return 6; // number
    case takt::TokenKind::Barline:
        return 5; // operator
    case takt::TokenKind::Directive:
        return 8; // macro
    case takt::TokenKind::Dynamic:
        return 9; // decorator
    case takt::TokenKind::TieSlur:
        return 5; // operator
    case takt::TokenKind::Articulation:
        return 9; // decorator
    case takt::TokenKind::Lyric:
        return 2; // string
    case takt::TokenKind::Error:
        return 0;
    }
    return 0;
}

void send_message(const JsonValue& msg)
{
    const std::string body = json_stringify(msg);
    std::cout << "Content-Length: " << body.size() << "\r\n\r\n" << body;
    std::cout.flush();
}

void send_response(const JsonValue& id, JsonValue result)
{
    JsonObject obj;
    obj["jsonrpc"] = "2.0";
    obj["id"] = id;
    obj["result"] = std::move(result);
    send_message(JsonValue(std::move(obj)));
}

void send_notification(const std::string& method, JsonValue params)
{
    JsonObject obj;
    obj["jsonrpc"] = "2.0";
    obj["method"] = method;
    obj["params"] = std::move(params);
    send_message(JsonValue(std::move(obj)));
}

bool read_message(std::string& out_body)
{
    size_t content_len = 0;
    std::string line;
    bool got_header = false;

    while (std::getline(std::cin, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.empty())
        {
            if (got_header)
            {
                break;
            }
            continue;
        }
        constexpr const char* kPrefix = "Content-Length:";
        if (line.rfind(kPrefix, 0) == 0)
        {
            content_len = static_cast<size_t>(std::stoul(line.substr(15)));
            got_header = true;
        }
    }

    if (!got_header || content_len == 0)
    {
        return false;
    }

    out_body.resize(content_len);
    std::cin.read(out_body.data(), static_cast<std::streamsize>(content_len));
    return std::cin.gcount() == static_cast<std::streamsize>(content_len);
}

JsonObject lsp_range(int line, int col, int end_line, int end_col)
{
    return JsonObject{{"start", JsonObject{{"line", line}, {"character", col}}},
                      {"end", JsonObject{{"line", end_line}, {"character", end_col}}}};
}

void publish_diagnostics(const std::string& uri, const takt::AnalysisResult& analysis)
{
    JsonArray diags;
    for (const auto& d : analysis.diagnostics)
    {
        diags.push_back(JsonValue(JsonObject{
            {"range", lsp_range(d.line, d.col, d.end_line, std::max(d.end_col, d.col + 1))},
            {"severity", static_cast<int>(d.severity)},
            {"source", "takt"},
            {"message", d.message},
        }));
    }
    JsonObject params{{"uri", uri}, {"diagnostics", std::move(diags)}};
    send_notification("textDocument/publishDiagnostics", JsonValue(std::move(params)));
}

std::pair<int, int> end_position_of_text(const std::string& s)
{
    int line = 0;
    int col = 0;
    for (char c : s)
    {
        if (c == '\n')
        {
            ++line;
            col = 0;
        }
        else
        {
            ++col;
        }
    }
    return {line, col};
}

JsonValue initialize_result()
{
    JsonArray tok_types{"comment",  "keyword", "string", "namespace", "variable",
                        "operator", "number",  "type",   "macro",     "decorator"};
    JsonObject legend{{"tokenTypes", std::move(tok_types)}, {"tokenModifiers", JsonArray{}}};
    JsonObject sem_tokens{{"legend", std::move(legend)}, {"full", true}};
    JsonObject completion{{"triggerCharacters", JsonArray{":", "\\", "@", "("}}};
    JsonObject caps{
        {"textDocumentSync", 1}, // Full sync
        {"hoverProvider", true},
        {"completionProvider", std::move(completion)},
        {"documentFormattingProvider", true},
        {"documentSymbolProvider", true},
        {"semanticTokensProvider", std::move(sem_tokens)},
    };
    JsonObject server_info{{"name", "takt_lsp"}, {"version", "0.1.0"}};
    return JsonValue(JsonObject{{"capabilities", std::move(caps)}, {"serverInfo", std::move(server_info)}});
}

// Open documents by URI, plus the request handlers that read them.
class TaktServer
{
  public:
    // Handles one message. Returns false once the client sent "exit".
    bool handle(const std::string& method, const JsonValue& id, const JsonValue& params, int& exit_code)
    {
        if (method == "exit")
        {
            exit_code = shutdown_requested_ ? 0 : 1;
            return false;
        }
        if (method == "initialize")
        {
            send_response(id, initialize_result());
        }
        else if (method == "shutdown")
        {
            shutdown_requested_ = true;
            send_response(id, JsonValue(nullptr));
        }
        else if (method == "textDocument/didOpen")
        {
            const auto& td = params.get("textDocument");
            update_document(td.get("uri").as_string(), td.get("text").as_string());
        }
        else if (method == "textDocument/didChange")
        {
            const auto& changes = params.get("contentChanges").as_array();
            if (!changes.empty())
            {
                update_document(uri_of(params), changes.back().get("text").as_string());
            }
        }
        else if (method == "textDocument/didSave")
        {
            if (const DocumentState* doc = find(params))
            {
                publish_diagnostics(uri_of(params), doc->analysis);
            }
        }
        else if (method == "textDocument/didClose")
        {
            docs_.erase(uri_of(params));
            publish_diagnostics(uri_of(params), takt::AnalysisResult{});
        }
        else if (method == "textDocument/hover")
        {
            send_response(id, hover(params));
        }
        else if (method == "textDocument/completion")
        {
            send_response(id, completion(params));
        }
        else if (method == "textDocument/formatting")
        {
            send_response(id, formatting(params));
        }
        else if (method == "textDocument/documentSymbol")
        {
            send_response(id, document_symbols(params));
        }
        else if (method == "textDocument/semanticTokens/full")
        {
            send_response(id, semantic_tokens(params));
        }
        else if (!id.is_null())
        {
            send_response(id, JsonValue(nullptr)); // unknown request
        }
        return true;
    }

  private:
    std::map<std::string, DocumentState> docs_;
    bool shutdown_requested_ = false;

    static std::string uri_of(const JsonValue& params)
    {
        return params.get("textDocument").get("uri").as_string();
    }

    const DocumentState* find(const JsonValue& params) const
    {
        const auto it = docs_.find(uri_of(params));
        return it == docs_.end() ? nullptr : &it->second;
    }

    void update_document(const std::string& uri, std::string text)
    {
        auto& doc = docs_[uri];
        doc.text = std::move(text);
        doc.analysis = takt::analyze_takt(doc.text);
        publish_diagnostics(uri, doc.analysis);
    }

    JsonValue hover(const JsonValue& params) const
    {
        const DocumentState* doc = find(params);
        if (!doc)
        {
            return JsonValue(nullptr);
        }
        const int line = params.get("position").get("line").as_int();
        const int ch = params.get("position").get("character").as_int();
        const takt::Token* tok = doc->analysis.token_at(line, ch);
        if (!tok || tok->hover_md.empty())
        {
            return JsonValue(nullptr);
        }
        JsonObject contents{{"kind", "markdown"}, {"value", tok->hover_md}};
        return JsonValue(JsonObject{
            {"contents", std::move(contents)},
            {"range", lsp_range(tok->line, tok->col, tok->line, tok->col + static_cast<int>(tok->length))},
        });
    }

    JsonValue completion(const JsonValue& params) const
    {
        const DocumentState* doc = find(params);
        const int line = params.get("position").get("line").as_int();
        const int ch = params.get("position").get("character").as_int();
        JsonArray arr;
        for (const auto& item : takt::complete_takt(doc ? doc->text : std::string(), line, ch))
        {
            arr.push_back(JsonValue(JsonObject{
                {"label", item.label},
                {"insertText", item.insert_text},
                {"detail", item.detail},
                {"kind", item.lsp_kind},
            }));
        }
        return JsonValue(std::move(arr));
    }

    // Same formatter as `takt_cli --format`: keeps comments and the author's line breaks.
    JsonValue formatting(const JsonValue& params) const
    {
        const DocumentState* doc = find(params);
        if (!doc)
        {
            return JsonValue(JsonArray{});
        }
        const takt::FormatResult result = takt::format_takt_source(doc->text);
        if (!result.ok || !result.changed)
        {
            return JsonValue(JsonArray{});
        }
        const auto [end_l, end_c] = end_position_of_text(doc->text);
        JsonObject edit{{"range", lsp_range(0, 0, end_l, end_c)}, {"newText", result.text}};
        return JsonValue(JsonArray{JsonValue(std::move(edit))});
    }

    JsonValue document_symbols(const JsonValue& params) const
    {
        JsonArray syms;
        if (const DocumentState* doc = find(params))
        {
            for (const auto& s : doc->analysis.symbols)
            {
                const JsonObject r = lsp_range(s.line, s.col, s.end_line, s.end_col);
                syms.push_back(JsonValue(JsonObject{
                    {"name", s.name},
                    {"detail", s.detail},
                    {"kind", s.lsp_kind},
                    {"range", r},
                    {"selectionRange", r},
                }));
            }
        }
        return JsonValue(std::move(syms));
    }

    // Delta-encoded (line, col, length, type, modifiers) quintuples, as LSP requires.
    JsonValue semantic_tokens(const JsonValue& params) const
    {
        JsonArray data;
        if (const DocumentState* doc = find(params))
        {
            int prev_line = 0;
            int prev_col = 0;
            for (const auto& tok : doc->analysis.tokens)
            {
                const int dl = tok.line - prev_line;
                const int dc = (dl == 0) ? (tok.col - prev_col) : tok.col;
                data.push_back(JsonValue(dl));
                data.push_back(JsonValue(dc));
                data.push_back(JsonValue(static_cast<int>(tok.length)));
                data.push_back(JsonValue(token_kind_to_lsp_type(tok.kind)));
                data.push_back(JsonValue(0));
                prev_line = tok.line;
                prev_col = tok.col;
            }
        }
        return JsonValue(JsonObject{{"data", std::move(data)}});
    }
};

} // namespace

int main()
{
#ifdef _WIN32
    // Prevent CRLF text-mode translation from corrupting LSP Content-Length framing on Windows
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    TaktServer server;
    std::string body;
    while (read_message(body))
    {
        JsonValue msg;
        JsonParser parser(body);
        if (!parser.parse(msg) || !msg.is_object())
        {
            continue;
        }
        int exit_code = 0;
        if (!server.handle(msg.get("method").as_string(), msg.get("id"), msg.get("params"), exit_code))
        {
            return exit_code;
        }
    }
    return 0;
}
