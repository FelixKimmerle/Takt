#pragma once

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace takt::lsp
{

struct JsonValue;
using JsonObject = std::map<std::string, JsonValue>;
using JsonArray = std::vector<JsonValue>;

struct JsonValue
{
    std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject> data{nullptr};

    JsonValue() = default;
    JsonValue(std::nullptr_t) : data(nullptr)
    {
    }
    JsonValue(bool b) : data(b)
    {
    }
    JsonValue(int v) : data(static_cast<double>(v))
    {
    }
    JsonValue(size_t v) : data(static_cast<double>(v))
    {
    }
    JsonValue(double v) : data(v)
    {
    }
    JsonValue(const char* s) : data(std::string(s))
    {
    }
    JsonValue(std::string s) : data(std::move(s))
    {
    }
    JsonValue(JsonArray a) : data(std::move(a))
    {
    }
    JsonValue(JsonObject o) : data(std::move(o))
    {
    }

    bool is_null() const
    {
        return std::holds_alternative<std::nullptr_t>(data);
    }
    bool is_object() const
    {
        return std::holds_alternative<JsonObject>(data);
    }
    bool is_array() const
    {
        return std::holds_alternative<JsonArray>(data);
    }
    bool is_string() const
    {
        return std::holds_alternative<std::string>(data);
    }
    bool is_number() const
    {
        return std::holds_alternative<double>(data);
    }

    const JsonObject& as_object() const
    {
        static const JsonObject empty;
        return is_object() ? std::get<JsonObject>(data) : empty;
    }
    const JsonArray& as_array() const
    {
        static const JsonArray empty;
        return is_array() ? std::get<JsonArray>(data) : empty;
    }
    std::string as_string(const std::string& def = {}) const
    {
        return is_string() ? std::get<std::string>(data) : def;
    }
    int as_int(int def = 0) const
    {
        return is_number() ? static_cast<int>(std::get<double>(data)) : def;
    }

    const JsonValue& get(const std::string& key) const
    {
        static const JsonValue null_val;
        if (!is_object())
        {
            return null_val;
        }
        const auto& obj = std::get<JsonObject>(data);
        const auto it = obj.find(key);
        return (it != obj.end()) ? it->second : null_val;
    }
};

inline std::string json_escape(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 8);
    out.push_back('"');
    for (unsigned char c : s)
    {
        switch (c)
        {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c < 0x20)
            {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                out += buf;
            }
            else
            {
                out.push_back(static_cast<char>(c));
            }
            break;
        }
    }
    out.push_back('"');
    return out;
}

