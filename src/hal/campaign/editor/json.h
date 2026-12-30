// The editor helper's protocol: one JSON object a line. Just enough of JSON for it: UTF-8 in and out, objects in the
// order written, a depth limit, and no exceptions from a bad line.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace camp::json {

struct Value {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> members;

    Value() = default;
    Value(bool v) : type(Type::Bool), b(v) {}
    Value(int v) : type(Type::Number), n(v) {}
    Value(double v) : type(Type::Number), n(v) {}
    Value(std::string v) : type(Type::String), s(std::move(v)) {}
    Value(const char* v) : type(Type::String), s(v) {}
    static Value array() { Value v; v.type = Type::Array; return v; }
    static Value object() { Value v; v.type = Type::Object; return v; }

    Value& add(std::string key, Value v) { return members.emplace_back(std::move(key), std::move(v)), *this; }
    Value& push(Value v) { return items.push_back(std::move(v)), *this; }
    const Value* get(std::string_view key) const {
        for (const auto& m : members)
            if (m.first == key) return &m.second;
        return nullptr;
    }
    std::string dump() const {
        std::string out;
        write(out);
        return out;
    }

private:
    // Text that is not UTF-8 (a mod's file in another code page) goes out as U+FFFD, so the line stays readable.
    static void quote(std::string& out, const std::string& text) {
        out += '"';
        for (size_t i = 0; i < text.size();) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            if (c < 0x80) {
                if (c == '"' || c == '\\') out += '\\', out += char(c);
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "\\r";
                else if (c == '\t') out += "\\t";
                else if (c < 0x20) {
                    char u[8];
                    std::snprintf(u, sizeof u, "\\u%04x", c);
                    out += u;
                } else out += char(c);
                ++i;
                continue;
            }
            const int len = c >= 0xC2 && c <= 0xDF ? 2 : c >= 0xE0 && c <= 0xEF ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
            unsigned code = len == 2 ? c & 0x1F : len == 3 ? c & 0x0F : c & 0x07;
            bool good = len && i + size_t(len) <= text.size();
            for (int k = 1; good && k < len; ++k) {
                const unsigned char t = static_cast<unsigned char>(text[i + size_t(k)]);
                good = (t & 0xC0) == 0x80;
                code = code << 6 | (t & 0x3F);
            }
            if (good) good = !(len == 3 && (code < 0x800 || (code >= 0xD800 && code <= 0xDFFF))) && !(len == 4 && (code < 0x10000 || code > 0x10FFFF));
            if (good) out.append(text, i, size_t(len)), i += size_t(len);
            else out += "\xEF\xBF\xBD", ++i;
        }
        out += '"';
    }
    void write(std::string& out) const {
        switch (type) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += b ? "true" : "false"; break;
        case Type::Number: {
            char buf[32];
            if (!std::isfinite(n)) std::snprintf(buf, sizeof buf, "null");
            else if (n == std::floor(n) && std::fabs(n) < 1e15) std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(n));
            else std::snprintf(buf, sizeof buf, "%.6g", n);
            out += buf;
            break;
        }
        case Type::String: quote(out, s); break;
        case Type::Array:
            out += '[';
            for (size_t i = 0; i < items.size(); ++i) {
                if (i) out += ',';
                items[i].write(out);
            }
            out += ']';
            break;
        case Type::Object:
            out += '{';
            for (size_t i = 0; i < members.size(); ++i) {
                if (i) out += ',';
                quote(out, members[i].first);
                out += ':';
                members[i].second.write(out);
            }
            out += '}';
            break;
        }
    }
};

class Parser {
public:
    explicit Parser(std::string_view text) : t_(text) {}
    // nullopt for anything but one complete value.
    std::optional<Value> parse() {
        Value v;
        if (!value(v, 0)) return std::nullopt;
        space();
        return i_ == t_.size() ? std::optional<Value>(std::move(v)) : std::nullopt;
    }

private:
    void space() {
        while (i_ < t_.size() && (t_[i_] == ' ' || t_[i_] == '\t' || t_[i_] == '\r' || t_[i_] == '\n')) ++i_;
    }
    bool eat(char c) {
        space();
        if (i_ >= t_.size() || t_[i_] != c) return false;
        ++i_;
        return true;
    }
    bool word(std::string_view w) {
        if (t_.substr(i_, w.size()) != w) return false;
        i_ += w.size();
        return true;
    }
    int hex4() {
        if (i_ + 4 > t_.size()) return -1;
        int v = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = t_[i_++];
            v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -100000);
            if (v < 0) return -1;
        }
        return v;
    }
    static void utf8(std::string& out, unsigned c) {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) out += char(0xC0 | c >> 6), out += char(0x80 | (c & 63));
        else if (c < 0x10000) out += char(0xE0 | c >> 12), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
        else out += char(0xF0 | c >> 18), out += char(0x80 | (c >> 12 & 63)), out += char(0x80 | (c >> 6 & 63)), out += char(0x80 | (c & 63));
    }
    bool string(std::string& out) {
        if (!eat('"')) return false;
        while (i_ < t_.size()) {
            const char c = t_[i_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (i_ >= t_.size()) return false;
            const char e = t_[i_++];
            if (e == '"' || e == '\\' || e == '/') out += e;
            else if (e == 'n') out += '\n';
            else if (e == 't') out += '\t';
            else if (e == 'r') out += '\r';
            else if (e == 'b') out += '\b';
            else if (e == 'f') out += '\f';
            else if (e == 'u') {
                int u = hex4();
                if (u < 0) return false;
                if (u >= 0xD800 && u <= 0xDBFF && t_.substr(i_, 2) == "\\u") {
                    i_ += 2;
                    const int low = hex4();
                    if (low < 0xDC00 || low > 0xDFFF) return false;
                    u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
                } else if (u >= 0xD800 && u <= 0xDFFF) u = 0xFFFD;
                utf8(out, unsigned(u));
            } else return false;
        }
        return false;
    }
    bool value(Value& v, int depth) {
        if (depth > 32) return false;
        space();
        if (i_ >= t_.size()) return false;
        const char c = t_[i_];
        if (c == '"') return v.type = Value::Type::String, string(v.s);
        if (c == '{') {
            ++i_;
            v.type = Value::Type::Object;
            if (eat('}')) return true;
            do {
                std::string key;
                Value item;
                if (!string(key) || !eat(':') || !value(item, depth + 1)) return false;
                v.members.emplace_back(std::move(key), std::move(item));
            } while (eat(','));
            return eat('}');
        }
        if (c == '[') {
            ++i_;
            v.type = Value::Type::Array;
            if (eat(']')) return true;
            do {
                Value item;
                if (!value(item, depth + 1)) return false;
                v.items.push_back(std::move(item));
            } while (eat(','));
            return eat(']');
        }
        if (word("null")) return true;
        if (word("true")) return v = Value(true), true;
        if (word("false")) return v = Value(false), true;
        if (c != '-' && (c < '0' || c > '9')) return false;
        size_t end = i_ + 1;
        while (end < t_.size() && std::string_view("0123456789+-.eE").find(t_[end]) != std::string_view::npos) ++end;
        const std::string number(t_.substr(i_, end - i_));
        char* stop = nullptr;
        const double n = std::strtod(number.c_str(), &stop);
        if (stop != number.c_str() + number.size() || !std::isfinite(n)) return false;
        i_ = end;
        v = Value(n);
        return true;
    }
    std::string_view t_;
    size_t i_ = 0;
};

inline std::optional<Value> parse(std::string_view text) { return Parser(text).parse(); }

} // namespace camp::json
