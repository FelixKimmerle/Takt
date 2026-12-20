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

void publish_diagnostics(const std::string& uri, const takt::AnalysisResult& analysis)
{
    JsonArray diags;
    for (const auto& d : analysis.diagnostics)
    {
        JsonObject start{{"line", d.line}, {"character", d.col}};
        JsonObject end{{"line", d.end_line}, {"character", std::max(d.end_col, d.col + 1)}};
        JsonObject range{{"start", std::move(start)}, {"end", std::move(end)}};
        JsonObject item{
            {"range", std::move(range)},
            {"severity", static_cast<int>(d.severity)},
            {"source", "takt"},
            {"message", d.message},
        };
        diags.push_back(JsonValue(std::move(item)));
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

    std::map<std::string, DocumentState> docs;
    bool shutdown_requested = false;

    std::string body;
    while (read_message(body))
    {
        JsonValue msg;
        JsonParser parser(body);
        if (!parser.parse(msg) || !msg.is_object())
        {
            continue;
        }

        const std::string method = msg.get("method").as_string();
        const JsonValue id = msg.get("id");
        const JsonValue params = msg.get("params");

        if (method == "initialize")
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
            JsonObject result{{"capabilities", std::move(caps)}, {"serverInfo", std::move(server_info)}};
            send_response(id, JsonValue(std::move(result)));
        }
        else if (method == "initialized")
        {
            // Ready
        }
        else if (method == "shutdown")
        {
            shutdown_requested = true;
            send_response(id, JsonValue(nullptr));
        }
        else if (method == "exit")
        {
            return shutdown_requested ? 0 : 1;
        }
        else if (method == "textDocument/didOpen")
        {
            const auto& td = params.get("textDocument");
            const std::string uri = td.get("uri").as_string();
            const std::string text = td.get("text").as_string();
            auto& doc = docs[uri];
            doc.text = text;
            doc.analysis = takt::analyze_takt(doc.text);
            publish_diagnostics(uri, doc.analysis);
        }
        else if (method == "textDocument/didChange")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            const auto& changes = params.get("contentChanges").as_array();
            if (!changes.empty())
            {
                auto& doc = docs[uri];
                doc.text = changes.back().get("text").as_string();
                doc.analysis = takt::analyze_takt(doc.text);
                publish_diagnostics(uri, doc.analysis);
            }
        }
        else if (method == "textDocument/didSave")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            if (auto it = docs.find(uri); it != docs.end())
            {
                publish_diagnostics(uri, it->second.analysis);
            }
        }
        else if (method == "textDocument/didClose")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            docs.erase(uri);
            publish_diagnostics(uri, takt::AnalysisResult{});
        }
        else if (method == "textDocument/hover")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            const int line = params.get("position").get("line").as_int();
            const int ch = params.get("position").get("character").as_int();
            auto it = docs.find(uri);
            if (it == docs.end())
            {
                send_response(id, JsonValue(nullptr));
                continue;
            }
            const takt::Token* tok = it->second.analysis.token_at(line, ch);
            if (!tok || tok->hover_md.empty())
            {
                send_response(id, JsonValue(nullptr));
                continue;
            }
            JsonObject contents{{"kind", "markdown"}, {"value", tok->hover_md}};
            JsonObject range{
                {"start", JsonObject{{"line", tok->line}, {"character", tok->col}}},
                {"end", JsonObject{{"line", tok->line}, {"character", tok->col + static_cast<int>(tok->length)}}},
            };
            send_response(id, JsonValue(JsonObject{{"contents", std::move(contents)}, {"range", std::move(range)}}));
        }
        else if (method == "textDocument/completion")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            const int line = params.get("position").get("line").as_int();
            const int ch = params.get("position").get("character").as_int();
            std::string text;
            if (auto it = docs.find(uri); it != docs.end())
            {
                text = it->second.text;
            }
            const auto items = takt::complete_takt(text, line, ch);
            JsonArray arr;
            for (const auto& item : items)
            {
                arr.push_back(JsonValue(JsonObject{
                    {"label", item.label},
                    {"insertText", item.insert_text},
                    {"detail", item.detail},
                    {"kind", item.lsp_kind},
                }));
            }
            send_response(id, JsonValue(std::move(arr)));
        }
        else if (method == "textDocument/formatting")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            auto it = docs.find(uri);
            if (it == docs.end())
            {
                send_response(id, JsonValue(JsonArray{}));
                continue;
            }
            // Same formatter as `takt_cli --format`: keeps comments and the author's line breaks.
            const takt::FormatResult result = takt::format_takt_source(it->second.text);
            if (!result.ok || !result.changed)
            {
                send_response(id, JsonValue(JsonArray{}));
                continue;
            }
            const std::string& formatted = result.text;
            const auto [end_l, end_c] = end_position_of_text(it->second.text);
            JsonObject edit{
                {"range", JsonObject{{"start", JsonObject{{"line", 0}, {"character", 0}}},
                                     {"end", JsonObject{{"line", end_l}, {"character", end_c}}}}},
                {"newText", formatted},
            };
            send_response(id, JsonValue(JsonArray{JsonValue(std::move(edit))}));
        }
        else if (method == "textDocument/documentSymbol")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            JsonArray syms;
            if (auto it = docs.find(uri); it != docs.end())
            {
                for (const auto& s : it->second.analysis.symbols)
                {
                    JsonObject r{
                        {"start", JsonObject{{"line", s.line}, {"character", s.col}}},
                        {"end", JsonObject{{"line", s.end_line}, {"character", s.end_col}}},
                    };
                    syms.push_back(JsonValue(JsonObject{
                        {"name", s.name},
                        {"detail", s.detail},
                        {"kind", s.lsp_kind},
                        {"range", r},
                        {"selectionRange", r},
                    }));
                }
            }
            send_response(id, JsonValue(std::move(syms)));
        }
        else if (method == "textDocument/semanticTokens/full")
        {
            const std::string uri = params.get("textDocument").get("uri").as_string();
            JsonArray data;
            if (auto it = docs.find(uri); it != docs.end())
            {
                int prev_line = 0;
                int prev_col = 0;
                for (const auto& tok : it->second.analysis.tokens)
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
            send_response(id, JsonValue(JsonObject{{"data", std::move(data)}}));
        }
        else if (!id.is_null())
        {
            send_response(id, JsonValue(nullptr));
        }
    }

    return 0;
}
