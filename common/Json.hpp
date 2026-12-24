#pragma once
// Tiny dependency-free JSON reader/writer. Objects keep insertion order, so saved files diff well in Git.
#include <charconv>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace json {

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;
    Value(bool v) : m_type(Type::Bool), m_bool(v) {}
    Value(double v) : m_type(Type::Number), m_num(v) {}
    Value(int v) : m_type(Type::Number), m_num(v) {}
    Value(unsigned v) : m_type(Type::Number), m_num(v) {}
    Value(const char* v) : m_type(Type::String), m_str(v) {}
    Value(std::string v) : m_type(Type::String), m_str(std::move(v)) {}

    static Value Array() { Value v; v.m_type = Type::Array; return v; }
    static Value Object() { Value v; v.m_type = Type::Object; return v; }

    Type type() const { return m_type; }
    bool isArray() const { return m_type == Type::Array; }
    bool isObject() const { return m_type == Type::Object; }
    bool isString() const { return m_type == Type::String; }
    const std::string& keyAt(size_t i) const { return m_keys[i]; } // objects only

    bool asBool(bool d = false) const { return m_type == Type::Bool ? m_bool : d; }
    double asNumber(double d = 0.0) const { return m_type == Type::Number ? m_num : d; }
    int asInt(int d = 0) const { return m_type == Type::Number ? static_cast<int>(std::llround(m_num)) : d; }
    float asFloat(float d = 0.0f) const { return m_type == Type::Number ? static_cast<float>(m_num) : d; }
    std::string asString(const std::string& d = std::string()) const { return m_type == Type::String ? m_str : d; }

    // Object access
    Value& set(const std::string& key, Value v) {
        if (m_type == Type::Null) m_type = Type::Object;
        for (size_t i = 0; i < m_keys.size(); ++i) {
            if (m_keys[i] == key) { m_items[i] = std::move(v); return m_items[i]; }
        }
        m_keys.push_back(key);
        m_items.push_back(std::move(v));
        return m_items.back();
    }
    const Value* find(const std::string& key) const {
        if (m_type != Type::Object) return nullptr;
        for (size_t i = 0; i < m_keys.size(); ++i)
            if (m_keys[i] == key) return &m_items[i];
        return nullptr;
    }

    // Array access
    Value& push(Value v) {
        if (m_type == Type::Null) m_type = Type::Array;
        m_items.push_back(std::move(v));
        return m_items.back();
    }
    size_t size() const { return m_items.size(); }
    const Value& at(size_t i) const { return m_items[i]; }
    const std::vector<Value>& items() const { return m_items; }

    std::string dump() const {
        std::string out;
        write(out, 0);
        out += '\n';
        return out;
    }

private:
    bool isScalar() const { return m_type != Type::Array && m_type != Type::Object; }

    static void writeString(std::string& out, const std::string& s) {
        out += '"';
        for (unsigned char c : s) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
            }
        }
        out += '"';
    }

    static void writeNumber(std::string& out, double n) {
        if (!std::isfinite(n)) { out += "0"; return; }
        char buf[48];
        const float f = static_cast<float>(n);
        std::to_chars_result r = (static_cast<double>(f) == n)
            ? std::to_chars(buf, buf + sizeof buf, f)
            : std::to_chars(buf, buf + sizeof buf, n);
        out.append(buf, r.ptr);
    }

    void write(std::string& out, int depth) const {
        switch (m_type) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += m_bool ? "true" : "false"; break;
        case Type::Number: writeNumber(out, m_num); break;
        case Type::String: writeString(out, m_str); break;
        case Type::Array: {
            bool inlineArray = m_items.size() <= 8;
            for (const Value& v : m_items) inlineArray = inlineArray && v.isScalar();
            if (m_items.empty()) { out += "[]"; break; }
            if (inlineArray) {
                out += '[';
                for (size_t i = 0; i < m_items.size(); ++i) {
                    if (i) out += ", ";
                    m_items[i].write(out, depth);
                }
                out += ']';
            } else {
                out += "[\n";
                for (size_t i = 0; i < m_items.size(); ++i) {
                    out.append(static_cast<size_t>(depth + 1) * 2, ' ');
                    m_items[i].write(out, depth + 1);
                    out += (i + 1 < m_items.size()) ? ",\n" : "\n";
                }
                out.append(static_cast<size_t>(depth) * 2, ' ');
                out += ']';
            }
            break;
        }
        case Type::Object: {
            if (m_items.empty()) { out += "{}"; break; }
            out += "{\n";
            for (size_t i = 0; i < m_items.size(); ++i) {
                out.append(static_cast<size_t>(depth + 1) * 2, ' ');
                writeString(out, m_keys[i]);
                out += ": ";
                m_items[i].write(out, depth + 1);
                out += (i + 1 < m_items.size()) ? ",\n" : "\n";
            }
            out.append(static_cast<size_t>(depth) * 2, ' ');
            out += '}';
            break;
        }
        }
    }

    Type m_type = Type::Null;
    bool m_bool = false;
    double m_num = 0.0;
    std::string m_str;
    std::vector<std::string> m_keys; // objects only
    std::vector<Value> m_items;      // array items or object values
};

namespace detail {

class Parser {
public:
    explicit Parser(const std::string& s) : m_s(s) {}