inline std::string json_stringify(const JsonValue& v)
{
    if (std::holds_alternative<std::nullptr_t>(v.data))
    {
        return "null";
    }
    if (std::holds_alternative<bool>(v.data))
    {
        return std::get<bool>(v.data) ? "true" : "false";
    }
    if (std::holds_alternative<double>(v.data))
    {
        const double d = std::get<double>(v.data);
        const long long i = static_cast<long long>(d);
        if (static_cast<double>(i) == d)
        {
            return std::to_string(i);
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.10g", d);
        return buf;
    }
    if (std::holds_alternative<std::string>(v.data))
    {
        return json_escape(std::get<std::string>(v.data));
    }
    if (std::holds_alternative<JsonArray>(v.data))
    {
        std::string out = "[";
        const auto& arr = std::get<JsonArray>(v.data);
        for (size_t i = 0; i < arr.size(); ++i)
        {
            if (i > 0)
            {
                out.push_back(',');
            }
            out += json_stringify(arr[i]);
        }
        out.push_back(']');
        return out;
    }
    std::string out = "{";
    const auto& obj = std::get<JsonObject>(v.data);
    bool first = true;
    for (const auto& [k, val] : obj)
    {
        if (!first)
        {
            out.push_back(',');
        }
        first = false;
        out += json_escape(k);
        out.push_back(':');
        out += json_stringify(val);
    }
    out.push_back('}');
    return out;
}

class JsonParser
{
  public:
    explicit JsonParser(const std::string& src) : s_(src)
    {
    }

    bool parse(JsonValue& out)
    {
        skip_ws();
        return parse_value(out);
    }

  private:
    const std::string& s_;
    size_t p_ = 0;

    void skip_ws()
    {
        while (p_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[p_])))
        {
            ++p_;
        }
    }

    char peek() const
    {
        return (p_ < s_.size()) ? s_[p_] : '\0';
    }

    bool parse_value(JsonValue& out)
    {
        skip_ws();
        const char c = peek();
        if (c == '{')
        {
            return parse_object(out);
        }
        if (c == '[')
        {
            return parse_array(out);
        }
        if (c == '"')
        {
            std::string str;
            if (!parse_string(str))
            {
                return false;
            }
            out = JsonValue(std::move(str));
            return true;
        }
        if (c == 't' && s_.compare(p_, 4, "true") == 0)
        {
            p_ += 4;
            out = JsonValue(true);
            return true;
        }
        if (c == 'f' && s_.compare(p_, 5, "false") == 0)
        {
            p_ += 5;
            out = JsonValue(false);
            return true;
        }
        if (c == 'n' && s_.compare(p_, 4, "null") == 0)
        {
            p_ += 4;
            out = JsonValue(nullptr);
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
        {
            const size_t start = p_;
            if (peek() == '-')
            {
                ++p_;
            }
            while (std::isdigit(static_cast<unsigned char>(peek())))
            {
                ++p_;
            }
            if (peek() == '.')
            {
                ++p_;
                while (std::isdigit(static_cast<unsigned char>(peek())))
                {
                    ++p_;
                }
            }
            if (peek() == 'e' || peek() == 'E')
            {
                ++p_;
                if (peek() == '+' || peek() == '-')
                {
                    ++p_;
                }
                while (std::isdigit(static_cast<unsigned char>(peek())))
                {
                    ++p_;
                }
            }
            try
            {
                out = JsonValue(std::stod(s_.substr(start, p_ - start)));
                return true;
            }
            catch (...)
            {
                return false;
            }
        }
        return false;
    }

    bool parse_string(std::string& out)
    {
        if (peek() != '"')
        {
            return false;
        }
        ++p_;
        out.clear();
        while (p_ < s_.size())
        {
            const char c = s_[p_++];
            if (c == '"')
            {
                return true;
            }
            if (c == '\\' && p_ < s_.size())
            {
                const char e = s_[p_++];
                switch (e)
                {
                case '"':
                    out.push_back('"');
                    break;
                case '\\':
                    out.push_back('\\');
                    break;
                case '/':
                    out.push_back('/');
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                case 'u':
                    if (p_ + 4 <= s_.size())
                    {
                        unsigned int cp = 0;
                        for (int i = 0; i < 4; ++i)
                        {
                            const char h = s_[p_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9')
                            {
                                cp |= static_cast<unsigned int>(h - '0');
                            }
                            else if (h >= 'a' && h <= 'f')
                            {
                                cp |= static_cast<unsigned int>(h - 'a' + 10);
                            }
                            else if (h >= 'A' && h <= 'F')
                            {
                                cp |= static_cast<unsigned int>(h - 'A' + 10);
                            }
                        }
                        if (cp < 0x80)
                        {
                            out.push_back(static_cast<char>(cp));
                        }
                        else if (cp < 0x800)
                        {
                            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                        else
                        {
                            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                    }
                    break;
                default:
                    out.push_back(e);
                    break;
                }
            }
            else
            {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parse_array(JsonValue& out)
    {
        ++p_; // '['
        JsonArray arr;
        skip_ws();
        if (peek() == ']')
        {
            ++p_;
            out = JsonValue(std::move(arr));
            return true;
        }
        while (p_ < s_.size())
        {
            JsonValue elem;
            if (!parse_value(elem))
            {
                return false;
            }
            arr.push_back(std::move(elem));
            skip_ws();
            if (peek() == ',')
            {
                ++p_;
                continue;
            }
            if (peek() == ']')
            {
                ++p_;
                out = JsonValue(std::move(arr));
                return true;
            }
            return false;
        }
        return false;
    }

    bool parse_object(JsonValue& out)
    {
        ++p_; // '{'
        JsonObject obj;
        skip_ws();
        if (peek() == '}')
        {
            ++p_;
            out = JsonValue(std::move(obj));
            return true;
        }
        while (p_ < s_.size())
        {
            skip_ws();
            std::string key;
            if (!parse_string(key))
            {
                return false;
            }
            skip_ws();
            if (peek() != ':')
            {
                return false;
            }
            ++p_;
            JsonValue val;
            if (!parse_value(val))
            {
                return false;
            }
            obj[std::move(key)] = std::move(val);
            skip_ws();
            if (peek() == ',')
            {
                ++p_;
                continue;
            }
            if (peek() == '}')
            {
                ++p_;
                out = JsonValue(std::move(obj));
                return true;
            }
            return false;
        }
        return false;
    }
};

} // namespace takt::lsp