    bool parse(Value& out, std::string& err) {
        skipWs();
        if (!value(out, 0)) { err = m_err; return false; }
        skipWs();
        if (m_i != m_s.size()) { fail("unexpected trailing characters"); err = m_err; return false; }
        return true;
    }

private:
    bool fail(const char* msg) {
        if (m_err.empty()) {
            int line = 1, col = 1;
            for (size_t i = 0; i < m_i && i < m_s.size(); ++i) {
                if (m_s[i] == '\n') { ++line; col = 1; } else { ++col; }
            }
            m_err = std::string(msg) + " (line " + std::to_string(line) + ", column " + std::to_string(col) + ")";
        }
        return false;
    }

    void skipWs() {
        while (m_i < m_s.size() && (m_s[m_i] == ' ' || m_s[m_i] == '\n' || m_s[m_i] == '\r' || m_s[m_i] == '\t')) ++m_i;
    }

    bool literal(const char* word) {
        size_t n = std::char_traits<char>::length(word);
        if (m_s.compare(m_i, n, word) != 0) return false;
        m_i += n;
        return true;
    }

    bool value(Value& out, int depth) {
        if (depth > 64) return fail("nesting too deep");
        if (m_i >= m_s.size()) return fail("unexpected end of file");
        const char c = m_s[m_i];
        if (c == '{') return object(out, depth);
        if (c == '[') return array(out, depth);
        if (c == '"') { std::string s; if (!string(s)) return false; out = Value(std::move(s)); return true; }
        if (c == 't') { if (!literal("true")) return fail("invalid literal"); out = Value(true); return true; }
        if (c == 'f') { if (!literal("false")) return fail("invalid literal"); out = Value(false); return true; }
        if (c == 'n') { if (!literal("null")) return fail("invalid literal"); out = Value(); return true; }
        return number(out);
    }

    bool number(Value& out) {
        const size_t start = m_i;
        while (m_i < m_s.size()) {
            const char c = m_s[m_i];
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') ++m_i; else break;
        }
        if (start == m_i) return fail("unexpected character");
        const std::string token = m_s.substr(start, m_i - start);
        char* end = nullptr;
        const double d = std::strtod(token.c_str(), &end);
        if (end != token.c_str() + token.size()) { m_i = start; return fail("invalid number"); }
        out = Value(d);
        return true;
    }

    static void appendUtf8(std::string& s, unsigned cp) {
        if (cp < 0x80) { s += static_cast<char>(cp); }
        else if (cp < 0x800) { s += static_cast<char>(0xC0 | (cp >> 6)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { s += static_cast<char>(0xE0 | (cp >> 12)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
        else { s += static_cast<char>(0xF0 | (cp >> 18)); s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    }

    bool hex4(unsigned& out) {
        if (m_i + 4 > m_s.size()) return fail("bad \\u escape");
        out = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = m_s[m_i++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= static_cast<unsigned>(c - 'A' + 10);
            else return fail("bad \\u escape");
        }
        return true;
    }

    bool string(std::string& out) {
        ++m_i; // opening quote
        while (m_i < m_s.size()) {
            const char c = m_s[m_i++];
            if (c == '"') return true;
            if (c != '\\') { out += c; continue; }
            if (m_i >= m_s.size()) break;
            const char e = m_s[m_i++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                unsigned cp = 0;
                if (!hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF && m_i + 1 < m_s.size() && m_s[m_i] == '\\' && m_s[m_i + 1] == 'u') {
                    m_i += 2;
                    unsigned lo = 0;
                    if (!hex4(lo)) return false;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                appendUtf8(out, cp);
                break;
            }
            default: return fail("invalid escape");
            }
        }
        return fail("unterminated string");
    }

    bool array(Value& out, int depth) {
        ++m_i;
        out = Value::Array();
        skipWs();
        if (m_i < m_s.size() && m_s[m_i] == ']') { ++m_i; return true; }
        while (true) {
            skipWs();
            Value v;
            if (!value(v, depth + 1)) return false;
            out.push(std::move(v));
            skipWs();
            if (m_i >= m_s.size()) return fail("unterminated array");
            if (m_s[m_i] == ',') { ++m_i; continue; }
            if (m_s[m_i] == ']') { ++m_i; return true; }
            return fail("expected ',' or ']'");
        }
    }

    bool object(Value& out, int depth) {
        ++m_i;
        out = Value::Object();
        skipWs();
        if (m_i < m_s.size() && m_s[m_i] == '}') { ++m_i; return true; }
        while (true) {
            skipWs();
            if (m_i >= m_s.size() || m_s[m_i] != '"') return fail("expected string key");
            std::string key;
            if (!string(key)) return false;
            skipWs();
            if (m_i >= m_s.size() || m_s[m_i] != ':') return fail("expected ':'");
            ++m_i;
            skipWs();
            Value v;
            if (!value(v, depth + 1)) return false;
            out.set(key, std::move(v));
            skipWs();
            if (m_i >= m_s.size()) return fail("unterminated object");
            if (m_s[m_i] == ',') { ++m_i; continue; }
            if (m_s[m_i] == '}') { ++m_i; return true; }
            return fail("expected ',' or '}'");
        }
    }

    const std::string& m_s;
    size_t m_i = 0;
    std::string m_err;
};

} // namespace detail

inline bool Parse(const std::string& text, Value& out, std::string& err) {
    detail::Parser p(text);
    return p.parse(out, err);
}

} // namespace json
